// Short waits, and a timer that wakes within a fraction of a millisecond.
#pragma once
#include <chrono>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

inline void sleepMs(unsigned ms) {Sleep(ms);}
inline void yieldSlice() {Sleep(0);} // The core to another thread that is ready.
inline void relaxCore() {YieldProcessor();} // Inside a loop that waits without giving the core away.

class PreciseTimer {
public:
    // High resolution where the system has it (Windows 10 1803 on).
    PreciseTimer():timer_(CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_ALL_ACCESS)) {}
    ~PreciseTimer() {if(timer_)CloseHandle(timer_);}
    PreciseTimer(const PreciseTimer&)=delete;
    PreciseTimer& operator=(const PreciseTimer&)=delete;
    explicit operator bool() const {return timer_!=nullptr;}
    void wait(std::chrono::nanoseconds time) {
        LARGE_INTEGER due;due.QuadPart=-time.count()/100; // Relative, in 100 ns.
        if(SetWaitableTimer(timer_,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer_,INFINITE);
    }
private:
    HANDLE timer_;
};
#else
#include <ctime>
#include <immintrin.h>
#include <sched.h>
#include <sys/prctl.h>

inline void sleepNs(long long ns) {
    timespec left{std::time_t(ns/1000000000),long(ns%1000000000)};
    while(clock_nanosleep(CLOCK_MONOTONIC,0,&left,&left)) {} // A signal cut it short: the rest.
}
inline void sleepMs(unsigned ms) {sleepNs(ms*1000000LL);}
inline void yieldSlice() {sched_yield();}
inline void relaxCore() {_mm_pause();}

class PreciseTimer {
public:
    PreciseTimer() {prctl(PR_SET_TIMERSLACK,1000UL);} // This thread's sleeps end within a microsecond of their time, not 50.
    explicit operator bool() const {return true;}
    void wait(std::chrono::nanoseconds time) {if(time.count()>0)sleepNs(time.count());}
};
#endif
