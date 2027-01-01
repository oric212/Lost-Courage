#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#else
#include <csignal>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#endif
#include "native/game_block.h"
#include "native/low_memory.h"
#include "host/program_path.h"
#include "ee/ee_runtime.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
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
enum : std::uint32_t {hw_read32 = 0x02000000, hw_write32 = 0x02000004, hw_read64 = 0x02000008, hw_write64 = 0x0200000C, wait_step = 0x02000010}; // game/build.py, HARDWARE.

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
std::size_t block_size = 0;
std::unordered_map<std::uint32_t, std::string> names; // By PS2 address.
std::vector<std::pair<std::uint32_t, std::uint32_t>> starts; // Where each function's C begins, and its PS2 address; sorted.

// The runtime gives some functions time when they ask for a file, told by the place of the call (ps2_runtime_dispatch.cpp).
struct Poll {std::uint32_t caller, target, source;};
constexpr Poll polls[] = {{0x100708, 0x2EF218, 0x1007F0}, {0x100CB8, 0x2EF218, 0x100D20}, {0x100D58, 0x2EC990, 0x100E38}};

std::uint32_t callerOf(std::uint32_t block_address, std::uint32_t otherwise) {
    const auto after = std::upper_bound(starts.begin(), starts.end(), std::pair{block_address, ~0u});
    return after == starts.begin() ? otherwise : std::prev(after)->second;
}

// The PS2 can read and write below 64 KB, and the game does so when it follows an empty pointer; the PC cannot. Such an
// instruction of the C runs once with its base register moved to the uncached alias, where all of main RAM is.
constexpr std::uint32_t alias = 0x20000000;
constexpr std::uint64_t trap_flag = 0x100; // The processor stops again after one instruction.
struct Step {bool on = false;unsigned number = 0;std::uint64_t before = 0;bool repeats = false;};
thread_local Step step;

// The processor where the C stopped: its registers in the order of their numbers (rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8 to r15).
struct Stopped {std::array<std::uint64_t*, 16> registers;std::uint64_t rip;};

void tell(const char* what, std::uint64_t rip, std::uint64_t address) {
    const auto function = callerOf(std::uint32_t(rip), 0);
    const auto name = names.find(function);
    char text[256];
    const int length = std::snprintf(text, sizeof text, "The C %s address 0x%llx in %s (0x%x, block 0x%llx)\n", what, static_cast<unsigned long long>(address),
                                     name == names.end() ? "?" : name->second.c_str(), function, static_cast<unsigned long long>(rip));
#ifdef _WIN32
    DWORD written;
    WriteFile(GetStdHandle(STD_ERROR_HANDLE), text, DWORD(length), &written, nullptr);
#else
    if (write(STDERR_FILENO, text, std::size_t(length)) < 0) return;
#endif
}

// After the one instruction: the base register as it was. False: the stop is not ours.
bool stepped(const Stopped& at) {
    if (!step.on) return false;
    auto& base = *at.registers[step.number];
    if (step.repeats) base -= alias;
    else if (base == step.before + alias) base = step.before; // Otherwise the instruction loaded it.
    step.on = false;
    return true;
}

// An address that cannot be reached: true when the instruction is to run again, for one step.
bool redirected(const Stopped& at, std::uint64_t address, bool writes) {
    if (at.rip < block_base || at.rip >= block_base + block_size) return false;
    int number = -1;
    bool repeats = false;
    if (address < 0x10000 && !step.on) {
        const auto* code = reinterpret_cast<const std::uint8_t*>(at.rip);
        while (*code == 0x66 || *code == 0x67 || *code == 0xF2 || *code == 0xF3) ++code;
        const unsigned rex = (*code & 0xF0) == 0x40 ? *code++ : 0;
        if (*code == 0xA4 || *code == 0xA5 || *code == 0xAA || *code == 0xAB) { // movs, stos
            number = std::uint32_t(*at.registers[7]) == address ? 7 : 6;
            repeats = true;
        } else {
            if (*code == 0x0F) {++code;if (*code == 0x38 || *code == 0x3A) ++code;}
            const unsigned modrm = *++code, mode = modrm >> 6, rm = modrm & 7;
            if (mode != 3 && rm != 4 && !(mode == 0 && rm == 5)) number = int(rm | (rex & 1) << 3);
            else if (mode != 3 && rm == 4) {
                const unsigned sib = code[1];
                if ((sib & 7) != 5 || mode != 0) number = int((sib & 7) | (rex & 1) << 3);
            }
            if (number == 4) number = -1; // The stack's own.
        }
    }
    if (number < 0) {
        tell(writes ? "stopped, writing to" : "stopped, reading", at.rip, address);
        return false;
    }
    static std::set<std::uint64_t> told;
    if (told.insert(at.rip).second) tell(writes ? "wrote to the PS2's" : "read the PS2's", at.rip, address);
    auto& base = *at.registers[unsigned(number)];
    step = {true, unsigned(number), base, repeats};
    base += alias;
    return true;
}

