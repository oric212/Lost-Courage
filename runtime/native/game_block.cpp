#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include "native/game_block.h"
#include "native/low_memory.h"
#include "ee/ee_runtime.h"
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
};
static_assert(offsetof(NativeFrame, context) == 128 && offsetof(NativeFrame, vu0_memory) == 152 && offsetof(NativeFrame, vu0_random) == 160
    && offsetof(NativeFrame, vu0_status) == 168 && offsetof(NativeFrame, condition) == 176);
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
    std::string kinds;      // The return value's kind, then the arguments' (game/build.py, kind()).
};
std::unordered_map<std::uint32_t, Function> functions;
EeRuntime* installed_in = nullptr;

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
    const std::uint32_t resume = frame->address + 4;
    context.r[29].low = sp;
    context.r[31].low = resume;
    runtime.dispatchGuestBranch(frame->rdram, &context, target, frame->address, resume, PS2Runtime::GuestBranchKind::DirectCall, "C");
    context.r[29].low = saved_sp;
    context.r[31].low = saved_ra;
    call->result = context.r[2].low;
    call->result_float = context.f[0];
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
        std::istringstream in(names);
        for (std::string name; std::getline(in, name, ',');) off.insert(name);
    }
    std::vector<NativeReplacement> replacements;
    std::size_t data = size;
    std::string line;
    while (std::getline(list, line)) {
        std::istringstream in(line);
        std::string what, kinds, name;
        std::uint32_t address = 0, at = 0;
        in >> what >> std::hex >> address;
        if (what == "data") {data = address - block_base;continue;}
        in >> at >> kinds >> name;
        auto& function = functions[address];
        if (function.code) continue;
        function = {at, kinds};
        if (what != "function" || off.contains("all") || off.contains(name)) continue;
        const auto generated = runtime.replaceFunction(address, enter);
        // Registers the calling convention leaves undefined after a call: at, v1, a0 to t7, t8, t9 (v0 without a result).
        std::uint32_t dead = 0x0300FFFAu;
        if (kinds[0] == 'v' || kinds[0] == 'f') dead |= 1u << 2;
        replacements.push_back({address, enter, generated, dead, 1u << 2, true, kinds[0] == 'f', name, kinds});
    }
    DWORD before;
    if (!VirtualProtect(block, data, PAGE_EXECUTE_READ, &before)) throw std::runtime_error("The C cannot be made executable");
    installed_in = &runtime;
    std::cerr << "The game's C: " << replacements.size() << " functions" << std::endl;
    return replacements;
}
