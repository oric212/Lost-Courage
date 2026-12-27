// ViewerWindow (host/viewer_window.h) on the Linux desktop. Without a GPU presenter the pictures are copied to the
// window by the processor.
#pragma once
#include "host/display_frame.h"
#include "host/painter.h"
#include "host/picture_layout.h"
#include "host/waiting.h"
#include "host/window_presenter.h"
#include "linux/desktop.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

class ViewerWindow {
public:
    enum class Scaling {Integer,Stretch};
    explicit ViewerWindow(Scaling scaling=Scaling::Integer):scaling_(scaling) {}
    void present(const DisplayFrame& frame,unsigned flip) {
        present(covered_?cover_:frame,"Lost Courage - frame "+std::to_string(flip)+(frame.unwritten?" (unwritten pixels)":""));
    }
    void setCovered(bool covered) {
        covered_=covered;
        if(covered && cover_.bgra.empty()) {cover_.width=640;cover_.height=448;cover_.bgra.assign(std::size_t(640)*448,0xFF000000u);}
    }
    bool covered() const {return covered_;}
    void present(const DisplayFrame& frame,const std::string& title) {
        if(closed())return;
        open(title);
        if(presenter_)showOnGpu(&frame,frame.width,frame.height);else {frame_=frame;draw();}
        pump();
    }
    void presentRendererAt(unsigned width,unsigned height,unsigned flip,std::chrono::steady_clock::time_point at) {
        if(presenter_)presenter_->presentAt(at);
        presentRenderer(width,height,flip);
    }
    void presentRenderer(unsigned width,unsigned height,unsigned flip) {
        if(!openForRenderer(flip))return;
        if(covered_)showOnGpu(&cover_,cover_.width,cover_.height);else showOnGpu(nullptr,width,height);
        pump();
    }
    void presentedElsewhere(unsigned width,unsigned height,unsigned flip) {
        if(!openForRenderer(flip))return;
        if(!covered_)showOnGpu(nullptr,width,height,true);
        pump();
    }
    void setFreeRun(bool free_run) {if(presenter_)presenter_->freeRun(free_run);}
    void setPresenter(WindowPresenter* presenter) {presenter_=presenter;}
    bool gpuPresented() const {return presenter_!=nullptr;}
    WindowPresenter::Presents presents() const {return presenter_?presenter_->presents():WindowPresenter::Presents{};}
    void setScaling(Scaling scaling) {scaling_=scaling;}
    void setWidescreen(bool widescreen) {
        if(widescreen==widescreen_)return;
        widescreen_=widescreen;applyLayout();
    }
    void setStatus(std::string text) {status_=std::move(text);}
    void showStatusNow(std::string text) {
        status_=std::move(text);
        if(window_) {
            drawStatus();
            if(presenter_)presenter_->showAgain(status_image_);else draw();
        }
        pump();
    }
    unsigned largestScale() const {
        const auto [width,height]=window_?window_->screen():desktop::mainScreen();
        return width && height?picture_layout::nearestScale(long(width),long(height),long(pictureWidth(640,448)),448):1;
    }
    void setLayout(unsigned scale,bool fullscreen) {
        if(scale==scale_ && fullscreen==fullscreen_)return;
        scale_=scale;fullscreen_=fullscreen;applyLayout();
    }
    unsigned fittedHeight() const {
        const auto [width,height]=clientSize();
        return std::min<unsigned>(height,unsigned(std::uint64_t(width)*448/pictureWidth(640,448)));
    }
    double refreshRate() const {return window_?window_->refreshRate():60;}
    std::pair<unsigned,unsigned> shownSize(unsigned width,unsigned height) const {
        const auto [w,h]=clientSize();const auto at=placement(w,h,width?width:640,height?height:448);
        return {unsigned(std::max(at.width,1)),unsigned(std::max(at.height,1))};
    }
    std::pair<unsigned,unsigned> clientSize() const {return window_?window_->pixels():std::pair{pictureWidth(640*scale_,448*scale_),448*scale_};}
    void pump() {desktop::pump();}
    void waitUntilClosed() {while(window_ && !closed()) {pump();sleepMs(10);}}
    bool closed() const {return window_ && window_->closeAsked();}
    bool focused() const {return window_ && window_->focused();}
    void attention() {if(window_ && !focused())window_->attention();}
    bool opened() const {return window_.has_value();}
    void* handle() {return window_?&*window_:nullptr;}
private:
    Scaling scaling_;std::optional<desktop::Window> window_;DisplayFrame frame_;
    unsigned scale_=2;bool fullscreen_=false,widescreen_=false;std::string title_,status_;
    WindowPresenter* presenter_=nullptr;
    std::string status_drawn_;DisplayFrame status_image_;
    bool covered_=false;DisplayFrame cover_;

