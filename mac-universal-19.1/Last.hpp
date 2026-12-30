#pragma once
namespace last {
inline size_t passes=0;
using Image=planetary::stack::Result;
using Params=std::array<double,10>;
constexpr Params neutral{0,100,1,0,0,0,0,0,0,0};
constexpr Params low{0,1,.25,-2,-100,-100,-100,-100,-100,-100},high{99,100,4,2,100,100,100,100,100,100};
using Hist=std::array<size_t,256>;
inline double y(double r,double g,double b){return .2126*r+.7152*g+.0722*b;}
inline Hist histogram(const Image&r){
    Hist h{};for(size_t i=0;i<r.pixels.size();i+=3){
        auto p=r.pixels.data()+i;h[std::min(255,int(y(p[0],p[1],p[2])/257+.5))]++;
    }return h;
}
inline bool automatic(const Hist&h,Params& t){
    size_t count=0;for(int i=9;i<256;i++)count+=h[i];
    if(count<64)return false;
    auto quantile=[&](double q){size_t n=0;for(int i=9;i<256;i++)if((n+=h[i])>=q*count)return i/255.;return 1.;};
    double l=quantile(.005),m=quantile(.50),w=quantile(.999);
    if(w-l<.04)return false;
    // Retain the sky and highlights: no automatic black clipping or white clipping.
    t[0]=0;t[1]=100;t[2]=std::clamp(log(m)/log(.75*m+.25*.53),.90,1.16);
    return true;
}
inline void apply(Image&r,const Params&t){
    if(t==neutral)return;
    const double red=exp(.005*t[8]+.003*t[9]),green=exp(-.006*t[9]),blue=exp(-.005*t[8]+.003*t[9]);
    double sat=1+t[7]*.01,scale=exp2(t[3]);
    bool tone=!std::equal(t.begin(),t.begin()+7,neutral.begin());
    std::vector<double> lut;
    if(tone){
        lut.resize(65536);
        for(int k=0;k<65536;k++){
            double a=std::clamp((100.*k/65535-t[0])/(t[1]-t[0]),0.,1.);
            if(t[2]!=1)a=pow(a,1/t[2]);
            if(scale>1){a=a*scale/(1+(scale-1)*a);}
            else a*=scale;
            a+=t[4]*.009*a*(1-a)*(2*a-1);
            a+=t[6]*.009*a*(1-a)*(1-a);
            a+=t[5]*.009*a*a*(1-a);
            lut[k]=a*65535;
        }
    }
    for(size_t j=0;j<r.pixels.size();j+=3){
        auto p=r.pixels.data()+j;double l=y(p[0],p[1],p[2]);if(!l)continue;
        double target=l;
        if(tone){int i=std::min(65534,int(l));target=std::lerp(lut[i],lut[i+1],l-i);}
        double c[]={red*p[0],green*p[1],blue*p[2]};
        double gain=target/y(c[0],c[1],c[2]),q=sat;
        for(auto &v:c){v=v*gain-target;if(v>0)q=std::min(q,(65535-target)/v);else if(v<0)q=std::min(q,-target/v);}
        for(int k=0;k<3;k++)p[k]=uint16_t(std::clamp(lround(target+q*c[k]),0L,65535L));
    }
}
inline bool white(const Image&r,int x,int y0,Params&t){
    std::vector<double> warm,tint;
    for(int j=std::max(y0-3,0);j<=std::min(r.h-1,y0+3);j++)
      for(int i=std::max(x-3,0);i<=std::min(r.w-1,x+3);i++){
        auto p=r.pixels.data()+3*(j*r.w+i);
        if(std::min({p[0],p[1],p[2]})<2600||std::max({p[0],p[1],p[2]})>64224){
            if(j==y0&&i==x)return false;
            continue;
        }
        warm.push_back(log(double(p[2])/p[0])*100);
        tint.push_back(log(p[1]/sqrt(double(p[0])*p[2]))/.009);
    }
    if(warm.size()<12)return false;
    auto trim=[](auto&v){std::sort(v.begin(),v.end());size_t m=v.size()/5;double s=0;for(size_t i=m;i<v.size()-m;i++)s+=v[i];return std::round(10*s/(v.size()-2*m))/10;};
    double a=trim(warm),b=trim(tint);if(std::max(std::abs(a),std::abs(b))>100)return false;
    t[8]=a;t[9]=b;return true;
}
}
