#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <stdexcept>
#include <thread>
#include <utility>
#include <memory>
#include "host/drop_log.h"
#include "display_frame.h"
#include "picture_layout.h"
#include "picture_window.h"
#include "window_presenter.h"
#include "stall_watchdog.h"

// Minimal Win32 presentation window: shows the latest decoded frame in the client area, either at the
// largest integer scale that fits (pixel-exact; windows only) or at the largest size of the picture's
// proportions that fits (the whole screen always); centred, with black borders. In widescreen (the game's widescreen patch, ee/game_patches.h)
// the picture is shown 16:9: as wide as its height times 16/9, whole multiples counted vertically.
// Messages are pumped by the caller at each presentation; closing the window sets closed(). The
// window does not pace the run (host/frame_pacer.h does). The window's size is a multiple of the game's
// picture (640 x 448) or the whole screen without a border; both, the scaling and a short status
// text in the corner (the frame rate display) can change while it is open. With a presenter
// (host/window_presenter.h) the pictures are shown on the GPU; the renderer's own picture then
// reaches the window without a copy through the processor (presentRenderer). In fullscreen a presenter's pictures go to a
// window of their own (host/picture_window.h), and this one is hidden: its size is still what the layout is made from.
class ViewerWindow {
public:
    enum class Scaling {Integer,Stretch};
    explicit ViewerWindow(Scaling scaling=Scaling::Integer):scaling_(scaling) {}
    ~ViewerWindow() {picture_.reset();if(hwnd_)DestroyWindow(hwnd_);}
    void present(const DisplayFrame& frame,unsigned flip) {
        present(covered_?cover_:frame,"Lost Courage - frame "+std::to_string(flip)+(frame.unwritten?" (unwritten pixels)":""));
    }
    // While covered the game's pictures are shown as black (the status line stays): quick start passes the logos, the
    // films and the title unseen (probe/quick_start.h). Menus drawn by the port are not covered.
    void setCovered(bool covered) {
        covered_=covered;
        if(covered && cover_.bgra.empty()) {cover_.width=640;cover_.height=448;cover_.bgra.assign(std::size_t(640)*448,0xFF000000u);}
    }
    bool covered() const {return covered_;}
    void present(const DisplayFrame& frame,const std::string& title) {
        if(closed_)return;
        if(!hwnd_)create();
        setTitle(title);
        if(presenter_) {showOnGpu(&frame,frame.width,frame.height);pump();return;}
        frame_=frame;
        InvalidateRect(hwnd_,nullptr,FALSE);UpdateWindow(hwnd_);
        pump();
    }
    // The renderer's last scanout (width x height), shown by the presenter.
    // The renderer's picture, presented no earlier than `at` (WindowPresenter::presentAt).
    void presentRendererAt(unsigned width,unsigned height,unsigned flip,std::chrono::steady_clock::time_point at) {
        if(presenter_)presenter_->presentAt(at);
        presentRenderer(width,height,flip);
    }
    void presentRenderer(unsigned width,unsigned height,unsigned flip) {
        if(closed_)return;
        if(!presenter_)throw std::runtime_error("Viewer: the renderer's picture needs a GPU presenter");
        if(!hwnd_)create();
        setTitle("Lost Courage - frame "+std::to_string(flip));
        if(covered_)showOnGpu(&cover_,cover_.width,cover_.height);else showOnGpu(nullptr,width,height);
        pump();
    }
    // A picture of the renderer presented from another thread (an early picture, scanned out on the GS thread): the
    // window's title, its layout and status line for that picture, and its messages, as presentRenderer does for its own.
    void presentedElsewhere(unsigned width,unsigned height,unsigned flip) {
        if(closed_)return;
        if(!presenter_)throw std::runtime_error("Viewer: the renderer's picture needs a GPU presenter");
        if(!hwnd_)create();
        setTitle("Lost Courage - frame "+std::to_string(flip));
        if(!covered_)showOnGpu(nullptr,width,height,true);
        pump();
    }
    // Fast forward or fast loading (WindowPresenter::freeRun).
    void setFreeRun(bool free_run) {if(presenter_)presenter_->freeRun(free_run);}
    void setPresenter(WindowPresenter* presenter) {
        const bool changed=(presenter!=nullptr)!=(presenter_!=nullptr);presenter_=presenter;
        if(changed && hwnd_ && fullscreen_)applyLayout();
    }
    bool gpuPresented() const {return presenter_!=nullptr;}
    WindowPresenter::Presents presents() const {return presenter_?presenter_->presents():WindowPresenter::Presents{};} // window_presenter.h
    void setScaling(Scaling scaling) {scaling_=scaling;}
    void setWidescreen(bool widescreen) {
        if(widescreen==widescreen_)return;
        widescreen_=widescreen;
        if(hwnd_)applyLayout();
    }
    void setStatus(std::string text) {status_=std::move(text);} // Drawn in the top left corner; empty for none.
    // The status line changed while no picture comes (the game waits): shown at once over the last picture.
    void showStatusNow(std::string text) {
        status_=std::move(text);
        if(presenter_ && hwnd_) {status_drawn_=status_;status_image_=drawStatus(status_);presenter_->showAgain(status_image_);}
        pump();
    }
    // The multiple of 640 x 448 nearest to the screen the window is on (the main screen before it
    // exists): the largest that fits, or one more when that is closer, which cuts a little off the
    // picture's edges.
    unsigned largestScale() const {
        MONITORINFO monitor{};monitor.cbSize=sizeof monitor;
        LONG width=GetSystemMetrics(SM_CXSCREEN),height=GetSystemMetrics(SM_CYSCREEN);
        if(hwnd_ && GetMonitorInfoA(MonitorFromWindow(shown(),MONITOR_DEFAULTTONEAREST),&monitor)) {width=monitor.rcMonitor.right-monitor.rcMonitor.left;height=monitor.rcMonitor.bottom-monitor.rcMonitor.top;}
        return picture_layout::nearestScale(width,height,LONG(pictureWidth(640,448)),448);
    }
    // The window's size as a multiple of 640 x 448, or the whole screen without a border.
    void setLayout(unsigned scale,bool fullscreen) {
        if(scale==scale_ && fullscreen==fullscreen_)return;
        scale_=scale;fullscreen_=fullscreen;
        if(hwnd_)applyLayout();
    }
    // The height the picture takes in the window when it fills it at its proportions (the renderer picks
    // its scanout's resolution by it).
    unsigned fittedHeight() const {
        const auto [width,height]=clientSize();
        return std::min<unsigned>(height,unsigned(std::uint64_t(width)*448/pictureWidth(640,448)));
    }
    // How often the screen the window is on shows a picture, a second; 60 where it does not say.
    double refreshRate() const {
        MONITORINFOEXW monitor{};monitor.cbSize=sizeof monitor;DEVMODEW mode{};mode.dmSize=sizeof mode;
        if(!GetMonitorInfoW(MonitorFromWindow(shown(),MONITOR_DEFAULTTONEAREST),&monitor) || !EnumDisplaySettingsW(monitor.szDevice,ENUM_CURRENT_SETTINGS,&mode) || mode.dmDisplayFrequency<2)return 60;
        return double(mode.dmDisplayFrequency);
    }
    // The pixels a renderer's picture of width x height takes in the window (what is drawn at its size is not scaled).
    std::pair<unsigned,unsigned> shownSize(unsigned width,unsigned height) const {
        const auto [w,h]=clientSize();const auto at=placement(LONG(w),LONG(h),width?width:640,height?height:448);
        return {unsigned(std::max(at.width,1)),unsigned(std::max(at.height,1))};
    }
    // The client area in pixels (640 x 448 times the scale before the window exists).
    std::pair<unsigned,unsigned> clientSize() const {
        RECT client{0,0,LONG(pictureWidth(640*scale_,448*scale_)),LONG(448*scale_)};
        if(hwnd_)GetClientRect(hwnd_,&client);
        return {unsigned(std::max<LONG>(client.right,1)),unsigned(std::max<LONG>(client.bottom,1))};
    }
    void pump() {
        MSG msg;
        // Windows keeps the thread in its own loop while the window is dragged or resized: not a stall.
        const stall_watchdog::Paused waiting;
        UINT last=0;const auto began=std::chrono::steady_clock::now();
        while(PeekMessageA(&msg,nullptr,0,0,PM_REMOVE)) {last=msg.message;TranslateMessage(&msg);DispatchMessageA(&msg);}
        // The watchdog does not see this wait: for the run's log.
        if(const auto took=std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count();took>=0.5)
            std::fprintf(stderr,"Windows kept the game for %.1f s in the window's messages (the last one 0x%X).\n",took,last);
    }
    void waitUntilClosed() {
        MSG msg;
        while(hwnd_ && !closed_ && GetMessageA(&msg,nullptr,0,0)>0) {TranslateMessage(&msg);DispatchMessageA(&msg);}
    }
    // Called every 100 ms while Windows keeps the thread in a loop of its own (the window dragged or resized, its system menu
    // open), where no picture and no field come; false ends that loop. An online battle keeps its connection so.
    std::function<bool()> while_held;
    bool closed() const {return closed_;}
    bool focused() const {return hwnd_ && GetForegroundWindow()==shown();} // Input is taken only then.
    // Brings the window forward where Windows allows it, and flashes it in the taskbar until it has the focus (an online
    // battle connected while the player was in a chat).
    void attention() {
        if(!hwnd_)return;
        if(IsIconic(shown()))ShowWindow(shown(),SW_RESTORE); // Minimized: it would say what it has to say to nobody.
        if(focused())return;
        SetForegroundWindow(shown());
        FLASHWINFO flash{sizeof flash,shown(),FLASHW_ALL|FLASHW_TIMERNOFG,0,0};FlashWindowEx(&flash);
    }
    bool opened() const {return hwnd_!=nullptr;}
    HWND handle() const {return hwnd_?shown():nullptr;} // For dialogs that belong to the window.
    // Hides the window, or shows it again in front.
    void setVisible(bool visible) {
        if(!hwnd_)return;
        ShowWindow(shown(),visible?SW_SHOW:SW_HIDE);
        if(visible)SetForegroundWindow(shown());
    }
    // The window's top left corner on the screen, for the next window to open in the same place.
    std::optional<POINT> position() const {
        RECT at;
        if(!hwnd_ || !GetWindowRect(shown(),&at))return std::nullopt;
        return POINT{at.left,at.top};
    }
private:
    Scaling scaling_;HWND hwnd_=nullptr;bool closed_=false;DisplayFrame frame_;
    unsigned scale_=2;bool fullscreen_=false,widescreen_=false;std::string title_,status_;
    WindowPresenter* presenter_=nullptr;
    std::unique_ptr<PictureWindow> picture_;bool on_picture_=false,unseen_=false; // Kept once made: the presenter's swapchain may still belong to it.
    HWND shown() const {return on_picture_?picture_->handle():hwnd_;} // The window the player sees.
    std::string status_drawn_;DisplayFrame status_image_; // The status text as a picture, for the presenter.
    bool covered_=false;DisplayFrame cover_; // setCovered: black at the game's size.
    void setTitle(const std::string& title) {if(title!=title_) {title_=title;SetWindowTextA(hwnd_,title.c_str());}}
    WindowPresenter::Rect placement(LONG client_width,LONG client_height,unsigned width,unsigned height) const {
        return picture_layout::placement(client_width,client_height,width,height,widescreen_,scaling_==Scaling::Integer && !fullscreen_);
    }
    void showOnGpu(const DisplayFrame* frame,unsigned width,unsigned height,bool layout_only=false) {
        RECT client;GetClientRect(shown(),&client);
        if(client.right<=0 || client.bottom<=0 || !width || !height)return; // Minimized.
        const auto at=placement(client.right,client.bottom,width,height);
        if(status_!=status_drawn_) {status_drawn_=status_;status_image_=drawStatus(status_);}
        // Whole multiples keep pixels as blocks; any other stretch (widescreen, scaling off) is filtered.
        const bool smooth=at.width%int(width) || at.height%int(height);
        const WindowPresenter::Rect status_at{at.x+6,at.y+4,int(status_image_.width),int(status_image_.height)};
        if(layout_only)presenter_->layout(shown(),at,unsigned(client.right),unsigned(client.bottom),smooth,status_image_,status_at);
        else presenter_->show(shown(),frame,at,unsigned(client.right),unsigned(client.bottom),smooth,status_image_,status_at);
    }
    // The status text as the GDI path draws it (yellow on black), as a picture.
    static DisplayFrame drawStatus(const std::string& text) {
        DisplayFrame image;
        if(text.empty())return image;
        HDC screen=GetDC(nullptr);HDC dc=CreateCompatibleDC(screen);ReleaseDC(nullptr,screen);
        SIZE size{};GetTextExtentPoint32A(dc,text.c_str(),int(text.size()),&size);
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(bi.bmiHeader);bi.bmiHeader.biWidth=std::max<LONG>(size.cx,1);
        bi.bmiHeader.biHeight=-std::max<LONG>(size.cy,1);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        void* bits=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bitmap) {DeleteDC(dc);return image;}
        const auto old=SelectObject(dc,bitmap);
        SetBkMode(dc,OPAQUE);SetBkColor(dc,RGB(0,0,0));SetTextColor(dc,RGB(255,255,0));
        TextOutA(dc,0,0,text.c_str(),int(text.size()));GdiFlush();
        image.width=unsigned(bi.bmiHeader.biWidth);image.height=unsigned(-bi.bmiHeader.biHeight);
        const auto* pixels=static_cast<const std::uint32_t*>(bits);
        image.bgra.assign(pixels,pixels+std::size_t(image.width)*image.height);
        for(auto& p:image.bgra)p|=0xFF000000u;
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
        return image;
    }
    unsigned pictureWidth(unsigned width,unsigned height) const {return picture_layout::shownWidth(width,height,widescreen_);}
    void applyLayout() {
        if(fullscreen_) {
            MONITORINFOEXA monitor{};monitor.cbSize=sizeof monitor;GetMonitorInfoA(MonitorFromWindow(shown(),MONITOR_DEFAULTTONEAREST),&monitor);
            if(unseen_) { // A test run stays outside every screen.
                RECT at;GetWindowRect(hwnd_,&at);OffsetRect(&monitor.rcMonitor,at.left-monitor.rcMonitor.left,at.top-monitor.rcMonitor.top);
            }
            const bool picture=presenter_!=nullptr;
            if(!picture && on_picture_) {on_picture_=false;picture_->hide();}
            SetWindowLongPtrA(hwnd_,GWL_STYLE,picture?WS_POPUP:WS_POPUP|WS_VISIBLE);
            // Above the taskbar while in front (frontmost): the taskbar is always on top, and Windows did not always
            // push it below the game's window; shown over the game it made Windows compose every picture, and 29 to 31%
            // of them were never shown on a 144 Hz display (the user saw the taskbar on top, 2026-12-10).
            SetWindowPos(hwnd_,frontmost(),monitor.rcMonitor.left,monitor.rcMonitor.top,monitor.rcMonitor.right-monitor.rcMonitor.left,
                monitor.rcMonitor.bottom-monitor.rcMonitor.top,SWP_FRAMECHANGED|(picture?SWP_HIDEWINDOW|SWP_NOACTIVATE:0));
            if(picture) {
                if(!picture_)picture_=std::make_unique<PictureWindow>(hwnd_,monitor.rcMonitor,unseen_);
                picture_->show(monitor.rcMonitor);on_picture_=true;
            }
            // Which screen it fills (with two screens Windows opens a window where the user works): the display's way
            // of showing it (flipped directly or composed) is measured per screen (docs/plans/graphics/HIGH_FRAME_RATE_PLAN.md).
            std::fprintf(stderr,"Viewer: fullscreen on %s (%ld x %ld at %ld,%ld)\n",monitor.szDevice,monitor.rcMonitor.right-monitor.rcMonitor.left,
                monitor.rcMonitor.bottom-monitor.rcMonitor.top,monitor.rcMonitor.left,monitor.rcMonitor.top);
        } else {
            RECT r{0,0,LONG(pictureWidth(640*scale_,448*scale_)),LONG(448*scale_)};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
            SetWindowLongPtrA(hwnd_,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);
            RECT at;GetWindowRect(shown(),&at);
            MONITORINFO monitor{};monitor.cbSize=sizeof monitor;GetMonitorInfoA(MonitorFromWindow(shown(),MONITOR_DEFAULTTONEAREST),&monitor);
            const RECT& free=monitor.rcWork; // Without the taskbar.
            const auto [x,y]=picture_layout::inside(at.left,at.top,r.right-r.left,r.bottom-r.top,free.left,free.top,free.right,free.bottom);
            SetWindowPos(hwnd_,HWND_NOTOPMOST,unseen_?at.left:x,unseen_?at.top:y,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_SHOWWINDOW|(unseen_?SWP_NOACTIVATE:0));
            if(on_picture_) {on_picture_=false;if(!unseen_)SetForegroundWindow(hwnd_);picture_->hide();} // In this order the focus stays with the game.
        }
    }
    // Fullscreen and in front: always on top (above the taskbar); otherwise an ordinary window.
    HWND frontmost() const {return fullscreen_ && GetForegroundWindow()==hwnd_?HWND_TOPMOST:HWND_NOTOPMOST;}
    void create() {
        SetProcessDPIAware(); // One picture pixel is a whole number of screen pixels; the system does not rescale the window.
        WNDCLASSA wc{};wc.lpfnWndProc=&ViewerWindow::proc;wc.hInstance=GetModuleHandleA(nullptr);
        wc.lpszClassName="LostCourageWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        wc.hIcon=LoadIconA(wc.hInstance,MAKEINTRESOURCEA(1)); // The program's icon (runtime/host/lost_courage.rc).
        RegisterClassA(&wc);
        RECT r{0,0,LONG(pictureWidth(640*scale_,448*scale_)),LONG(448*scale_)};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
        // BT2_WINDOW_AT=<x>,<y>: the window's top left corner on the screen, and with it the screen that a fullscreen
        // window fills. Outside every screen (test runs): it takes no focus and is not in the taskbar.
        int x=CW_USEDEFAULT,y=CW_USEDEFAULT;
        if(const char* at=std::getenv("BT2_WINDOW_AT")) {int ax=0,ay=0;if(std::sscanf(at,"%d,%d",&ax,&ay)==2) {x=ax;y=ay;}}
        const RECT place{x,y,x+r.right-r.left,y+r.bottom-r.top};
        const bool unseen=unseen_=x!=CW_USEDEFAULT && !MonitorFromRect(&place,MONITOR_DEFAULTTONULL);
        hwnd_=CreateWindowExA(unseen?WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE:0,wc.lpszClassName,"Lost Courage",WS_OVERLAPPEDWINDOW|(unseen || (fullscreen_ && presenter_)?0:WS_VISIBLE),x,y,
            r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,this);
        if(!hwnd_)throw std::runtime_error("Viewer window creation failed");
        if(unseen && !(fullscreen_ && presenter_))ShowWindow(hwnd_,SW_SHOWNOACTIVATE);
        SetWindowLongPtrA(hwnd_,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        if(fullscreen_)applyLayout();
    }
    void paint(HDC dc) {
        if(presenter_)return; // The presenter draws the window.
        RECT client;GetClientRect(hwnd_,&client);
        if(frame_.bgra.empty()) {FillRect(dc,&client,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));return;}
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(bi.bmiHeader);bi.bmiHeader.biWidth=LONG(frame_.width);
        bi.bmiHeader.biHeight=-LONG(frame_.height);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        // The picture keeps its shape in every window: whole multiples of its size, or the largest
        // size of the same proportions that fits; the rest of the window is black.
        const auto at=placement(client.right,client.bottom,frame_.width,frame_.height);
        const int x=at.x,y=at.y,w=at.width,h=at.height;
        // Black only the borders around the frame: clearing the whole client area first made every
        // presented frame flash black briefly (flicker).
        const auto black=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        const RECT borders[4]={{0,0,client.right,y},{0,y+h,client.right,client.bottom},{0,y,x,y+h},{x+w,y,client.right,y+h}};
        for(const auto& border:borders)if(border.right>border.left && border.bottom>border.top)FillRect(dc,&border,black);
        // Pixels are copied, also where the stretch is not a whole multiple (widescreen, scaling off):
        // GDI's filtered stretch (HALFTONE) took about 12 ms per picture at 1592 x 896.
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,x,y,w,h,0,0,int(frame_.width),int(frame_.height),frame_.bgra.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        if(!status_.empty()) {
            SetBkMode(dc,OPAQUE);SetBkColor(dc,RGB(0,0,0));SetTextColor(dc,RGB(255,255,0));
            TextOutA(dc,x+6,y+4,status_.c_str(),int(status_.size()));
        }
    }
    static constexpr UINT_PTR held_timer=1;
    static LRESULT CALLBACK proc(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
        auto* self=reinterpret_cast<ViewerWindow*>(GetWindowLongPtrA(hwnd,GWLP_USERDATA));
        switch(message) {
        case WM_PAINT: {PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);if(self)self->paint(dc);EndPaint(hwnd,&ps);return 0;}
        case WM_ERASEBKGND: return 1;
        case WM_ACTIVATE: // Fullscreen: on top while in front, an ordinary window once another one is (frontmost).
            drop_log.frontChanged();
            if(self && self->fullscreen_)
                SetWindowPos(hwnd,LOWORD(w)!=WA_INACTIVE?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            return DefWindowProcA(hwnd,message,w,l);
        case WM_ENTERSIZEMOVE:case WM_ENTERMENULOOP: SetTimer(hwnd,held_timer,100,nullptr);return 0;
        case WM_EXITSIZEMOVE:case WM_EXITMENULOOP: KillTimer(hwnd,held_timer);return 0;
        case WM_TIMER:
            if(w!=held_timer)return DefWindowProcA(hwnd,message,w,l);
            if(self && self->while_held && !self->while_held()) {KillTimer(hwnd,held_timer);EndMenu();SendMessageA(hwnd,WM_CANCELMODE,0,0);}
            return 0;
        case WM_GETMINMAXINFO: { // A window may be larger than the screen (a size chosen as a multiple).
            auto* limits=reinterpret_cast<MINMAXINFO*>(l);limits->ptMaxTrackSize.x=limits->ptMaxTrackSize.y=32000;return 0;
        }
        // Closing (Alt+F4, the close box) only marks the window closed: the GPU presenter's swapchain and the picture it may
        // be presenting belong to it, and the renderer's GS thread waits while a picture is presented, so destroying it
        // here left a present that never finished and the run's end waiting for it until the stall watchdog ended the
        // run as stalled. The window goes when its owner ends (~ViewerWindow), after the presenter.
        case WM_CLOSE: if(self)self->closed_=true;else DestroyWindow(hwnd);return 0;
        case WM_DESTROY: if(self)self->hwnd_=nullptr;return 0;
        default: return DefWindowProcA(hwnd,message,w,l);
        }
    }
};
#else
#include "linux/viewer_window.h"
#endif
