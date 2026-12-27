#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace planetary::finish {
// Port of the LUMERYS 0.1.0 CLAHE: fixed 256-bin HSV value histograms,
// clipped CDFs with uniform excess redistribution, spatial and intensity
// interpolation, and one shared gain for RGB. Planetary samples are 16-bit.
template<class Apply> inline void claheMap(const std::vector<uint16_t>& value,int w,int h,float scale,float limit,Apply apply){
    scale=std::clamp(scale,2.f,100.f);limit=std::clamp(limit,1.f,16.f);constexpr int bins=256;
    auto minmax=std::minmax_element(value.begin(),value.end());if(*minmax.first==*minmax.second)return;
    const int tile=std::max(2,int(std::lround(std::min(w,h)*scale/100.f)));
    const int nx=(w+tile-1)/tile,ny=(h+tile-1)/tile;
    std::vector<float> xc(nx),yc(ny);
    for(int x=0;x<nx;++x)xc[x]=(x*tile+std::min((x+1)*tile,w)-1)*.5f;
    for(int y=0;y<ny;++y)yc[y]=(y*tile+std::min((y+1)*tile,h)-1)*.5f;
    std::vector<std::array<float,bins>> maps(size_t(nx)*ny);
    for(int ty=0;ty<ny;++ty)for(int tx=0;tx<nx;++tx){
        const int x0=tx*tile,x1=std::min(x0+tile,w),y0=ty*tile,y1=std::min(y0+tile,h);
        std::array<double,bins> hist{};uint16_t low=65535,high=0;
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){auto v=value[size_t(y)*w+x];low=std::min(low,v);high=std::max(high,v);++hist[v>>8];}
        auto& m=maps[size_t(ty)*nx+tx];
        if(low==high){for(int k=0;k<bins;++k)m[k]=float(k)/(bins-1);continue;}
        const double cap=std::max(1.,double(limit)*(x1-x0)*(y1-y0)/bins);double excess=0;
        for(auto& q:hist){excess+=std::max(0.,q-cap);q=std::min(q,cap);}
        double first=hist[0]+excess/bins,den=double(x1-x0)*(y1-y0)-first,cdf=0;
        for(int k=0;k<bins;++k){cdf+=hist[k]+excess/bins;m[k]=den>0?float(std::clamp((cdf-first)/den,0.,1.)):float(k)/(bins-1);}
    }
    struct Neighbor{int l,r;float f;};
    auto neighbors=[](int len,const std::vector<float>& centers){std::vector<Neighbor> ret(len);for(int i=0;i<len;++i){int r=std::clamp(int(std::upper_bound(centers.begin(),centers.end(),i)-centers.begin()),0,int(centers.size())-1);int l=std::max(0,r-1);float d=centers[r]-centers[l];ret[i]={l,r,d>0?std::clamp((i-centers[l])/d,0.f,1.f):0.f};}return ret;};
    auto xs=neighbors(w,xc),ys=neighbors(h,yc);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const size_t j=size_t(y)*w+x;const float v=value[j]/65535.f;
        const float pos=v*(bins-1);const int lo=int(pos),hi=std::min(lo+1,bins-1);const float frac=pos-lo;
        auto a=xs[x],b=ys[y];auto lookup=[&](int yy,int xx){const auto& m=maps[size_t(yy)*nx+xx];return std::lerp(m[lo],m[hi],frac);};
        const float eq=std::lerp(std::lerp(lookup(b.l,a.l),lookup(b.l,a.r),a.f),std::lerp(lookup(b.r,a.l),lookup(b.r,a.r),a.f),b.f);
        apply(j,v,eq);
    }
}
inline float claheSmooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);}
// Brightness mode deliberately preserves the first CLAHE Lab algorithm exactly.
inline void clahe(stack::Result& out,float amount,float scale,float limit){
    if(amount<=0||out.pixels.empty())return;
    amount=std::clamp(amount,0.f,1.f);std::vector<uint16_t> value(out.pixels.size()/3);
    for(size_t j=0;j<value.size();++j){auto p=&out.pixels[j*3];value[j]=std::max({p[0],p[1],p[2]});}
    claheMap(value,out.w,out.h,scale,limit,[&](size_t j,float v,float eq){
        if(v<=.008f)return;
        const float blend=amount*claheSmooth((v-.008f)/.04f);
        const float target=std::clamp(std::lerp(v,eq,blend),0.f,1.f);const float gain=target/v;
        auto p=&out.pixels[3*j];for(int c=0;c<3;++c)p[c]=uint16_t(std::lround(std::clamp(p[c]*gain,0.f,65535.f)));
    });
}
// Chroma histogram uses RGB chroma magnitude. Reconstruct by scaling the
// RGB vector about Rec.709 luma: the same hue direction and luma are retained.
inline void claheChroma(stack::Result& out,float amount,float scale,float limit){
    if(amount<=0||out.pixels.empty())return;
    amount=std::clamp(amount,0.f,1.f);std::vector<uint16_t> chroma(out.pixels.size()/3);
    for(size_t j=0;j<chroma.size();++j){const auto p=&out.pixels[j*3];chroma[j]=std::max({p[0],p[1],p[2]})-std::min({p[0],p[1],p[2]});}
    claheMap(chroma,out.w,out.h,scale,limit,[&](size_t j,float c,float eq){
        auto p=&out.pixels[3*j];if(c<=.002f)return; // exact grays, black and near-neutral colors are untouched
        const double r=p[0],g=p[1],b=p[2],y=.2126*r+.7152*g+.0722*b;
        const double peak=std::max({r,g,b}),low=std::min({r,g,b});if(peak<=524)return;
        const float gate=claheSmooth((float(y)/65535.f-.008f)/.04f)*claheSmooth((c-.002f)/.02f);
        const float relative=std::clamp(eq/c,.5f,2.f);
        double gain=std::lerp(1.f,relative,amount*gate);
        // Bound shared chroma gain by available light/dark gamut headroom, not by channel clipping.
        if(peak>y)gain=std::min(gain,(65535.-y)/(peak-y));
        if(low<y)gain=std::min(gain,y/(y-low));
        for(int k=0;k<3;++k)p[k]=uint16_t(std::lround(std::clamp(y+(double(p[k])-y)*gain,0.,65535.)));
    });
}
}
