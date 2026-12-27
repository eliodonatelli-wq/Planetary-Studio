#pragma once
#include "Crop.hpp"
namespace planetary::stack {
inline Crop sourceCrop(Crop c,bool horizontal,bool vertical){
    if(horizontal){auto left=c.l;c.l=1-c.r;c.r=1-left;}
    if(vertical){auto top=c.t;c.t=1-c.b;c.b=1-top;}
    return c;
}
inline Result oriented(Result r,Crop c,bool horizontal,bool vertical){
    if(c.active)r=cropped(r,c);
    if(horizontal)for(int y=0;y<r.h;y++)for(int x=0;x<r.w/2;x++){
        auto a=(size_t(y)*r.w+x)*3,b=(size_t(y)*r.w+r.w-1-x)*3;
        for(int k=0;k<3;k++)std::swap(r.pixels[a+k],r.pixels[b+k]);
    }
    if(vertical)for(int y=0;y<r.h/2;y++){
        auto a=r.pixels.begin()+size_t(y)*r.w*3,b=r.pixels.begin()+size_t(r.h-1-y)*r.w*3;
        std::swap_ranges(a,a+r.w*3,b);
    }
    return r;
}
}
