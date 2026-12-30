#pragma once
// The window that shows the pictures in fullscreen (Windows). Windows hands a game's pictures straight to the display, each
// for as long as the game means it to be seen, or mixes them into the desktop first, where some are never shown and the
// others stay unevenly long. The game's own window, which starts small with a frame and is made fullscreen later, was mixed
// in most of the time; the same fight in a window like this one went straight to the display with every picture shown
// (PresentMon at 60 on a 144 Hz display, 2026-12-29 and 30; which of the differences does it is not known). So it is made the
// plain way: without a frame, over the whole screen before it is first shown, painted by nobody but the presenter, and
// with a thread of its own for its messages.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <future>
#include <stdexcept>
#include <thread>
#include "host/drop_log.h"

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
    void show(const RECT& screen) {
        SetWindowPos(window_,unseen_?HWND_NOTOPMOST:HWND_TOPMOST,screen.left,screen.top,screen.right-screen.left,screen.bottom-screen.top,
            SWP_SHOWWINDOW|(unseen_?SWP_NOACTIVATE:0));
        if(!unseen_)SetForegroundWindow(window_);
    }
    void hide() {ShowWindow(window_,SW_HIDE);}
private:
    static constexpr UINT close_now=WM_APP+1;
    HWND game_;bool unseen_;HWND window_=nullptr;std::thread messages_;

    void run(const RECT& screen,std::promise<HWND>& made) {
        WNDCLASSA wc{};wc.lpfnWndProc=&PictureWindow::proc;wc.hInstance=GetModuleHandleA(nullptr);
        wc.lpszClassName="LostCouragePicture";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconA(wc.hInstance,MAKEINTRESOURCEA(1));
        RegisterClassA(&wc);
        const HWND window=CreateWindowExA(unseen_?WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE:0,wc.lpszClassName,"Lost Courage",WS_POPUP,
            screen.left,screen.top,screen.right-screen.left,screen.bottom-screen.top,nullptr,nullptr,wc.hInstance,nullptr);
        if(window)SetWindowLongPtrA(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        made.set_value(window); // `made` is gone from here on.
        if(!window)return;
        MSG message;
        while(GetMessageA(&message,nullptr,0,0)>0) {TranslateMessage(&message);DispatchMessageA(&message);}
    }
    static LRESULT CALLBACK proc(HWND window,UINT message,WPARAM w,LPARAM l) {
        const auto* self=reinterpret_cast<const PictureWindow*>(GetWindowLongPtrA(window,GWLP_USERDATA));
        switch(message) {
        case WM_ERASEBKGND: return 1;
        // On top (above the taskbar, which Windows did not always push below it) while in front, an ordinary window once
        // another one is.
        case WM_ACTIVATE:
            drop_log.frontChanged();
            if(self && !self->unseen_)
                SetWindowPos(window,LOWORD(w)!=WA_INACTIVE?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            break;
        // The game decides what closing means (viewer_window.h). Posted: the game's thread may be waiting for this one.
        case WM_CLOSE: if(self)PostMessageA(self->game_,WM_CLOSE,0,0);return 0;
        case close_now: DestroyWindow(window);return 0;
        case WM_DESTROY: PostQuitMessage(0);return 0;
        }
        return DefWindowProcA(window,message,w,l);
    }
};
#endif
