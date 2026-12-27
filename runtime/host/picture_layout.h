// Where a picture goes in a window, and how large a window is.
#pragma once
#include "host/window_presenter.h"
#include <algorithm>
#include <cstdint>
#include <utility>

namespace picture_layout {
// The shown width of a picture: its own (one pixel for one pixel at scale 1), or 16:9 of its height.
inline unsigned shownWidth(unsigned width,unsigned height,bool widescreen) {return widescreen?(height*16+4)/9:width;}

// Where a picture of width x height goes in a client area: with `whole`, whole multiples of its shown size; otherwise
// (or for a picture larger than the window) the largest size of its shown proportions that fits; centred.
inline WindowPresenter::Rect placement(long client_width,long client_height,unsigned width,unsigned height,bool widescreen,bool whole) {
    const long shown_width=long(shownWidth(width,height,widescreen)),shown_height=long(height);
    // In widescreen the width of a multiple is 16:9 of its height, so a super-sampled picture
    // (1280 x 896) fills the same window as the game's (640 x 448) at half the multiple.
    const int scale=int(client_height/shown_height);
    int w,h;
    if(whole && scale>=1 && shown_width<=client_width) {
        int fitting=scale;
        while(fitting>1 && long(shownWidth(width*fitting,height*fitting,widescreen))>client_width)--fitting;
        w=int(shownWidth(width*fitting,height*fitting,widescreen));h=int(shown_height)*fitting;
    } else if(std::int64_t(client_width)*shown_height<=std::int64_t(client_height)*shown_width) {
        w=std::max(1,int(client_width));h=std::max(1,int(std::int64_t(client_width)*shown_height/shown_width));
    } else {
        h=std::max(1,int(client_height));w=std::max(1,int(std::int64_t(client_height)*shown_width/shown_height));
    }
    return {int(client_width-w)/2,int(client_height-h)/2,w,h};
}

// Where a window goes so that it lies on its monitor (whose corners may be negative: left of or above the main one); one
// larger than the monitor starts at its top left corner.
inline std::pair<long,long> inside(long x,long y,long width,long height,long left,long top,long right,long bottom) {
    return {std::max(left,std::min(x,right-width)),std::max(top,std::min(y,bottom-height))};
}

// The multiple of a picture's size nearest to a screen's: the tighter of the two directions, rounded.
inline unsigned nearestScale(long width,long height,long picture_width,long picture_height) {
    const bool by_width=std::int64_t(width)*picture_height<=std::int64_t(height)*picture_width;
    const long have=by_width?width:height,unit=by_width?picture_width:picture_height;
    return unsigned(std::max<long>(1,(have+unit/2)/unit));
}
}
