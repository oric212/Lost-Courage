#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif
#include "ee/watched_memory.h"
#include "native/low_memory.h"
#include <cstdlib>
#include <stdexcept>
#include <string_view>

namespace watched_memory {

bool enabled() {
    // The measure (probe/run_ahead_measure.h) and the rerun check's saves of the game's state (ee/frame_save.h).
    static const bool on=[] {
        const char* v=std::getenv("BT2_RUN_AHEAD_MEASURE");
        return (v && std::string_view(v)!="0") || std::getenv("BT2_RERUN_CHECK");
    }();
    return on;
}

namespace {
bool watched(std::size_t bytes) {return enabled() && bytes>=(1u<<20);}
}

void* allocate(std::size_t bytes) {
    if(!watched(bytes)) {
        if(void* const low=low_memory::allocateMainRam(bytes))return low; // At the PS2's addresses too, for the C.
        return ::operator new(bytes);
    }
#ifdef _WIN32
    void* p=VirtualAlloc(nullptr,bytes,MEM_RESERVE|MEM_COMMIT|MEM_WRITE_WATCH,PAGE_READWRITE);
    if(!p)throw std::bad_alloc();
    return p;
#else
    throw std::runtime_error("BT2_RUN_AHEAD_MEASURE and BT2_RERUN_CHECK need Windows (memory watched for writes)");
#endif
}

void release(void* pointer,std::size_t bytes) {
    if(!pointer)return;
    if(low_memory::release(pointer))return;
    if(!watched(bytes)) {::operator delete(pointer);return;}
#ifdef _WIN32
    VirtualFree(pointer,0,MEM_RELEASE);
#endif
}

std::size_t takeWritten(const void* base,std::size_t bytes,std::vector<std::size_t>* offsets) {
    if(!watched(bytes))throw std::logic_error("takeWritten: the memory is not watched (BT2_RUN_AHEAD_MEASURE)");
#ifdef _WIN32
    thread_local std::vector<void*> pages;
    pages.resize(bytes/page+1);
    ULONG_PTR count=pages.size();DWORD granularity=0;
    if(GetWriteWatch(WRITE_WATCH_FLAG_RESET,const_cast<void*>(base),bytes,pages.data(),&count,&granularity)!=0)
        throw std::runtime_error("GetWriteWatch failed");
    if(offsets) {
        offsets->clear();
        for(ULONG_PTR n=0;n<count;++n)offsets->push_back(static_cast<std::size_t>(static_cast<const char*>(pages[n])-static_cast<const char*>(base)));
    }
    return count;
#else
    (void)base;(void)offsets;
    throw std::logic_error("takeWritten: memory is watched on Windows only");
#endif
}


}
