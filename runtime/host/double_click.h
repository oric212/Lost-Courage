// The program started by itself, with a double-click: tools/run.py --play, which knows the player's folders, starts it again
// with its disc image and settings. No console window opens; what goes wrong is said in a box.
#pragma once
#ifdef _WIN32
#include "host/program_path.h"
#include <cstdio>
#include <optional>

namespace double_click {
// Runs a command without a window in `folder`; its exit code and what it printed. Nullopt: there is no such program.
struct Ended {DWORD code=1;std::string text;};
inline std::optional<Ended> run(std::wstring command,const std::filesystem::path& folder) {
    SECURITY_ATTRIBUTES inherit{sizeof inherit,nullptr,TRUE};
    HANDLE from=nullptr,to=nullptr;
    if(!CreatePipe(&from,&to,&inherit,0))return std::nullopt;
    SetHandleInformation(from,HANDLE_FLAG_INHERIT,0);
    STARTUPINFOW startup{};startup.cb=sizeof startup;startup.dwFlags=STARTF_USESTDHANDLES;startup.hStdOutput=startup.hStdError=to;
    PROCESS_INFORMATION process{};
    const bool started=CreateProcessW(nullptr,command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&startup,&process);
    CloseHandle(to);
    if(!started) {CloseHandle(from);return std::nullopt;}
    Ended ended;char part[1024];DWORD got=0;
    while(ReadFile(from,part,sizeof part,&got,nullptr) && got)ended.text.append(part,got);
    WaitForSingleObject(process.hProcess,INFINITE);
    GetExitCodeProcess(process.hProcess,&ended.code);
    CloseHandle(process.hThread);CloseHandle(process.hProcess);CloseHandle(from);
    return ended;
}

// A windowed program has no console of its own: one started from a terminal writes to that one. What is already sent to a
// file or a pipe stays there. False: there is no terminal.
inline bool useTerminal() {
    const DWORD names[]{STD_INPUT_HANDLE,STD_OUTPUT_HANDLE,STD_ERROR_HANDLE};
    HANDLE before[3];bool sent[3];
    for(int k=0;k<3;++k)before[k]=GetStdHandle(names[k]);
    const bool terminal=AttachConsole(ATTACH_PARENT_PROCESS);
    for(int k=0;k<3;++k) {
        DWORD mode=0;
        sent[k]=before[k] && before[k]!=INVALID_HANDLE_VALUE && GetFileType(before[k])!=FILE_TYPE_UNKNOWN && !GetConsoleMode(before[k],&mode);
        if(sent[k])SetStdHandle(names[k],before[k]);
    }
    if(terminal) {
        FILE* file=nullptr;
        if(!sent[1])freopen_s(&file,"CONOUT$","w",stdout);
        if(!sent[2])freopen_s(&file,"CONOUT$","w",stderr);
    }
    return terminal;
}

inline int play(bool terminal) {
    const auto say=[&](const std::wstring& text) {
        if(!terminal)MessageBoxW(nullptr,text.c_str(),L"Budokai Tenkaichi 2",MB_OK|MB_ICONERROR);
        else std::fwprintf(stderr,L"%ls\n",text.c_str());
        return 1;
    };
    const auto program=programPath();
    std::filesystem::path root=program.parent_path();
    std::error_code error;
    while(!std::filesystem::is_regular_file(root/"tools"/"run.py",error)) {
        if(root==root.parent_path())return say(L"The program has to stay in its project's folder: tools\\run.py is not above "+program.wstring());
        root=root.parent_path();
    }
    SetEnvironmentVariableW(L"PYTHONIOENCODING",L"utf-8");
    const std::wstring script=L" \""+(root/"tools"/"run.py").wstring()+L"\" --play --config "+program.parent_path().filename().wstring();
    for(const wchar_t* python:{L"python",L"py -3"}) {
        const auto ended=run(python+script,root);
        if(!ended || ended->code==9009)continue; // 9009: Windows' stand-in, which only offers the Store.
        if(ended->text.empty())return int(ended->code);
        const int bytes=int(ended->text.size());
        std::wstring text(std::size_t(MultiByteToWideChar(CP_UTF8,0,ended->text.data(),bytes,nullptr,0)),L'\0');
        MultiByteToWideChar(CP_UTF8,0,ended->text.data(),bytes,text.data(),int(text.size()));
        say(text);
        return int(ended->code);
    }
    return say(L"Python is missing. Install it from python.org and start the game again.");
}
}
#endif
