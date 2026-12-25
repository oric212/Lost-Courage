// Painter (host/painter.h) drawn by our own code: every shape says how much of a pixel it covers, and the pixel is mixed
// by that. Text comes from linux/truetype.h; without any font the menus have shapes only, which the log says.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include "host/utf8.h"
#include "linux/truetype.h"

class Painter {
    struct Face {double size;std::unordered_map<char32_t,TrueType::Glyph> glyphs;};
public:
    using Font=Face*;using Colour=std::uint32_t;struct Point {long x,y;}; // Colours: 0x00RRGGBB, as the pixels.
    static constexpr Colour colour(int r,int g,int b) {return Colour(std::uint8_t(r))<<16|Colour(std::uint8_t(g))<<8|Colour(std::uint8_t(b));}
    Painter(unsigned width,unsigned height):width_(int(width)),height_(int(height)),pixels_(std::size_t(width)*height) {
        if(static bool told=false;!TrueType::system() && !std::exchange(told,true))
            std::cerr<<"Menus without text: no TrueType font found under /usr/share/fonts; BT2_FONT=<file> names one"<<std::endl;
    }
    std::uint32_t* pixels() {return pixels_.data();}
    static Font font(int size) {return new Face{double(size),{}};}
    static void release(Font font) {delete font;}

    // (x, y) is the top left corner of the text's line.
    void text(const std::string& s,int x,int y,Font font,Colour colour) {
        const auto* const type=TrueType::system();
        if(!type)return;
        double pen=x;const int base=y+int(std::lround(type->ascent(font->size)));
        for(const char32_t c:charactersOf(s)) {
            const auto& glyph=glyphOf(*type,*font,c);
            const int left=int(std::lround(pen))+glyph.left,top=base+glyph.top;
            for(unsigned gy=0;gy<glyph.height;++gy)for(unsigned gx=0;gx<glyph.width;++gx)
                mix(left+int(gx),top+int(gy),colour,glyph.cover[std::size_t(gy)*glyph.width+gx]/255.0);
            pen+=std::round(glyph.advance); // Whole pixels, so that a text is as wide wherever it stands.
        }
    }
    int extent(const std::string& s,Font font) {
        const auto* const type=TrueType::system();
        double width=0;
        if(type)for(const char32_t c:charactersOf(s))width+=std::round(glyphOf(*type,*font,c).advance);
        return int(width);
    }
    static int lineHeight(Font font) {const auto* const type=TrueType::system();return type?int(std::ceil(type->height(font->size))):0;}

    void polygon(const Point* points,int count,Colour colour) { // Convex, either way round.
        double area=0;long x0=points[0].x,x1=x0,y0=points[0].y,y1=y0;
        for(int n=0;n<count;++n) {
            const auto& a=points[n];const auto& b=points[(n+1)%count];
            area+=double(a.x*b.y-b.x*a.y);
            x0=std::min(x0,a.x);x1=std::max(x1,a.x);y0=std::min(y0,a.y);y1=std::max(y1,a.y);
        }
        cover(int(x0)-1,int(y0)-1,int(x1)+1,int(y1)+1,colour,[&](double x,double y) {
            double inside=1e9; // The distance to the nearest edge, inside positive.
            for(int n=0;n<count;++n) {
                const auto& a=points[n];const auto& b=points[(n+1)%count];
                const double dx=double(b.x-a.x),dy=double(b.y-a.y),length=std::hypot(dx,dy);
                if(length>0)inside=std::min(inside,(dx*(y-double(a.y))-dy*(x-double(a.x)))/length*(area>0?1:-1));
            }
            return inside;
        });
    }
    void disc(int x0,int y0,int x1,int y1,Colour colour) {
        cover(x0-1,y0-1,x1+1,y1+1,colour,[&](double x,double y){return -outside(x0,y0,x1,y1,x,y);});
    }
    void circle(int x0,int y0,int x1,int y1,int thick,Colour colour) {
        cover(x0-thick,y0-thick,x1+thick,y1+thick,colour,[&](double x,double y){return thick/2.0-std::abs(outside(x0,y0,x1,y1,x,y));});
    }
    void line(int x0,int y0,int x1,int y1,int thick,Colour colour) {
        const double dx=x1-x0,dy=y1-y0,square=dx*dx+dy*dy;
        cover(std::min(x0,x1)-thick,std::min(y0,y1)-thick,std::max(x0,x1)+thick,std::max(y0,y1)+thick,colour,[&](double x,double y) {
            const double t=square>0?std::clamp(((x-x0)*dx+(y-y0)*dy)/square,0.0,1.0):0;
            return thick/2.0-std::hypot(x-x0-t*dx,y-y0-t*dy);
        });
    }
private:
    // How far (x, y) lies outside the ellipse in the box, near its edge.
    static double outside(int x0,int y0,int x1,int y1,double x,double y) {
        const double rx=(x1-x0)/2.0,ry=(y1-y0)/2.0;
        if(rx<=0 || ry<=0)return 1e9;
        return (std::hypot((x-(x0+x1)/2.0)/rx,(y-(y0+y1)/2.0)/ry)-1)*std::min(rx,ry);
    }
    template<class Inside> void cover(int x0,int y0,int x1,int y1,Colour colour,Inside inside) {
        for(int y=std::max(y0,0);y<std::min(y1+1,height_);++y)for(int x=std::max(x0,0);x<std::min(x1+1,width_);++x)
            mix(x,y,colour,std::clamp(inside(x+0.5,y+0.5)+0.5,0.0,1.0));
    }
    void mix(int x,int y,Colour colour,double part) {
        if(part<=0 || x<0 || y<0 || x>=width_ || y>=height_)return;
        auto& under=pixels_[std::size_t(y)*std::size_t(width_)+std::size_t(x)];
        const auto channel=[&](unsigned shift) {
            const double a=under>>shift&255,b=colour>>shift&255;
            return std::uint32_t(a+(b-a)*part+0.5)<<shift;
        };
        under=channel(0)|channel(8)|channel(16);
    }
    static const TrueType::Glyph& glyphOf(const TrueType& type,Face& face,char32_t c) {
        const auto [at,added]=face.glyphs.try_emplace(c);
        if(added)at->second=type.draw(c,face.size);
        return at->second;
    }
    int width_,height_;std::vector<std::uint32_t> pixels_;
};
