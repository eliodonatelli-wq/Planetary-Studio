#pragma once
#include "Stack.hpp"
namespace planetary::finish {
struct Contrast {
    std::vector<float> gain;
    static float soft(float n){n=std::clamp(n,0.f,1.f);return n*n*(3-2*n);}
    static std::vector<float> blur(const std::vector<float>& src,int w,int h,double sigma){
        int r=int(std::ceil(sigma*3)); std::vector<float> k(2*r+1),tmp(src.size()),dst(src.size());float sum=0;
        for(int i=-r;i<=r;i++){k[i+r]=std::exp(-.5*i*i/(sigma*sigma));sum+=k[i+r];}
        for(auto &a:k)a/=sum;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            float v=0;for(int u=-r;u<=r;u++)v+=src[y*w+std::clamp(x+u,0,w-1)]*k[u+r];tmp[y*w+x]=v;
        }
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            float v=0;for(int u=-r;u<=r;u++)v+=tmp[std::clamp(y+u,0,h-1)*w+x]*k[u+r];dst[y*w+x]=v;
        }
        return dst;
    }
    Contrast()=default;
    Contrast(const stack::Result& r,const quality::Frame& f,bool full=false,float width=1.f,float center=0.f){
        const int w=r.w,h=r.h;const auto n=size_t(w)*h;
        gain.assign(n,0);if(!full&&(f.rx<8||f.ry<8))return;
        std::vector<float> mask(n),weighted(n),radial(n);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            auto i=size_t(y)*w+x;auto p=&r.pixels[i*3];
            const float rho=std::hypot((x-f.cx)/std::max(1.,f.rx),(y-f.cy)/std::max(1.,f.ry));
            const float Y=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535;
            radial[i]=rho;mask[i]=full?1.f:soft((.99f-rho)/.08f);
            weighted[i]=Y*mask[i];
        }
        double scale=std::clamp(std::min(f.rx,f.ry)/116.,.55,2.);
        scale*=std::exp2(center);
        const double spread=std::pow(5.5,.5*(width-1.));
        const double lower=2.*scale/spread,upper=11.*scale*spread;
        auto hi=blur(weighted,w,h,lower),lo=blur(weighted,w,h,upper);
        auto hiw=blur(mask,w,h,lower),low=blur(mask,w,h,upper);
        for(size_t i=0;i<n;i++){
            const float edge=full?1.f:soft((.90f-radial[i])/.14f);
            if(edge==0)continue;
            const float Y=weighted[i]/std::max(mask[i],.01f);
            const float band=hi[i]/std::max(hiw[i],.01f)-lo[i]/std::max(low[i],.01f);
            gain[i]=edge*std::clamp(1.7f*band/std::max(Y,.04f),-.22f,.22f);
        }
    }
    uint16_t at(const stack::Result& r,size_t i,int c,float amount,float extra=0)const{
        auto value=r.pixels[3*i+c];
        float g=std::clamp((gain.size()>i?amount*gain[i]:0)+extra,-.55f,.55f);
        if(g==0)return value;
        if(g>0){
            auto p=&r.pixels[3*i];float mx=std::max({p[0],p[1],p[2]});
            g=std::min(g,65535.f/std::max(1.f,mx)-1);
        }
        return uint16_t(std::lround(std::clamp(value*(1+g),0.f,65535.f)));
    }
};
}
