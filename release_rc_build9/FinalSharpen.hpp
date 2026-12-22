#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace planetary::finish {
// Fine output sharpening in luminance, with a continuous edge mask.
inline void finalSharpen(stack::Result& out,float amount,float masking){
    if(amount<=0||out.pixels.empty())return;
    masking=std::clamp(masking,0.f,1.f);
    const int w=out.w,h=out.h;
    const size_t n=size_t(w)*h;
    std::vector<float> lum(n),tmp(n),smooth(n);
    for(size_t j=0;j<n;++j){
        auto p=&out.pixels[3*j];
        lum[j]=.2126f*p[0]+.7152f*p[1]+.0722f*p[2];
    }
    auto at=[&](int x,int y){return size_t(std::clamp(y,0,h-1))*w+std::clamp(x,0,w-1);};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const auto j=at(x,y);
        tmp[j]=(lum[at(x-2,y)]+4.f*(lum[at(x-1,y)]+lum[at(x+1,y)])+6.f*lum[j]+lum[at(x+2,y)])/16.f;
    }
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const auto j=at(x,y);
        smooth[j]=(tmp[at(x,y-2)]+4.f*(tmp[at(x,y-1)]+tmp[at(x,y+1)])+6.f*tmp[j]+tmp[at(x,y+2)])/16.f;
    }
    // Keep the first quarter identical to v2 and open additional headroom above it.
    const float upper=std::clamp((amount-.25f)/.75f,0.f,1.f);
    const float extra=upper*upper;
    const float strength=amount*(1.15f+5.85f*amount)+16.f*extra;
    auto soft=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3.f-2.f*v);};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const auto j=at(x,y);
        const float src=lum[j];
        if(src<=0)continue;
        float gate=1;
        if(masking>0){
            const float dx=smooth[at(x+1,y)]-smooth[at(x-1,y)];
            const float dy=smooth[at(x,y+1)]-smooth[at(x,y-1)];
            const float edge=std::hypot(dx,dy)/std::max(12000.f,smooth[j]);
            gate=std::lerp(1.f,soft((edge-.10f*masking*masking)/(.025f+.045f*masking)),masking);
        }
        const float haloLimit=std::max(26.f,src*(.11f+.17f*extra));
        const float delta=std::clamp(strength*gate*(src-smooth[j]),-haloLimit,haloLimit);
        auto p=&out.pixels[3*j];
        const float peak=std::max({float(p[0]),float(p[1]),float(p[2]),1.f});
        const float gain=std::min((src+delta)/src,65535.f/peak);
        for(int c=0;c<3;c++)p[c]=uint16_t(std::lround(std::clamp(p[c]*gain,0.f,65535.f)));
    }
}
}
