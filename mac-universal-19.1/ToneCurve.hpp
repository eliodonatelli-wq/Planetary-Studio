#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace planetary::finish {
struct TonePoint {
    float x,y;
    bool operator==(const TonePoint&)const=default;
};
struct ToneCurve {
    bool operator==(const ToneCurve&)const=default;
    static constexpr int steps=4096;
    std::vector<TonePoint> points={{0,0},{1,1}};
    bool relative=false;
    static ToneCurve adjustment(){
        ToneCurve c;
        c.relative=true;c.points={{0,.5f},{1,.5f}};
        return c;
    }
    static std::array<ToneCurve,6> defaults();
    bool active()const{
        if(points.front().x>0.f||points.back().x<1.f)return true;
        for(auto p:points)if(std::abs((relative?.5f:p.x)-p.y)>.00001f)return true;
        return false;
    }
    void makeTable(std::array<float,steps+1>& out)const{
        const size_t n=points.size();
        if(relative){
            for(int i=0,k=0;i<=steps;i++){
                const float x=float(i)/steps;
                while(k+2<n&&x>points[k+1].x)++k;
                const auto a=points[k],b=points[k+1];
                const float t=std::clamp((x-a.x)/(b.x-a.x),0.f,1.f);
                out[i]=std::lerp(a.y,b.y,t*t*(3.f-2.f*t));
            }
            return;
        }
        std::vector<float> d(n-1),m(n);
        for(size_t i=0;i+1<n;++i)d[i]=(points[i+1].y-points[i].y)/(points[i+1].x-points[i].x);
        m.front()=d.front();m.back()=d.back();
        for(size_t i=1;i+1<n;++i)if(d[i-1]>0&&d[i]>0)m[i]=2.f/(1.f/d[i-1]+1.f/d[i]);
        for(size_t i=0,k=0;i<=steps;++i){
            const float x=float(i)/steps;
            while(k+2<n&&x>points[k+1].x)++k;
            const auto a=points[k],b=points[k+1];
            const float w=b.x-a.x,t=std::clamp((x-a.x)/w,0.f,1.f),q=t*t;
            if(d[k]==0){out[i]=a.y;continue;}
            // Limit slopes on each segment to avoid reversals and overshoots.
            const float left=m[k]/d[k],right=m[k+1]/d[k];
            const float scale=std::min(1.f,3.f/std::max(.0001f,std::hypot(left,right)));
            out[i]=std::clamp((2*q*t-3*q+1)*a.y+(q*t-2*q+t)*w*m[k]*scale+
                              (-2*q*t+3*q)*b.y+(q*t-q)*w*m[k+1]*scale,a.y,b.y);
        }
    }
    static float lookup(float x,const std::array<float,steps+1>& lut){
        const float u=std::clamp(x*steps,0.f,float(steps));
        const int i=std::min(int(u),steps-1);
        return std::lerp(lut[i],lut[i+1],u-i);
    }
    static void applyColor(std::array<uint16_t,3>& p,const std::array<float,steps+1>* chromaLut,
                           const std::array<float,steps+1>* saturationLut){
        const auto [low,high]=std::minmax_element(p.begin(),p.end());
        const float chroma=float(*high-*low)/65535.f;
        if(chroma<=0.f)return; // A neutral pixel has no hue to amplify.
        const float y=.2126f*p[0]+.7152f*p[1]+.0722f*p[2];
        float gain=chromaLut?lookup(chroma,*chromaLut)/chroma:1.f;
        if(saturationLut)gain*=2.f*lookup(y/65535.f,*saturationLut);
        if(std::abs(gain-1.f)<.000001f)return;
        // Move along a common ray from neutral gray, retaining luminance
        // and limiting gain at the gamut boundary instead of clipping channels.
        for(auto c:p){
            const float d=c-y;
            if(d>0.f)gain=std::min(gain,(65535.f-y)/d);
            if(d<0.f)gain=std::min(gain,-y/d);
        }
        for(auto& c:p)c=uint16_t(std::lround(std::clamp(y+gain*(c-y),0.f,65535.f)));
    }
    static uint16_t channel(uint16_t code,const std::array<float,steps+1>& lut){
        const float u=code*(float(steps)/65535.f);
        const int i=std::min(int(u),steps-1);
        return uint16_t(std::lround(65535.f*std::lerp(lut[i],lut[i+1],u-i)));
    }
    static void apply(std::array<uint16_t,3>& p,const std::array<float,steps+1>& lut){
        constexpr float maxCode=65535.f;
        const float y=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/maxCode;
        const float u=std::clamp(y*steps,0.f,float(steps));
        const int i=std::min(int(u),steps-1);
        const float target=std::lerp(lut[i],lut[i+1],u-i);
        if(std::abs(target-y)<.000001f)return;
        // Scale RGB together; only compress chroma if needed to fit the destination gamut.
        const float gain=y>0.f?target/y:0.f;
        float compress=1.f;
        std::array<float,3> c;
        for(int j=0;j<3;++j){
            c[j]=(p[j]/maxCode-y)*gain;
            if(c[j]>0.f)compress=std::min(compress,(1.f-target)/c[j]);
        }
        for(int j=0;j<3;++j)p[j]=uint16_t(std::lround(maxCode*std::clamp(target+compress*c[j],0.f,1.f)));
    }
};
inline std::array<ToneCurve,6> ToneCurve::defaults(){
    std::array<ToneCurve,6> curves{};
    curves.back()=adjustment();
    return curves;
}
}
