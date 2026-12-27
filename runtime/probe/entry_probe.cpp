#include "host/double_click.h"
#include "host/waiting.h"
#ifdef BT2_GPU_GS
#include "gs/gpu/gpu_gs_mirror.h"
#include "gs/gpu/in_between_frames.h"
#include "scene/scene_live.h"
#endif
#include "host/live_settings.h"
#include "host/viewer_window.h"
#include "gs/textures/gs_texture_names.h"
#include "probe_state.h"
#include "game_starter.h"
#include "online_session.h"
#include "quick_start.h"
#include "host/audio_device.h"
#include "host/crash_handler.h"
#include "host/stall_watchdog.h"
#include "host/drop_log.h"
#include "probe/run_ahead_measure.h"
#include "probe/rerun_check.h"
#include "probe/run_ahead.h"
#include "host/fallback_log.h"
#include "host/flight_recorder.h"
#include "host/early_picture.h"
#include "host/usual_moment.h"
#include "host/list_prediction.h"
#include "host/frame_pacer.h"
#include "host/host_input.h"
#include "host/input_mapping.h"
#include "host/upnp_port.h"
#include "host/loading_skip.h"
#include "host/player_session.h"
#include "host/power_throttling.h"
#include "host/sample_profiler.h"
#include "host/thread_priority.h"
#include "host/wav_writer.h"
#include "vu/vu1_program.h"
#include "ee/ee_runtime.h"
#include "ee/dma_chain.h"
#include "ee/guest_image.h"
#include "ee/native_functions.h"
#include "native/game_block.h"
#include "ee/ps2_runtime_macros.h"
#include "ee/state_hash.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <filesystem>
#include <functional>
#include <tuple>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#if defined(_WIN32) && defined(_DEBUG)
#include <crtdbg.h>
#endif

// Entry probe: runs the generated BT2 entry on a prepared guest image with the startup evidence (every
// input; tools/ps2recomp/run_startup_probe.py passes them), classifies the checked boundary where it
// stops, validates the reached state and writes the private report. Stages live in probe_inputs.cpp,
// startup_bindings.cpp, checkpoint_checks.cpp and probe_reports.cpp.

// 60 fps battles (gs/gpu/in_between_frames.h): the picture shown in the field between two fight flips,
// and the fight's 30 fps waits counted per frame (a frame that waited is a fight frame).
namespace sixty_fps {
std::function<void()> field_picture; // Called at each field's end before its deadline is waited for.
unsigned main_flip = 0; // The last flip whose own picture was handed to the window (its in-between picture goes a field later).
// The in-between picture shown from its own thread the moment it is drawn (on_picture), a field after its flip's picture:
// the game's thread is busy with the next field's work then and handed it over 7 ms late. `direct`: that way is on;
// `shown_main_flip`: the flip whose own picture went out last; `job_flip`: the flip each recent job belongs to;
// `keeping_up`: the in-between pictures keep up (InBetweenFrames::keepsUp); `direct_shown`: one went out since the
// game's thread last looked.
std::atomic<bool> direct{false}, keeping_up{true}, direct_shown{false};
std::atomic<unsigned> shown_main_flip{0};
std::array<std::atomic<unsigned>, 16> job_flip{};
// How long after its flip each recent in-between picture was ready: it is drawn from the next frame's commands, which the
// game sends during the field after the flip, so the flip's own picture waits until its partner can follow a field later.
std::chrono::steady_clock::time_point main_flipped{};
std::array<std::chrono::steady_clock::duration, 120> partner_ready{};
std::size_t partner_count = 0, partner_next = 0;
inline void notePartnerReady(std::chrono::steady_clock::time_point ready_at) {
    partner_ready[partner_next++ % partner_ready.size()] = ready_at - main_flipped;
    partner_count = std::min(partner_count + 1, partner_ready.size());
}
// When 99% of recent in-between pictures were ready after their flip, plus a millisecond (zero before any).
inline std::chrono::steady_clock::duration partnerReadyAfterFlip() {
    if (!partner_count) return std::chrono::steady_clock::duration::zero();
    auto recent = partner_ready;
    std::sort(recent.begin(), recent.begin() + partner_count);
    return recent[std::min(partner_count - 1, partner_count * 99 / 100)] + std::chrono::milliseconds(1);
}
unsigned fight_waits = 0;
unsigned story_waits = 0; // Those of the story's map and scenes alone, for the new renderer.
bool watching = false; // The last of them was a story scene's that the player only watches.
bool counting = false;
// Early pictures (with Low input lag; BT2_SIXTY_FPS_EARLY=0 turns them off): a fight frame's in-between picture and its
// own go out from the end of the field its list was sent in, a field apart (InBetweenFrames::finishEarly), instead of
// around its flip two fields later. `early_shown`: an early in-between picture went out since the game's thread last looked.
bool early = false;
std::atomic<bool> early_shown{false};
std::uint64_t last_fight_field = 0; // The field in which a fight frame last waited for its step (the drop log's context).
}

// "Low input lag" (BT2_LOW_INPUT_LAG=1, the setting; host/early_picture.h): the picture after a flip goes out at the end
// of the flip's field instead of at the next flip.
// The renderer's held picture slots (GpuGsBackend::held_slots) of the 60 fps fights' early pairs; the rest are Low input
// lag's own.
constexpr unsigned early_pair_slots = 4;

namespace low_lag {
std::function<void()> field_picture; // Called at each field's end, after sixty_fps::field_picture, before the deadline.
EarlyPicture early;
std::chrono::steady_clock::time_point shown_at{}; // When the last early picture was handed to the window.
std::pair<unsigned, unsigned> picture_size{}; // The size of the last flip's picture (an early one's, which another thread presents).
}

// A 60 fps fight frame's in-between picture: to the drop log and the flight recorder.
// BT2_LATENCY_LOG=<path>: each shown flip (the flip handler, run-ahead's pictures); tools/perf/latency_report.py.
static std::ofstream& latencyLog() {
    static std::ofstream log = [] {const char* p = std::getenv("BT2_LATENCY_LOG");return p ? std::ofstream(p) : std::ofstream();}();
    return log;
}
static std::mutex latency_lock; // The game's thread and the GS thread (run-ahead's pictures) write lines.
// The latency log's "shown,<flip>,<microseconds>": when a fight frame's own picture is presented where the flip line
// cannot say (60 fps fights' early pairs, run-ahead), to compare press to picture by flip.
static void noteShown(unsigned flip, std::chrono::steady_clock::time_point at) {
    auto& log = latencyLog();
    if (!log.is_open()) return;
    std::lock_guard hold(latency_lock);
    log << "shown," << flip << ',' << std::chrono::duration_cast<std::chrono::microseconds>(at.time_since_epoch()).count() << '\n';
}

// "own,<microseconds>,<microseconds>": the field a fight step was computed in began, and its own picture is presented.
static void noteOwn(std::chrono::steady_clock::time_point field_start, std::chrono::steady_clock::time_point at) {
    auto& log = latencyLog();
    if (!log.is_open()) return;
    const auto us = [](auto t) {return std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count();};
    std::lock_guard hold(latency_lock);
    log << "own," << us(field_start) << ',' << us(at) << '\n';
}

// BT2_SIXTY_FPS_SNAPSHOT="<flip>:<path>;...": the in-between pictures of those flips' frames, written (a check).
static const std::map<unsigned, std::string>& sixtySnapshots() {
    static const std::map<unsigned, std::string> shots = [] {
        std::map<unsigned, std::string> parsed;
        if (const char* list = std::getenv("BT2_SIXTY_FPS_SNAPSHOT")) {
            const std::string text = list;
            for (std::size_t at = 0; at < text.size();) {
                const auto end = std::min(text.find(';', at), text.size());const auto entry = text.substr(at, end - at);
                const auto colon = entry.find(':');
                if (colon != std::string::npos) parsed[static_cast<unsigned>(std::stoul(entry))] = entry.substr(colon + 1);
                at = end + 1;
            }
        }
        return parsed;
    }();
    return shots;
}

static void inBetweenOutcome(DropLog::InBetween outcome) {
    drop_log.inBetween(outcome);
    flight_recorder.inBetween(FlightRecorder::InBetween(unsigned(outcome) + 1)); // The same order, after None.
}

