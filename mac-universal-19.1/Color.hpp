#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace planetary::finish {
struct BlackPoint {
    float threshold;
    explicit BlackPoint(float fraction):threshold(std::clamp(fraction,0.f,.12f)*65535.f){}
    void apply(std::array<uint16_t,3>& p)const{
        if(threshold<=0)return;
        // A shared luminance-based RGB multiplier avoids clipping individual channels.
        const float y=.2126f*p[0]+.7152f*p[1]+.0722f*p[2];
        if(y<=threshold){p={0,0,0};return;}
        const float u=std::min(1.f,(y-threshold)/std::max(2.f*threshold,256.f));
        if(u>=1.f)return;
        const float gain=u*u*(3.f-2.f*u);
        for(auto& c:p)c=uint16_t(std::lround(c*gain));
    }
};
struct Balance {
    std::array<float,3> g;
    float saturation,vibrance;
    static float soft(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
    explicit Balance(float temperature,float tint,float sat=0,float vib=0) :
      g{std::exp(.48f*temperature+.15f*tint),std::exp(-.30f*tint),std::exp(-.48f*temperature+.15f*tint)},saturation(std::clamp(1.f+sat,0.f,2.f)),vibrance(std::clamp(vib,0.f,1.f)){}
    void apply(std::array<uint16_t,3>& p)const{
        if(vibrance==0&&saturation==1&&g==std::array<float,3>{1,1,1})return;
        constexpr std::array<float,3> weights={.2126f,.7152f,.0722f};
        float Y=0,L=0;std::array<float,3> q{};
        for(int i=0;i<3;i++){Y+=weights[i]*p[i];q[i]=g[i]*p[i];L+=weights[i]*q[i];}
        if(L<=0)return;
        float limit=1;
        float boost=1;
        if(vibrance>0){
            auto [lo,hi]=std::minmax_element(q.begin(),q.end());
            float chroma=(*hi-*lo)/std::max(1.f,*hi);
            // Boost muted color; leave near-neutrals, dark noise and strong
            // colors alone. Do not mix in luminance sharpening or local contrast.
            boost+=1.25f*vibrance*soft((chroma-.018f)/.12f)*soft((.74f-chroma)/.48f)*soft((Y/65535.f-.015f)/.08f);
        }
        for(auto& c:q){c=saturation*boost*(c*Y/L-Y);if(c>0)limit=std::min(limit,(65535-Y)/c);else if(c<0)limit=std::min(limit,-Y/c);}
        for(int i=0;i<3;i++)p[i]=uint16_t(std::lround(std::clamp(Y+limit*q[i],0.f,65535.f)));
    }
};
}
