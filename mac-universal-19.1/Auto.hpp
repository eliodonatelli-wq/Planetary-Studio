#pragma once
#include "Quality.hpp"
#include <atomic>
#include <limits>
#include <stdexcept>
namespace planetary::autopick {
constexpr double goal=.01, detailFloor=.90, noisePerDetail=.30;
struct Trial { size_t count; double noise,detail; };
struct Advice { std::vector<Trial> trials; Trial choice{}; bool met=false,limited=false; };
inline Advice choose(std::vector<Trial> trials) {
    Advice out;out.trials=std::move(trials);
    double bestDetail=0,minNoise=std::numeric_limits<double>::infinity();
    for(auto t:out.trials){
        if(t.detail<bestDetail*detailFloor){out.limited=true;break;}
        bestDetail=std::max(bestDetail,t.detail);
        if(t.noise<minNoise){minNoise=t.noise;out.choice=t;}
        if(t.noise<=std::min(goal,noisePerDetail*t.detail)){out.choice=t;out.met=true;break;}
    }
    return out;
}
inline double median(std::vector<double>& v) {
    auto mid=v.begin()+v.size()/2;
    std::nth_element(v.begin(),mid,v.end());return *mid;
}
template<class Source,class Report>
Advice run(Source& reader,const std::vector<quality::Frame>& rank,const std::atomic_bool& stop,Report report) {
    const auto &m=reader.metadata();
    const auto cap=rank.size() & ~size_t(1);
    if(cap<32)throw std::runtime_error("At least 32 valid frames are needed to estimate this.");
    std::vector<size_t> cut;
    for(size_t n:{32,64,100,160,240,300,450,600,750,1000,1500,2250})if(n<=cap)cut.push_back(n);
    if(cut.back()!=cap)cut.push_back(cap);
    // Compare the same inner patch in every frame, on a 2×2 analysis grid.
    // The rank stores centres in source pixels; no modification to the SER or its preview.
    const int hx=std::min(72,int(rank[0].rx*.65/2)),hy=std::min(72,int(rank[0].ry*.57/2));
    if(hx<8||hy<8)throw std::runtime_error("The disk is too small for a reliable estimate.");
    const int w=2*hx+1,h=2*hy+1;
    const size_t area=size_t(w)*h;
    std::vector<uint8_t> raw(m.frame_bytes);
    std::vector<double> sum[2]={std::vector<double>(area),std::vector<double>(area)};
    std::vector<double> ref(area), patch(area);
    std::vector<Trial> trials;
    const unsigned bytes=m.bit_depth>8?2:1, channels=m.channels;
    auto bin=[&](int x,int y){
        unsigned sum=0;
        for(int yy=0;yy<2;yy++)for(int xx=0;xx<2;xx++){
           auto offset=(size_t(2*y+yy)*m.width+size_t(2*x+xx))*channels*bytes;
           for(unsigned c=0;c<channels;c++,offset+=bytes)
              sum+=unsigned(raw[offset])+(bytes==2?(unsigned(raw[offset+1])<<8):0);
        }
        return sum/double(4*channels);
    };
    auto inside=[&](int x,int y){
        return x>=hx && y>=hy && x+hx<int(m.width/2) && y+hy<int(m.height/2);
    };
    size_t i=0;
    for(size_t n:cut){
        for(;i<n;i++){
            if(stop)return {};
            const auto &f=rank[i];reader.read_frame(f.index,raw);
            int cx=std::lround((f.cx-.5)/2),cy=std::lround((f.cy-.5)/2);
            if(!inside(cx,cy))throw std::runtime_error("The measurement area is not completely visible.");
            int bx=cx,by=cy;
            if(i){
                double best=-2;
                for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
                    if(!inside(cx+dx,cy+dy))continue;
                    double a=0,b=0,c=0,d=0,e=0;int k=0;
                    for(int y=3;y<h-3;y+=4)for(int x=3;x<w-3;x+=4){
                        double p=ref[y*w+x],q=bin(cx+dx+x-hx,cy+dy+y-hy);
                        a+=p;b+=q;c+=p*p;d+=q*q;e+=p*q;k++;
                    }
                    double v=(k*e-a*b)/std::sqrt(std::max(1.,(k*c-a*a)*(k*d-b*b)));
                    if(v>best){best=v;bx=cx+dx;by=cy+dy;}
                }
            }
            double mean=0;
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                const auto k=y*w+x;patch[k]=bin(bx+x-hx,by+y-hy);mean+=patch[k];
            }
            mean/=area;if(mean<=0)throw std::runtime_error("No measurable signal on the disk.");
            if(!i)ref=patch;
            auto &dst=sum[i%2];
            for(size_t k=0;k<area;k++)dst[k]+=patch[k]/mean;
            if((i%192)==191)report(i+1,cap);
        }
        double detail=0, light=0;size_t used=0;
        std::vector<std::pair<double,double>> samples;samples.reserve(area);
        for(int y=2;y<h-2;y++)for(int x=2;x<w-2;x++){
            if(std::pow(double(x-hx)/hx,2)+std::pow(double(y-hy)/hy,2)>1)continue;
            const int k=y*w+x;
            auto hp=[&](const auto& a){return (a[k]-.25*(a[k-2]+a[k+2]+a[k-2*w]+a[k+2*w]))*2/n;};
            double d1=hp(sum[0]),d2=hp(sum[1]);
            samples.emplace_back(std::abs(d1+d2),std::abs(sum[0][k]-sum[1][k])*2/n);
            detail+=d1*d2;
            light+=(sum[0][k]+sum[1][k])/n;used++;
        }
        if(!used||light<=0)throw std::runtime_error("Invalid measurement area.");
        auto middle=samples.begin()+samples.size()/2;
        std::nth_element(samples.begin(),middle,samples.end());
        std::vector<double> quiet;quiet.reserve(samples.size()/2);
        for(auto j=samples.begin();j!=middle;++j)quiet.push_back(j->second);
        const double level=light/used;
        trials.push_back({n,1.4826*.5*median(quiet)/level,std::sqrt(std::max(0.,detail/used))/level});
    }
    return choose(std::move(trials));
}
}