int main(int argc, char** argv) {
#ifdef _WIN32
    const bool terminal = double_click::useTerminal();
    if (argc == 1) return double_click::play(terminal); // Without a disc image: started by hand.
#endif
#if defined(_WIN32) && defined(_DEBUG)
    // Automated runs: the debug library's assertions and heap reports go to the error output, not a dialog.
    for (const int kind : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {_CrtSetReportMode(kind, _CRTDBG_MODE_FILE);_CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);}
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    // A crash says where in the run's messages and leaves a dump (host/crash_handler.h): a player's run in their user
    // folder (beside the settings file), other runs where BT2_CRASH_DUMPS names.
    // The flight recorder's last 20 s (host/flight_recorder.h) are written beside the dump.
    {
        std::filesystem::path folder;
        if (const char* settings = std::getenv("BT2_PLAYER_SETTINGS")) folder = std::filesystem::path(settings).parent_path();
        else if (const char* dumps = std::getenv("BT2_CRASH_DUMPS")) folder = dumps;
        if (!folder.empty())
            crash_handler::install(folder, [folder] {
                UpnpPort::closeAll(std::chrono::seconds(2)); // An online battle's port on the router (host/upnp_port.h).
                std::string text = drop_log.summary();
                if (flight_recorder.fields()) {
                    const auto record = flight_recorder.write(folder, "the run stopped (its reason is in the run's messages, user/last-run.log).");
                    text += record.empty() ? "Flight record: could not be written.\n" : "Flight record: the last fields written to " + FlightRecorder::pathText(record) + "\n";
                }
                return text;
            });
    }
    stopPowerThrottling();
    try {
        live_settings::atStart(); // A player's run: the switches from their settings file.
        prepareOnlineSession(); // BT2_NET: before anything reads the switches a session sets.
        if (argc != probe_argument_count) throw std::runtime_error("Usage: lost-courage STOP_REPORT DISC_IMAGE");
        // The game's memory at its start, made from the player's disc image (ee/guest_image.h).
        const std::vector<std::uint8_t> image = guestImage(gameExecutableFromDisc(argv[2]));
        EeRuntime runtime;
        runtime.ee_sound_dispatch_probe = std::getenv("BT2_EE_SOUND_DISPATCH_PROBE") != nullptr;
        runtime.ee_queued_sound_rpc = !runtime.ee_sound_dispatch_probe;
        // Frame budget: stop after this many display flips (default 1000, none in viewer mode;
        // BT2_FRAME_LIMIT overrides, 0 disables).
        const bool viewer_mode = std::getenv("BT2_VIEWER") != nullptr;
        runtime.frame_limit = viewer_mode ? 0 : 1000;
        if (const char* limit = std::getenv("BT2_FRAME_LIMIT")) runtime.frame_limit = static_cast<unsigned>(std::stoul(limit));
        if (const char* watch = std::getenv("BT2_EE_WATCH_FLOAT")) {
            runtime.float_watch_address = static_cast<std::uint32_t>(std::stoul(watch, nullptr, 16));
            runtime.float_watch_limit = std::strchr(watch, ':') ? std::stof(std::strchr(watch, ':') + 1) : 1e9f;
        }
        // BT2_STALL_FIELDS: fields without a display flip before the run stops (default 3600).
        if (const char* limit = std::getenv("BT2_STALL_FIELDS")) runtime.flipless_field_limit = static_cast<unsigned>(std::stoul(limit));
        // BT2_STATE_HASH=<path>: a hash of the guest memories at the end of every field; with
        // BT2_STATE_HASH_PAGES=<field> also each 4 KB page's hash at that field (compare_state_hash.py).
        std::unique_ptr<StateHashLog> state_hash;
        if (const char* path = std::getenv("BT2_STATE_HASH")) {
            const char* pages = std::getenv("BT2_STATE_HASH_PAGES");
            state_hash = std::make_unique<StateHashLog>(path, pages ? static_cast<unsigned>(std::stoul(pages)) : 0u);
            // BT2_STATE_HASH_SKIP=<hex from>-<hex to>: pages of main RAM left out, the end not included (the main stack: 1ff0-2000).
            std::size_t skip_from = 0, skip_to = 0;
            if (const char* skip = std::getenv("BT2_STATE_HASH_SKIP"); skip && std::strchr(skip, '-')) {
                skip_from = std::stoul(skip, nullptr, 16);
                skip_to = std::stoul(std::strchr(skip, '-') + 1, nullptr, 16);
            }
            runtime.on_field_end = [&runtime, &state_hash, skip_from, skip_to] {
                runtime.settleGsDownloads(); // Guest memory as a synchronous readback leaves it (ee/gs_downloads_later.h).
                const StateHashLog::Region regions[] = {{"ee", runtime.memory(), skip_from, skip_to}, {"sp", runtime.scratchpad()},
                    {"vu0", runtime.vu0_memory_}, {"vu1data", runtime.vif1.vu.data}, {"vu1code", runtime.vif1.vu.program}};
                state_hash->field(static_cast<unsigned>(runtime.vblank_deliveries + 1), static_cast<unsigned>(runtime.gs_display_flips), regions);
            };
        }
        // BT2_FIELD_LOG=<path>: one line per field (where loading time goes): the field, flips, the disc's
        // sector reads, file and CRI stream requests, the load-wait idle points so far, the peak of the
        // field's mixed audio (0: silent), and the IPU's decoded macroblocks so far (the films).
        static std::ofstream field_log;
        static int field_audio_peak = -1;
        if (const char* path = std::getenv("BT2_FIELD_LOG")) {
            field_log.open(path);
            if (!field_log) throw std::runtime_error(std::string("Cannot write the field log ") + path);
            field_log << "field,microseconds,calls,flips,sector_reads,file_requests,stream_transfers,load_idles,audio_peak,ipu_macroblocks\n";
            auto previous = std::move(runtime.on_field_end);
            runtime.on_field_end = [&runtime, previous] {
                if (previous) previous();
                // The field's time on the game's thread (with the pacer's wait, when there is one).
                static auto last = std::chrono::steady_clock::now();
                const auto now = std::chrono::steady_clock::now();
                const auto microseconds = std::chrono::duration_cast<std::chrono::microseconds>(now - last).count();last = now;
                field_log << runtime.vblank_deliveries + 1 << ',' << microseconds << ',' << runtime.guest_calls << ',' << runtime.gs_display_flips << ',' << runtime.ncmd_read_calls << ','
                    << runtime.fileio_calls << ',' << runtime.cri_stream_transfers << ','
                    << runtime.load_poll_idles + runtime.file_load_idles + runtime.asset_poll_idles << ',' << field_audio_peak << ',' << runtime.ipu.macroblocks << '\n';
                field_audio_peak = -1;
            };
        }
        // BT2_NO_INTERIOR_ENTRIES: dispatch knows function starts only (compare with the default).
        if (std::getenv("BT2_NO_INTERIOR_ENTRIES")) runtime.interior_entries_disabled = true;
        // BT2_AUDIO_WAV=<path>: the mixed audio of the run as a 48 kHz stereo WAV file.
        std::unique_ptr<WavWriter> wav;
        if (const char* path = std::getenv("BT2_AUDIO_WAV")) {
            wav = std::make_unique<WavWriter>(path, AudioMixer::rate, 2);
        }
        // BT2_AUDIO_DEVICE: play the mixed audio on the default audio device.
        // Pacing: with the viewer or the audio device the run is held at the game's field rate by the
        // clock (host/frame_pacer.h). Each field waits once for its deadline, when its picture is shown
        // or at its end. With the device, the period follows the device's queue (kept near 50 ms).
        struct Speaker {
            std::unique_ptr<AudioDevice> device;
            ~Speaker() {
                if (device) std::cerr << std::dec << "Audio device: " << device->fields << " fields played, ran dry before " << device->dry
                    << ", waited " << device->waits << " times for the device." << std::endl;
            }
        };
        static Speaker speaker; // Static, so the summary is also printed when the viewer's closing ends the run.
        static std::unique_ptr<FramePacer> pacer;
        static bool quick_title = false; // BT2_QUICK_TITLE: the startup still in fast forward.
        // Without a playback device (none set as default, disabled or unplugged) the run goes on in
        // silence, paced by the clock alone as with the viewer; the log names the reason.
        if (std::getenv("BT2_AUDIO_DEVICE")) {
            try {
                speaker.device = std::make_unique<AudioDevice>(AudioMixer::rate, 2, AudioMixer::rate / 4);
                speaker.device->fillTo(AudioMixer::rate / 20); // The queue starts at its target level.
            } catch (const std::exception& error) {
                speaker.device.reset();
                std::cerr << "Sound off: " << error.what() << ". The game runs without sound." << std::endl;
            }
        }
        // BT2_MASTER_VOLUME=<percent> (tool runs): the mix's volume, as the setting (0: the device paces the run in silence).
        if (const char* volume = std::getenv("BT2_MASTER_VOLUME")) runtime.audio_mixer.master_percent = static_cast<unsigned>(std::stoul(volume));
        if (viewer_mode || speaker.device) {
            pacer = std::make_unique<FramePacer>();
            // A paced run: the game's busiest fields must not share a core with the renderers (host/thread_priority.h).
            if (const auto reserved = reserveCoreForTheGame(); !reserved.empty()) std::cerr << "Game thread: " << reserved << '.' << std::endl;
        }
        // The frame-drop log (host/drop_log.h): every paced field's lateness with what it was doing, summed up at the
        // run's end in its messages (a player's user/last-run.log).
        static struct DropSummary {
            ~DropSummary() {
                const auto text = drop_log.summary();if (!text.empty()) std::cerr << text << std::flush;
                // BT2_FLIGHT_RECORD=<absolute folder>: the flight recorder's last fields written at the run's end too.
                if (const char* folder = std::getenv("BT2_FLIGHT_RECORD"); folder && flight_recorder.fields()) {
                    const auto record = flight_recorder.write(folder, "the run ended (BT2_FLIGHT_RECORD).");
                    std::cerr << (record.empty() ? std::string("Flight record: could not be written.") : "Flight record: " + FlightRecorder::pathText(record)) << std::endl;
                }
            }
        } drop_summary;
        // BT2_FAST_FORWARD: the whole run in fast forward, as when its key is held (to measure it).
        if (pacer && std::getenv("BT2_FAST_FORWARD")) pacer->free_run = true;
        // BT2_FAST_LOADING=1 (always on for a player): silent loading waits run free (host/loading_skip.h).
        static struct FastLoading {
            bool on = false;LoadingSkip skip;
            ~FastLoading() {if (on) std::cerr << std::dec << "Fast loading: " << skip.fields << " fields run free." << std::endl;}
        } fast_loading;
        fast_loading.on = pacer && std::getenv("BT2_FAST_LOADING") && std::string_view(std::getenv("BT2_FAST_LOADING")) == "1";
        // Its second part, also with sound: a file the game waits for takes no fields (EeRuntime::fileWait). BT2_FILES_AT_ONCE=0: off.
        runtime.files_at_once = std::getenv("BT2_FAST_LOADING") && std::string_view(std::getenv("BT2_FAST_LOADING")) == "1" && !std::getenv("BT2_NET")
            && !(std::getenv("BT2_FILES_AT_ONCE") && std::string_view(std::getenv("BT2_FILES_AT_ONCE")) == "0");
        if (wav || pacer || field_log.is_open())
            runtime.on_audio_field = [&wav, &runtime](std::span<const std::int16_t> pcm) {
                if (field_log.is_open() || fast_loading.on) {
                    int peak = 0;for (const auto sample : pcm) peak = std::max(peak, std::abs(int(sample)));
                    field_audio_peak = std::max(field_audio_peak, peak);
                    // This field's wait too: it loaded in silence.
                    if (fast_loading.on)
                        pacer->loading_run = fast_loading.skip.update({std::uint64_t(runtime.ncmd_read_calls) + runtime.fileio_calls + runtime.load_poll_idles
                            + runtime.file_load_idles + runtime.asset_poll_idles, !runtime.audio_mixer.audible, runtime.padButtonsHeld()});
                }
                if (wav) wav->write(pcm);
                if (pacer) flight_recorder.sound(pcm, !pacer->freeRun());
                if (pacer) {
                    if (quick_title && runtime.padButtonsHeld()) quick_title = pacer->free_run = false; // The player takes over.
                    if (sixty_fps::field_picture) sixty_fps::field_picture(); // An in-between picture, at this field's deadline.
                    if (low_lag::field_picture && !run_ahead::hidingFlips()) low_lag::field_picture(); // The next picture, when this field flipped.
                    pacer->wake = run_ahead::hidingFlips() ? FramePacer::run_ahead_wake : FramePacer::usual_wake;
                    pacer->wait(); // The field that ends here (with low input lag also a field that flipped).
                    // The drop log: this field, unless it ran free (fast forward, fast loading, quick start).
                    static std::uint64_t calls_before = 0, loads_before = 0, macroblocks_before = 0;
                    // Loading as fast loading counts it; the sound streams' transfers go on through fights and films.
                    const std::uint64_t loads = std::uint64_t(runtime.ncmd_read_calls) + runtime.fileio_calls
                                                + runtime.load_poll_idles + runtime.file_load_idles + runtime.asset_poll_idles;
                    const std::uint64_t field = runtime.vblank_deliveries;
                    const DropLog::Field dropped{field, unsigned(runtime.gs_display_flips), pacer->freeRun() ? 0.0 : pacer->fieldLateMs(),
                                                 std::uint32_t(runtime.guest_calls - std::uint32_t(calls_before)),
                                                 sixty_fps::last_fight_field && field <= sixty_fps::last_fight_field + 4, loads != loads_before,
                                                 runtime.ipu.macroblocks != macroblocks_before};
                    if (!pacer->freeRun()) drop_log.field(dropped);
                    // The flight recorder (host/flight_recorder.h): every field of a paced run, run free or not.
                    {
                        const auto pad = [&runtime](unsigned port) {
                            FlightRecorder::Pad out;
                            if (const auto held = runtime.padHeld(port)) out = {true, held->pressed, held->sticks};
                            return out;
                        };
                        static constexpr FlightRecorder::What whats[]{FlightRecorder::What::Fight, FlightRecorder::What::Loading, FlightRecorder::What::Film, FlightRecorder::What::Other};
                        flight_recorder.field({dropped.field, dropped.flip, dropped.late_ms, std::uint32_t(dropped.calls), whats[std::size_t(DropLog::context(dropped))],
                                               pacer->freeRun(), pad(0), pad(1)});
                    }
                    calls_before = runtime.guest_calls;loads_before = loads;macroblocks_before = runtime.ipu.macroblocks;
                    // A queue above its target means the fields come faster than the device plays them: lengthen the period a little.
                    const double excess = speaker.device ? (double(speaker.device->queuedFrames()) - AudioMixer::rate / 20) / AudioMixer::rate : 0;
                    pacer->fieldStarted(1.0 + excess * 0.1);
                }
                // Fast forward is silent; when it ends the device's queue, run empty meanwhile, is filled
                // to its target with silence at once instead of running dry for seconds.
                static bool was_fast = false;
                const bool fast = pacer && pacer->freeRun();
                if (speaker.device && !fast) {
                    try {
                        if (was_fast) speaker.device->fillTo(AudioMixer::rate / 20);
                        speaker.device->write(pcm);
                    } catch (const std::exception& error) { // The device went away during the run: on in silence.
                        std::cerr << "Sound off: " << error.what() << " after " << speaker.device->fields << " fields. The game runs on without sound." << std::endl;
                        speaker.device.reset();
                    }
                }
                was_fast = fast;
            };
        // BT2_SOUND_LOG=<folder>: the sound effects requests as text (requests.txt: field, kind, function,
        // command words) and each loaded bank's two blocks as files. Local evidence, not committed.
        std::ofstream sound_log;
        if (const char* folder = std::getenv("BT2_SOUND_LOG")) {
            const std::string base = folder;
            sound_log.open(base + "/requests.txt");
            if (!sound_log) throw std::runtime_error("Cannot write the sound log in " + base);
            runtime.on_sound_evidence = [&runtime, &sound_log, base](std::string_view kind, std::uint32_t number, std::span<const std::uint8_t> data) {
                static unsigned banks = 0;
                if (kind == "bank-head" || kind == "bank-body" || kind == "samples") {
                    if (kind == "samples") ++banks; // The sample transfer precedes its bank load.
                    std::ofstream(base + "/bank-" + std::to_string(banks) + (kind == "bank-head" ? "-head.bin" : kind == "samples" ? "-samples.bin" : "-body.bin"), std::ios::binary)
                        .write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
                    sound_log << runtime.vblank_deliveries << ' ' << kind << ' ' << std::hex << number << ' ' << data.size() << std::dec << '\n';
                    return;
                }
                sound_log << runtime.vblank_deliveries << ' ' << kind << ' ' << std::hex << number;
                for (std::size_t n = 0; n + 4 <= data.size(); n += 4) { std::uint32_t word; std::memcpy(&word, data.data() + n, 4); sound_log << ' ' << word; }
                sound_log << std::dec << '\n';
            };
        }
        // BT2_VU1_CENSUS=<existing folder>: every distinct VU1 microprogram the run starts (the pairs
        // reachable from each start address), one file per program named by its key: the start address,
        // the pair count and the pairs as address, lower word, upper word. Local evidence, not committed.
        struct Vu1Census {
            struct Cost {std::uint64_t runs=0,pairs=0,nanoseconds=0;};
            std::string folder;std::map<std::uint64_t,std::size_t> programs;unsigned entries=0,indirect=0;
            std::array<std::uint64_t,Vu1::program_mask+1> key_at{};std::map<std::uint64_t,Cost> cost;
            ~Vu1Census() {
                if(folder.empty())return;
                std::size_t pairs=0;for(const auto& [key,count]:programs)pairs+=count;
                std::cerr<<std::dec<<"VU1 census: "<<entries<<" new entries, "<<programs.size()<<" distinct programs ("<<indirect<<" with register jumps), "<<pairs<<" pairs in all."<<std::endl;
                // What each program cost over the run: `key size runs pairs milliseconds`.
                std::ofstream out(folder+"/cost.txt");
                for(const auto& [key,c]:cost)out<<std::hex<<std::setw(16)<<std::setfill('0')<<key<<std::dec<<' '<<programs[key]<<' '<<c.runs<<' '<<c.pairs<<' '<<c.nanoseconds/1'000'000<<'\n';
            }
        };
        static Vu1Census census;
        if (const char* folder = std::getenv("BT2_VU1_CENSUS")) {
            census.folder = folder;
            runtime.vif1.vu.on_entry = [&runtime](std::uint32_t start) {
                const auto program = Vu1Program::reachable(runtime.vif1.vu.program, start);
                ++census.entries;census.key_at[start & Vu1::program_mask] = program.key;
                if (!census.programs.emplace(program.key, program.pairs.size()).second) return;
                if (program.indirect) ++census.indirect;
                char name[32];std::snprintf(name, sizeof name, "/%016llx.vu1", static_cast<unsigned long long>(program.key));
                std::ofstream out(census.folder + name, std::ios::binary);
                const std::uint32_t head[2] = {program.start, static_cast<std::uint32_t>(program.pairs.size())};
                out.write(reinterpret_cast<const char*>(head), 8);
                out.write(reinterpret_cast<const char*>(program.pairs.data()), std::streamsize(program.pairs.size() * sizeof(Vu1Program::Pair)));
                if (!out) throw std::runtime_error("Cannot write the VU1 census in " + census.folder);
            };
            runtime.vif1.vu.on_ran = [](std::uint32_t start, std::uint64_t pairs, std::uint64_t nanoseconds) {
                auto& c = census.cost[census.key_at[start]];++c.runs;c.pairs += pairs;c.nanoseconds += nanoseconds;
            };
        }
        // BT2_FIELD_CALLS=<file>:<field>: how often each function and call site was called in that field (the
        // functions behind a field's work), written when the field ends: target, calls, the busiest caller.
        if (const char* spec = std::getenv("BT2_FIELD_CALLS")) {
            const std::string text = spec;const auto colon = text.rfind(':');
            if (colon == std::string::npos) throw std::runtime_error("BT2_FIELD_CALLS needs <file>:<field>");
            static const std::string path = text.substr(0, colon);
            static const unsigned field = static_cast<unsigned>(std::stoul(text.substr(colon + 1)));
            static std::map<std::uint32_t, std::map<std::uint32_t, unsigned>> calls; // target -> caller -> calls
            runtime.on_guest_call = [&runtime](const R5900Context&, std::uint32_t source, std::uint32_t target) {
                if (runtime.vblank_deliveries + 1 == field) ++calls[target][source];
            };
            auto previous = std::move(runtime.on_field_end);
            runtime.on_field_end = [&runtime, previous] {
                if (previous) previous();
                if (runtime.vblank_deliveries + 1 != field) return;
                std::vector<std::tuple<unsigned, std::uint32_t, std::uint32_t, unsigned>> rows;
                for (const auto& [target, sources] : calls) {
                    unsigned total = 0, top = 0;std::uint32_t top_source = 0;
                    for (const auto& [source, count] : sources) {total += count;if (count > top) {top = count;top_source = source;}}
                    rows.emplace_back(total, target, top_source, top);
                }
                std::sort(rows.rbegin(), rows.rend());
                std::ofstream out(path);
                for (const auto& [total, target, source, top] : rows) out << std::hex << target << std::dec << ' ' << total << ' ' << std::hex << source << std::dec << ' ' << top << '\n';
            };
        }
        // The stall watchdog (host/stall_watchdog.h): in a player's run, 20 s without a field ends the run with a named
        // code; BT2_STALL_SECONDS=<n> sets the limit (and turns it on in other runs; 0: off). BT2_TEST_STALL=<field>: the
        // game thread waits for ever at the end of that field, to test it.
        if (const char* seconds = std::getenv("BT2_STALL_SECONDS"); seconds || std::getenv("BT2_PLAYER_SETTINGS")) {
            const unsigned limit = seconds ? unsigned(std::stoul(seconds)) : 20;
            static const unsigned test_stall = std::getenv("BT2_TEST_STALL") ? unsigned(std::stoul(std::getenv("BT2_TEST_STALL"))) : 0;
            if (limit) {
                auto previous = std::move(runtime.on_field_end);
                runtime.on_field_end = [&runtime, previous] {
                    if (previous) previous();
                    stall_watchdog::beat();
                    if (test_stall && runtime.vblank_deliveries + 1 == test_stall) for (;;) sleepMs(1000);
                };
                stall_watchdog::start(std::chrono::seconds(limit));
            }
        }
        // BT2_EE_WATCH_WORD=<file>:<hex address>[,<hex address>...]: one line each time a word there is found changed at
        // a guest call: the flip, the call (source and target) it changed before, the old and new words in hex, and with
        // several addresses the address first. Finds which function wrote a scalar (the store watch below sees 128-bit
        // stores only). Not with BT2_EE_CALL_TRACE.
        static std::ofstream word_watch;
        if (const char* watch = std::getenv("BT2_EE_WATCH_WORD")) {
            const std::string text = watch;
            const auto colon = text.rfind(':');
            if (colon == std::string::npos || colon < 2) throw std::runtime_error("BT2_EE_WATCH_WORD needs <file>:<address>[,<address>...]");
            word_watch.open(text.substr(0, colon));
            if (!word_watch) throw std::runtime_error("Cannot write the word watch " + text.substr(0, colon));
            std::vector<std::uint32_t> addresses;
            for (std::size_t at = colon + 1; at < text.size();) {
                const auto end = std::min(text.find(',', at), text.size());
                addresses.push_back(static_cast<std::uint32_t>(std::stoul(text.substr(at, end - at), nullptr, 16)));
                at = end + 1;
            }
            if (addresses.empty()) throw std::runtime_error("BT2_EE_WATCH_WORD needs an address");
            runtime.on_guest_call = [&runtime, addresses, last = std::vector<std::optional<std::uint32_t>>(addresses.size())](const R5900Context&, std::uint32_t source, std::uint32_t target) mutable {
                for (std::size_t n = 0; n < addresses.size(); ++n) {
                    std::uint32_t now;std::memcpy(&now, runtime.memory().data() + addresses[n], 4);
                    if (last[n] && *last[n] != now) {
                        if (addresses.size() > 1) word_watch << std::hex << addresses[n] << ' ';
                        word_watch << std::dec << runtime.gs_display_flips << std::hex << " before " << source << "->" << target << ' ' << *last[n] << ' ' << now << std::endl;
                    }
                    last[n] = now;
                }
            };
        }
        // BT2_EE_CALL_TRACE=<file>:<from flip>:<hex address>[,<hex address>...]: one line per call of those
        // functions from that display flip on: the flip, the calling address, the target, a0 to a3,
        // f12, f13 and f0 (the previous call's result), v0 (the previous call's integer result, if nothing changed it since),
        // and the four floats at each of a0 to a2 that points into RAM. Local evidence, not committed.
        static std::ofstream call_trace;
        if (const char* trace = std::getenv("BT2_EE_CALL_TRACE")) {
            const std::string text = trace;
            const auto list = text.rfind(':'), from = text.rfind(':', list - 1);
            if (list == std::string::npos || from == std::string::npos) throw std::runtime_error("BT2_EE_CALL_TRACE needs <file>:<from flip>:<addresses>");
            call_trace.open(text.substr(0, from));
            if (!call_trace) throw std::runtime_error("Cannot write the call trace " + text.substr(0, from));
            const unsigned first = static_cast<unsigned>(std::stoul(text.substr(from + 1, list - from - 1)));
            // "a0=<hex>" in place of the addresses: every call whose a0 holds that value (a structure's users).
            std::vector<std::uint32_t> targets;std::optional<std::uint32_t> a0_filter;
            if (text.compare(list + 1, 3, "a0=") == 0) a0_filter = static_cast<std::uint32_t>(std::stoul(text.substr(list + 4), nullptr, 16));
            else for (std::size_t at = list + 1; at < text.size();) {
                const auto end = std::min(text.find(',', at), text.size());
                targets.push_back(static_cast<std::uint32_t>(std::stoul(text.substr(at, end - at), nullptr, 16)));at = end + 1;
            }
            runtime.on_guest_call = [&runtime, targets, a0_filter, first](const R5900Context& context, std::uint32_t source, std::uint32_t target) {
                if (runtime.gs_display_flips < first) return;
                if (a0_filter ? context.r[4].low != *a0_filter : std::find(targets.begin(), targets.end(), target) == targets.end()) return;
                call_trace << std::dec << runtime.gs_display_flips << std::hex << ' ' << source << ' ' << target;
                for (unsigned reg = 4; reg < 8; ++reg) call_trace << ' ' << context.r[reg].low;
                call_trace << std::dec << ' ' << context.f[12] << ' ' << context.f[13] << ' ' << context.f[0] << std::hex << " v0 " << context.r[2].low << std::dec;
                for (unsigned reg = 4; reg < 7; ++reg) {
                    const std::uint32_t address = context.r[reg].low;
                    if (address < 0x80000 || address > runtime.memory().size() - 16) continue;
                    float values[4];std::memcpy(values, runtime.memory().data() + address, 16);
                    call_trace << " | a" << reg - 4 << ':';
                    for (const float value : values) call_trace << ' ' << value;
                }
                call_trace << '\n';
            };
        }
        // BT2_EE_CALL_SUMS=<file>:<hex call address>[,...]:<hex word>[:<start>-<end>...]: the field, flips, a word and
        // checksums at every call from that address, as the PCSX2 comparison's logging sites write them (call_sums.cpp).
        if (const char* sums = std::getenv("BT2_EE_CALL_SUMS")) installCallSums(runtime, sums);
        // BT2_EE_CALL_RAM=<file>:<hex call address>:<n>: EE RAM before the n-th call from that address (call_ram.cpp).
        if (const char* ram = std::getenv("BT2_EE_CALL_RAM")) installCallRam(runtime, ram);
        // BT2_EE_CALL_SET=%<hex function>:<n>:<reg>=<value>,...[;...]: a comparison session's --set (call_set.cpp).
        if (const char* set = std::getenv("BT2_EE_CALL_SET")) installCallSet(runtime, set);
        // BT2_RPC_LOG=<file>: every SIF RPC request and synchronous reply with its buffer's checksum (rpc_log.cpp).
        if (const char* rpc = std::getenv("BT2_RPC_LOG")) installRpcLog(runtime, rpc);
        // BT2_IPU_TRACE=<file>:<first flip>:<last flip>: the film library's calls and the IPU's accesses (ipu_trace.cpp).
        if (const char* trace = std::getenv("BT2_IPU_TRACE")) installIpuTrace(runtime, trace);
        // BT2_EE_WATCH_QUADWORD=<file>:<from flip>:<hex address>: one line per 128-bit store to that EE
        // address from that display flip on: the flip, main's program counter and return address, the
        // last call (source and target) and the four floats stored. Local evidence, not committed.
        static std::ofstream store_trace;
        if (const char* watch = std::getenv("BT2_EE_WATCH_QUADWORD")) {
            const std::string text = watch;
            const auto address = text.rfind(':'), from = text.rfind(':', address - 1);
            if (address == std::string::npos || from == std::string::npos) throw std::runtime_error("BT2_EE_WATCH_QUADWORD needs <file>:<from flip>:<address>");
            ps2GuestRamChecked = true; // RAM stores through the runtime, which watches them.
            store_trace.open(text.substr(0, from));
            if (!store_trace) throw std::runtime_error("Cannot write the store trace " + text.substr(0, from));
            const unsigned first = static_cast<unsigned>(std::stoul(text.substr(from + 1, address - from - 1)));
            runtime.quadword_watch_address = static_cast<std::uint32_t>(std::stoul(text.substr(address + 1), nullptr, 16));
            runtime.on_watched_quadword = [&runtime, first](const ProbeGpr& value) {
                if (runtime.gs_display_flips < first) return;
                float lanes[4];std::memcpy(lanes, &value, 16);
                const auto* context = runtime.mainContext();
                store_trace << std::dec << runtime.gs_display_flips << std::hex << " pc " << (context ? context->pc : 0) << " ra " << (context ? context->r[31].low : 0)
                            << " call " << runtime.lastCallSource() << "->" << runtime.lastCallTarget() << std::dec;
                for (const float lane : lanes) store_trace << ' ' << lane;
                store_trace << '\n';
            };
        }
        // BT2_CARD_FOLDER=<folder>: a memory card folder in slot 1 (the player's run takes it from the settings later).
        {
#ifdef _WIN32
            // The folder may have a name outside the system's code page: read it as wide characters.
            wchar_t card[1024];
            const DWORD length = GetEnvironmentVariableW(L"BT2_CARD_FOLDER", card, DWORD(std::size(card)));
            if (length && length < std::size(card)) runtime.memory_card_folder = std::filesystem::path(card);
#else
            if (const char* card = std::getenv("BT2_CARD_FOLDER")) runtime.memory_card_folder = card;
#endif
            // Named in the run's log: the card the game loads from and saves to (in a player's run, the launcher's).
            if (!runtime.memory_card_folder.empty()) {
                std::cerr << "Memory card in slot 1: " << reinterpret_cast<const char*>(runtime.memory_card_folder.u8string().c_str()) << std::endl;
                try {
                    if (const auto done = save_files::recover(runtime.memory_card_folder, runtime.memory_card_folder.parent_path()); !done.empty()) std::cerr << "Memory card: " << done << std::endl;
                } catch (const std::exception& e) {std::cerr << "Memory card: what an import left could not be put back: " << e.what() << std::endl;}
            }
        }
        // BT2_VU1_INTERPRET: run every VU1 microprogram in the interpreter, also where the build has a native translation.
        if (std::getenv("BT2_VU1_INTERPRET")) runtime.vif1.vu.use_native = false;
        // BT2_VU1_NO_HAND_WRITTEN: leave the hand-written VU1 programs out (translations and the interpreter only).
        if (std::getenv("BT2_VU1_NO_HAND_WRITTEN")) runtime.vif1.vu.use_hand_written = false;
        // BT2_VU1_VERIFY: run every start that has a native program in the interpreter as well and stop at the first difference.
        if (std::getenv("BT2_VU1_VERIFY")) runtime.vif1.vu.verify_native = true;
        // BT2_VU1_KICK_HASH: hash every packet VU1 sends (the report's vu1_kick_hash; the gate's battle run).
        if (std::getenv("BT2_VU1_KICK_HASH")) runtime.vif1.vu.hash_kicks = true;
        // BT2_PROFILE_TOTALS: the frame profile's sums over the whole run, printed at exit (headless runs).
        if (std::getenv("BT2_PROFILE_TOTALS")) {
            frame_profile.enabled = true;
            static const struct Totals {
                ~Totals() {
                    std::cerr << "Profile totals: VIF1 without VU1 " << frame_profile.vif1 - frame_profile.vu1 << " s, VU1 without its GS packets "
                              << frame_profile.vu1 - frame_profile.vu1_gs << " s, GS packet handling " << frame_profile.gs
                              << " s (of VU1's packets " << frame_profile.vu1_gs << " s), the GS threads' work " << frame_profile.renderer
                              << " s, waited for them " << frame_profile.gs_wait << " s, GPU flush " << frame_profile.flush << " s" << std::endl;
                }
            } totals;
        }
        // BT2_EE_LOOP_LIMIT: loop iterations one thread may run within a field before the runaway guard stops it.
        if (const char* limit = std::getenv("BT2_EE_LOOP_LIMIT")) runtime.checkpoint_limit = static_cast<unsigned>(std::stoul(limit));
        // Viewer mode: present the displayed framebuffer at each flip; keep the last frame visible after
        // the run stops until the window is closed. Closing the window during a run ends the process.
        const char* scale = std::getenv("BT2_VIEWER_SCALE");
        static ViewerWindow viewer(scale && std::string_view(scale) == "stretch" ? ViewerWindow::Scaling::Stretch : ViewerWindow::Scaling::Integer);
        {   // In widescreen the game draws 16:9; the window shows it so.
            const char* wide = std::getenv("BT2_WIDESCREEN");
            if (wide && std::string_view(wide) == "1") viewer.setWidescreen(true);
        }
        if (std::getenv("BT2_VIEWER_FULLSCREEN")) viewer.setLayout(2, true); // Tool runs: the player's fullscreen layout.
        struct ViewerHold {bool active;~ViewerHold(){if(active && viewer.opened())viewer.waitUntilClosed();}} viewer_hold{viewer_mode && !std::getenv("BT2_VIEWER_CLOSE")}; // BT2_VIEWER_CLOSE: the window closes with the run (automated runs with a window).
#ifndef BT2_GPU_GS
        if (viewer_mode) throw std::runtime_error("The viewer needs a probe built with -DBT2_GPU_GS=ON (the GPU renderer draws every picture)");
#endif
        // BT2_HOST_INPUT: the keyboard and a gamepad play the game while the viewer window has the focus
        // (default mapping, host/input_mapping.h); a pad script is then ignored.
        // BT2_PAD_RECORD=<path>: the buttons and sticks played, written as a pad script that replays the session.
        static std::unique_ptr<HostInput> host_input;
        static std::unique_ptr<PlayerSession> player;
        static std::ofstream pad_record;
        if (std::getenv("BT2_HOST_INPUT")) {
            // BT2_SETTINGS_TEST: also without a window, as fast as it goes.
            if (!viewer_mode && !std::getenv("BT2_SETTINGS_TEST")) throw std::runtime_error("BT2_HOST_INPUT needs the viewer");
            host_input = std::make_unique<HostInput>();
            runtime.on_pad_input = [] {
                if (!viewer.focused()) return PadInput{};
                return mapInput(InputMapping{}, host_input->gamepad(), &HostInput::keyDown);
            };
            // BT2_PAD2_LIVE (tool runs): a controller in port 2 too. "gamepad": the same input as port 1, so both
            // sides do what the player does; "keyboard": the gamepad in port 1 and the keyboard in port 2.
            if (const char* live = std::getenv("BT2_PAD2_LIVE")) {
                const std::string_view source(live);
                if (source == "gamepad") runtime.on_pad2_input = runtime.on_pad_input;
                else if (source == "keyboard") {
                    runtime.on_pad_input = [] {
                        if (!viewer.focused()) return PadInput{};
                        return mapInput(InputMapping{}, host_input->gamepad(), [](std::uint8_t) { return false; });
                    };
                    runtime.on_pad2_input = [] {
                        if (!viewer.focused()) return PadInput{};
                        return mapInput(InputMapping{}, GamepadState{}, &HostInput::keyDown);
                    };
                } else throw std::runtime_error("BT2_PAD2_LIVE is gamepad or keyboard");
            }
            // BT2_PLAYER_SETTINGS=<settings file>: a player's run (host/player_session.h). Set by the game program only.
            if (const char* settings_path = std::getenv("BT2_PLAYER_SETTINGS")) {
                player = std::make_unique<PlayerSession>(settings_path, viewer, *host_input, runtime.audio_mixer, pacer.get());
                player->online = std::getenv("BT2_NET") != nullptr;
                player->card_folder = runtime.memory_card_folder;
                runtime.on_pad_input = [] { return player->padInput(); };
                // Port 2: the player may connect a controller there while the game runs.
                runtime.on_pad2_input = [] { return player->pad2Input(); };
                runtime.pad2_connected = [] { return player->settings.second_controller; };
            }
            if (const char* path = std::getenv("BT2_PAD_RECORD")) {
                pad_record.open(path);
                if (!pad_record) throw std::runtime_error(std::string("Cannot write ") + path);
                runtime.on_pad_change = [](unsigned field, const PadInput& input) {
                    static bool first = true;
                    pad_record << (first ? "" : ",") << PadScript::step(field, input);first = false;
                    pad_record.flush();
                };
                // Live input in port 2: its steps in "<path>.pad2.txt", a script for BT2_PAD2_SCRIPT.
                if (runtime.on_pad2_input) {
                    static std::ofstream pad2_record;
                    pad2_record.open(std::string(path) + ".pad2.txt");
                    if (!pad2_record) throw std::runtime_error(std::string("Cannot write ") + path + ".pad2.txt");
                    runtime.on_pad2_change = [](unsigned field, const PadInput& input) {
                        static bool first = true;
                        pad2_record << (first ? "" : ",") << PadScript::step(field, input);first = false;
                        pad2_record.flush();
                    };
                }
            }
        }
        // BT2_KERNEL_READS=<path> (docs/plans/launcher/RELEASE_PLAN.md): each kernel word the run read from the snapshot,
        // "offset value" in hex, written at the end.
        static struct KernelReads {
            std::map<std::uint32_t, std::uint32_t> words;std::string path;
            ~KernelReads() {if (path.empty()) return;std::ofstream out(path);for (const auto& [offset, value] : words) out << std::hex << offset << ' ' << value << '\n';}
        } kernel_reads;
        if (const char* path = std::getenv("BT2_KERNEL_READS")) {kernel_reads.path = path;runtime.kernel_word_reads = &kernel_reads.words;}
        startOnlineSession(runtime, player && viewer_mode ? &viewer : nullptr, host_input.get(), player.get(), pacer.get()); // BT2_NET: connects; both ports then play the session's input (online_session.h).
        // BT2_TEXTURE_NAMES=<path>: name each texture drawn as PCSX2's texture replacement does and write
        // the names with how often each was named, and what the names' copy of GS memory did not follow,
        // when the run ends (docs/plans/graphics/HD_TEXTURES_PLAN.md, step 1).
        static struct TextureNameLog {
            GsTextureNames names;std::string path;
            ~TextureNameLog() {
                if (names.uploaded_pixels) std::cerr << "Texture names: " << names.uploads << " uploads (" << names.uploaded_pixels << " pixels), " << names.clut_loads << " CLUT loads; "
                    << names.repeated_uploads << " uploads and " << names.repeated_cluts << " CLUT loads repeated into unchanged memory" << std::endl;
                if (path.empty()) return;
                std::ofstream out(path);
                out << "# uploaded_pixels " << names.uploaded_pixels << " unsupported_uploads " << names.unsupported_uploads
                    << " local_copies " << names.local_copies << " unsupported_cluts " << names.unsupported_cluts
                    << " unsupported_textures " << names.unsupported_textures;
                for (const auto& [psm, count] : names.unsupported_formats) out << " psm_" << std::hex << psm << std::dec << ' ' << count;
                out << '\n';
                for (const auto& [name, count] : names.drawn) out << name << ' ' << count << '\n';
            }
        } texture_name_log;
        if (const char* path = std::getenv("BT2_TEXTURE_NAMES")) {
            texture_name_log.path = path;
            runtime.gs_sink.texture_names = &texture_name_log.names;
        }
#ifdef BT2_GPU_GS
        // paraLLEl-GS draws every picture; the GS command sink checks the packets and follows the registers.
        // BT2_GPU_GS=off: nothing is drawn, for tool runs that compare the game's logic without a graphics card.
        static GpuGsMirror gpu_mirror;
        // The mirror outlives the game's memory, which its HD textures' thread reads.
        struct LoadsFollowed {~LoadsFollowed() {gpu_mirror.stopFollowingLoads();}} loads_followed_until_here;
        const char* const gpu_mode = std::getenv("BT2_GPU_GS");
        if (const std::string_view mode = gpu_mode ? gpu_mode : "on"; mode == "off") {
            if (viewer_mode || std::getenv("BT2_SIXTY_FPS")) throw std::runtime_error("BT2_GPU_GS=off draws nothing: not with a window or 60 fps");
        } else if (mode != "on") throw std::runtime_error("BT2_GPU_GS is on or off");
        else
        {
            // BT2_SUPER_SAMPLING=<1|2|4|8|16>: samples per pixel; 4 or more scan out at twice the resolution.
            static unsigned super_sampling = 1;
            super_sampling = std::getenv("BT2_SUPER_SAMPLING") ? static_cast<unsigned>(std::stoul(std::getenv("BT2_SUPER_SAMPLING"))) : 1u;
            gpu_mirror.attach(runtime.gs_sink, super_sampling);
            probe_gs_memory = [] {return gpu_mirror.readVram();}; // BT2_REPLAY_CALL's GS memory (call_replay.cpp).
            // The names follow the renderer on the GS thread (gs/gpu/gpu_gs_mirror.h), not the game's sink.
            if (runtime.gs_sink.texture_names) {gpu_mirror.nameTextures(*runtime.gs_sink.texture_names);runtime.gs_sink.texture_names = nullptr;}
            if (std::getenv("BT2_GPU_TIMESTAMPS")) gpu_mirror.enableTimestamps(); // GPU time by stage, printed at the end.
            // BT2_HD_TEXTURES=<pack folder>[:<budget in MB; default: half the card's free video memory>]: draw with a
            // PCSX2 texture pack's replacements (docs/plans/graphics/HD_TEXTURES_PLAN.md). BT2_HD_BUTTONS=xbox: the
            // pack's Xbox button art instead of its PlayStation art.
            static const auto start_hd_textures = [] {
                const char* hd = std::getenv("BT2_HD_TEXTURES");
                if (!hd) return;
                texture_name_log.names.count_drawn = !texture_name_log.path.empty(); // Only the naming log counts draws.
                std::string folder = hd;std::uint64_t budget_mb = 0;
                if (const auto colon = folder.rfind(':'); colon != std::string::npos && colon > 1) {budget_mb = std::stoull(folder.substr(colon + 1));folder.resize(colon);}
                const char* buttons = std::getenv("BT2_HD_BUTTONS");
                if (buttons && std::string_view(buttons) != "xbox" && std::string_view(buttons) != "playstation")
                    throw std::runtime_error("BT2_HD_BUTTONS must be xbox or playstation");
                gpu_mirror.enableHdTextures(folder, budget_mb << 20, texture_name_log.names, !buttons || std::string_view(buttons) == "playstation");
            };
            // A pack that cannot be read ends a tool's run; a player plays without it, as after a change in the menu.
            try {start_hd_textures();} catch (const std::exception& e) {
                if (!live_settings::playing()) throw;
                std::cerr << "HD textures: " << e.what() << std::endl;
            }
            // A player may turn HD textures on later: their names must have followed GS memory from the start.
            if (live_settings::playing() && !gpu_mirror.hasHdTextures()) {
                texture_name_log.names.count_drawn = !texture_name_log.path.empty();
                gpu_mirror.nameTextures(texture_name_log.names);
            }
            // BT2_SIXTY_FPS=1 (the setting "60 fps battles"): a picture between each two fight frames, drawn
            // from the game's commands by a second renderer (gs/gpu/in_between_frames.h); the game is unchanged.
            // BT2_SIXTY_FPS=replay (a check): the second renderer only replays the frames, and
            // BT2_SIXTY_FPS_SNAPSHOT="<flip>:<path>;..." writes its pictures, to compare with the main ones.
            // BT2_SIXTY_FPS_DISPLAY=<n>: the display registers of the flip n flips back scan it out (default 1).
            static std::unique_ptr<InBetweenFrames> in_between;
            // The worker's frame started at the field `in_between_vblank` (after flip `in_between_flip`).
            static bool in_between_started = false;static std::uint64_t in_between_vblank = 0;static unsigned in_between_flip = 0;
            static bool in_between_fight = false; // The frame started was a fight frame: an in-between picture is due (the drop log).
            // Delayed fights (BT2_SIXTY_FPS_DELAY=1; off by default since 2026-11-02, when in-between pictures became cheap
            // enough to be ready in the flip's own field: 26.5 against 49.2 ms flip to screen, the same pictures shown):
            // in a fight every picture is shown a field later, the flip's own at the next field and, at the flip's
            // deadline, the in-between picture of the job started at the flip before; so an in-between picture has a
            // field more to be drawn (16.7 ms later input in fights).
            static const bool delay_fights = std::getenv("BT2_SIXTY_FPS_DELAY") && std::string_view(std::getenv("BT2_SIXTY_FPS_DELAY")) == "1";
            static struct DelayedMain {bool pending = false;unsigned slot = 0, width = 0, height = 0, flip = 0;std::uint64_t vblank = 0;bool presented = false;} delayed_main;
            // A failure ends the in-between pictures, not the game.
            static const auto stop_in_between = [&runtime](const std::exception& e) {
                std::cerr << "60 fps battles stopped at flip " << runtime.gs_display_flips << ": " << e.what() << std::endl;
                runtime.take_vif1_transfer = nullptr;runtime.gs_sink.on_input = nullptr; // field_picture checks in_between.
                in_between_started = false;in_between.reset();
            };
            // `running`: turned on in the middle of a game.
            static const auto make_in_between = [&runtime, viewer_mode](std::string_view sixty, bool running) {
                if (std::getenv("BT2_VIF1_DUMP") || std::getenv("BT2_VIF1_REPLACE")) throw std::runtime_error("BT2_SIXTY_FPS excludes BT2_VIF1_DUMP and BT2_VIF1_REPLACE");
                in_between = std::make_unique<InBetweenFrames>(gpu_mirror, runtime.vif1, super_sampling,
                                                               gpu_mirror.hasHdTextures(), sixty == "replay");
                if (running) in_between->continueFrom(runtime.gs_sink);
                in_between->scan_replay = sixty == "check"; // "In-between" pictures drawn all the way to the newer frame.
                if (const char* view = std::getenv("BT2_ONLINE_VIEW")) in_between->hideView(3 - unsigned(std::atoi(view))); // As the main renderer (below).
                runtime.take_vif1_transfer = [&runtime](std::vector<std::uint32_t>& words) {
                    return in_between->takeVif1Transfer(words);
                };
                runtime.gs_sink.on_input = [&runtime](std::span<const std::uint8_t> data) {
                    in_between->gsInput(data, runtime.vif1_running);
                };
                sixty_fps::counting = true;
                sixty_fps::field_picture = [&runtime, viewer_mode] {
                    if (pacer && pacer->freeRun()) sixty_fps::direct = false; // Fast forward: only the flips' pictures, when due.
                    if (delayed_main.pending) {
                        // A delayed fight: the flip's own picture, held at the flip, a field after it.
                        // The field after the flip's (the call counted vblank + 1 is the flip's own field's end, where its
                        // deadline showed the in-between picture).
                        if (runtime.vblank_deliveries < delayed_main.vblank + 2) return;
                        delayed_main.pending = false;in_between_started = false;
                        if (runtime.vblank_deliveries > delayed_main.vblank + 2) return; // Its field has passed.
                        if (delayed_main.presented) return; // Scheduled at its flip (ahead of the deadline).
                        if (pacer) pacer->wait();
                        gpu_mirror.showHeld(nullptr, int(delayed_main.slot));
                        viewer.presentRenderer(delayed_main.width, delayed_main.height, delayed_main.flip);
                        gpu_mirror.showPictureOf(nullptr);
                        if (player) player->shown();
                        return;
                    }
                    if (!in_between || !in_between_started) return;
                    // The in-between picture goes out exactly a field after the flip's own: with a variable refresh display
                    // each picture then stays a field, with a fixed one the two stay a field apart. It is drawn from the next
                    // frame's commands, about 17 ms after the flip, while the game's thread works on the next field: so it is
                    // shown from its own thread as soon as it is drawn (sixty_fps::direct, on_picture), timed on the
                    // presenter's thread a field after the flip's picture was presented. Here, at the next field's end (its
                    // deadline), the game's thread only does the bookkeeping. Without that way (delayed fights, checks,
                    // pictures at the deadline) the picture is handed over here, at the moment the flips' pictures go out.
                    static const bool at_deadline = std::getenv("BT2_PICTURE_AT_DEADLINE") != nullptr;
                    if (runtime.vblank_deliveries != in_between_vblank + 2) {
                        if (runtime.vblank_deliveries > in_between_vblank + 2) in_between_started = false; // A flip came first.
                        return;
                    }
                    in_between_started = false;
                    if (!viewer_mode || !viewer.gpuPresented() || (pacer && pacer->freeRun()) || in_between->replay_only || in_between->scan_replay) return;
                    if (sixty_fps::early) return; // Presented at their lists' fields' ends (or, not drawn so, from the thread).
                    const bool direct = sixty_fps::direct && sixty_fps::main_flip == in_between_flip;
                    if (pacer) while (!in_between->ready() && in_between->busy() && std::chrono::steady_clock::now() < pacer->deadline()) yieldSlice();
                    if (pacer && !direct) {if (at_deadline) pacer->wait(); else pacer->waitToShow();}
                    const bool ready = in_between->ready(), late = !ready && in_between->busy();
                    if (late) ++in_between->late;
                    sixty_fps::keeping_up = in_between->keepsUp(late);
                    if (in_between_fight)
                        inBetweenOutcome(late ? DropLog::InBetween::NotReady : !ready ? DropLog::InBetween::NotMade : sixty_fps::keeping_up ? DropLog::InBetween::Shown : DropLog::InBetween::LeftOut);
                    if (!ready || !sixty_fps::keeping_up) {
                        // A fight frame without its in-between picture by design (a camera cut, lists that do not pair): its
                        // own picture again a field after it (as presentMain below; BT2_CUT_REPEAT=0: not).
                        static const bool repeat = !std::getenv("BT2_CUT_REPEAT") || std::string_view(std::getenv("BT2_CUT_REPEAT")) != "0";
                        if (direct && repeat && in_between_fight && !ready && !late) {
                            const auto field = std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(FramePacer::field_seconds));
                            gpu_mirror.presentPictureOf(gpu_mirror, field, 'C');
                        }
                        return; // None, or they have not been keeping up: a steady 30.
                    }
                    if (direct) {
                        sixty_fps::notePartnerReady(in_between->readyAt());
                        if (player && sixty_fps::direct_shown.exchange(false)) player->shown();
                        return;
                    }
                    gpu_mirror.showPictureOf(&in_between->renderer());
                    const auto size = in_between->pictureSize();
                    viewer.presentRenderer(size.first, size.second, runtime.gs_display_flips);
                    gpu_mirror.showPictureOf(nullptr);
                    ++in_between->shown;
                    if (player) player->shown();
                };
                // On the in-between thread: its picture to the presenter a field after its flip's own, unless a later flip's
                // picture went out first (never out of order) or they do not keep up.
                in_between->on_picture = [](std::uint64_t job) {
                    if (!sixty_fps::direct || !sixty_fps::keeping_up) return;
                    if (sixty_fps::shown_main_flip != sixty_fps::job_flip[job % sixty_fps::job_flip.size()]) return;
                    const auto field = std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(FramePacer::field_seconds));
                    if (gpu_mirror.presentPictureOf(in_between->renderer(), field)) {++in_between->shown;sixty_fps::direct_shown = true;}
                };
                std::cerr << "60 fps battles: in-between pictures on" << (in_between->replay_only ? " (replay check)" : "") << std::endl;
            };
            // BT2_SCENE=1: fights drawn by the new renderer (scene/scene_live.h), BT2_SCENE_RATE pictures a second (default 120), in
            // place of the 60 fps pictures. Its lists come with run-ahead. BT2_SCENE_SIZE=<w>x<h>[;<flip>:<w>x<h>...]: the pictures'
            // size without a window (from that flip on another, as a window's changes); BT2_SCENE_SNAPSHOT="<flip>:<path>;..." writes a step's pictures.
            static std::unique_ptr<scene::Live> new_renderer;
            static std::map<unsigned, std::string> scene_snapshots;
            static bool new_shown = false; // The last picture shown was its.
            // While the new renderer's pictures are shown the original's, which nobody sees, are drawn with one sample a pixel:
            // what follows the fight starts from them. BT2_SCENE_REST=0: as ever (comparisons).
            static bool original_rests = false;
            static const auto rest_original = [&runtime](bool rest) {
                static const bool may = !std::getenv("BT2_SCENE_REST") || std::string_view(std::getenv("BT2_SCENE_REST")) != "0";
                if (rest == original_rests || !may || super_sampling <= 1) return;
                original_rests = rest;
                const auto from = std::chrono::steady_clock::now();
                gpu_mirror.change([rest](GpuGsBackend& gpu) {gpu.setSuperSampling(rest ? 1 : super_sampling);});
                if (std::getenv("BT2_SAMPLES_LOG")) std::cerr << std::dec << "The original " << (rest ? "rests" : "draws again") << " from flip " << runtime.gs_display_flips << ": " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() << " ms" << std::endl;
            };
            // The size of its pictures: what the window shows, or no more than BT2_SCENE_LINES (a lower choice of "Resolution").
            static const auto scene_lines = [] {const char* most = std::getenv("BT2_SCENE_LINES");return most ? unsigned(std::atoi(most)) : 0u;};
            static const auto window_size = [] {return viewer.shownSize(low_lag::picture_size.first, low_lag::picture_size.second);};
            static const auto make_scene = [&runtime, viewer_mode] {
                if (!run_ahead::requested()) throw std::runtime_error("BT2_SCENE needs run-ahead (BT2_RUN_AHEAD=1)");
                if (const char* list = std::getenv("BT2_SCENE_SNAPSHOT"); list && scene_snapshots.empty()) {
                    std::stringstream entries(list);
                    for (std::string entry; std::getline(entries, entry, ';');) {
                        const auto path = entry.substr(entry.find(':') + 1); // <flip>:<file>, or <first>-<last>:<folder>.
                        unsigned from = 0, to = 0;
                        if (std::sscanf(entry.c_str(), "%u-%u:", &from, &to) == 2) for (char name[16]; from <= to; ++from) {std::snprintf(name, sizeof name, "/%05u.ppm", from);scene_snapshots[from] = path + name;}
                        else scene_snapshots[unsigned(std::stoul(entry))] = path;
                    }
                }
                const char* rate = std::getenv("BT2_SCENE_RATE");
                double pictures = 120;
                if (rate && std::string_view(rate) == "screen") pictures = viewer_mode ? std::clamp(viewer.refreshRate(), 60.0, 480.0) : 60;
                else if (rate) pictures = std::stod(rate);
                new_renderer = std::make_unique<scene::Live>(gpu_mirror, runtime.gs_sink.state.regs, [&runtime, viewer_mode] {
                    unsigned width = 1920, height = 1080;
                    if (const char* size = std::getenv("BT2_SCENE_SIZE")) {
                        std::sscanf(size, "%ux%u", &width, &height);
                        unsigned flip = 0, w = 0, h = 0;
                        while ((size = std::strchr(size, ';'))) if (std::sscanf(++size, "%u:%ux%u", &flip, &w, &h) == 3 && runtime.gs_display_flips >= flip) {width = w;height = h;}
                    }
                    else if (viewer_mode) std::tie(width, height) = Settings::within(window_size(), scene_lines());
                    return std::pair(width, height);
                }, pictures);
                if (const char* view = std::getenv("BT2_ONLINE_VIEW")) new_renderer->hideView(3 - unsigned(std::atoi(view))); // As the original (below).
                runtime.take_vif1_transfer = [](std::vector<std::uint32_t>& words) {return new_renderer->list(words);};
                runtime.gs_sink.on_input = [&runtime](std::span<const std::uint8_t> data) {new_renderer->gif(data, runtime.vif1_running);};
                new_renderer->own_shown = noteOwn;
                new_renderer->on_fallback = [](const scene::Live::Fallback& f) {fallback_log::note(f.text());};
                new_renderer->useHdTextures(gpu_mirror.sharedHdTextures());
                new_renderer->smoothEffects(live_settings::on("BT2_SMOOTH_EFFECTS"));
                std::cerr << "New renderer: on, " << pictures << " pictures a second" << std::endl;
            };
            if (live_settings::on("BT2_SCENE")) try {make_scene();} catch (const std::exception& e) {fallback_log::note(std::string("from the start on: ") + e.what());}
            if (const char* sixty = std::getenv("BT2_SIXTY_FPS"); sixty && !new_renderer) make_in_between(sixty, false);
            // The window shows the renderer's picture on the GPU, without reading it back (host/window_presenter.h);
            // BT2_VIEWER_GDI=1 reads each picture back and draws it with GDI as before.
            if (viewer_mode && !std::getenv("BT2_VIEWER_GDI")) {
                viewer.setPresenter(&gpu_mirror.windowPresenter());
                menu_screens::drawn_size = [] {
                    const auto [width, height] = window_size();
                    return menu_screens::DrawnSize{width, height, scene_lines(), new_renderer ? new_renderer->percent() : 100};
                };
                if (player) player->picture_source = [] {
                    if (new_renderer && new_shown) try {if (auto picture = new_renderer->picture(); picture.width) return picture;} catch (const std::exception& e) {std::cerr << "New renderer: " << e.what() << std::endl;}
                    return gpu_mirror.readback();
                };
            }
            // Early fight frames (with Low input lag; host/list_prediction.h): at the end of the field in which a fight frame's
            // list was sent, the main renderer has drawn the picture the game shows two flips later; it goes out then, a game
            // frame sooner than Low input lag alone (at 60 fps with its in-between picture, show_early_sixty; at 30 fps alone,
            // early_frames). BT2_EARLY_FRAMES=0 turns the 30 fps form off.
            static ListPrediction list_prediction;
            static bool early_frames = false;
            // BT2_EARLY_CHECK=<absolute folder> (a check, at 30 fps): each early fight frame is read back instead of shown
            // and compared with the main renderer's picture at the flip that shows it; the first differing pairs are
            // written to the folder. The pictures shown are Low input lag's.
            static struct EarlyCheck {
                std::string folder;std::map<unsigned, DisplayFrame> pictures;unsigned same = 0, different = 0, saved = 0;
                ~EarlyCheck() {if (!folder.empty()) std::cerr << std::dec << "Early fight frames check: " << same << " pictures equal to the flip's, " << different << " not." << std::endl;}
            } early_check;
            // A 60 fps fight frame's early pictures (sixty_fps::early, and run-ahead's): the main renderer's picture
            // of a frame whose list is complete (the game shows it two flips later) is held, and the in-between renderer
            // finishes the in-between picture before it and presents both a field apart, at the usual moment after
            // `field_end` (the list's field's end; for run-ahead the field's start) unless later than `limit` after it.
            // `display`: the registers that will show the frame. Whether they started.
            using PairClock = std::chrono::steady_clock;
            static std::function<bool(const std::array<std::uint64_t, 15>&, PairClock::time_point, PairClock::duration, unsigned)> show_early_sixty;
            if (viewer_mode && pacer && (in_between || live_settings::playing()))
                show_early_sixty = [&runtime](const std::array<std::uint64_t, 15>& display, PairClock::time_point field_end, PairClock::duration limit, unsigned field) {
                    // Neither picture waits on this thread: the main renderer's is scanned out by its own GS thread after the
                    // list's packets (a scanout here waited about 4 ms for them), the in-between one on its thread; whichever
                    // is done second presents the main renderer's, a field after the in-between picture.
                    struct Pair {
                        std::mutex lock;unsigned slot = 0, flip = 0;bool pending = false, main_done = false, main_ok = false, in_between_done = false, in_between_shown = false, repeated = false;
                        std::chrono::steady_clock::time_point at{}, planned{}, main_at{}, began{};
                        // The second one, under the lock: a field after the in-between picture's time. A field after the
                        // in-between picture as flipped, it came 0.1 to 0.6 ms late (the presenter's wake-up), and the
                        // next in-between picture, at its own time, that much less than a field after it (2026-12-10).
                        // Without its in-between picture (a camera cut, lists that do not pair, one late) the picture before goes
                        // out again at the in-between picture's moment (repeatBefore) and the frame's own at its usual one: the
                        // pictures keep a field apart, so a display that follows their rate (FreeSync, G-Sync) and a frame
                        // counter see no field without a picture. Until 2026-12-22 the frame's own picture went out at both
                        // moments, but a cut's is often not drawn by the first: gaps of 25 to 29 ms and then 5 to 9
                        // (BT2_CUT_REPEAT=0: the frame's own once, at the first).
                        // After a late in-between picture the frame's own keeps its moment, a field after the planned
                        // one (not after the late one), but at least half a field after it: a late picture then moves
                        // only itself, where it moved the frame's picture too and the next in-between picture came that
                        // much less than a field later (16.9, 29.9, 16.7, 7.4 ms in a CPU fight, 2026-12-14;
                        // BT2_LATE_KEEPS_GRID=0: as before).
                        void presentMain() {
                            if (!main_ok) return;
                            static const bool keep_grid = !std::getenv("BT2_LATE_KEEPS_GRID") || std::string_view(std::getenv("BT2_LATE_KEEPS_GRID")) != "0";
                            const auto field = std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(FramePacer::field_seconds));
                            const auto after_in_between = keep_grid ? std::max(planned + field, at + field / 2) : at + field;
                            const auto shown_at = in_between_shown ? after_in_between : repeated ? at + field : at;
                            main_at = shown_at;
                            gpu_mirror.presentHeldAt(slot, shown_at);
                            noteShown(flip, shown_at);noteOwn(began, shown_at);
                        }
                    };
                    static std::array<Pair, early_pair_slots> pairs;
                    // The frame before's picture once more, when it is the last one handed over. Not when the game sent this frame's
                    // list a field late (some camera cuts): a field has then gone by already, and the frame's own picture goes out at
                    // this moment. Repeated, the new picture came 50 ms after the one before (2026-12-22).
                    static const auto repeatBefore = [](const Pair& pair, std::chrono::steady_clock::time_point at) {
                        static const bool repeat = !std::getenv("BT2_CUT_REPEAT") || std::string_view(std::getenv("BT2_CUT_REPEAT")) != "0";
                        auto& before = pairs[(pair.slot + early_pair_slots - 1) % early_pair_slots];
                        std::lock_guard hold(before.lock);
                        const auto field = std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(FramePacer::field_seconds));
                        return repeat && before.flip + 1 == pair.flip && before.main_ok && before.in_between_done && at - before.main_at < field * 3 / 2 && gpu_mirror.presentHeldAt(before.slot, at, 'C');
                    };
                    static unsigned next_slot = 0;
                    const unsigned slot = next_slot;
                    auto& pair = pairs[slot];
                    {
                        std::lock_guard hold(pair.lock);
                        if (pair.pending && !(pair.main_done && pair.in_between_done)) return false; // Still busy from four frames ago.
                        pair.pending = true;pair.main_done = pair.main_ok = pair.in_between_done = pair.in_between_shown = pair.repeated = false;pair.slot = slot;pair.flip = field;pair.began = field_end;
                    }
                    const unsigned crt = runtime.gs_crt_request[1];
                    try {
                        if (!in_between->finishEarly(display, crt, field, field_end, limit, sixty_fps::watching,
                                                     [&pair](bool shown, std::chrono::steady_clock::time_point at, std::chrono::steady_clock::time_point planned) {
                                                         inBetweenOutcome(shown ? DropLog::InBetween::Shown : DropLog::InBetween::NotReady);
                                                         if (shown) sixty_fps::early_shown = true;
                                                         std::lock_guard hold(pair.lock);
                                                         pair.in_between_done = true;pair.in_between_shown = shown;pair.at = at;pair.planned = planned;
                                                         if (!shown) pair.repeated = repeatBefore(pair, at);
                                                         if (pair.main_done) pair.presentMain();
                                                     })) {
                            std::lock_guard hold(pair.lock);pair.pending = false;
                            return false;
                        }
                    } catch (const std::exception& e) {stop_in_between(e);return false;}
                    next_slot = (next_slot + 1) % early_pair_slots;
                    gpu_mirror.queue([&pair, display, crt, field, drawn = in_between->mainDrawn()] {
                        // The frame's work goes to the GPU before its scanout (as below, for the light depth of field).
                        gpu_mirror.submit();
                        const auto [width, height] = gpu_mirror.vsync(display, crt, field);
                        if (width) gpu_mirror.holdPicture(pair.slot);
                        drawn();
                        std::lock_guard hold(pair.lock);
                        pair.main_done = true;pair.main_ok = width != 0;
                        if (pair.in_between_done) pair.presentMain();
                    });
                    low_lag::shown_at = std::chrono::steady_clock::now();
                    if (player) {player->shown();if (sixty_fps::early_shown.exchange(false)) player->shown();}
                    viewer.presentedElsewhere(low_lag::picture_size.first, low_lag::picture_size.second, field);
                    return true;
                };
            // BT2_LOW_INPUT_LAG=1 (the setting "Low input lag"; host/early_picture.h): at the end of a field that flipped,
            // the next picture (drawn by then) goes out, at the moment such pictures are usually ready, before the field's
            // deadline is waited for. Not with BT2_PICTURE_AT_DEADLINE or in an online session.
            static const bool low_lag_on = live_settings::on("BT2_LOW_INPUT_LAG"); // Always in a player's run (host/live_settings.cpp).
            static const auto decide_early = [] {
                const auto off = [](const char* name) {return std::getenv(name) && std::string_view(std::getenv(name)) == "0";};
                const bool usable = low_lag::field_picture && viewer.gpuPresented() && !(in_between && (in_between->replay_only || in_between->scan_replay));
                sixty_fps::early = usable && in_between && !delay_fights && !off("BT2_SIXTY_FPS_EARLY");
                early_frames = usable && !off("BT2_EARLY_FRAMES");
            };
            if (viewer_mode && pacer && low_lag_on
                && !std::getenv("BT2_PICTURE_AT_DEADLINE") && !std::getenv("BT2_NET")) {
                // Low input lag's picture (the next flip's, complete at this field's end), scanned out by the main renderer's
                // GS thread after the field's packets and presented from there at the same moment of every field: when 99%
                // of the recent ones were scanned out, plus a millisecond (as FramePacer::waitToShow). On the game's thread
                // the scanout waited for the GS thread and the moment for the picture: at the user's settings a 30 fps fight
                // had 78 fields late by over a millisecond in 5,852 (11 at 60 fps, which presents this way), and 3% of its
                // pictures were shown half a field early or late (2026-12-10). Its held pictures: the slots after the
                // 60 fps pairs'.
                static const auto show_early_picture = [&runtime](const EarlyPicture::Registers& registers, unsigned next) {
                    using Clock = std::chrono::steady_clock;
                    static unsigned turn = 0;
                    const unsigned slot = early_pair_slots + turn++ % (GpuGsBackend::held_slots - early_pair_slots);
                    const Clock::time_point field_start = pacer->deadline() - pacer->period();
                    const Clock::duration period = pacer->period();
                    const unsigned crt = runtime.gs_crt_request[1];
                    gpu_mirror.queue([registers, crt, next, slot, field_start, period] {
                        static UsualMoment ready; // The GS thread's own: when recent pictures were ready after their field's start.
                        gpu_mirror.submit();
                        const auto [width, height] = gpu_mirror.vsync(registers, crt, next);
                        if (!width) return;
                        gpu_mirror.holdPicture(slot);
                        const auto after = std::clamp<Clock::duration>(Clock::now() - field_start, Clock::duration::zero(), period);
                        const auto usual = std::min<Clock::duration>(ready.note(after), period);
                        gpu_mirror.presentHeldAt(slot, field_start + std::max(after, usual), 'F');
                        noteShown(next, field_start + std::max(after, usual));
                    });
                    low_lag::shown_at = Clock::now();
                    if (player) player->shown();
                    viewer.presentedElsewhere(low_lag::picture_size.first, low_lag::picture_size.second, next);
                };
                low_lag::field_picture = [&runtime] {
                    // The pattern needs the write pointer at every kick field's end, before anything else is decided.
                    std::optional<ListPrediction::List> list;
                    if (early_frames || sixty_fps::early) {
                        std::uint32_t pointer;std::memcpy(&pointer, runtime.memory().data() + ListPrediction::end_pointer, 4);
                        list = list_prediction.fieldEnded(runtime.vblank_deliveries, pointer);
                    }
                    const auto registers = low_lag::early.fieldEnded(runtime.gs_sink.transfers);
                    if (!registers) return;
                    if (pacer->freeRun() || !viewer.gpuPresented()) {low_lag::early.cancel();return;}
                    const unsigned next = runtime.gs_display_flips + 1;
                    // The frame's work so far goes to the GPU first, as the flip's frame change does before its scanout: a
                    // scanout over work not yet submitted spoiled later pictures where the light depth of field rewrites the
                    // frame's alpha (a green outline around a fighter in Frieza's Death Ball; the user, 2026-11-11).
                    if (list && sixty_fps::early && in_between && in_between_fight && show_early_sixty(low_lag::early.afterNext(), pacer->deadline(), pacer->period(), next + 1)) return;
                    // An early fight frame at 30 fps (early_frames): the picture of the flip after next, with its registers.
                    // The list itself is not read: only that a fight frame's list was sent in this field, as the pattern says.
                    if (list && early_frames && !(in_between && in_between_fight) && !viewer.covered()) {
                        if (early_check.folder.empty()) {show_early_picture(low_lag::early.afterNext(), next + 1);return;}
                        gpu_mirror.submit();
                        if (gpu_mirror.vsync(low_lag::early.afterNext(), runtime.gs_crt_request[1], next + 1).first)
                            early_check.pictures[next + 1] = gpu_mirror.readback();
                    }
                    // The picture is scanned out and presented from the main renderer's GS thread (show_early_picture), so
                    // the game's thread does not wait for either; covered pictures (quick start) go the window's way.
                    static const bool on_game_thread = std::getenv("BT2_EARLY_ON_GAME_THREAD") != nullptr;
                    if (!viewer.covered() && !on_game_thread) {show_early_picture(*registers, next);return;}
                    gpu_mirror.submit();
                    const auto [width, height] = gpu_mirror.vsync(*registers, runtime.gs_crt_request[1], next);
                    if (!width) {low_lag::early.cancel();return;}
                    pacer->waitToShow();
                    low_lag::shown_at = std::chrono::steady_clock::now();
                    if (player) player->shown();
                    viewer.presentRenderer(width, height, next);
                };
                static struct LowLagSummary {
                    ~LowLagSummary() {std::cerr << std::dec << "Low input lag: " << low_lag::early.shown_early << " pictures shown at the end of the field before their flip, "
                                                << low_lag::early.shown_at_flip << " at their flip." << std::endl;}
                } low_lag_summary;
                std::cerr << "Low input lag: on" << std::endl;
                // With 60 fps battles, early pictures (sixty_fps::early); the list's field is found as for early fight frames.
                decide_early();
                if (sixty_fps::early) std::cerr << "60 fps battles: early pictures on" << std::endl;
                if (early_frames) {
                    if (const char* folder = std::getenv("BT2_EARLY_CHECK")) early_check.folder = folder;
                    std::cerr << "Early fight frames: on" << (early_check.folder.empty() ? "" : " (check)") << std::endl;
                }
                if (sixty_fps::early || early_frames) {
                    if (runtime.on_vif1_list) throw std::runtime_error("Early pictures: the VIF1 lists are already followed");
                    // The field a kick comes in ends with vblank_deliveries one higher (the field's end is counted first).
                    runtime.on_vif1_list = [&runtime](std::uint32_t start, std::uint32_t end_tag, std::span<const std::uint32_t>) {
                        list_prediction.kicked(runtime.vblank_deliveries + 1, start, end_tag);
                    };
                }
            }
            // GPU-only: VRAM lives in the renderer, which also answers local->host transfers.
            runtime.gs_download_source = [](std::span<std::uint8_t> out) { gpu_mirror.readFifo(out); };
            // Deferred readbacks (ee/gs_downloads_later.h): the game never waits for the graphics card at a local->host
            // transfer; BT2_SYNC_READBACKS=1 reads each one at once, as before (for comparisons).
            if (!std::getenv("BT2_SYNC_READBACKS")) {
                gpu_mirror.deferReadbacks();
                runtime.gs_download_take = [](std::span<std::uint8_t> out) {
                    if (!gpu_mirror.takeDeferredReadback(out)) throw std::runtime_error("GS readback: the renderer has no deferred transfer");
                };
            }
            // With the viewer, the window shows the GPU scanout instead of the CPU framebuffer.
            // BT2_GPU_GS_SNAPSHOT=<flip>:<path> writes that flip's GPU scanout as a binary PPM.
            // Several flips: <flip>:<path> entries separated by ';'.
            static std::map<unsigned, std::string> snapshots;
            if (const char* snapshot = std::getenv("BT2_GPU_GS_SNAPSHOT")) {
                std::string list = snapshot;
                for (std::size_t at = 0; at < list.size();) {
                    const auto end = std::min(list.find(';', at), list.size());
                    const auto entry = list.substr(at, end - at);
                    const auto colon = entry.find(':');
                    if (colon != std::string::npos) {
                        const auto path = entry.substr(colon + 1);
                        // The file is a PPM whatever its name: another extension makes a file that viewers refuse.
                        if (path.size() < 4 || path.compare(path.size() - 4, 4, ".ppm") != 0)
                            throw std::runtime_error("BT2_GPU_GS_SNAPSHOT: the pictures are PPM files; name them .ppm: " + path);
                        snapshots[static_cast<unsigned>(std::stoul(entry))] = path;
                    }
                    at = end + 1;
                }
            }
            // Low input lag in fights: their pictures are drawn as soon as their lists are built (probe/run_ahead.h).
            if (run_ahead::requested()) {
                if (rerun_check::on()) throw std::runtime_error("BT2_RUN_AHEAD and BT2_RERUN_CHECK are each a run of their own");
                // The last shown picture's display registers and flip: its in-between job's, closed at the next fight wait.
                static run_ahead::Registers ahead_display{};static unsigned ahead_flip = 0;static bool ahead_shown = false;
                run_ahead::install(runtime, {
                    [] {return !(pacer && pacer->freeRun()) && !std::getenv("BT2_NET");},
                    // 60 fps: the recording up to the fight's wait closes over the GS memory kept at the wait before; the next
                    // is recorded from the one kept now, in the slot after the last flip's (60 fps keeps a slot at each flip,
                    // three in turn): not the one the in-between thread may still take.
                    [&runtime, viewer_mode] {
                        if (new_renderer) new_renderer->startStep(runtime.vif1);
                        if (!in_between) return;
                        const unsigned slot = (runtime.gs_display_flips + 1) % GpuGsBackend::kept_slots;
                        gpu_mirror.keepOwnStateLater(slot);
                        try {
                            static const bool exact = std::getenv("BT2_SIXTY_FPS_SNAPSHOT") != nullptr;
                            if (exact) {
                                if (in_between->wait())
                                    if (const auto shot = sixtySnapshots().find(in_between_flip); shot != sixtySnapshots().end()) writePpm(shot->second, in_between->renderer().readback());
                            } else in_between->keepPace(pacer != nullptr);
                            const unsigned flip = ahead_shown ? ahead_flip : runtime.gs_display_flips;
                            in_between->start(true, runtime.vif1, ahead_shown ? ahead_display : runtime.gs_privileged, runtime.gs_crt_request[1], flip, slot);
                            in_between_flip = flip;in_between_started = false;
                            sixty_fps::direct = false; // Pictures go out when their lists are drawn (present).
                            in_between_fight = true;ahead_shown = false;
                            // BT2_IN_BETWEEN_FIRST=0: both renderers side by side, as before (for comparisons).
                            static const bool first = !std::getenv("BT2_IN_BETWEEN_FIRST") || std::string_view(std::getenv("BT2_IN_BETWEEN_FIRST")) != "0";
                            if (first && !exact && viewer_mode && pacer && viewer.gpuPresented() && !viewer.covered()) in_between->drawBeforeMain(pacer->deadline() - pacer->period());
                        } catch (const std::exception& e) {stop_in_between(e);}
                    },
                    [&runtime, viewer_mode](const run_ahead::Registers& registers) {
                        const unsigned flip = runtime.gs_display_flips + 2; // The flip that will display it (the one after next).
                        ahead_display = registers;ahead_flip = flip - 1;ahead_shown = true; // Its in-between job, as the flip before.
                        if (const auto snapshot = snapshots.find(flip); snapshot != snapshots.end()) {
                            gpu_mirror.submit(); // The frame's work first, as for its picture below.
                            writePpm(snapshot->second, gpu_mirror.scanout(registers, runtime.gs_crt_request[1], flip));
                            std::cerr << "Snapshot: flip " << flip << " (run ahead) at field " << runtime.vblank_deliveries << std::endl;
                        }
                        const bool shows = viewer_mode && viewer.gpuPresented() && pacer && !viewer.covered();
                        using Clock = std::chrono::steady_clock;
                        const Clock::time_point t0 = Clock::now(), field_start = pacer ? pacer->deadline() - pacer->period() : t0;
                        if (new_renderer) {
                            static unsigned unlike = 0; // As in the story: for a step or two the change, which stops everything for a moment, is not worth it.
                            const auto shot = scene_snapshots.find(flip);
                            new_renderer->at(flip, "a fight");
                            if (new_renderer->finishStep(field_start, shows, shot == scene_snapshots.end() ? std::string() : shot->second)) {
                                unlike = 0;new_shown = true;
                                rest_original(true);
                                if (player) player->shown();
                                viewer.presentedElsewhere(low_lag::picture_size.first, low_lag::picture_size.second, flip);
                                return true;
                            }
                            if (new_renderer->undrawable() && ++unlike >= 30) rest_original(false); // The original's own pictures are seen now.
                        }
                        if (!shows) return false;
                        new_shown = false;
                        const Clock::duration period = pacer->period();
                        // 60 fps: its in-between picture at the usual moment after the field's start (finished up to two fields
                        // after it: the list comes late in the field), its own picture a field later.
                        if (in_between && show_early_sixty && show_early_sixty(registers, field_start, 2 * period, flip)) return true;
                        // Scanned out and presented from the main renderer's GS thread after the frame's packets, at the same
                        // moment of every field (as Low input lag's pictures): the game's thread waits for neither.
                        static unsigned turn = 0;
                        const unsigned slot = turn++ % GpuGsBackend::held_slots; // 60 fps and Low input lag's slots are unused meanwhile.
                        const unsigned crt = runtime.gs_crt_request[1];
                        gpu_mirror.queue([registers, crt, flip, slot, field_start, period, t0] {
                            // Up to two fields: the list comes late in its field. 6 ms over the usual: the card is then done
                            // with nearly every picture by its time (1 ms left up to 28 of 3,291 more than 2 ms off, 2026-12-22).
                            static UsualMoment ready{std::chrono::milliseconds(6), UsualMoment::Rise::Gentle};
                            gpu_mirror.submit();
                            const auto [width, height] = gpu_mirror.vsync(registers, crt, flip);
                            if (!width) return;
                            gpu_mirror.holdPicture(slot);
                            const auto after = std::clamp<Clock::duration>(Clock::now() - field_start, Clock::duration::zero(), 2 * period);
                            const auto at = field_start + std::max(after, std::min<Clock::duration>(ready.note(after), 2 * period));
                            gpu_mirror.presentHeldAt(slot, at, 'A');
                            noteShown(flip, at);noteOwn(field_start, at);
                            if (auto& latency_log = latencyLog(); latency_log.is_open()) {
                                const auto us = [](Clock::time_point t) {return std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count();};
                                std::lock_guard hold(latency_lock);
                                latency_log << "flip," << flip << ',' << us(t0) << ',' << us(at) << ",0\n";
                            }
                        });
                        if (player) player->shown();
                        viewer.presentedElsewhere(low_lag::picture_size.first, low_lag::picture_size.second, flip);
                        return true;
                    }});
            }
            // The latency log also notes each pad script step when it is read (an in-game press's time):
            // "pad,<field>,<microseconds>,<buttons>".
            if (latencyLog().is_open())
                runtime.on_pad_step = [](unsigned field, const PadInput& input) {
                    std::lock_guard hold(latency_lock);
                    latencyLog() << "pad," << field << ',' << std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()
                                 << ',' << input.pressed << '\n';
                };
            // The scanout's resolution follows the window: with 16 samples, four times the game's once the
            // picture is shown taller than twice it (BT2_SCANOUT_QUAD=1 also without a window, for pictures). Set at
            // every flip, for both renderers alike (the in-between pictures are scanned out on their own thread).
            static const auto follow_window = [viewer_mode] {
                static const bool quad_always = std::getenv("BT2_SCANOUT_QUAD") && std::string_view(std::getenv("BT2_SCANOUT_QUAD")) == "1";
                if (!(viewer_mode && viewer.gpuPresented()) && !quad_always) return;
                const bool quad = quad_always || viewer.fittedHeight() > 2 * 448;
                gpu_mirror.setQuadResolution(quad);
                if (in_between) in_between->renderer().setQuadResolution(quad);
            };
            static const auto end_if_closed = [] {
                if (viewer.closed()) {std::cerr << "Viewer closed; ending the run." << std::endl; std::exit(0);}
            };
            // The settings the player changed in the menu, from the next picture on (host/live_settings.h).
            static std::array<std::string, 6> renderer_settings;
            static const auto rendererSettings = [] {
                std::array<std::string, 6> values;std::size_t n = 0;
                for (const char* name : {"BT2_SUPER_SAMPLING", "BT2_HD_TEXTURES", "BT2_HD_BUTTONS", "BT2_SIXTY_FPS", "BT2_SCENE", "BT2_SCENE_RATE"}) {
                    const char* value = std::getenv(name);values[n++] = value ? value : "";
                }
                return values;
            };
            renderer_settings = rendererSettings();
            static const auto follow_settings = [&runtime] {
                // It failed: the original goes on alone, until a change in the menu makes the new one again (below).
                if (new_renderer && new_renderer->stopped()) {
                    runtime.take_vif1_transfer = nullptr;runtime.gs_sink.on_input = nullptr;
                    new_renderer.reset();new_shown = false;rest_original(false);
                    if (live_settings::on("BT2_SIXTY_FPS")) make_in_between("1", true);
                    decide_early();
                }
                // Online the menu has no settings; a test may change them (BT2_SETTINGS_TEST).
                static const bool testing = std::getenv("BT2_SETTINGS_TEST") != nullptr;
                if (!player || (player->online && !testing) || !player->takeChanged()) return;
                live_settings::write(player->settings);
                live_settings::toGame(runtime.memory());
                viewer.setWidescreen(player->settings.widescreen);
                if (new_renderer) new_renderer->smoothEffects(live_settings::on("BT2_SMOOTH_EFFECTS"));
                // The renderer. A change of it ends the in-between pictures' renderer first, which is then made again as the
                // main one is: they share the device, the pack and the size of the states handed over.
                const auto now = rendererSettings();
                if (now != renderer_settings) {
                    const auto before = std::exchange(renderer_settings, now);
                    const auto changed = [&](std::size_t from, std::size_t to) {return !std::equal(now.begin() + from, now.begin() + to, before.begin() + from);};
                    if (in_between) {
                        try {in_between->wait();} catch (const std::exception& e) {std::cerr << "60 fps battles: " << e.what() << std::endl;}
                        runtime.take_vif1_transfer = nullptr;runtime.gs_sink.on_input = nullptr;
                        in_between_started = false;delayed_main.pending = false;in_between.reset();
                        sixty_fps::direct = false;
                    }
                    const bool scene = live_settings::on("BT2_SCENE");
                    // Made again below; the original goes on where it is. Also for another pack: the old one's loader lives as long
                    // as its last user, and the new one's would run beside it under the same thread index (HdTexturePack).
                    if (new_renderer && (!scene || changed(1, 3) || changed(4, 6))) {
                        runtime.take_vif1_transfer = nullptr;runtime.gs_sink.on_input = nullptr;
                        new_renderer.reset();
                        if (!scene) rest_original(false); // Else it rests on: at its samples again, it made shaders for one picture (0.3 s).
                    }
                    if (changed(1, 3)) {
                        gpu_mirror.change([](GpuGsBackend& gpu) {gpu.disableHdTextures();});
                        try {start_hd_textures();} catch (const std::exception& e) {std::cerr << "HD textures: " << e.what() << std::endl;}
                    }
                    if (changed(0, 1)) {
                        super_sampling = player->settings.originalSamples();
                        if (!scene || !original_rests) {original_rests = false;gpu_mirror.change([](GpuGsBackend& gpu) {gpu.setSuperSampling(super_sampling);});}
                    }
                    if (!scene) {if (live_settings::on("BT2_SIXTY_FPS")) make_in_between("1", true);}
                    else if (!new_renderer) try {make_scene();} catch (const std::exception& e) {
                        rest_original(false);fallback_log::note("from flip " + std::to_string(runtime.gs_display_flips) + " on: " + e.what());
                        if (live_settings::on("BT2_SIXTY_FPS")) make_in_between("1", true);
                    }
                }
                decide_early();
            };
            runtime.on_display_flip = [&runtime, viewer_mode] {
                follow_settings();
                const auto flip = runtime.gs_display_flips;
                // Run-ahead: in its fights pictures are shown when their lists are drawn, at the flips none (probe/run_ahead.h).
                gpu_mirror.followLoads(runtime.memory()); // Once for each pack.
                gpu_mirror.noteLoads(std::uint64_t(runtime.ncmd_read_calls) + runtime.fileio_calls + runtime.load_poll_idles + runtime.file_load_idles + runtime.asset_poll_idles, in_between != nullptr && sixty_fps::fight_waits > 0);
                if (run_ahead::requested()) {
                    run_ahead::flipped(runtime.gs_privileged);
                    if (run_ahead::hidingFlips()) {
                        gpu_mirror.flip();
                        // What every flip does for the window, though this one shows no picture: without it a window closed in a
                        // fight stopped answering and the game never ended (2026-12-22).
                        gpu_mirror.noteFight(in_between != nullptr, false);
                        follow_window();
                        end_if_closed();
                        return;
                    }
                }
                // The new renderer in the story's map and scenes: a step is what the game drew from flip to flip, shown here
                // in place of the original's picture.
                static bool story_step = false, ours_before = false;
                bool ours = false;
                // A film draws at every second flip. A flip before which the game sent nothing repeats the picture before it: the
                // original's again when that was the original's (the new renderer knows only later that the step was empty).
                static auto sent_before = runtime.gs_sink.transfers;
                const bool sent = std::exchange(sent_before, runtime.gs_sink.transfers) != runtime.gs_sink.transfers;
                if (new_renderer) {
                    // Every other screen too, at its own rate; a step without drawing (a film, a black screen) is the original's to
                    // show. BT2_SCENE_MENUS=0: fights and the story alone.
                    static const bool menus = !std::getenv("BT2_SCENE_MENUS") || live_settings::on("BT2_SCENE_MENUS");
                    const bool moving = std::exchange(sixty_fps::story_waits, 0u) > 0, story = (moving || menus) && !(pacer && pacer->freeRun());
                    if (story_step && story) {
                        const auto shot = scene_snapshots.find(flip);
                        const auto now = std::chrono::steady_clock::now();
                        new_renderer->at(flip, moving ? "the story" : "a screen without a fight");
                        ours = new_renderer->finishStep(pacer ? std::min(now, pacer->deadline() - pacer->period()) : now, (sent || ours_before) && viewer_mode && viewer.gpuPresented() && pacer && !viewer.covered(),
                                                        shot == scene_snapshots.end() ? std::string() : shot->second, moving);
                    } else new_renderer->leave();
                    if (story) new_renderer->startStep(runtime.vif1);
                    story_step = story;
                    ours_before = new_shown = ours;
                    // The change stops both renderers' threads for a moment: done as a fight's loading ends, not among its first pictures.
                    static std::uint32_t fights = 0;static unsigned begins = 0;
                    if (const auto begun = live_settings::fightsBegun(); begun != fights) {fights = begun;begins = 30;}
                    else if (begins) --begins;
                    // Films and black screens leave it as it is: they look the same with one sample a pixel.
                    static unsigned unlike = 0;unlike = story && new_renderer->undrawable() ? unlike + 1 : 0;
                    rest_original(ours || begins || (story && original_rests && unlike < 30));
                }
                // Low input lag: whether the picture after this flip may go out at the end of its field (not in fast
                // forward, not in a fight with 60 fps, whose in-between picture needs that time), and whether this
                // flip's own picture already went out so (host/early_picture.h).
                const bool low_lag_allowed = low_lag::field_picture && pacer && !pacer->freeRun() && !story_step && !(in_between && sixty_fps::fight_waits > 0 && !sixty_fps::early);
                const bool early_shown = low_lag::field_picture && low_lag::early.flipped(runtime.gs_privileged, runtime.gs_sink.transfers, low_lag_allowed);
                // BT2_SAMPLE_PROFILE=<path>: sample where this thread executes, from flip
                // BT2_SAMPLE_FROM (default 1) to the end of the run or to flip BT2_SAMPLE_TO (host/sample_profiler.h).
                static std::unique_ptr<SampleProfiler> profiler;
                static const char* profile_path = std::getenv("BT2_SAMPLE_PROFILE");
                static const unsigned profile_from = std::getenv("BT2_SAMPLE_FROM") ? static_cast<unsigned>(std::stoul(std::getenv("BT2_SAMPLE_FROM"))) : 1;
                static const unsigned profile_to = std::getenv("BT2_SAMPLE_TO") ? static_cast<unsigned>(std::stoul(std::getenv("BT2_SAMPLE_TO"))) : UINT32_MAX;
                static bool profiled = false;
                if (profile_path && !profiler && !profiled && flip >= profile_from) {profiler = std::make_unique<SampleProfiler>(profile_path, true);profiled = true;}
                if (profiler && flip >= profile_to) profiler.reset(); // Written when it ends.
                static const bool windowed = std::getenv("BT2_SAMPLE_FROM") != nullptr;
                if (windowed) SampleProfiler::window = flip >= profile_from && flip < profile_to; // Other threads' profilers.
                // The worker's last frame ends before the main renderer's flip (they share the device and the HD pack).
                bool in_between_ready = false;
                // Checks and snapshots wait for the frame; play only keeps the in-between thread within a frame of the game.
                const bool exact_in_between = in_between && (in_between->replay_only || in_between->scan_replay || std::getenv("BT2_SIXTY_FPS_SNAPSHOT"));
                if (in_between) try {if (exact_in_between) in_between_ready = in_between->wait();else in_between->keepPace(pacer && !pacer->freeRun());} catch (const std::exception& e) {stop_in_between(e);}
                gpu_mirror.flip();
                {
                    // GPU memory reserved for 60 fps fights at the load before them (gs/gpu/gpu_memory_reserve.h); without
                    // the in-between pictures nothing is reserved, and what was is given back after the fight.
                    static unsigned last_load_waits = 0;
                    const unsigned load_waits = runtime.load_poll_idles + runtime.file_load_idles + runtime.asset_poll_idles;
                    gpu_mirror.noteFight(in_between && sixty_fps::fight_waits > 0, in_between && load_waits != last_load_waits);
                    last_load_waits = load_waits;
                }
                if (in_between) gpu_mirror.keepState(flip % GpuGsBackend::kept_slots); // The state the next frame starts from, for its in-between picture.
                // The next frame goes to the worker when this flip's own work is done (its picture shown):
                // the presenter's frame context would otherwise wait for the worker.
                struct StartInBetween {
                    EeRuntime& runtime;unsigned flip;
                    ~StartInBetween() {
                        if (!in_between) return;
                        static std::deque<std::array<std::uint64_t, 15>> shown;
                        shown.push_back(runtime.gs_privileged);if (shown.size() > 4) shown.pop_front();
                        static const std::size_t back = std::getenv("BT2_SIXTY_FPS_DISPLAY") ? std::stoul(std::getenv("BT2_SIXTY_FPS_DISPLAY")) : 1;
                        const auto& display = shown[shown.size() - 1 - std::min(back, shown.size() - 1)];
                        try {
                            // A free run (fast forward, fast loading) shows no in-between pictures: its frames are handed on as
                            // other frames, replayed for the renderer's state without a picture drawn.
                            in_between_fight = sixty_fps::fight_waits > 0 && !(pacer && pacer->freeRun());
                            in_between->start(in_between_fight, runtime.vif1, display, runtime.gs_crt_request[1], flip, flip % GpuGsBackend::kept_slots);
                            in_between_started = true;in_between_vblank = runtime.vblank_deliveries;in_between_flip = flip;
                            sixty_fps::job_flip[in_between->lastJob() % sixty_fps::job_flip.size()] = flip;
                        } catch (const std::exception& e) {stop_in_between(e);}
                        sixty_fps::fight_waits = 0;
                    }
                } start_in_between{runtime, flip};
                // The picture of the frame started at the last flip (BT2_SIXTY_FPS_SNAPSHOT counts that flip).
                if (in_between && in_between_ready) if (const auto shot = sixtySnapshots().find(in_between_flip); shot != sixtySnapshots().end()) writePpm(shot->second, in_between->renderer().readback());
                follow_window();
                const auto snapshot = snapshots.find(flip);
                // In fast forward a picture is read back and shown only once per field period of the clock.
                const bool show = viewer_mode && (!pacer || pacer->pictureDue());
                if (!show && snapshot == snapshots.end()) return;
                // BT2_VIEWER_STATS: every 120 flips, the wall-clock rate of flips and fields and the time
                // per flip spent on the renderer's flush, on reading the picture back and on showing it.
                using Clock = std::chrono::steady_clock;
                static const bool stats = std::getenv("BT2_VIEWER_STATS") != nullptr;
                if (stats) frame_profile.enabled = true; // Never off here: BT2_PROFILE_TOTALS may have switched it on.
                static Clock::time_point window_start = Clock::now();
                static double scanout_s = 0, present_s = 0, slowest_s = 0, waited_at_window = 0;static unsigned window_fields = 0, late = 0;
                static Clock::time_point last_flip = Clock::now();
                const auto t0 = Clock::now();
                // On the GPU path the picture stays in the renderer; it is read back only for a snapshot.
                const bool on_gpu = viewer.gpuPresented();
                DisplayFrame frame;unsigned width = 0, height = 0;
                if (on_gpu) std::tie(width, height) = gpu_mirror.vsync(runtime.gs_privileged, runtime.gs_crt_request[1], flip);
                if (width) low_lag::picture_size = {width, height};
                else {frame = gpu_mirror.scanout(runtime.gs_privileged, runtime.gs_crt_request[1], flip);width = frame.width;height = frame.height;}
                const auto t1 = Clock::now();
                if (const auto at = early_check.pictures.find(flip); at != early_check.pictures.end()) {
                    const auto main = on_gpu ? gpu_mirror.readback() : frame;
                    const bool same = main.width == at->second.width && main.height == at->second.height && main.bgra == at->second.bgra;
                    ++(same ? early_check.same : early_check.different);
                    if (!same && early_check.saved < 3) {
                        const auto prefix = early_check.folder + "/flip-" + std::to_string(flip);
                        writePpm(prefix + "-flip.ppm", main);writePpm(prefix + "-early.ppm", at->second);++early_check.saved;
                    }
                    early_check.pictures.erase(at);
                }
                // Pictures checked early whose flip never came (the pattern broke), not counted.
                while (!early_check.pictures.empty() && early_check.pictures.begin()->first < flip) early_check.pictures.erase(early_check.pictures.begin());
                if (snapshot != snapshots.end()) {
                    // The field is what a pad script counts in; flips are what snapshots count in.
                    writePpm(snapshot->second, on_gpu ? gpu_mirror.readback() : frame);
                    std::cerr << "Snapshot: flip " << flip << " at field " << runtime.vblank_deliveries << std::endl;
                }
                if (!show || !width) return;
                viewer.setFreeRun(pacer && pacer->freeRun());
                const double waited_before = pacer ? pacer->waited_seconds : 0;
                const bool delayed = on_gpu && in_between && delay_fights && sixty_fps::fight_waits > 0 && !(pacer && pacer->freeRun())
                                     && !in_between->replay_only && !in_between->scan_replay;
                // The picture goes out ahead of its field's deadline, at the same moment in every field (FramePacer::
                // waitToShow), and the deadline is waited for after it: the game's pace and input are unchanged, the
                // screen is a field closer to the button. A delayed 60 fps fight does the same with its two pictures:
                // the in-between picture (usually drawn before the flip: the frame's commands come a frame ahead)
                // goes out when such pictures are usually ready, and the flip's own exactly a field after it,
                // scheduled on the presenter's thread (presentRendererAt). Otherwise with 60 fps the in-between picture goes out
                // a field after the flip's, at the same moment in its field (sixty_fps::field_picture), so the two stay a
                // field apart. BT2_PICTURE_AT_DEADLINE=1 keeps the deadline for every picture.
                static const bool at_deadline = std::getenv("BT2_PICTURE_AT_DEADLINE") != nullptr;
                const bool ahead_sixty = pacer && delayed && on_gpu && !at_deadline;
                const bool ahead = pacer && !at_deadline && (ahead_sixty || !delayed);
                // Low input lag: a picture that already went out presents nothing; one that did not goes out now, ahead of
                // the deadline; either way the field's deadline is waited for at its end, after the next picture is drawn.
                const bool skip_present = (early_shown || ours) && !delayed;
                const bool low_lag_flip = !delayed && on_gpu && (early_shown || low_lag_allowed);
                Clock::time_point shown_at{};
                if (low_lag_flip) {
                    if (!skip_present) pacer->waitToShow();
                } else if (ahead_sixty) {
                    // The game's thread waits for this field's deadline anyway: meanwhile, for the in-between picture.
                    if (in_between_flip + 1 == flip) {
                        const auto job = in_between->lastJob();
                        while (!in_between->readyFor(job) && in_between->busy() && Clock::now() < pacer->deadline()) yieldSlice();
                    }
                    shown_at = pacer->waitToShow(Clock::now());
                } else if (ahead && in_between && sixty_fps::fight_waits > 0 && !pacer->freeRun()) {
                    // A 60 fps fight: the flip's picture no earlier than its in-between partner can follow a field later.
                    sixty_fps::main_flipped = t0;
                    const auto partner = t0 + sixty_fps::partnerReadyAfterFlip() - pacer->period();
                    pacer->waitToShow(std::max(Clock::now(), partner));
                    while (Clock::now() < partner) relaxCore(); // A millisecond or two at most.
                } else if (ahead) pacer->waitToShow(); else if (pacer) pacer->wait();
                const auto t_shown = Clock::now();
                // The flip's own picture with 60 fps ahead: a field after the in-between picture.
                const auto main_at = skip_present ? low_lag::shown_at : ahead_sixty ? shown_at + pacer->period() : t_shown;
                // BT2_LATENCY_LOG=<path>: each shown flip: when the game flipped it and when it was handed to the
                // window after the pacer's wait (steady clock, microseconds), and whether 60 fps holds it a field;
                // the presenter writes <path>.presents (gpu_window_presenter.h). tools/perf/latency_report.py.
                auto& latency_log = latencyLog();
                if (latency_log.is_open()) {
                    std::lock_guard hold(latency_lock);
                    const auto us = [](Clock::time_point t) {return std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count();};
                    latency_log << "flip," << flip << ',' << us(t0) << ',' << us(main_at) << ',' << (delayed && !ahead_sixty ? 1 : 0) << '\n';
                }
                if (delayed) {
                    // This flip's picture is held for the next field; its deadline shows the in-between picture of the
                    // job started at the last flip (between the picture shown a field ago and this one), when ready.
                    gpu_mirror.holdPicture(flip % GpuGsBackend::held_slots);
                    delayed_main = {true, flip % GpuGsBackend::held_slots, width, height, flip, runtime.vblank_deliveries};
                    if (in_between_flip + 1 == flip) {
                        const auto job = in_between->lastJob();
                        const bool ready = in_between->readyFor(job), late = !ready && in_between->busy();
                        if (late) ++in_between->late;
                        const bool keeps_up = in_between->keepsUp(late);
                        inBetweenOutcome(late ? DropLog::InBetween::NotReady : !ready ? DropLog::InBetween::NotMade : keeps_up ? DropLog::InBetween::Shown : DropLog::InBetween::LeftOut);
                        if (keeps_up && ready) {
                            const auto size = in_between->pictureSizeFor(job);
                            gpu_mirror.showHeld(&in_between->renderer(), int(job % GpuGsBackend::held_slots));
                            viewer.presentRenderer(size.first, size.second, flip);
                            gpu_mirror.showPictureOf(nullptr);
                            ++in_between->shown;
                            if (player) player->shown();
                        }
                    }
                    if (ahead_sixty) {
                        gpu_mirror.showHeld(nullptr, int(delayed_main.slot));
                        viewer.presentRendererAt(width, height, flip, main_at);
                        gpu_mirror.showPictureOf(nullptr);
                        if (player) player->shown();
                        delayed_main.presented = true;
                    }
                } else {
                    delayed_main.pending = false;
                    if (ours) {
                        if (player) player->shown();
                        viewer.presentedElsewhere(width, height, flip);
                    } else if (!skip_present) {
                        if (player) player->shown(on_gpu ? nullptr : &frame);
                        if (on_gpu) viewer.presentRenderer(width, height, flip); else viewer.present(frame, flip);
                    }
                    sixty_fps::main_flip = flip;sixty_fps::shown_main_flip = flip;
                    static const bool at_deadline_direct = std::getenv("BT2_PICTURE_AT_DEADLINE") != nullptr;
                    sixty_fps::direct = in_between && viewer_mode && viewer.gpuPresented() && pacer && !pacer->freeRun() && !delay_fights && !at_deadline_direct
                                        && !in_between->replay_only && !in_between->scan_replay;
                }
                if (stats) {
                    const auto t2 = Clock::now();
                    scanout_s += std::chrono::duration<double>(t1 - t0).count();present_s += std::chrono::duration<double>(t2 - t_shown).count();
                    // The slowest single flip of the window, and how many took more than 1.25 fields (20.9 ms):
                    // at 60 flips per second each of those is a visible dip.
                    const double this_flip = std::chrono::duration<double>(t2 - last_flip).count();last_flip = t2;
                    // BT2_FLIP_TIMES=<file> (with the stats): each flip's time, the game's wait for the GS threads
                    // in it and their work, in milliseconds.
                    static std::ofstream flip_times = [] {const char* p = std::getenv("BT2_FLIP_TIMES");return p ? std::ofstream(p) : std::ofstream();}();
                    static double last_wait = 0, last_work = 0;
                    if (flip_times.is_open()) flip_times << flip << ' ' << this_flip * 1000 << ' ' << (frame_profile.gs_wait - last_wait) * 1000 << ' ' << (frame_profile.renderer - last_work) * 1000 << '\n';
                    last_wait = frame_profile.gs_wait;last_work = frame_profile.renderer;
                    if (flip % 120 == 0) last_wait = last_work = 0;
                    slowest_s = std::max(slowest_s, this_flip);if (this_flip > 0.0209) ++late;
                    if (flip % 120 == 0) {
                        const double wall = std::chrono::duration<double>(t2 - window_start).count();
                        std::cerr << std::dec << "Viewer stats at flip " << flip << ": " << 120 / wall << " flips/s, " << (runtime.vblank_deliveries - window_fields) / wall
                            << " fields/s; per flip " << wall / 120 * 1000 << " ms (slowest " << slowest_s * 1000 << " ms, " << late << " over 20.9 ms), work " << (wall - ((pacer ? pacer->waited_seconds : 0) - waited_at_window)) / 120 * 1000 << " ms, of it scanout " << scanout_s / 120 * 1000 << " ms, show " << present_s / 120 * 1000
                            << " ms, VIF1 " << (frame_profile.vif1 - frame_profile.vu1) / 120 * 1000 << " ms, VU1 with its GS packets " << frame_profile.vu1 / 120 * 1000 << " ms, GS packets (all) " << frame_profile.gs / 120 * 1000 << " ms, the GS threads' work " << frame_profile.renderer / 120 * 1000 << " ms, waited for them " << frame_profile.gs_wait / 120 * 1000
                            << " ms, GPU flush " << frame_profile.flush / 120 * 1000 << " ms" << std::endl;
                        window_start = t2;scanout_s = present_s = slowest_s = 0;late = 0;waited_at_window = pacer ? pacer->waited_seconds : 0;(void)waited_before;window_fields = runtime.vblank_deliveries;frame_profile = {};frame_profile.enabled = true;
                    }
                }
                if (ahead && !low_lag_flip) pacer->wait(); // The field's deadline, before the game goes on (it reads its input after it).
                end_if_closed();
            };
        }
