#pragma once
#include "Color.hpp"
#include "ColorBrush.hpp"

namespace planetary::finish {
struct SelectiveColor {
    bool operator==(const SelectiveColor&)const=default;
    using Pixel=std::array<uint16_t,3>;
    struct HSV {float h,s;};
    bool sampled=false,byLuma=false,enabled=true;
    bool inverted=false,manual=false;
    Pixel sample{};
    std::shared_ptr<ColorBrush> brush;
    float range=24,feather=50,lo=0,hi=100;
    float hue=0,sat=0,light=0,temp=0,tint=0;
    bool ready()const{return manual||byLuma||sampled;}
    bool active()const{return enabled&&ready()&&(!manual||bool(brush))&&(hue!=0||sat!=0||light!=0||temp!=0||tint!=0);}
    static float luma(const Pixel& p){return .2126f*p[0]+.7152f*p[1]+.0722f*p[2];}
    static HSV hsv(const Pixel& p){
        const float r=p[0],g=p[1],b=p[2];
        const float v=std::max({r,g,b}),d=v-std::min({r,g,b});
        if(d<=0)return {};
        float h=60.f*(v==r?(g-b)/d:(v==g?(b-r)/d+2.f:(r-g)/d+4.f));
        return {h<0?h+360:h,d/v};
    }
    float weight(const Pixel& p,float center)const{
        if(!ready())return 0;
        const float y=luma(p)*(100.f/65535.f);
        if(y<=0)return 0;
        const float edge=feather*.25f;
        const auto ramp=[](float d,float w){return w>0?Balance::soft(1.f+d/w):float(d>=0);};
        float w=(lo<=0?1.f:ramp(y-lo,edge))*(hi>=100?1.f:ramp(hi-y,edge));
        if(byLuma||w<=0)return w;
        const auto [h,s]=hsv(p);
        const float distance=std::abs(std::remainder(h-center,360.f));
        return w*Balance::soft((s-.02f)/.08f)*ramp(range-distance,range*feather*.01f);
    }
    struct Render {
        const SelectiveColor& s;
        const float center;
        explicit Render(const SelectiveColor& x):s(x),center(hsv(x.sample).h){}
        float weight(const Pixel& p)const{
            if(s.manual)return 1.f; // Only the manually painted mask determines selection.
            if(!s.ready()||luma(p)<=0)return 0;
            const float selected=s.weight(p,center);
            return s.inverted?1.f-selected:selected;
        }
        void apply(Pixel& p,float w)const{
            if(w<=0)return;
            const auto [h,sat]=hsv(p);
            if(s.hue!=0&&sat>0){
                const float luminance=luma(p);
                float u=(h+w*s.hue+360.f)/60.f;
                if(u>=6.f)u-=6.f;
                constexpr std::array<float,3> offsets={5,3,1};
                Pixel q{};
                for(int c=0;c<3;c++){
                    float k=u+offsets[c];if(k>=6.f)k-=6.f;
                    const float ramp=std::clamp(std::min(k,4.f-k),0.f,1.f);
                    q[c]=uint16_t(std::lround(65535.f*(1.f-sat*ramp)));
                }
                const float gain=luminance/std::max(1.f,luma(q));
                // Keep hue and luminance without independently clipping channels.
                float limit=1;
                for(auto& c:q)if(c*gain>65535.f)
                    limit=std::min(limit,(65535.f-luminance)/(c*gain-luminance));
                for(int c=0;c<3;c++)p[c]=uint16_t(std::lround(std::clamp(luminance+limit*(q[c]*gain-luminance),0.f,65535.f)));
            }
            if(s.temp!=0||s.tint!=0||s.sat!=0)Balance(w*s.temp,w*s.tint,w*s.sat).apply(p);
            if(s.light!=0){
                const float peak=std::max({p[0],p[1],p[2]});
                const float gain=std::min(std::exp2(w*s.light),65535.f/std::max(1.f,peak));
                for(auto& c:p)c=uint16_t(std::lround(c*gain));
            }
        }
    };
};
}
