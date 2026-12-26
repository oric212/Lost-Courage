// The crash handler (host/crash_handler.h) on Linux: a signal's name, address and call stack go to the run's messages
// and to crash-<date>.txt in the player's folder; then the system ends the program by the same signal, so a core dump is
// made where the system keeps them.
#pragma once
#include "host/local_time.h"
#include "host/stop_reasons.h"
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <exception>
#include <execinfo.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <ucontext.h>
#include <unistd.h>
#include <vector>

namespace crash_handler {
constexpr unsigned aborted_exit_code=stop_reasons::aborted_exit_code;
constexpr std::size_t kept_reports=5;

namespace detail {
inline std::filesystem::path& folder() {static std::filesystem::path f;return f;}
inline std::function<std::string()>& extra() {static std::function<std::string()> e;return e;}
inline std::atomic<bool>& entered() {static std::atomic<bool> e{false};return e;}

// "lost-courage+0x1a2b3c" for an address in a loaded file (addr2line reads the offset).
inline std::string where(const void* address) {
    char text[64];Dl_info info{};
    if(dladdr(address,&info) && info.dli_fname) {
        std::snprintf(text,sizeof text,"+0x%zx",std::size_t(static_cast<const char*>(address)-static_cast<const char*>(info.dli_fbase)));
        return std::filesystem::path(info.dli_fname).filename().string()+text;
    }
    std::snprintf(text,sizeof text,"%p",address);
    return text;
}
// The first `count` addresses of a call stack, one a line.
inline std::string listed(void* const* addresses,int count) {
    std::string lines;
    std::for_each(addresses,addresses+count,[&](const void* one) {lines.append("  ").append(where(one)).push_back('\n');});
    return lines;
}
inline std::string callStack() {
    std::vector<void*> frames(48);
    return listed(frames.data(),backtrace(frames.data(),int(frames.size())));
}
// Everything a crash writes; once per process.
inline void report(const std::string& what,const std::string* lines=nullptr) {
    if(entered().exchange(true))return;
    std::string text="\n"+std::string(lines?"Stopped: ":"Crash: ")+what+"\n";
    if(lines)text+=*lines;
    else text+="Crash: call stack (most recent first):\n"+callStack();
    std::fputs(text.c_str(),stderr);std::fflush(stderr); // Before anything that may fail.
    if(extra())try {const auto more=extra()();text+=more;std::fputs(more.c_str(),stderr);} catch(...) {}
    if(!folder().empty()) {
        const auto local=localTime(std::time(nullptr));
        char name[64];std::strftime(name,sizeof name,"crash-%Y-%m-%d-%H%M%S.txt",&local);
        std::ofstream out(folder()/name);out<<text;out.close();
        std::fprintf(stderr,"Crash: %s %s\n",out?"written to":"could not be written to",(folder()/name).c_str());
    }
    std::fflush(stderr);
}
inline void onSignal(int signal,siginfo_t* info,void* context) {
    const auto& registers=static_cast<ucontext_t*>(context)->uc_mcontext.gregs;
    char address[32];std::snprintf(address,sizeof address,"%p",info->si_addr);
    std::string what=strsignal(signal);
    what+=" at "+where(reinterpret_cast<const void*>(registers[REG_RIP]));
    if(signal==SIGSEGV || signal==SIGBUS)what+=std::string(registers[REG_ERR]&16?", executing":registers[REG_ERR]&2?", writing":", reading")+" address "+address;
    // The handler was left out of `sa_mask`: a second crash while writing comes here again and goes straight on.
    report(what);
    std::signal(signal,SIG_DFL);
    raise(signal);
}
[[noreturn]] inline void aborted(const std::string& what) {report(what);_exit(int(aborted_exit_code));}
inline void named(std::string what) {
    if(const auto current=std::current_exception()) {
        what="the program ended on an error nobody handled";
        try {std::rethrow_exception(current);} catch(const std::exception& e) {what+=": ";what+=e.what();} catch(...) {}
    }
    aborted(what);
}
inline void terminated() {named("the program ended on an error nobody handled");}
inline void abortSignal(int) {named("abort() was called");}
}

// The program ends the run itself: `what` and `lines`, the extra lines, then `code`.
[[noreturn]] inline void stopRun(unsigned code,const std::string& what,const std::string& lines) {detail::report(what,&lines);_exit(int(code));}

// `reports`: where they go (made if missing; empty: none written). Call once, early, on the game's thread.
inline void install(const std::filesystem::path& reports,std::function<std::string()> extra={}) {
    std::error_code error;
    if(!reports.empty()) {
        std::filesystem::create_directories(reports,error);
        std::vector<std::filesystem::path> old;
        for(std::filesystem::directory_iterator at(reports,error),end;!error && at!=end;at.increment(error))
            if(const auto name=at->path().filename().string();name.starts_with("crash-") && name.ends_with(".txt"))old.push_back(at->path());
        std::sort(old.begin(),old.end()); // The names hold the date and time.
        for(std::size_t n=0;n+kept_reports<=old.size();++n)std::filesystem::remove(old[n],error);
    }
    detail::folder()=reports;
    detail::extra()=std::move(extra);
    void* first[1];backtrace(first,1); // Its library is loaded now, not in a crash.
    // A stack overflow leaves no stack for the handler: it has one of its own.
    static std::vector<char> stack(256*1024);
    stack_t other{};other.ss_sp=stack.data();other.ss_size=stack.size();sigaltstack(&other,nullptr);
    struct sigaction action{};action.sa_sigaction=detail::onSignal;action.sa_flags=SA_SIGINFO|SA_ONSTACK|SA_NODEFER;
    for(const int signal:{SIGSEGV,SIGBUS,SIGILL,SIGFPE})sigaction(signal,&action,nullptr);
    std::signal(SIGABRT,detail::abortSignal);
    std::set_terminate(detail::terminated);
}
}
