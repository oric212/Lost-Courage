#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include "retained_ee_stack.h"
#include <exception>
#include <stdexcept>
#include <utility>

struct RetainedEeStack::Impl {
    struct Cancel {};
    std::function<void()> entry;
    void* fiber = nullptr;
    void* parent = nullptr;
    DWORD owner = GetCurrentThreadId();
    State state = State::Ready;
    bool cancel = false;
    std::exception_ptr error;
    static void WINAPI run(void* pointer) noexcept {
        auto& self = *static_cast<Impl*>(pointer);
        try {
            self.entry();
            self.state = State::Completed;
        } catch (const Cancel&) {
            self.state = State::Cancelled;
        } catch (...) {
            self.error = std::current_exception();
            self.state = State::Failed;
        }
        SwitchToFiber(self.parent);
        // A terminal stack must never be scheduled again.
        std::terminate();
    }
};
RetainedEeStack::RetainedEeStack(std::function<void()> entry) : impl_(std::make_unique<Impl>()) {
    if (!entry) throw std::invalid_argument("Missing EE stack entry");
    impl_->entry = std::move(entry);
    impl_->fiber = CreateFiberEx(64 * 1024, 4 * 1024 * 1024, FIBER_FLAG_FLOAT_SWITCH, Impl::run, impl_.get());
    if (!impl_->fiber) throw std::runtime_error("Cannot allocate retained EE stack");
}
RetainedEeStack::~RetainedEeStack() {
    if (impl_->owner != GetCurrentThreadId() || impl_->state == State::Running) std::terminate();
    if (impl_->state == State::Waiting) {
        impl_->cancel = true;
        try { resume(); } catch (...) { std::terminate(); }
        if (impl_->state != State::Cancelled) std::terminate();
    }
    DeleteFiber(impl_->fiber);
}
void RetainedEeStack::resume() {
    auto& self = *impl_;
    if (self.owner != GetCurrentThreadId() || (self.state != State::Ready && self.state != State::Waiting))
        throw std::logic_error("Invalid retained EE dispatch");
    const bool converted = !IsThreadAFiber();
    self.parent = converted ? ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH) : GetCurrentFiber();
    if (!self.parent) throw std::runtime_error("Cannot retain EE parent stack");
    self.state = State::Running;
    SwitchToFiber(self.fiber);
    if (converted && !ConvertFiberToThread()) std::terminate();
    if (self.error) std::rethrow_exception(self.error);
}
void RetainedEeStack::yield() {
    auto& self = *impl_;
    if (self.owner != GetCurrentThreadId() || self.state != State::Running || GetCurrentFiber() != self.fiber)
        throw std::logic_error("EE yield outside owned stack");
    self.state = State::Waiting;
    SwitchToFiber(self.parent);
    if (self.cancel) throw Impl::Cancel{};
}
RetainedEeStack::State RetainedEeStack::state() const { return impl_->state; }
#else
#include "retained_ee_stack.h"
#include <cxxabi.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstdint>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <thread>
#include <utility>

// Linux: a stack of its own memory, entered and left by switch_stack (native/bridge_linux.S).
extern "C" void switch_stack(void** from, void* to);
extern "C" void first_on_stack();

namespace {
constexpr std::size_t stack_bytes = 4 * 1024 * 1024;
// What the C++ library keeps per thread about exceptions being handled belongs to the stack that handles them: a stack
// may wait inside a catch block while another one throws.
struct Exceptions {void* caught = nullptr;unsigned int uncaught = 0;};
Exceptions exchangeExceptions(Exceptions other) {
    auto* const now = reinterpret_cast<Exceptions*>(abi::__cxa_get_globals());
    return std::exchange(*now, other);
}
}

struct RetainedEeStack::Impl {
    struct Cancel {};
    std::function<void()> entry;
    std::byte* memory = nullptr;
    std::size_t guard = std::size_t(sysconf(_SC_PAGESIZE)); // Below the stack: running over its end is a crash, not damage.
    void* own = nullptr;    // Where this stack goes on.
    void* parent = nullptr; // Where its parent does.
    Exceptions exceptions;
    std::thread::id owner = std::this_thread::get_id();
    State state = State::Ready;
    bool cancel = false;
    std::exception_ptr error;

    Impl() {
        void* const at = mmap(nullptr, guard + stack_bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_STACK, -1, 0);
        if (at == MAP_FAILED) throw std::runtime_error("Cannot allocate retained EE stack");
        memory = static_cast<std::byte*>(at);
        if (mprotect(memory, guard, PROT_NONE)) {munmap(memory, guard + stack_bytes);throw std::runtime_error("Cannot guard retained EE stack");}
        // As switch_stack leaves a stack: the float modes, r15 to r12, rbx, rbp, the return address.
        struct First {std::uint32_t csr;std::uint16_t x87, unused;std::uint64_t r15, r14, r13, r12, rbx, rbp;void (*start)();std::uint64_t end;};
        First first{0x1F80, 0x037F, 0, 0, 0, reinterpret_cast<std::uint64_t>(this), reinterpret_cast<std::uint64_t>(&run), 0, 0, first_on_stack, 0};
        static_assert(sizeof first == 72);
        own = memory + guard + stack_bytes - 80; // first_on_stack then begins with an aligned stack.
        std::memcpy(own, &first, sizeof first);
    }
    ~Impl() {munmap(memory, guard + stack_bytes);}
    void enter() {
        exceptions = exchangeExceptions(exceptions);
        switch_stack(&parent, own);
        exceptions = exchangeExceptions(exceptions);
    }
    static void run(Impl* pointer) noexcept {
        auto& self = *pointer;
        try {
            self.entry();
            self.state = State::Completed;
        } catch (const Cancel&) {
            self.state = State::Cancelled;
        } catch (...) {
            self.error = std::current_exception();
            self.state = State::Failed;
        }
        switch_stack(&self.own, self.parent);
        // A terminal stack must never be scheduled again.
        std::terminate();
    }
};
RetainedEeStack::RetainedEeStack(std::function<void()> entry) : impl_(std::make_unique<Impl>()) {
    if (!entry) throw std::invalid_argument("Missing EE stack entry");
    impl_->entry = std::move(entry);
}
RetainedEeStack::~RetainedEeStack() {
    if (impl_->owner != std::this_thread::get_id() || impl_->state == State::Running) std::terminate();
    if (impl_->state == State::Waiting) {
        impl_->cancel = true;
        try { resume(); } catch (...) { std::terminate(); }
        if (impl_->state != State::Cancelled) std::terminate();
    }
}
void RetainedEeStack::resume() {
    auto& self = *impl_;
    if (self.owner != std::this_thread::get_id() || (self.state != State::Ready && self.state != State::Waiting))
        throw std::logic_error("Invalid retained EE dispatch");
    self.state = State::Running;
    self.enter();
    if (self.error) std::rethrow_exception(self.error);
}
void RetainedEeStack::yield() {
    auto& self = *impl_;
    const auto* const here = static_cast<const std::byte*>(__builtin_frame_address(0));
    if (self.owner != std::this_thread::get_id() || self.state != State::Running || here < self.memory || here >= self.memory + self.guard + stack_bytes)
        throw std::logic_error("EE yield outside owned stack");
    self.state = State::Waiting;
    switch_stack(&self.own, self.parent);
    if (self.cancel) throw Impl::Cancel{};
}
RetainedEeStack::State RetainedEeStack::state() const { return impl_->state; }
#endif