    unsigned pictureWidth(unsigned width,unsigned height) const {return picture_layout::shownWidth(width,height,widescreen_);}
    WindowPresenter::Rect placement(unsigned client_width,unsigned client_height,unsigned width,unsigned height) const {
        return picture_layout::placement(long(client_width),long(client_height),width,height,widescreen_,scaling_==Scaling::Integer && !fullscreen_);
    }
    void open(const std::string& title) {
        if(!window_) {
            // BT2_WINDOW_AT=<x>,<y>: the window's place on the screen, where the desktop lets programs choose it (not on Wayland).
            std::optional<std::pair<int,int>> place;
            if(const char* at=std::getenv("BT2_WINDOW_AT")) {int x=0,y=0;if(std::sscanf(at,"%d,%d",&x,&y)==2)place={x,y};}
            const auto [width,height]=clientSize();
            window_.emplace("Lost Courage",width,height,presenter_!=nullptr,place);
            if(fullscreen_)applyLayout();
        }
        if(title!=title_) {title_=title;window_->title(title);}
    }
    bool openForRenderer(unsigned flip) {
        if(closed())return false;
        if(!presenter_)throw std::runtime_error("Viewer: the renderer's picture needs a GPU presenter");
        open("Lost Courage - frame "+std::to_string(flip));
        return true;
    }
    void applyLayout() {
        if(!window_)return;
        window_->fullscreen(fullscreen_);
        if(!fullscreen_) {window_->size(pictureWidth(640*scale_,448*scale_),448*scale_);return;}
        const auto [width,height]=window_->pixels();
        std::fprintf(stderr,"Viewer: fullscreen on %s (%u x %u)\n",window_->screenName().c_str(),width,height);
    }
    void showOnGpu(const DisplayFrame* frame,unsigned width,unsigned height,bool layout_only=false) {
        const auto [client_width,client_height]=window_->pixels();
        if(!width || !height)return;
        const auto at=placement(client_width,client_height,width,height);
        drawStatus();
        // Whole multiples keep pixels as blocks; any other stretch is filtered.
        const bool smooth=at.width%int(width) || at.height%int(height);
        const WindowPresenter::Rect status_at{at.x+6,at.y+4,int(status_image_.width),int(status_image_.height)};
        if(layout_only)presenter_->layout(handle(),at,client_width,client_height,smooth,status_image_,status_at);
        else presenter_->show(handle(),frame,at,client_width,client_height,smooth,status_image_,status_at);
    }
    void draw() {
        if(frame_.bgra.empty())return;
        const auto [client_width,client_height]=window_->pixels();
        const auto at=placement(client_width,client_height,frame_.width,frame_.height);
        drawStatus();
        window_->draw({frame_.bgra.data(),frame_.width,frame_.height},{at.x,at.y,at.width,at.height},
                      {status_image_.bgra.data(),status_image_.width,status_image_.height},at.x+6,at.y+4);
    }
    // The status text, yellow on black, as a picture; kept while it stays the same.
    void drawStatus() {
        if(status_==status_drawn_)return;
        status_drawn_=status_;status_image_={};
        if(status_.empty())return;
        const auto font=Painter::font(14);
        const unsigned width=unsigned(Painter(1,1).extent(status_,font)),height=unsigned(Painter::lineHeight(font));
        if(width && height) {
            Painter painter(width,height);
            painter.text(status_,0,0,font,Painter::colour(255,255,0));
            status_image_.width=width;status_image_.height=height;
            status_image_.bgra.assign(painter.pixels(),painter.pixels()+std::size_t(width)*height);
            for(auto& p:status_image_.bgra)p|=0xFF000000u;
        }
        Painter::release(font);
    }
};
