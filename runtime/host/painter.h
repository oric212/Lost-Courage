// The drawing surface of the menus and the status line: text in the system's font, filled shapes and lines, and its
// pixels (0x00RRGGBB) for everything the menus mix by themselves. Windows draws with GDI, Linux with code of our own.
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <stdexcept>
#include <string>
#include "host/utf8.h"

class Painter {
public:
    using Font=HFONT;using Colour=COLORREF;using Point=POINT;
    static constexpr Colour colour(int r,int g,int b) {return Colour(BYTE(r)|WORD(BYTE(g))<<8|DWORD(BYTE(b))<<16);}
    Painter(unsigned width,unsigned height) {
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(bi.bmiHeader);bi.bmiHeader.biWidth=LONG(width);bi.bmiHeader.biHeight=-LONG(height);
        bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        dc_=CreateCompatibleDC(nullptr);void* bits=nullptr;
        bitmap_=CreateDIBSection(dc_,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc_ || !bitmap_)throw std::runtime_error("Menu drawing surface could not be created");
        bits_=static_cast<std::uint32_t*>(bits);old_=SelectObject(dc_,bitmap_);
        SetBkMode(dc_,TRANSPARENT);
    }
    ~Painter() {SelectObject(dc_,old_);DeleteDC(dc_);DeleteObject(bitmap_);}
    Painter(const Painter&)=delete;
    Painter& operator=(const Painter&)=delete;
    std::uint32_t* pixels() {return bits_;}
    static Font font(int size) {
        return CreateFontA(-size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,"Segoe UI");
    }
    static void release(Font font) {if(font)DeleteObject(font);}
    void text(const std::string& s,int x,int y,Font font,Colour colour) {
        SelectObject(dc_,font);const std::wstring wide=wideFromUtf8(s);
        SetTextColor(dc_,colour);TextOutW(dc_,x,y,wide.c_str(),int(wide.size()));
    }
    int extent(const std::string& s,Font font) {
        const std::wstring wide=wideFromUtf8(s);SelectObject(dc_,font);
        SIZE size{};GetTextExtentPoint32W(dc_,wide.c_str(),int(wide.size()),&size);return size.cx;
    }
    void polygon(const Point* points,int count,Colour colour) {
        const HBRUSH brush=CreateSolidBrush(colour);const HGDIOBJ old_brush=SelectObject(dc_,brush),old_pen=SelectObject(dc_,GetStockObject(NULL_PEN));
        Polygon(dc_,points,count);
        SelectObject(dc_,old_brush);SelectObject(dc_,old_pen);DeleteObject(brush);
    }
    void disc(int x0,int y0,int x1,int y1,Colour colour) {
        const HBRUSH brush=CreateSolidBrush(colour);const HGDIOBJ old_brush=SelectObject(dc_,brush),old_pen=SelectObject(dc_,GetStockObject(NULL_PEN));
        Ellipse(dc_,x0,y0,x1,y1);
        SelectObject(dc_,old_brush);SelectObject(dc_,old_pen);DeleteObject(brush);
    }
    void circle(int x0,int y0,int x1,int y1,int thick,Colour colour) {
        const HPEN pen=CreatePen(PS_SOLID,thick,colour);const HGDIOBJ old_pen=SelectObject(dc_,pen),old_brush=SelectObject(dc_,GetStockObject(NULL_BRUSH));
        Ellipse(dc_,x0,y0,x1,y1);
        SelectObject(dc_,old_pen);SelectObject(dc_,old_brush);DeleteObject(pen);
    }
    void line(int x0,int y0,int x1,int y1,int thick,Colour colour) {
        const HPEN pen=CreatePen(PS_SOLID,thick,colour);const HGDIOBJ old_pen=SelectObject(dc_,pen);
        MoveToEx(dc_,x0,y0,nullptr);LineTo(dc_,x1,y1);
        SelectObject(dc_,old_pen);DeleteObject(pen);
    }
private:
    HDC dc_=nullptr;HBITMAP bitmap_=nullptr;HGDIOBJ old_=nullptr;std::uint32_t* bits_=nullptr;
};
#else
#include "linux/painter.h"
#endif