#ifdef _WIN32
// The exceptions arrive on the game's stack, which Windows' normal handling does not accept: hence the vectored handler.
LONG CALLBACK onFault(EXCEPTION_POINTERS* info) {
    const auto& record = *info->ExceptionRecord;
    auto& context = *info->ContextRecord;
    Stopped at{{}, context.Rip};
    for (unsigned n = 0; n < 16; ++n) at.registers[n] = &(&context.Rax)[n];
    if (record.ExceptionCode == EXCEPTION_SINGLE_STEP && stepped(at)) {
        context.EFlags &= ~DWORD(trap_flag);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (record.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || !redirected(at, record.ExceptionInformation[1], record.ExceptionInformation[0] != 0))
        return EXCEPTION_CONTINUE_SEARCH;
    context.EFlags |= DWORD(trap_flag);
    return EXCEPTION_CONTINUE_EXECUTION;
}
void catchFaults() {AddVectoredExceptionHandler(1, onFault);}

void* reserveBlock(std::size_t size) {
    return VirtualAlloc(reinterpret_cast<void*>(std::uintptr_t(block_base)), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}
void makeExecutable(void* block, std::size_t size) {
    DWORD before;
    if (!VirtualProtect(block, size, PAGE_EXECUTE_READ, &before)) throw std::runtime_error("The C cannot be made executable");
}
// Writable while it lives.
struct OpenSlot {
    void* slot;DWORD before;
    explicit OpenSlot(void* at) : slot(at) {
        if (!VirtualProtect(slot, 16, PAGE_EXECUTE_READWRITE, &before)) throw std::runtime_error("A slot of the C cannot be changed");
    }
    ~OpenSlot() {
        DWORD unused;
        VirtualProtect(slot, 16, before, &unused);
        FlushInstructionCache(GetCurrentProcess(), slot, 16);
    }
};
#else
// Signals must not arrive on the game's stack, where they would write into the game's memory: they get one of their own.
struct sigaction segv_before, trap_before;

void passOn(const struct sigaction& to, int number, siginfo_t* info, void* context) {
    if (to.sa_flags & SA_SIGINFO) to.sa_sigaction(number, info, context);
    else if (to.sa_handler != SIG_DFL && to.sa_handler != SIG_IGN) to.sa_handler(number);
    else signal(number, SIG_DFL); // The instruction runs again and ends the program as it would have.
}

void onFault(int number, siginfo_t* info, void* pointer) {
    auto& registers = static_cast<ucontext_t*>(pointer)->uc_mcontext.gregs;
    static constexpr int order[16] = {REG_RAX, REG_RCX, REG_RDX, REG_RBX, REG_RSP, REG_RBP, REG_RSI, REG_RDI,
                                      REG_R8, REG_R9, REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15};
    Stopped at{{}, std::uint64_t(registers[REG_RIP])};
    for (unsigned n = 0; n < 16; ++n) at.registers[n] = reinterpret_cast<std::uint64_t*>(&registers[order[n]]);
    if (number == SIGTRAP) {
        if (stepped(at)) registers[REG_EFL] &= ~greg_t(trap_flag);
        else passOn(trap_before, number, info, pointer);
    } else if ((info->si_code == SEGV_MAPERR || info->si_code == SEGV_ACCERR) && redirected(at, reinterpret_cast<std::uint64_t>(info->si_addr), (registers[REG_ERR] & 2) != 0)) {
        registers[REG_EFL] |= greg_t(trap_flag);
    } else passOn(segv_before, number, info, pointer);
}

void catchFaults() {
    stack_t now{};
    if (sigaltstack(nullptr, &now) == 0 && (now.ss_flags & SS_DISABLE)) { // The crash handler may have given one already.
        static std::array<std::uint8_t, 128 * 1024> room;
        stack_t own{};
        own.ss_sp = room.data();
        own.ss_size = room.size();
        if (sigaltstack(&own, nullptr)) throw std::runtime_error("No stack for the signals of the C");
    }
    struct sigaction action{};
    action.sa_sigaction = onFault;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGSEGV, &action, &segv_before) || sigaction(SIGTRAP, &action, &trap_before)) throw std::runtime_error("The C's faults cannot be caught");
}

