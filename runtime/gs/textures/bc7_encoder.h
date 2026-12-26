// RGBA pixels as BC7 blocks, all in its mode 6: two colours with alpha for each 4 x 4 pixels and 16 steps between them. The renderer takes
// a compressed image, and only that, for a replacement at a size of its own (parallel_gs_texture_replacement.patch of BT2-Recomp).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bc7_encoder {
using Pixel=std::array<float,4>;
inline constexpr std::array<int,16> steps{0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};

inline void encodeBlock(const std::array<Pixel,16>& pixels,std::uint8_t* out) {
    Pixel mean{};
    for(const auto& p:pixels)for(int i=0;i<4;++i)mean[i]+=p[i]/16;
    // The line the colours lie along: their covariance's main axis.
    float spread[4][4]{};
    for(const auto& p:pixels)for(int i=0;i<4;++i)for(int j=0;j<4;++j)spread[i][j]+=(p[i]-mean[i])*(p[j]-mean[j]);
    int widest=0;for(int i=1;i<4;++i)if(spread[i][i]>spread[widest][widest])widest=i;
    Pixel axis;for(int i=0;i<4;++i)axis[i]=spread[widest][i];
    for(int turn=0;turn<6;++turn) {
        Pixel next{};float size=0;
        for(int i=0;i<4;++i) {for(int j=0;j<4;++j)next[i]+=spread[i][j]*axis[j];size+=next[i]*next[i];}
        if(size<1e-6f)break;
        for(int i=0;i<4;++i)axis[i]=next[i]/std::sqrt(size);
    }
    float length=0;for(float v:axis)length+=v*v;
    float low=0,high=0;
    if(length>1e-6f)for(const auto& p:pixels) {
        float at=0;for(int i=0;i<4;++i)at+=(p[i]-mean[i])*axis[i]/length;
        low=std::min(low,at);high=std::max(high,at);
    }
    // Ends of 7 bits and a shared lowest bit, left 0: so 0 and 128, the PS2's clear and opaque, are exact.
    std::array<std::array<int,4>,2> ends;
    for(int i=0;i<4;++i) {
        ends[0][i]=std::clamp(int(std::lround((mean[i]+axis[i]*low)/2)),0,127);
        ends[1][i]=std::clamp(int(std::lround((mean[i]+axis[i]*high)/2)),0,127);
    }
    std::array<int,16> index{};
    for(int n=0;n<16;++n) {
        float best=1e30f;
        for(int s=0;s<16;++s) {
            float off=0;
            for(int i=0;i<4;++i) {const float d=float((ends[0][i]*2*(64-steps[s])+ends[1][i]*2*steps[s]+32)>>6)-pixels[n][i];off+=d*d;}
            if(off<best) {best=off;index[n]=s;}
        }
    }
    if(index[0]>=8) {std::swap(ends[0],ends[1]);for(auto& s:index)s=15-s;} // The first index has no highest bit.
    std::fill_n(out,16,std::uint8_t(0));
    unsigned at=0;
    const auto put=[&](unsigned value,unsigned bits){for(unsigned b=0;b<bits;++b,++at)if(value>>b&1)out[at/8]|=std::uint8_t(1u<<(at%8));};
    put(1u<<6,7);
    for(int i=0;i<4;++i) {put(unsigned(ends[0][i]),7);put(unsigned(ends[1][i]),7);}
    put(0,2);
    for(int n=0;n<16;++n)put(unsigned(index[n]),n==0?3:4);
}

// `pixels`: red in the low byte; `width` and `height` multiples of 4.
inline std::vector<std::uint8_t> encode(const std::vector<std::uint32_t>& pixels,unsigned width,unsigned height) {
    std::vector<std::uint8_t> out(std::size_t(width)*height);
    for(unsigned y=0;y<height;y+=4)for(unsigned x=0;x<width;x+=4) {
        std::array<Pixel,16> block;
        for(unsigned n=0;n<16;++n) {
            const auto p=pixels[std::size_t(y+n/4)*width+x+n%4];
            for(unsigned i=0;i<4;++i)block[n][i]=float(p>>(8*i)&255);
        }
        encodeBlock(block,&out[(std::size_t(y/4)*(width/4)+x/4)*16]);
    }
    return out;
}
}
