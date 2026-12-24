#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace planetary::finish {
// Three separable box passes approximate a Gaussian at linear pixel cost.
// Applied in luminance, after black point, with a continuous source-light gate.
inline void ortonEffect(stack::Result& out,float amount,float radius){
    if(amount<=0||out.pixels.empty())return;
    amount=std::clamp(amount,0.f,1.f);radius=std::clamp(radius,1.f,24.f);
    const int w=out.w,h=out.h;const size_t n=size_t(w)*h;
    std::vector<float> lum(n),a(n),b(n);
    for(size_t j=0;j<n;++j){const auto p=&out.pixels[j*3];lum[j]=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535.f;}
    a=lum;
    const int r=std::max(1,int(std::lround((std::sqrt(1.f+4.f*radius*radius)-1.f)/2.f)));
    const float inv=1.f/(2*r+1);
    for(int pass=0;pass<3;++pass){
        for(int y=0;y<h;++y){auto pos=size_t(y)*w;double sum=0;for(int u=-r;u<=r;++u)sum+=a[pos+std::clamp(u,0,w-1)];
          for(int x=0;x<w;++x){b[pos+x]=float(sum*inv);sum+=a[pos+std::clamp(x+r+1,0,w-1)]-a[pos+std::clamp(x-r,0,w-1)];}}
        for(int x=0;x<w;++x){double sum=0;for(int u=-r;u<=r;++u)sum+=b[size_t(std::clamp(u,0,h-1))*w+x];
          for(int y=0;y<h;++y){a[size_t(y)*w+x]=float(sum*inv);sum+=b[size_t(std::clamp(y+r+1,0,h-1))*w+x]-b[size_t(std::clamp(y-r,0,h-1))*w+x];}}
    }
    auto smooth=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    for(size_t j=0;j<n;++j){const float src=lum[j];if(src<=0.008f)continue;
        const float blurred=std::clamp(a[j],0.f,1.f);
        // Screen-like glow proportional to existing light. Bounded detail compression
        // softens grain but cannot brighten the empty sky or turn a limb into a halo.
        const float weight=amount*smooth((src-.008f)/.075f);
        const float soft=std::clamp(.42f*(blurred-src),-.14f*src,.14f*src);
        const float glow=.46f*src*blurred*(1.f-src);
        const float target=std::clamp(src+weight*(soft+glow),0.f,1.f);
        auto p=&out.pixels[3*j];const float peak=std::max({float(p[0]),float(p[1]),float(p[2]),1.f});
        const float gain=std::min(target/src,65535.f/peak);
        for(int c=0;c<3;c++)p[c]=uint16_t(std::lround(std::clamp(p[c]*gain,0.f,65535.f)));
    }
}
}
