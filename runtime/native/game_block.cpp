#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include "native/game_block.h"
#include "native/low_memory.h"
#include "ee/ee_runtime.h"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

namespace {
constexpr std::uint32_t block_base = 0x04000000;

struct NativeFrame { // Its layout is known to bridge.asm.
    std::uint64_t host_rsp;
    std::uint64_t ints[6];
    float floats[8];
    std::uint32_t function, guest_sp;
    std::uint64_t result;
    float result_float;
    std::uint32_t host_csr;
    void (*callout)(NativeFrame*, struct Callout*);
    std::uint8_t* rdram;
    R5900Context* context;
    EeRuntime* runtime;
    std::uint32_t address; // The function's PS2 address.
    std::uint8_t* vu0_memory;     // For the translated PS2 assembly (game/ps2_asm.py), like the context's offsets below.
    std::uint32_t* vu0_random;
    std::uint16_t* vu0_status;
    std::uint8_t condition[8];
    std::uint32_t calls; // From C to C since the runtime was last told (the slots count them).
};
static_assert(offsetof(NativeFrame, context) == 128 && offsetof(NativeFrame, vu0_memory) == 152 && offsetof(NativeFrame, vu0_random) == 160
    && offsetof(NativeFrame, vu0_status) == 168 && offsetof(NativeFrame, condition) == 176 && offsetof(NativeFrame, calls) == 184);
static_assert(offsetof(R5900Context, r) == 0 && offsetof(R5900Context, f) == 584 && offsetof(R5900Context, vu0_vf) == 720
    && offsetof(R5900Context, vu0_acc) == 1232 && offsetof(R5900Context, vu0_q) == 1248 && offsetof(R5900Context, vi) == 1280
    && offsetof(R5900Context, vu0_clip_flags) == 1312);
static_assert(offsetof(NativeFrame, function) == 88 && offsetof(NativeFrame, result) == 96 && offsetof(NativeFrame, callout) == 112);

struct Callout { // Likewise.
    std::uint64_t ints[6];
    float floats[8];
    std::uint64_t guest_rsp, target, result;
    float result_float;
};
static_assert(offsetof(Callout, guest_rsp) == 0x50 && offsetof(Callout, result) == 0x60);

struct Function {
    std::uint32_t code = 0; // In the block; 0: only its signature is known.
    std::uint32_t slot = 0, start = 0; // Calls in the C jump through the slot; the C's own first byte.
    bool whole = false; // It takes or returns a structure, which the C can only pass to C: its slot stays.
    std::string kinds;      // The return value's kind, then the arguments' (game/build.py, kind()).
};
std::unordered_map<std::uint32_t, Function> functions;
EeRuntime* installed_in = nullptr;
std::vector<std::pair<std::uint32_t, std::uint32_t>> starts; // Where each function's C begins, and its PS2 address; sorted.

// The runtime gives some functions time when they ask for a file, told by the place of the call (ps2_runtime_dispatch.cpp).
struct Poll {std::uint32_t caller, target, source;};
constexpr Poll polls[] = {{0x100708, 0x2EF218, 0x1007F0}, {0x100CB8, 0x2EF218, 0x100D20}, {0x100D58, 0x2EC990, 0x100E38}};

std::uint32_t callerOf(std::uint32_t block_address, std::uint32_t otherwise) {
    const auto after = std::upper_bound(starts.begin(), starts.end(), std::pair{block_address, ~0u});
    return after == starts.begin() ? otherwise : std::prev(after)->second;
}

// A value as the PS2's registers carry it.
std::uint64_t extended(std::uint64_t value, char kind) {
    switch (kind) {
        case 'b': return std::uint8_t(value);
        case 'B': return std::uint64_t(std::int64_t(std::int8_t(value)));
        case 'h': return std::uint16_t(value);
        case 'H': return std::uint64_t(std::int64_t(std::int16_t(value)));
        case 'l': return value;
        default: return std::uint64_t(std::int64_t(std::int32_t(value)));
    }
}

extern "C" void native_enter(NativeFrame*);
extern "C" void native_callout();
extern "C" void native_return();

// The PS2 passes the first eight integers in a0 to t3 and the first eight floats in f12 to f19, the rest in 8-byte
// slots from sp up; System V passes six and eight, the rest in 8-byte slots above the return address.
void callOut(NativeFrame* frame, Callout* call) {
    auto& context = *frame->context;
    auto& runtime = *frame->runtime;
    const auto target = std::uint32_t(call->target);
    const auto known = functions.find(target);
    static const std::string any = "iiiiiiiii";
    const std::string& kinds = known == functions.end() ? any : known->second.kinds;
    const auto* const stack = reinterpret_cast<const std::uint64_t*>(call->guest_rsp + 8);
    const std::uint64_t saved_sp = context.r[29].low, saved_ra = context.r[31].low;
    std::uint32_t sp = (std::uint32_t(call->guest_rsp) - 128) & ~15u;
    unsigned ints = 0, floats = 0, from = 0, to = 0;
    for (std::size_t i = 1; i < kinds.size(); ++i) {
        std::uint64_t value;
        if (kinds[i] == 'f') {
            float number;
            if (floats < 8) number = call->floats[floats];
            else std::memcpy(&number, &stack[from++], 4);
            if (floats++ < 8) {context.f[11 + floats] = number;continue;}
            value = 0;std::memcpy(&value, &number, 4);
        } else {
            value = extended(ints < 6 ? call->ints[ints] : stack[from++], kinds[i]);
            if (ints++ < 8) {context.r[3 + ints].low = value;continue;}
        }
        std::memcpy(frame->rdram + sp + 8 * to++, &value, 8);
    }
    std::uint32_t return_address;
    std::memcpy(&return_address, reinterpret_cast<const void*>(call->guest_rsp), 4);
    std::uint32_t source = callerOf(return_address, frame->address);
    for (const auto& poll : polls) if (poll.caller == source && poll.target == target) source = poll.source;
    const std::uint32_t resume = source + 4;
    runtime.countMainCalls(std::exchange(frame->calls, 0));
    context.r[29].low = sp;
    context.r[31].low = resume;
    runtime.dispatchGuestBranch(frame->rdram, &context, target, source, resume, PS2Runtime::GuestBranchKind::DirectCall, "C");
    context.r[29].low = saved_sp;
    context.r[31].low = saved_ra;
    call->result = context.r[2].low;
    call->result_float = context.f[0];
}

void turnSlot(const Function& function, std::uint32_t address, bool to_c) {
    auto* const slot = reinterpret_cast<std::uint8_t*>(std::uintptr_t(function.slot));
    DWORD before, unused;
    if (!VirtualProtect(slot, 16, PAGE_EXECUTE_READWRITE, &before)) throw std::runtime_error("A slot of the C cannot be changed");
    if (to_c) {
        const std::uint8_t in[] = {0x41, 0xFF, 0x87, 184, 0, 0, 0, 0xE9}; // inc dword [r15 + calls]; jmp start
        const std::uint32_t distance = function.start - (function.slot + sizeof in + 4);
        std::memcpy(slot, in, sizeof in);
        std::memcpy(slot + sizeof in, &distance, 4);
    } else {
        const std::uint8_t out[] = {0x41, 0xBB, 0, 0, 0, 0, 0xFF, 0x24, 0x25, 0, 0, 0, 4}; // mov r11d, address; jmp [block_base]
        std::memcpy(slot, out, sizeof out);
        std::memcpy(slot + 2, &address, 4);
    }
    VirtualProtect(slot, 16, before, &unused);
    FlushInstructionCache(GetCurrentProcess(), slot, 16);
}

// Stands for every installed function: the pc tells which.
void enter(std::uint8_t* rdram, R5900Context* context, PS2Runtime* base) {
    const std::uint32_t address = context->pc;
    const Function& function = functions.at(address);
    NativeFrame frame{};
    frame.function = function.code;
    frame.callout = callOut;
    frame.rdram = rdram;
    frame.context = context;
    frame.runtime = static_cast<EeRuntime*>(base);
    frame.address = address;
    frame.vu0_memory = frame.runtime->vu0_memory_.data();
    frame.vu0_random = &frame.runtime->vu0_random_;
    frame.vu0_status = &frame.runtime->vu0_status_flags_;
    const auto sp = std::uint32_t(context->r[29].low);
    std::uint64_t stack[16];
    unsigned ints = 0, floats = 0, from = 0, to = 0;
    const auto next = [&] {std::uint64_t value;std::memcpy(&value, rdram + ((sp + 8 * from++) & (EeRuntime::ram_size - 1)), 8);return value;};
    for (std::size_t i = 1; i < function.kinds.size(); ++i) {
        std::uint64_t value = 0;
        if (function.kinds[i] == 'f') {
            float number;
            if (floats < 8) {number = context->f[12 + floats];frame.floats[floats++] = number;continue;}
            value = next();++floats;
        } else {
            value = ints < 8 ? context->r[4 + ints].low : next();
            if (ints++ < 6) {frame.ints[ints - 1] = value;continue;}
        }
        if (to == std::size(stack)) throw std::runtime_error("Too many arguments for the C");
        stack[to++] = value;
    }
    frame.guest_sp = (sp - 8 * to) & ~15u;
    if (frame.guest_sp < 0x10000 || frame.guest_sp >= EeRuntime::ram_size) throw std::runtime_error("The C has no stack in main RAM");
    std::memcpy(rdram + frame.guest_sp, stack, 8 * to);
    native_enter(&frame);
    frame.runtime->countMainCalls(frame.calls);
    const char result = function.kinds[0];
    if (result == 'f') context->f[0] = frame.result_float;
    else if (result != 'v') context->r[2].low = extended(frame.result, result);
    context->pc = std::uint32_t(context->r[31].low);
}
}

