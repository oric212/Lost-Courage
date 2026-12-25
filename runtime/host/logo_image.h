// The game's logo on an online battle's waiting screens (probe/online_session.cpp): a PNG with
// transparency, assets/logo.png next to the program, which the player adds: the build makes none.
// Read with the Windows imaging component and scaled with its high-quality filter to the size a
// screen needs; without the file the screen has no logo.
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <vector>
#pragma comment(lib,"windowscodecs.lib")

struct LogoImage {
    unsigned width=0,height=0;
    std::vector<std::uint32_t> bgra; // Premultiplied alpha.
    bool empty() const {return bgra.empty();}

    // The image in `path` scaled to fit `max_width` x `max_height` (keeping its shape); empty when
    // the file is missing or cannot be read.
    static LogoImage load(const std::filesystem::path& path,unsigned max_width,unsigned max_height) {
        LogoImage image;
        std::error_code error;
        if(!max_width || !max_height || !std::filesystem::is_regular_file(path,error))return image;
        const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        IWICImagingFactory* factory=nullptr;IWICBitmapDecoder* decoder=nullptr;IWICBitmapFrameDecode* frame=nullptr;
        IWICBitmapScaler* scaler=nullptr;IWICFormatConverter* converter=nullptr;
        UINT w=0,h=0;
        if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))
           && SUCCEEDED(factory->CreateDecoderFromFilename(path.wstring().c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))
           && SUCCEEDED(decoder->GetFrame(0,&frame)) && SUCCEEDED(frame->GetSize(&w,&h)) && w && h) {
            const double scale=std::min(double(max_width)/w,double(max_height)/h);
            const UINT sw=std::max(1u,UINT(w*scale+0.5)),sh=std::max(1u,UINT(h*scale+0.5));
            if(SUCCEEDED(factory->CreateBitmapScaler(&scaler)) && SUCCEEDED(scaler->Initialize(frame,sw,sh,WICBitmapInterpolationModeHighQualityCubic))
               && SUCCEEDED(factory->CreateFormatConverter(&converter))
               && SUCCEEDED(converter->Initialize(scaler,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0.0,WICBitmapPaletteTypeCustom))) {
                image.bgra.resize(std::size_t(sw)*sh);
                if(SUCCEEDED(converter->CopyPixels(nullptr,sw*4,UINT(image.bgra.size()*4),reinterpret_cast<BYTE*>(image.bgra.data())))) {image.width=sw;image.height=sh;}
                else image.bgra.clear();
            }
        }
        for(IUnknown* object:{static_cast<IUnknown*>(converter),static_cast<IUnknown*>(scaler),static_cast<IUnknown*>(frame),static_cast<IUnknown*>(decoder),static_cast<IUnknown*>(factory)})
            if(object)object->Release();
        if(SUCCEEDED(com))CoUninitialize();
        return image;
    }
};
#else
#include "linux/desktop.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <vector>

struct LogoImage {
    unsigned width=0,height=0;
    std::vector<std::uint32_t> bgra; // Premultiplied alpha.
    bool empty() const {return bgra.empty();}

    static LogoImage load(const std::filesystem::path& path,unsigned max_width,unsigned max_height) {
        LogoImage image;
        const auto from=max_width && max_height?desktop::readPng(path):desktop::Image{};
        if(from.bgra.empty())return image;
        const double scale=std::min(double(max_width)/from.width,double(max_height)/from.height);
        image.width=std::max(1u,unsigned(from.width*scale+0.5));image.height=std::max(1u,unsigned(from.height*scale+0.5));
        image.bgra.resize(std::size_t(image.width)*image.height);
        // Every pixel is the mean of the part of the image it covers, each pixel there by its share.
        const double step_x=double(from.width)/image.width,step_y=double(from.height)/image.height;
        for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x) {
            const double x0=x*step_x,x1=x0+step_x,y0=y*step_y,y1=y0+step_y;
            double sum[4]{},area=0;
            for(unsigned sy=unsigned(y0);sy<from.height && sy<y1;++sy)for(unsigned sx=unsigned(x0);sx<from.width && sx<x1;++sx) {
                const double part=(std::min(x1,sx+1.0)-std::max(x0,double(sx)))*(std::min(y1,sy+1.0)-std::max(y0,double(sy)));
                const std::uint32_t p=from.bgra[std::size_t(sy)*from.width+sx];
                const double alpha=part*(p>>24)/255.0;
                for(unsigned c=0;c<3;++c)sum[c]+=alpha*(p>>8*c&255);
                sum[3]+=part*(p>>24);area+=part;
            }
            auto& out=image.bgra[std::size_t(y)*image.width+x];
            for(unsigned c=0;c<4;++c)out|=std::uint32_t(std::clamp(sum[c]/area+0.5,0.0,255.0))<<8*c;
        }
        return image;
    }
};
#endif