void* reserveBlock(std::size_t size) {
    void* const wanted = reinterpret_cast<void*>(std::uintptr_t(block_base));
    void* const at = mmap(wanted, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (at == wanted) return at;
    if (at != MAP_FAILED) munmap(at, size);
    return nullptr;
}
void makeExecutable(void* block, std::size_t size) {
    if (mprotect(block, size, PROT_READ | PROT_EXEC)) throw std::runtime_error("The C cannot be made executable");
}
struct OpenSlot { // Writable while it lives; the C does not run meanwhile.
    void* page;std::size_t bytes;
    explicit OpenSlot(void* slot) {
        const auto size = std::uintptr_t(sysconf(_SC_PAGESIZE)), at = reinterpret_cast<std::uintptr_t>(slot);
        page = reinterpret_cast<void*>(at / size * size);
        bytes = std::size_t((at + 16 + size - 1) / size * size - at / size * size);
        if (mprotect(page, bytes, PROT_READ | PROT_WRITE | PROT_EXEC)) throw std::runtime_error("A slot of the C cannot be changed");
    }
    ~OpenSlot() {if (installed_in) mprotect(page, bytes, PROT_READ | PROT_EXEC);} // Before that the whole block is still being written.
};
#endif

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

// A hardware register that the C reads or writes (decomp/include/sys/hw.h). It does not count as a call: time passes as in
// the recompiled code. A read may let a field pass, whose handlers use the stack below the C's.
void hardware(NativeFrame* frame, Callout* call) {
    auto& context = *frame->context;
    auto& runtime = *frame->runtime;
    const auto address = std::uint32_t(call->ints[0]);
    runtime.countMainCalls(std::exchange(frame->calls, 0));
    const std::uint64_t saved_sp = context.r[29].low;
    context.r[29].low = (std::uint32_t(call->guest_rsp) - 128) & ~15u;
    switch (std::uint32_t(call->target)) {
        case hw_read32: call->result = runtime.Load32(frame->rdram, &context, address);break;
        case hw_write32: runtime.Store32(frame->rdram, &context, address, std::uint32_t(call->ints[1]));break;
        case hw_read64: call->result = runtime.Load64(frame->rdram, &context, address);break;
        case hw_write64: runtime.Store64(frame->rdram, &context, address, call->ints[1]);break;
        default: if (runtime.on_wait_step) runtime.on_wait_step(address, call->ints[1] != 0); // Pc_WaitStep(kind, isSteered).
    }
    context.r[29].low = saved_sp;
}

// The PS2 passes the first eight integers in a0 to t3 and the first eight floats in f12 to f19, the rest in 8-byte
// slots from sp up; System V passes six and eight, the rest in 8-byte slots above the return address.
void callOut(NativeFrame* frame, Callout* call) {
    if (call->target >= hw_read32 && call->target <= wait_step) return hardware(frame, call);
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
    const OpenSlot open(slot);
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

std::filesystem::path gameBlockFolder() {
    const char* const folder = std::getenv("BT2_GAME");
    if (folder) return folder;
    const auto beside = std::filesystem::path(programPath()).parent_path(); // A release has it beside the program, a build one folder up.
    std::error_code error;
    return std::filesystem::is_regular_file(beside / "game" / "game.txt", error) ? beside / "game" : beside.parent_path() / "game";
}

std::uint64_t gameBlockHash(const std::filesystem::path& folder) {
    std::string text;
    for (const char* name : {"game.bin", "data.bin"}) {
        std::ifstream in(folder / name, std::ios::binary);
        text.append(std::istreambuf_iterator<char>(in), {});
    }
    if (const char* names = std::getenv("BT2_GAME_OFF")) text += names;
    return nativeCodeHash({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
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
    auto* const block = static_cast<std::uint8_t*>(reserveBlock(size));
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
        names[address] = name;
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
    makeExecutable(block, size);
    installed_in = &runtime;
    block_size = size;
    catchFaults();
    std::cerr << "The game's C: " << replacements.size() << " functions" << std::endl;
    return replacements;
}
