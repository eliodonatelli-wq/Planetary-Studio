#pragma once
#include "Color.hpp"
#include <vector>
#include <memory>
namespace planetary::finish {
// This is only an exclusion multiplier; restoring it to one cannot create a selection.
struct ColorBrush {
    int w,h;
    std::vector<uint8_t> alpha;
    ColorBrush(int w_,int h_):w(w_),h(h_),alpha(size_t(w)*h,255){}
    float at(size_t j,int sourceW,int sourceH)const {
        if(w==sourceW&&h==sourceH)return alpha[j]/255.f;
        size_t y=((j/sourceW*2+1)*h)/(2*sourceH);
        size_t x=((j%sourceW*2+1)*w)/(2*sourceW);
        return alpha[y*w+x]/255.f;
    }
    void stroke(double ax,double ay,double bx,double by,double radius,double softness,bool restore){
        ax*=w;bx*=w;ay*=h;by*=h;
        double dx=bx-ax,dy=by-ay,d2=dx*dx+dy*dy;
        const int x0=std::max(0,int(std::floor(std::min(ax,bx)-radius)));
        const int y0=std::max(0,int(std::floor(std::min(ay,by)-radius)));
        const int x1=std::min(w-1,int(std::ceil(std::max(ax,bx)+radius)));
        const int y1=std::min(h-1,int(std::ceil(std::max(ay,by)+radius)));
        const double fade=std::max(.50,radius*std::clamp(softness,0.,1.));
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            double u=x+.5-ax,v=y+.5-ay;
            double f=d2>0?std::clamp((u*dx+v*dy)/d2,0.,1.):0.;
            double rr=(u-f*dx)*(u-f*dx)+(v-f*dy)*(v-f*dy);
            if(rr>=radius*radius)continue;
            auto dab=uint8_t(std::lround(255*Balance::soft(float((radius-std::sqrt(rr))/fade))));
            auto& current=alpha[size_t(y)*w+x];
            current=restore?std::max(current,dab):std::min(current,uint8_t(255-dab));
        }
    }
};
}
