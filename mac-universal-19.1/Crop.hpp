#pragma once
#include "Stack.hpp"
namespace planetary::stack {
struct Crop { double l=0,t=0,r=1,b=1;bool active=false; };
struct CropRegion {
    int x0=0,y0=0,x1=0,y1=0;
    int w()const{return x1-x0;}
    int h()const{return y1-y0;}
    bool operator==(const CropRegion&)const=default;
};
inline CropRegion cropRegion(const Result& full,Crop c){
    if(!c.active)return {0,0,full.w,full.h};
    const int x0=std::clamp(int(std::lround(c.l*full.w)),0,full.w-1);
    const int y0=std::clamp(int(std::lround(c.t*full.h)),0,full.h-1);
    const int x1=std::clamp(int(std::lround(c.r*full.w)),x0+1,full.w);
    const int y1=std::clamp(int(std::lround(c.b*full.h)),y0+1,full.h);
    return {x0,y0,x1,y1};
}
inline Result cropped(const Result& full,Crop c){
    if(!c.active)return full;
    const auto [x0,y0,x1,y1]=cropRegion(full,c);
    Result out{ x1-x0,y1-y0,full.count,{},full.maxShift,full.local,full.accepted,full.scale,full.pixfrac };
    out.pixels.resize(size_t(out.w)*out.h*3);
    for(int y=0;y<out.h;y++)std::copy_n(full.pixels.begin()+(size_t(y+y0)*full.w+x0)*3,
        out.w*3,out.pixels.begin()+size_t(y)*out.w*3);
    return out;
}
}
