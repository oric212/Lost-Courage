#include "gs/textures/picture_sharpener.h"
#include "host/thread_priority.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <thread>

namespace picture_sharpener {
namespace {
using Colour=std::array<float,4>; // Red, green and blue times alpha, and alpha: 0 to 1.
template<class T> struct Plane {
    int width,height;std::vector<T> at;
    Plane(int w,int h):width(w),height(h),at(std::size_t(w)*h) {}
    T& operator()(int x,int y) {return at[std::size_t(y)*width+x];}
    const T& clamped(int x,int y) const {return at[std::size_t(std::clamp(y,0,height-1))*width+std::clamp(x,0,width-1)];}
};
template<std::size_t N> void add(std::array<float,N>& a,const std::array<float,N>& b,float k) {for(std::size_t i=0;i<N;++i)a[i]+=b[i]*k;}

// `row(y)` for every row, on a few threads.
template<class F> void rows(int height,const F& row) {
    constexpr int threads=4;
    const auto part=[&](int n){for(int y=height*n/threads;y<height*(n+1)/threads;++y)row(y);};
    std::array<std::jthread,threads-1> others;
    for(int n=1;n<threads;++n)others[n-1]=std::jthread([&part,n]{giveWayToTheGameIfSharing();part(n);});
    part(0);
}

// Between the pixels, by a Catmull-Rom curve.
Colour sample(const Plane<Colour>& p,float x,float y) {
    const float fx=std::floor(x),fy=std::floor(y);
    const auto weights=[](float t) {
        return std::array<float,4>{-.5f*t+t*t-.5f*t*t*t,1-2.5f*t*t+1.5f*t*t*t,.5f*t+2*t*t-1.5f*t*t*t,-.5f*t*t+.5f*t*t*t};
    };
    const auto wx=weights(x-fx),wy=weights(y-fy);
    Colour out{};
    const int left=int(fx)-1,top=int(fy)-1;
    if(left>=0 && top>=0 && left+4<=p.width && top+4<=p.height) {
        for(int j=0;j<4;++j) {
            const Colour* at=&p.at[std::size_t(top+j)*p.width+left];
            for(int i=0;i<4;++i)add(out,at[i],wx[i]*wy[j]);
        }
    } else for(int j=0;j<4;++j)for(int i=0;i<4;++i)add(out,p.clamped(left+i,top+j),wx[i]*wy[j]);
    return out;
}

template<std::size_t N> Plane<std::array<float,N>> blurred(const Plane<std::array<float,N>>& in,float sigma) {
    const int r=int(3*sigma+1);
    std::vector<float> k;float sum=0;
    for(int i=-r;i<=r;++i) {k.push_back(std::exp(-float(i*i)/(2*sigma*sigma)));sum+=k.back();}
    for(auto& v:k)v/=sum;
    Plane<std::array<float,N>> across(in.width,in.height),out(in.width,in.height);
    rows(in.height,[&](int y){for(int x=0;x<in.width;++x)for(int i=-r;i<=r;++i)add(across(x,y),in.clamped(x+i,y),k[i+r]);});
    rows(in.height,[&](int y){for(int i=-r;i<=r;++i)for(int x=0;x<in.width;++x)add(out(x,y),across.clamped(x,y+i),k[i+r]);});
    return out;
}
Colour slope(const Colour& a,const Colour& b) {Colour d;for(int i=0;i<4;++i)d[i]=b[i]-a[i];return d;}

// Each pixel as the mean of its neighbours along the line it lies on; where there is no line, as it is.
Plane<Colour> alongLines(const Plane<Colour>& in) {
    const auto soft=blurred(in,.8f);
    Plane<std::array<float,3>> tensor(in.width,in.height);
    rows(in.height,[&](int y){for(int x=0;x<in.width;++x) {
        const auto dx=slope(soft.clamped(x-1,y),soft.clamped(x+1,y)),dy=slope(soft.clamped(x,y-1),soft.clamped(x,y+1));
        auto& t=tensor(x,y);
        for(int i=0;i<4;++i) {t[0]+=dx[i]*dx[i]/4;t[1]+=dx[i]*dy[i]/4;t[2]+=dy[i]*dy[i]/4;}
    }});
    tensor=blurred(tensor,factor*.6f);
    Plane<Colour> out(in.width,in.height);
    constexpr float reach=factor*1.2f;
    rows(in.height,[&](int y){for(int x=0;x<in.width;++x) {
        const auto& t=tensor(x,y);
        const float all=t[0]+t[2],one=std::sqrt((t[0]-t[2])*(t[0]-t[2])+4*t[1]*t[1])/(all+1e-5f);
        const float length=reach*one*one*std::clamp(all*400,0.f,1.f),angle=.5f*std::atan2(2*t[1],t[0]-t[2]);
        const float dx=-std::sin(angle)*length,dy=std::cos(angle)*length;
        if(length<.05f) {out(x,y)=in.clamped(x,y);continue;}
        float sum=0;
        for(int i=-3;i<=3;++i) {
            const float s=float(i)/3,w=std::exp(-2*s*s);
            add(out(x,y),sample(in,x+dx*s,y+dy*s),w);sum+=w;
        }
        for(auto& v:out(x,y))v/=sum;
    }});
    return out;
}

// Pixels beside an edge take the colour a little further from it: the soft edge gets narrower.
Plane<Colour> drawnTogether(const Plane<Colour>& in) {
    const auto soft=blurred(in,factor*.22f);
    Plane<std::array<float,1>> edge(in.width,in.height);
    rows(in.height,[&](int y){for(int x=0;x<in.width;++x) {
        const auto dx=slope(soft.clamped(x-1,y),soft.clamped(x+1,y)),dy=slope(soft.clamped(x,y-1),soft.clamped(x,y+1));
        float sum=0;for(int i=0;i<4;++i)sum+=dx[i]*dx[i]+dy[i]*dy[i];
        edge(x,y)[0]=std::sqrt(sum);
    }});
    edge=blurred(edge,factor*.18f);
    Plane<Colour> out(in.width,in.height);
    rows(in.height,[&](int y){for(int x=0;x<in.width;++x) {
        const float dx=edge.clamped(x+1,y)[0]-edge.clamped(x-1,y)[0],dy=edge.clamped(x,y+1)[0]-edge.clamped(x,y-1)[0];
        const float size=std::sqrt(dx*dx+dy*dy)+1e-6f,step=std::clamp(size*60,0.f,1.f)*factor*.22f/size;
        out(x,y)=size*step<.02f?in.clamped(x,y):sample(in,x-dx*step,y-dy*step);
    }});
    return out;
}
}

std::vector<std::uint32_t> sharpen(const std::vector<std::uint32_t>& pixels,unsigned width,unsigned height,Edges edges) {
    Plane<Colour> small{int(width),int(height)};
    for(std::size_t i=0;i<small.at.size();++i) {
        const auto p=pixels[i];const float a=float(p>>24)/255;
        small.at[i]={float(p&255)/255*a,float(p>>8&255)/255*a,float(p>>16&255)/255*a,a};
    }
    Plane<Colour> large(int(width*factor),int(height*factor));
    rows(large.height,[&](int y){for(int x=0;x<large.width;++x)large(x,y)=sample(small,(x+.5f)/factor-.5f,(y+.5f)/factor-.5f);});
    for(int i=0;i<2;++i)large=alongLines(large);
    if(edges==Edges::Narrow)for(int i=0;i<2;++i)large=drawnTogether(large);
    std::vector<std::uint32_t> out(large.at.size());
    for(std::size_t i=0;i<out.size();++i) {
        const auto& c=large.at[i];const float a=std::clamp(c[3],0.f,1.f);
        const auto byte=[](float v){return std::uint32_t(std::clamp(v,0.f,1.f)*255+.5f);};
        out[i]=byte(a)<<24;
        for(int k=0;k<3;++k)out[i]|=byte(a>1e-3f?c[k]/a:0)<<(8*k);
    }
    return out;
}
}
