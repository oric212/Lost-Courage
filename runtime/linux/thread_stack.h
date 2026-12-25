// Another thread's call stack: it is asked by a signal and writes its own frames down. What the stall watchdog
// (host/stall_watchdog.h) needs of the system.
#pragma once
#include "linux/crash_handler.h"
#include <atomic>
#include <csignal>
#include <execinfo.h>
#include <fstream>
#include <pthread.h>
#include <string>
#include "host/waiting.h"

namespace thread_stack {
using Thread=pthread_t;
inline Thread current() {return pthread_self();}
namespace detail {
inline void* frames[48];
inline std::atomic<int> count{-1};
inline void answer(int) {const int saved=errno;count=backtrace(frames,48);errno=saved;}
}
inline std::string of(Thread thread) {
    const int signal=SIGRTMIN+3;
    struct sigaction action{};action.sa_handler=detail::answer;action.sa_flags=SA_ONSTACK|SA_RESTART;
    detail::count=-1;
    if(sigaction(signal,&action,nullptr) || pthread_kill(thread,signal))return "  (the game thread could not be asked)\n";
    for(int tries=0;tries<200 && detail::count<0;++tries)sleepMs(5);
    const int count=detail::count;
    return count<0?"  (the game thread did not answer)\n":crash_handler::detail::stackText(detail::frames,count);
}
inline bool debugged() {
    std::ifstream status("/proc/self/status");
    for(std::string line;std::getline(status,line);)if(line.starts_with("TracerPid:"))return line.find_first_of("123456789")!=std::string::npos;
    return false;
}
}
