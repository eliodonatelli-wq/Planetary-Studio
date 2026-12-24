#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace planetary::finish {
// Port of LUMERYS Color & Tone's seven HSV ranges, without its global/tone controls.
struct ColorMixer {
    bool operator==(const ColorMixer&)const=default;
    static constexpr int bands=7, axes=3;
    std::array<std::array<float,axes>,bands> values{};
    bool active()const {
        for(auto& row:values)for(float v:row)if(v!=0)return true;
        return false;
    }
    static float soft(float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);}
    void apply(std::array<uint16_t,3>& p)const {
        const float r=p[0],g=p[1],b=p[2];
        const float v=std::max({r,g,b}),d=v-std::min({r,g,b});
        if(d<=0)return; // Black, white and exact neutrals are unchanged.
        const float s=d/v, gate=soft(s/.15f);
        float h=60.f*(v==r?(g-b)/d:(v==g?(b-r)/d+2.f:(r-g)/d+4.f));
        if(h<0)h+=360.f;
        constexpr std::array<float,bands+2> centers={-60,0,45,75,120,180,240,300,360};
        float dh=0,ds=0,dl=0;
        for(int i=0;i<bands;++i){
            const auto& row=values[i];
            if(row[0]==0&&row[1]==0&&row[2]==0)continue;
            const float c=centers[i+1];
            float delta=h-c;
            if(delta>=180.f)delta-=360.f;else if(delta< -180.f)delta+=360.f;
            const float width=delta<0?c-centers[i]:centers[i+2]-c;
            const float weight=soft(1.f-std::abs(delta)/width)*gate;
            dh+=row[0]*weight;ds+=row[1]*weight;dl+=row[2]*weight;
        }
        if(dh==0&&ds==0&&dl==0)return;
        float u=(h+30.f*dh)/60.f;
        if(u>=6.f)u-=6.f;else if(u<0.f)u+=6.f;
        const float sat=std::clamp(s*(1.f+ds),0.f,1.f);
        const float peak=dl==0?v:v*std::exp2(dl);
        constexpr std::array<float,axes> offsets={5,3,1};
        for(int i=0;i<axes;++i){
            float k=u+offsets[i];if(k>=6.f)k-=6.f;
            const float ramp=std::clamp(std::min(k,4.f-k),0.f,1.f);
            p[i]=uint16_t(std::lround(std::clamp(peak*(1.f-sat*ramp),0.f,65535.f)));
        }
    }
};
}
