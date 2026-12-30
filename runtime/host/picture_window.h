#pragma once
// The window that shows the pictures in fullscreen (Windows). Windows hands a game's pictures straight to the display, each
// for as long as the game means it to be seen, or mixes them into the desktop first, where some are never shown and the
// others stay unevenly long. The game's own window, which starts small with a frame and is made fullscreen later, was mixed
// in most of the time; the same fight in a window like this one went straight to the display with every picture shown
// (PresentMon at 60 on a 144 Hz display, 2026-12-29 and 30). What that window did and the game's did not: it hid the mouse
// pointer (setPointer; docs/plan.md, "The fullscreen window"). It is made the plain way: without a
// frame, over the whole screen before it is first shown, painted by nobody but the presenter, and
// with a thread of its own for its messages.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#include <future>
#include <stdexcept>
#include <thread>
#include "host/drop_log.h"
#pragma comment(lib,"dwmapi.lib")

class PictureWindow {
public:
    // Over `screen`, not shown yet. `game`: the game's own window, which is told when the player closes this one.
    // `unseen`: outside every screen (test runs), without the focus and not in the taskbar.
    PictureWindow(HWND game,const RECT& screen,bool unseen):game_(game),unseen_(unseen) {
        std::promise<HWND> made;auto window=made.get_future();
        messages_=std::thread([this,screen,&made] {run(screen,made);});
        window_=window.get();
        if(!window_) {messages_.join();throw std::runtime_error("The fullscreen window could not be made");}
    }
    ~PictureWindow() {PostMessageA(window_,close_now,0,0);messages_.join();}
    PictureWindow(const PictureWindow&)=delete;
    PictureWindow& operator=(const PictureWindow&)=delete;
    HWND handle() const {return window_;}
    // Shown, in front and above everything when this returns: the first picture comes after it.
    void show(const RECT& screen) {
        SetWindowPos(window_,unseen_?HWND_NOTOPMOST:HWND_TOPMOST,screen.left,screen.top,screen.right-screen.left,screen.bottom-screen.top,
            SWP_SHOWWINDOW|(unseen_?SWP_NOACTIVATE:0));
        if(!unseen_) {takeFront(window_);raise(window_);}
    }
    void hide() {ShowWindow(window_,SW_HIDE);}
private:
    static constexpr UINT close_now=WM_APP+1;
    static constexpr UINT_PTR top_timer=1;
    HWND game_;bool unseen_;HWND window_=nullptr;std::thread messages_;

    void run(const RECT& screen,std::promise<HWND>& made) {
        WNDCLASSA wc{};wc.lpfnWndProc=&PictureWindow::proc;wc.hInstance=GetModuleHandleA(nullptr);
        wc.lpszClassName="LostCouragePicture";wc.hIcon=LoadIconA(wc.hInstance,MAKEINTRESOURCEA(1));
        RegisterClassA(&wc);
        const HWND window=CreateWindowExA(unseen_?WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE:0,wc.lpszClassName,"Lost Courage",WS_POPUP,
            screen.left,screen.top,screen.right-screen.left,screen.bottom-screen.top,nullptr,nullptr,wc.hInstance,nullptr);
        if(window)SetWindowLongPtrA(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        made.set_value(window); // `made` is gone from here on.
        if(!window)return;
        if(!unseen_)SetTimer(window,top_timer,200,nullptr);
        MSG message;
        while(GetMessageA(&message,nullptr,0,0)>0) {TranslateMessage(&message);DispatchMessageA(&message);}
    }
    // Above the ordinary windows, and the first among those that are always on top.
    static void raise(HWND window) {
        for(const HWND place:{HWND_TOPMOST,HWND_TOP})SetWindowPos(window,place,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    }
    // The player started the game or chose fullscreen, so it gets the keyboard. Windows refuses that when another window was
    // used meanwhile (the game takes seconds to start), unless this thread shares that window's input for the moment.
    static void takeFront(HWND window) {
        if(SetForegroundWindow(window) && GetForegroundWindow()==window)return;
        const HWND front=GetForegroundWindow();
        if(!front || front==window || IsHungAppWindow(front))return;
        const DWORD theirs=GetWindowThreadProcessId(front,nullptr),ours=GetCurrentThreadId();
        if(theirs==ours || !AttachThreadInput(ours,theirs,TRUE))return;
        SetForegroundWindow(window);
        AttachThreadInput(ours,theirs,FALSE);
    }
    // Whether another program's window is seen above this one. A launcher's overlay (always on top, often transparent, so that
    // the player does not know of it) put itself over the game, and Windows mixed every picture with it (2026-12-30).
    static bool covered(HWND window) {
        RECT own;GetWindowRect(window,&own);
        for(HWND above=GetWindow(window,GW_HWNDPREV);above;above=GetWindow(above,GW_HWNDPREV)) {
            RECT at,both;DWORD process=0,cloaked=0;
            if(!IsWindowVisible(above) || !GetWindowRect(above,&at) || !IntersectRect(&both,&own,&at))continue;
            GetWindowThreadProcessId(above,&process);
            if(process==GetCurrentProcessId())continue; // The game's own dialogs.
            if(SUCCEEDED(DwmGetWindowAttribute(above,DWMWA_CLOAKED,&cloaked,sizeof cloaked)) && cloaked)continue; // Not drawn.
            return true;
        }
        return false;
    }
    // No mouse pointer over the game while it is in front (the game has no use for one). Where Windows draws the pointer itself
    // instead of the display's hardware (seen with an enlarged, coloured one and HDR on), it counts as something lying over the
    // game: every picture was refused the straight way to the display ("rejected, reason 3", the only other thing drawn was the
    // pointer, 2026-12-30).
    static void setPointer(HWND window) {SetCursor(GetForegroundWindow()==window?nullptr:LoadCursor(nullptr,IDC_ARROW));}
    // Windows asks for the pointer only when the mouse moves; it may be lying still where the window appears.
    static void hidePointer(HWND window) {
        POINT at;
        if(GetForegroundWindow()==window && GetCursorPos(&at) && WindowFromPoint(at)==window)SetCursor(nullptr);
    }
    static LRESULT CALLBACK proc(HWND window,UINT message,WPARAM w,LPARAM l) {
        const auto* self=reinterpret_cast<const PictureWindow*>(GetWindowLongPtrA(window,GWLP_USERDATA));
        switch(message) {
        case WM_ERASEBKGND: return 1;
        case WM_SETCURSOR: if(LOWORD(l)==HTCLIENT) {setPointer(window);return TRUE;}break;
        // On top (above the taskbar, which Windows did not always push below it) while in front, an ordinary window once
        // another one is.
        case WM_ACTIVATE:
            drop_log.frontChanged();
            if(self && !self->unseen_) {
                if(LOWORD(w)!=WA_INACTIVE) {raise(window);hidePointer(window);}
                else SetWindowPos(window,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            }
            break;
        // While in front it stays above everything, also above what comes on top later.
        case WM_TIMER:
            if(w==top_timer && GetForegroundWindow()==window) {if(covered(window))raise(window);hidePointer(window);}
            return 0;
        // The game decides what closing means (viewer_window.h). Posted: the game's thread may be waiting for this one.
        case WM_CLOSE: if(self)PostMessageA(self->game_,WM_CLOSE,0,0);return 0;
        case close_now: DestroyWindow(window);return 0;
        case WM_DESTROY: PostQuitMessage(0);return 0;
        }
        return DefWindowProcA(window,message,w,l);
    }
};
#endif