std::vector<NativeReplacement> installGameBlock(EeRuntime& runtime, const std::filesystem::path& folder) {
    if (installed_in) throw std::runtime_error("The game's C is installed once");
    std::ifstream list(folder / "game.txt"), code(folder / "game.bin", std::ios::binary | std::ios::ate);
    if (!list || !code) {
        std::cerr << "No C in " << folder.string() << " (python game/build.py makes it): everything runs recompiled" << std::endl;
        return {};
    }
    if (!low_memory::mapped()) throw std::runtime_error("The game's memory is not at the PS2's addresses, so the C cannot run");
    const auto size = std::size_t(code.tellg());
    auto* const block = static_cast<std::uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(std::uintptr_t(block_base)), size,
                                                                MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!block) throw std::runtime_error("The C's address is taken");
    code.seekg(0);
    code.read(reinterpret_cast<char*>(block), std::streamsize(size));
    const auto entry = reinterpret_cast<std::uint64_t>(&native_callout);
    std::memcpy(block, &entry, 8);
    const auto back = reinterpret_cast<std::uint64_t>(&native_return);
    std::memcpy(block + 8, &back, 8);

    std::set<std::string> off;
    if (const char* names = std::getenv("BT2_GAME_OFF")) {
        std::string all = names;
        if (all.starts_with('@')) { // A file with one name per line.
            std::ifstream file(all.substr(1));
            all.assign(std::istreambuf_iterator<char>(file), {});
            std::replace(all.begin(), all.end(), '\n', ',');
        }
        std::istringstream in(all);
        for (std::string name; std::getline(in, name, ',');) off.insert(name);
    }
    std::vector<NativeReplacement> replacements;
    std::uint32_t data = 0;
    std::string line;
    while (std::getline(list, line)) {
        std::istringstream in(line);
        std::string what, kinds, name;
        std::uint32_t address = 0, at = 0;
        in >> what >> std::hex >> address;
        if (what == "data") {data = address;continue;}
        in >> at >> kinds >> name;
        auto& function = functions[address];
        if (function.code) continue;
        function = {at, 0, 0, false, kinds};
        if (what != "function") continue;
        in >> function.slot >> function.start;
        starts.emplace_back(function.start, address);
        std::string file, passes;
        in >> file >> passes;
        function.whole = !passes.empty();
        if (off.contains("all") || (off.contains(name) && !function.whole)) {turnSlot(function, address, false);continue;}
        if (!runtime.hasFunction(address)) {runtime.registerFunction(address, enter);continue;} // Nothing recompiled calls it.
        const auto generated = runtime.replaceFunction(address, enter);
        // Registers the calling convention leaves undefined after a call: at, v1, a0 to t7, t8, t9 (v0 without a result).
        std::uint32_t dead = 0x0300FFFAu;
        if (kinds[0] == 'v' || kinds[0] == 'f') dead |= 1u << 2;
        replacements.push_back({address, enter, generated, dead, 1u << 2, true, kinds[0] == 'f', name, kinds});
    }
    // The C's own constants, over PS2 code that nothing runs any more (game/build.py).
    std::ifstream constants(folder / "data.bin", std::ios::binary | std::ios::ate);
    const auto length = constants ? std::size_t(constants.tellg()) : 0;
    if (!data || !length || data + length > EeRuntime::ram_size) throw std::runtime_error("The C's constants are missing");
    constants.seekg(0);
    constants.read(reinterpret_cast<char*>(runtime.memory().data() + data), std::streamsize(length));
    std::sort(starts.begin(), starts.end());
    runtime.on_replaced = [](std::uint32_t address, EeRuntime::RecompiledFunction by) {
        if (const auto found = functions.find(address); found != functions.end() && found->second.slot && !found->second.whole)
            turnSlot(found->second, address, by == enter);
    };
    DWORD before;
    if (!VirtualProtect(block, size, PAGE_EXECUTE_READ, &before)) throw std::runtime_error("The C cannot be made executable");
    installed_in = &runtime;
    std::cerr << "The game's C: " << replacements.size() << " functions" << std::endl;
    return replacements;
}
