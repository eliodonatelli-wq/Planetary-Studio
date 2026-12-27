#pragma once
#include "Contrast.hpp"
namespace planetary::finish {
struct Wavelet {
    std::vector<float> bands[2],limbMask,fineNoiseWeight,fineDenoise,mediumNoiseWeight,mediumDenoise;
    float band(int q,size_t i)const{return limbMask[i]*bands[q][i];}
    float cut[2]{};
    float matched[2]={1.f,1.f};
    static std::vector<float> smooth(const std::vector<float>& src,int w,int h,int hole){
        constexpr float f[]={1.f/16,4.f/16,6.f/16,4.f/16,1.f/16};
        std::vector<float> tmp(src.size()),out(src.size());
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            float v=0;for(int k=-2;k<=2;k++)v+=f[k+2]*src[y*w+std::clamp(x+k*hole,0,w-1)];tmp[y*w+x]=v;
        }
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            float v=0;for(int k=-2;k<=2;k++)v+=f[k+2]*tmp[std::clamp(y+k*hole,0,h-1)*w+x];out[y*w+x]=v;
        }
        return out;
    }
    static std::vector<float> scaledSmooth(const std::vector<float>& src,int w,int h,float step){
        if(step<.0001f)return src;
        int n=int(step);
        if(step==n)return smooth(src,w,h,n);
        auto low=n?smooth(src,w,h,n):src;
        auto high=smooth(src,w,h,n+1);
        for(size_t i=0;i<low.size();++i)low[i]=std::lerp(low[i],high[i],step-n);
        return low;
    }
    Wavelet()=default;
    Wavelet(const stack::Result& r,const quality::Frame& f,bool gaussian=false,bool full=false,std::array<float,2> radii={1.f,1.f},std::array<float,2> centers={0.f,0.f}){
        const int w=r.w,h=r.h;const auto n=size_t(w)*h;
        for(auto& b:bands)b.assign(n,0);
        limbMask.assign(n,0);fineNoiseWeight.assign(n,0);fineDenoise.assign(n,0);mediumNoiseWeight.assign(n,0);mediumDenoise.assign(n,0);
        if(!full&&(f.rx<8||f.ry<8))return;
        std::vector<float> Y(n),rho(n),sky[2];
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            size_t k=size_t(y)*w+x;auto p=&r.pixels[3*k];Y[k]=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535;
            rho[k]=std::hypot((x-f.cx)/std::max(1.,f.rx),(y-f.cy)/std::max(1.,f.ry));
        }
        auto l1=gaussian?Contrast::blur(Y,w,h,1.0):smooth(Y,w,h,1);
        auto l2=gaussian?Contrast::blur(l1,w,h,2.0):smooth(l1,w,h,2);
        if(!gaussian&&(radii[1]!=1.f||centers[1]!=0.f)){
            const float oct=std::exp2(centers[1]);
            const float f=std::pow(std::sqrt(5.f),.5f*(radii[1]-1.f));
            const float lower=oct/f, upper=std::sqrt(5.f)*oct*f;
            l1=scaledSmooth(Y,w,h,lower);
            l2=scaledSmooth(l1,w,h,std::sqrt(std::max(.01f,upper*upper-lower*lower)));
        }
        const bool changedFine=!gaussian&&(radii[0]!=1.f||centers[0]!=0.f);
        std::vector<float> fineLow,fineHigh;
        if(changedFine){
            const float oct=std::exp2(centers[0]);
            fineLow=scaledSmooth(Y,w,h,oct*std::max(0.f,(1.f-radii[0])*.5f));
            fineHigh=scaledSmooth(Y,w,h,oct*(1.f+radii[0])*.5f);
        }else if(!gaussian&&(radii[1]!=1.f||centers[1]!=0.f)){
            fineLow=Y;fineHigh=smooth(Y,w,h,1);
        }
        auto fineAt=[&](size_t i){return fineHigh.empty()?Y[i]-l1[i]:fineLow[i]-fineHigh[i];};
        // Keep sub-threshold details in the original; only their gain is suppressed.
        for(int y=8;y<h-8;y+=3)for(int x=8;x<w-8;x+=3){
            size_t i=size_t(y)*w+x;
            if((full?Y[i]<.025f:(rho[i]>1.13&&rho[i]<1.45))&&Y[i]>.0001f){sky[0].push_back(fineAt(i));sky[1].push_back(l1[i]-l2[i]);}
        }
        for(int q=0;q<2;q++){
            auto &v=sky[q];cut[q]=q==0?.00018f:.00013f;
            if(v.size()>40){
                auto mid=v.begin()+v.size()/2;
                std::nth_element(v.begin(),mid,v.end());const float med=*mid;
                for(auto& a:v)a=std::abs(a-med);
                std::nth_element(v.begin(),mid,v.end());
                cut[q]=std::max(cut[q],2.2f*1.4826f*(*mid));
            }
        }
        for(size_t i=0;i<n;i++){
            // Cache unmasked detail inside the disk only, so slider changes need no new blur.
            if(!full&&!(rho[i]<1.f))continue;
            limbMask[i]=full?1.f:Contrast::soft((.97f-rho[i])/.08f);
            const float b[]={fineAt(i),l1[i]-l2[i]};
            // Fade the extra protection out smoothly for stronger coefficients.
            const float scale=std::max(cut[0],.00065f);
            fineNoiseWeight[i]=1.f-Contrast::soft((std::abs(b[0])/scale-1.f)/7.f);
            fineDenoise[i]=b[0]*fineNoiseWeight[i]/std::max(Y[i],.045f);
            const float medScale=std::max(cut[1],.00065f);
            mediumNoiseWeight[i]=1.f-Contrast::soft((std::abs(b[1])/medScale-1.f)/7.f);
            mediumDenoise[i]=b[1]*mediumNoiseWeight[i]/std::max(Y[i],.045f);
            for(int q=0;q<2;q++){
                const float v=std::copysign(std::max(0.f,std::abs(b[q])-cut[q]),b[q]);
                bands[q][i]=std::clamp((q==0?4.8f:4.0f)*v/std::max(Y[i],.045f),-.38f,.38f);
            }
        }
    }
    void matchStrength(const Wavelet& reference){
        for(int k=0;k<2;k++){
            double a=0,b=0;
            for(size_t i=0;i<bands[k].size();i++){
                float x=band(k,i),y=reference.band(k,i);
                if(std::abs(x)<.001f&&std::abs(y)<.001f)continue;
                a+=x*x;b+=y*y;
            }
            if(a>0&&b>0)matched[k]=std::clamp(float(std::sqrt(b/a)),.60f,1.65f);
        }
    }
    static float mediumDrive(float position){
        position=std::clamp(position,0.f,1.f);
        const float above=std::max(0.f,(position-1.f/3)/(2.f/3));
        return position+2.5f*above*above;
    }
    static float fineDrive(float position){
        position=std::clamp(position,0.f,1.f);
        const float above=std::max(0.f,(position-1.f/3)/(2.f/3));
        const float top=std::max(0.f,(position-.65f)/.35f);
        return position+5.f*above*above+4.f*top*top;
    }
    float gain(size_t i,float fine,float medium,float protection=1.f,float fineNoise=0.f,float mediumNoise=0.f)const{
        if(i>=bands[0].size())return 0;
        const float mask=std::lerp(1.f,limbMask[i],protection);
        const float damp=std::clamp(fineNoise,0.f,1.f);
        return matched[0]*(mask*bands[0][i])*fineDrive(fine)*(1.f-damp*fineNoiseWeight[i])
            +matched[1]*(mask*bands[1][i])*mediumDrive(medium)*(1.f-mediumNoise*mediumNoiseWeight[i])
            -limbMask[i]*.92f*(damp*fineDenoise[i]+mediumNoise*mediumDenoise[i]);
    }
};
}