#else
        if (std::getenv("BT2_GPU_GS")) throw std::runtime_error("BT2_GPU_GS needs a probe built with -DBT2_GPU_GS=ON");
        // Without the GPU renderer the run is headless: nothing draws its pictures.
#endif
        if (const char* phase = std::getenv("BT2_PHASE_STOP")) runtime.phase_stop = static_cast<std::uint32_t>(std::stoul(phase, nullptr, 16));
        runtime.loadMemory(image);
        // BT2_VIF1_DUMP=<first flip>,<flips>:<folder>: every VIF1 transfer of those flips, one file per flip
        // (vif1-<flip>.bin: each transfer as its word count and its words), for the 60 fps plan's study of a
        // frame's commands (docs/plans/graphics/HIGH_FRAME_RATE_PLAN.md). The game's data: stays in work/.
        if (const char* dump = std::getenv("BT2_VIF1_DUMP")) {
            const std::string text = dump;const auto comma = text.find(','), colon = text.find(':', comma == std::string::npos ? 0 : comma);
            if (comma == std::string::npos || colon == std::string::npos) throw std::runtime_error("BT2_VIF1_DUMP is <first flip>,<flips>:<folder>");
            const unsigned first = static_cast<unsigned>(std::stoul(text.substr(0, comma))), count = static_cast<unsigned>(std::stoul(text.substr(comma + 1, colon - comma - 1)));
            const std::string folder = text.substr(colon + 1);
            runtime.on_vif1_transfer = [&runtime, first, count, folder](std::span<std::uint32_t> words) {
                const unsigned flip = runtime.gs_display_flips;
                if (flip < first || flip >= first + count) return;
                static unsigned open_flip = ~0u;static std::ofstream out;
                // state-<flip>.bin, what the lists start from (scene/scene_check.cpp): GS memory, the GS registers, VU1's data
                // and program memory, VIF1's registers.
                if (flip == first && open_flip == ~0u && probe_gs_memory) {
                    std::ofstream state(folder + "/state-" + std::to_string(flip) + ".bin", std::ios::binary);
                    const auto put = [&state](const void* data, std::size_t size) {state.write(static_cast<const char*>(data), std::streamsize(size));};
                    const auto memory = probe_gs_memory();put(memory.data(), memory.size() * 4);
                    put(runtime.gs_sink.state.regs.data(), sizeof runtime.gs_sink.state.regs);
                    put(runtime.vif1.vu.data.data(), runtime.vif1.vu.data.size());put(runtime.vif1.vu.program.data(), runtime.vif1.vu.program.size());
                    put(&runtime.vif1.r, sizeof runtime.vif1.r);
                }
                if (open_flip != flip) {out.close();out.open(folder + "/vif1-" + std::to_string(flip) + ".bin", std::ios::binary);open_flip = flip;}
                const auto size = static_cast<std::uint32_t>(words.size());
                out.write(reinterpret_cast<const char*>(&size), 4);out.write(reinterpret_cast<const char*>(words.data()), std::streamsize(words.size() * 4));
            };
        }
        // BT2_VIF1_REPLACE=<flip>:<file>: that flip's VIF1 transfers are replaced, one for one, by those of a
        // file in BT2_VIF1_DUMP's form (the same sizes): what VU1 and the GS receive changes, the game does not
        // (the 60 fps plan's in-between picture drawn offline).
        else if (const char* replace = std::getenv("BT2_VIF1_REPLACE")) {
            const std::string text = replace;const auto colon = text.find(':');
            if (colon == std::string::npos) throw std::runtime_error("BT2_VIF1_REPLACE is <flip>:<file>");
            const unsigned at_flip = static_cast<unsigned>(std::stoul(text.substr(0, colon)));
            std::ifstream in(text.substr(colon + 1), std::ios::binary);
            if (!in) throw std::runtime_error("BT2_VIF1_REPLACE: cannot read " + text.substr(colon + 1));
            static std::vector<std::vector<std::uint32_t>> replacements;
            for (std::uint32_t size; in.read(reinterpret_cast<char*>(&size), 4);) {
                replacements.emplace_back(size);
                in.read(reinterpret_cast<char*>(replacements.back().data()), std::streamsize(size) * 4);
            }
            runtime.on_vif1_transfer = [&runtime, at_flip](std::span<std::uint32_t> words) {
                static std::size_t next = 0;
                if (runtime.gs_display_flips != at_flip) return;
                if (next >= replacements.size() || replacements[next].size() != words.size())
                    throw std::runtime_error("BT2_VIF1_REPLACE: transfer " + std::to_string(next) + " does not match the file");
                std::size_t changed = 0;
                for (std::size_t i = 0; i < words.size(); ++i) changed += words[i] != replacements[next][i];
                std::copy(replacements[next].begin(), replacements[next].end(), words.begin());++next;
                std::cerr << "VIF1 replacement: transfer " << next << " of flip " << at_flip << ", " << changed << " words changed" << std::endl;
            };
            std::cerr << "VIF1 replacement at flip " << at_flip << ": " << replacements.size() << " transfers" << std::endl;
        }
        loadStartupEvidence(runtime,argv);
        constexpr std::uint32_t zero_start=startup_zero_start,zero_end=startup_zero_end;
        runtime.expectStartupZeroRegion(zero_start, zero_end);
        // Poison only the observed startup zero region so zero stores are observable.
        std::fill(runtime.memory().begin() + zero_start, runtime.memory().begin() + zero_end, std::uint8_t{0xA5});
        R5900Context context{};
        for (auto& reg : context.r) reg = {UINT64_MAX, UINT64_MAX};
        context.f.fill(1.0f);
        context.hi = context.lo = context.hi1 = context.lo1 = UINT64_MAX;
        context.fcr31 = context.sa = UINT32_MAX;
        context.f_acc = 1.0f;
        // A user thread runs with IE set (the kernel enters it so; the captured Status at the sound thread's
        // start is 0x70030C11); EI and DI change EIE.
        context.cop0_status = 1;
        registerStartupFunctions(runtime);
        registerKernelPayloads(runtime);
        // Game functions as host code (ee/native_functions.h); BT2_NO_NATIVE_FUNCTIONS keeps the generated ones.
        if (!std::getenv("BT2_NO_NATIVE_FUNCTIONS")) registerNativeFunctions(runtime);
        // BT2_SOFDEC_DIFF=<file>:<calls>: what each picture decode changes (sofdec_diff.cpp).
        if (const char* diff = std::getenv("BT2_SOFDEC_DIFF")) installSofdecDiff(runtime, diff);
        // The decompiled C in place of recompiled functions (native/game_block.h); BT2_GAME: where the block lies.
        auto replacements = installGameBlock(runtime, gameBlockFolder());
        for (const auto& replacement : nativeReplacements()) replacements.push_back(replacement);
        if (const char* check = std::getenv("BT2_NATIVE_CHECK")) installNativeCheck(runtime, check, replacements);
        // BT2_ONLINE_VIEW=1|2 (online battles): the local player, whose view alone is shown full screen: the C
        // makes both views so (PcSettings.onlineSide), the renderer leaves out the other one.
        if (const char* view = std::getenv("BT2_ONLINE_VIEW")) {
            const unsigned player = unsigned(std::atoi(view));
            if (player != 1 && player != 2) throw std::runtime_error("BT2_ONLINE_VIEW is 1 or 2");
            runtime.gs_sink.hidden_view = 3 - player;
        }
        // BT2_REPLAY_CALL (docs/plans/validation/PCSX2_COMPARISON_PLAN.md): one function on a state captured from PCSX2, then exit.
        if (const char* replay = std::getenv("BT2_REPLAY_CALL")) {replayCall(runtime, context, replay);std::exit(0);}
        // BT2_QUICK_TITLE=1 (the in-game menu's "Return to the title screen"): the startup (logos, films) runs in fast
        // forward until the title begins or a button is pressed. 0x24BE80 runs once, as the title starts (traced
        // 2026-11-03: flip 1,498 of a boot with a card, called from the overlay at 0x3BC458).
        if (pacer && std::getenv("BT2_QUICK_TITLE") && std::string_view(std::getenv("BT2_QUICK_TITLE")) == "1") {
            static PS2Runtime::RecompiledFunction title_start = nullptr;
            pacer->free_run = quick_title = true;
            title_start = runtime.replaceFunction(0x24BE80, [](std::uint8_t* rdram, R5900Context* ctx, PS2Runtime* base) {
                if (quick_title) {quick_title = pacer->free_run = false;}
                title_start(rdram, ctx, base);
            });
        }
        // The flight recorder's list of sounds: the effects and the files played as streams (ADXT_StartAfs: part, file).
        // BT2_STREAMS_AT_ONCE=1 (on in a paced run, 0: off): a stream begins at once (EeRuntime::startStreams).
        const char* at_once = std::getenv("BT2_STREAMS_AT_ONCE");
        runtime.streams_at_once = !std::getenv("BT2_NET") && (at_once ? std::string_view(at_once) == "1" : bool(pacer));
        static struct Streams {
            const EeRuntime* of = nullptr;
            ~Streams() {if (of && of->streams_started + of->streams_late) std::cerr << std::dec << "Streams begun at once: " << of->streams_started << " (" << of->stream_steps << " steps), " << of->streams_late << " not." << std::endl;}
        } streams;
        if (runtime.streams_at_once) streams.of = &runtime;
        if (pacer || runtime.streams_at_once) {
            if (!runtime.on_sound_evidence) runtime.on_sound_evidence = [&runtime](std::string_view kind, std::uint32_t number, std::span<const std::uint8_t> data) {
                if (kind != "sounds" || number != 0x40) return;
                for (unsigned k = 1; k <= data[0] && k <= 15; ++k) {
                    std::int16_t cents;std::memcpy(&cents, data.data() + 0x80 + k * 2, 2);
                    flight_recorder.asked({runtime.vblank_deliveries, false, data[k], data[0x20 + k], data[0x40 + k], data[0x60 + k], cents});
                }
            };
            static PS2Runtime::RecompiledFunction stream_start = nullptr;
            static auto& counted = runtime;
            stream_start = runtime.replaceFunction(0x2F7040, [](std::uint8_t* rdram, R5900Context* ctx, PS2Runtime* base) {
                constexpr unsigned part1_first = 0x33B2; // FILE_PART1_FIRST: the game's own numbers run on from part 0 to part 1.
                ++counted.streams_asked;
                flight_recorder.asked({counted.vblank_deliveries, true, 0, unsigned(ctx->r[6].low) + (ctx->r[5].low ? part1_first : 0u)});
                stream_start(rdram, ctx, base);
            });
        }
        live_settings::toGame(runtime.memory()); // What the game's own C reads (decomp/include/pc_settings.h).
        // BT2_START_BATTLE / BT2_START_SCREEN / BT2_START_EPISODE: a CPU-against-CPU battle, a screen or a
        // story episode without input, for tool runs (game_starter.h).
        {
            const char* battle = std::getenv("BT2_START_BATTLE");
            const char* screen = std::getenv("BT2_START_SCREEN");
            if ((battle || (screen && !std::getenv("BT2_NET"))) && std::getenv("BT2_PLAYER_SETTINGS") && !std::getenv("BT2_SETTINGS_TEST")) throw std::runtime_error("BT2_START_BATTLE and BT2_START_SCREEN are for tool runs, not a player's session");
            if ((std::getenv("BT2_PAD2_SCRIPT") || std::getenv("BT2_PAD2_LIVE")) && std::getenv("BT2_PLAYER_SETTINGS")) throw std::runtime_error("BT2_PAD2_SCRIPT and BT2_PAD2_LIVE are for tool runs, not a player's session");
            const char* episode = std::getenv("BT2_START_EPISODE");
            if ((battle != nullptr) + (screen != nullptr) + (episode != nullptr) > 1) throw std::runtime_error("BT2_START_BATTLE, BT2_START_SCREEN and BT2_START_EPISODE exclude each other");
            if (episode && std::getenv("BT2_PLAYER_SETTINGS")) throw std::runtime_error("BT2_START_EPISODE is for tool runs, not a player's session");
            if (battle) {
                auto start = parseBattleStart(battle);
                // BT2_START_BATTLE_PLAYER=1: side 0 is played with the controller in port 1 (to play into a situation and record it);
                // 2: side 1 too, with the controller in port 2 (BT2_PAD2_SCRIPT, BT2_PAD2_LIVE).
                if (const char* players = std::getenv("BT2_START_BATTLE_PLAYER")) {
                    start.players = static_cast<std::uint32_t>(std::stoul(players));
                    if (start.players > 2) throw std::runtime_error("BT2_START_BATTLE_PLAYER is 1 or 2");
                }
                if (const char* level = std::getenv("BT2_START_BATTLE_CPU_LEVEL")) start.cpu_level = static_cast<std::uint32_t>(std::stoul(level));
                if (const char* team = std::getenv("BT2_START_BATTLE_TEAM")) { // More fighters for both sides, to change between.
                    std::istringstream names(team);
                    for (std::string name; std::getline(names, name, ',');) start.reserves.push_back(static_cast<std::uint32_t>(std::stoul(name)));
                    if (start.reserves.size() > 4 || std::ranges::any_of(start.reserves, [](std::uint32_t c) { return c >= 130; })) throw std::runtime_error("BT2_START_BATTLE_TEAM is up to four characters below 130");
                }
                if (const char* rule = std::getenv("BT2_START_BATTLE_TIME")) start.time_rule = static_cast<std::uint32_t>(std::stoul(rule));
                start.struggle_cpu = std::getenv("BT2_START_BATTLE_STRUGGLE_CPU") && std::string_view(std::getenv("BT2_START_BATTLE_STRUGGLE_CPU")) == "1";
                installBattleStarter(runtime, start);
            }
            if (screen) installScreenStarter(runtime, parseScreenStart(screen), std::getenv("BT2_START_SCREEN_PLAYERS") && std::string_view(std::getenv("BT2_START_SCREEN_PLAYERS")) == "1");
            if (episode) installEpisodeStarter(runtime, parseEpisodeStart(episode));
        }
        // BT2_FIXED_CLOCK=1 (tool runs, tools/check/sweep.py): the C library's clock() (0x339410), which the game only asks for
        // seeds of its random numbers, always gives 1. The time comes from counted calls, so the C and the recompiled code
        // would get other seeds and play other fights.
        if (const char* fixed = std::getenv("BT2_FIXED_CLOCK"); fixed && std::string_view(fixed) == "1") {
            if (std::getenv("BT2_PLAYER_SETTINGS")) throw std::runtime_error("BT2_FIXED_CLOCK is for tool runs, not a player's session");
            runtime.replaceFunction(0x339410u, [](std::uint8_t*, R5900Context* ctx, PS2Runtime*) {
                ctx->r[2].low = 1;
                ctx->pc = static_cast<std::uint32_t>(ctx->r[31].low);
            });
        }
        // BT2_QUICK_START=1 (the setting "Quick start"): to the main menu with the card's save loaded, the logos, films and
        // title passed by the game's own skips, unseen and in fast forward (probe/quick_start.h). Not with the starters,
        // an online session or the return to the title (BT2_QUICK_TITLE: the player asked for the title).
        if (const char* quick = std::getenv("BT2_QUICK_START"); quick && std::string_view(quick) == "1" && !std::getenv("BT2_QUICK_TITLE")) {
            for (const char* name : {"BT2_START_BATTLE", "BT2_START_SCREEN", "BT2_START_EPISODE", "BT2_NET", "BT2_REPLAY_CALL"})
                if (std::getenv(name)) throw std::runtime_error(std::string("BT2_QUICK_START cannot be used with ") + name);
            static struct QuickStartEnd {bool on = false;~QuickStartEnd() {if (on && quick_start::running()) std::cerr << quick_start::summary() << std::endl;}} quick_start_end;
            quick_start_end.on = true;
            quick_start::install(runtime, {[](bool on) {if (pacer) pacer->starting_run = on;}, [viewer_mode](bool on) {if (viewer_mode) viewer.setCovered(on);}});
        }
        // BT2_FIGHT_UNCAPPED (tool runs; the 60 fps study, docs/plans/graphics/HIGH_FRAME_RATE_PLAN.md): the fight's
        // frame wait (0x28C790: until Timer 1 has counted 400 lines, which makes a fight frame two fields) finds the
        // count reached and returns at once, so the fight steps once per field. Shows whether the engine steps by
        // a fixed amount (the fight then runs at double speed) or by the time passed.
        // BT2_FIGHT_UNCAPPED=<flip>: from that flip on (0: from the start).
        // The 60 fps pictures count the same wait: a frame that waited is a fight frame.
        const char* uncapped = std::getenv("BT2_FIGHT_UNCAPPED");
        // Paced runs count it too: the drop log tells fight fields from others (the wait itself is unchanged).
        if (rerun_check::on()) {
            if (pacer || std::getenv("BT2_RUN_AHEAD_MEASURE")) throw std::runtime_error("BT2_RERUN_CHECK is for headless tool runs, without BT2_RUN_AHEAD_MEASURE");
            rerun_check::install(runtime); // probe/rerun_check.h
        }
        if (uncapped || sixty_fps::counting || pacer || run_ahead_measure::on() || rerun_check::on() || run_ahead::requested()) {
            if (uncapped && std::getenv("BT2_PLAYER_SETTINGS")) throw std::runtime_error("BT2_FIGHT_UNCAPPED is for tool runs, not a player's session");
            static PS2Runtime::RecompiledFunction original_wait = nullptr;
            static unsigned from_flip = UINT32_MAX;if (uncapped) from_flip = static_cast<unsigned>(std::stoul(uncapped));
            original_wait = runtime.replaceFunction(0x28C790, [](std::uint8_t* rdram, R5900Context* context, PS2Runtime* base) {
                auto* ee = static_cast<EeRuntime*>(base);
                // The waits of the fight's frame functions (EeRuntime::fight_step) and of the story's scenes, its map first
                // (EeRuntime::scene_step): both get pictures in between. Other screens that wait the same way do not.
                if (ee->scene_step && !ee->fight_step) {++sixty_fps::fight_waits;++sixty_fps::story_waits;}
                // On the map the player steers: its small map is open then (gStory.windows.isMapOpen).
                sixty_fps::watching = ee->scene_step && !ee->fight_step && !rdram[0x3B2A0F];
                // Online the fights' steps are taken at their flips, as the scenes' are, not by the run-ahead: that reads the
                // controllers at another moment, and in lockstep both games must read them at the same one.
                static const bool online = std::getenv("BT2_NET") != nullptr;
                if (ee->fight_step && online) ++sixty_fps::story_waits;
                if (ee->fight_step) {++sixty_fps::fight_waits;sixty_fps::last_fight_field = ee->vblank_deliveries;}
                if (ee->fight_step && rerun_check::on()) rerun_check::fightWait(*ee, *context);
                else if (ee->fight_step && run_ahead::requested()) run_ahead::fightWait(*ee); // probe/run_ahead.h
                else if (ee->fight_step && run_ahead_measure::on()) run_ahead_measure::fightWait(*ee); // probe/run_ahead_measure.h
                if (ee->gs_display_flips >= from_flip) ee->timer1.writeCount(0x190);
                original_wait(rdram, context, base);
            });
        }
        // The fight's frame functions mark EeRuntime::fight_step while they run (fight frames for 60 fps and the drop
        // log).
        {
            static PS2Runtime::RecompiledFunction original_steps[2] = {};
            struct InStep {
                EeRuntime& ee;
                explicit InStep(PS2Runtime* base) : ee(*static_cast<EeRuntime*>(base)) {++ee.fight_step;}
                ~InStep() {--ee.fight_step;}
            };
            original_steps[0] = runtime.replaceFunction(0x102F30, [](std::uint8_t* rdram, R5900Context* context, PS2Runtime* base) {
                InStep in(base);original_steps[0](rdram, context, base);
            });
            original_steps[1] = runtime.replaceFunction(0x102E80, [](std::uint8_t* rdram, R5900Context* context, PS2Runtime* base) {
                InStep in(base);original_steps[1](rdram, context, base);
            });
            // The story's map and scenes (Story_RunScene). BT2_SIXTY_FPS_STORY=0: 30 pictures a second there, as the original.
            static PS2Runtime::RecompiledFunction original_scene = nullptr;
            const char* story = std::getenv("BT2_SIXTY_FPS_STORY");
            if (!(story && std::string_view(story) == "0"))
                original_scene = runtime.replaceFunction(0x2ABF30, [](std::uint8_t* rdram, R5900Context* context, PS2Runtime* base) {
                    auto& ee = *static_cast<EeRuntime*>(base);
                    struct In {EeRuntime& ee;explicit In(EeRuntime& e) : ee(e) {++ee.scene_step;} ~In() {--ee.scene_step;}} in(ee);
                    original_scene(rdram, context, base);
                });
        }
        // The interpreter bridge for code no generated function holds (ee_interpreter.cpp). BT2_EE_INTERPRET:
        // "off" stops at such code as before; "all" runs every generated function interpreted as well
        // (a diagnostic comparison with the compiled run through BT2_STATE_HASH).
        {
            const char* interpret = std::getenv("BT2_EE_INTERPRET");
            const std::string mode = interpret ? interpret : "";
            if (!mode.empty() && mode != "off" && mode != "all") throw std::runtime_error("BT2_EE_INTERPRET must be off or all");
            if (mode != "off") runtime.setInterpreterHandlers({ee_interpreter_handler_parts, ee_interpreter_handler_part_count});
            runtime.interpret_all = mode == "all";
        }
        bool stopped = false,execution_budget_exhausted=false;
        std::uint32_t stop_address = 0;
        std::size_t stop_size = 0;
        std::uint32_t stop_selector = 0, stop_handler = 0;
        std::uint32_t stop_target = 0, stop_source = 0, stop_resume = 0;
        try { runtime.callFunction(0x00100008, context); }
        catch (const UnsupportedGuestBranch& stop) {
            if(runtime.ee_sound_probe_attempted) context=runtime.ee_sound_probe_frontier;
            std::cerr << "Branch target/source/resume: " << std::hex << stop.target << "/" << stop.source_pc << "/" << stop.resume_pc << "\n";
            stop_target = stop.target; stop_source = stop.source_pc; stop_resume = stop.resume_pc; stopped = true;
        }
        catch (const UnsupportedGuestMemory& stop) {
            if(runtime.ee_sound_probe_attempted) context=runtime.ee_sound_probe_frontier;
            std::cerr << "Memory address/pc: " << std::hex << stop.address << "/" << context.pc << "\n";
            std::cerr << "Memory sp-offset/ra/main/cri/graph/display: " << std::hex << (runtime.initial_sp-context.r[29].low) << "/" << context.r[31].low << "/" << runtime.main_priority_admissions << "/" << std::dec << runtime.cri_rpc_calls << "/" << runtime.graph_startup_phase << "/" << runtime.display_reset_phase << " stat/polled/mask " << std::hex << runtime.display_intc_stat << "/" << runtime.polled_vblanks << "/" << runtime.intc_mask << "\n";
            // Frame phase (after the first display flip, main thread): a refused access to a hardware
            // register (EE registers or GS privileged registers) is the checked boundary of the next
            // subsystem, named by its address. Refused accesses elsewhere (RAM) remain failures.
            const bool hardware_register=(stop.address>=0x10000000 && stop.address<0x10010000) || (stop.address>=0x12000000 && stop.address<0x12002000);
            const bool frame_register_boundary=runtime.gs_display_flips>=1 && runtime.current_thread_id==1 && (stop.size==4 || stop.size==8 || runtime.frame_budget_reached)
                && hardware_register;
            if(!frame_register_boundary) throw; // Explicit subsystem boundaries only; no unsupported request succeeds.
            stop_address = stop.address;
            stop_size = stop.size;
            stopped = true;
        }
        catch (const UnsupportedSyscall& stop) {
            if(runtime.ee_sound_probe_attempted) context=runtime.ee_sound_probe_frontier;
            std::cerr << "Syscall selector/handler/pc: " << std::hex << stop.selector << "/" << stop.handler << "/" << context.pc << "\n";
            stop_selector = stop.selector;
            stop_handler = stop.handler;
            stopped = true;
        }
        catch (const std::runtime_error& error) {
            if(!std::string_view(error.what()).starts_with("Bootstrap execution budget exceeded;"))throw;
            std::cerr << error.what() << "\n";execution_budget_exhausted=true;stopped=true;
        }
        const ProbeStop stop{stopped,execution_budget_exhausted,stop_address,stop_size,stop_selector,stop_handler,stop_target,stop_source,stop_resume};
        checkRuntimeBoundary(runtime,context,stop);
        writeRuntimeBoundaryReport(runtime,context,stop,argv);
        writeEvidenceDumps(runtime,argv);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Entry probe failed: " << error.what() << '\n';
        return 1;
    }
}
