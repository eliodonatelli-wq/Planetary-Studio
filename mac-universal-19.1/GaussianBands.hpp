#pragma once
#include "Contrast.hpp"
#include <array>
namespace planetary::finish {
// Independent difference-of-Gaussians decomposition; signed coefficients have no DC gain.
// Strength is linear. Suppression is exclusively the user-selected denoise.
struct GaussianBands {
    std::array<std::vector<float>,3> detail,fineRGB,mediumRGB,coarseRGB;
    std::array<float,3> fineNoiseRGB{},mediumNoiseRGB{},coarseNoiseRGB{};float fineGainBase=280.f;
    std::array<float,3> noise{};
    GaussianBands()=default;
    GaussianBands(const stack::Result& r,std::array<float,3> radius,std::array<float,3> center){
        const int w=r.w,h=r.h;size_t n=size_t(w)*h;
        std::vector<float> y(n);
        for(size_t j=0;j<n;++j){const auto* p=&r.pixels[j*3];y[j]=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535.f;}
        const std::array<float,3> sigma{.4f,.8f,1.2f};
        const std::array<float,3> baseLower{0.f,.4f,.4f};
        // Generate the default dyadic levels once; adjusted scales are independent.
        std::vector<float> previous=y;
        for(int k=0;k<3;++k){
            const float oct=std::exp2(center[k]);
            const float upper=sigma[k]*oct*radius[k],lower=k==0?0.f:baseLower[k]*oct/radius[k];
            auto hi=Contrast::blur(y,w,h,std::max(.20f,upper));
            bool normal=std::abs(radius[k]-1.f)<.001f&&std::abs(center[k])<.001f;
            bool prevNormal=k==0||(std::abs(radius[k-1]-1.f)<.001f&&std::abs(center[k-1])<.001f);
            auto lo=k==0?y:Contrast::blur(y,w,h,std::max(.20f,std::min(lower,upper*.95f)));
            detail[k].resize(n);
            std::vector<float> sample;sample.reserve(n/64+1);
            for(size_t j=0;j<n;j++){detail[k][j]=lo[j]-hi[j];if(j%64==0&&y[j]>.002f)sample.push_back(std::abs(detail[k][j]));}
            if(!sample.empty()){auto m=sample.begin()+sample.size()/2;std::nth_element(sample.begin(),m,sample.end());noise[k]=std::max(.00008f,*m*1.4826f);}
            if(k==0){
                // Use a pixel-scale Gaussian; normalize its neighbouring-pixel response as Radius changes.
                auto edgeWeight=[](float radius){float r=std::max(.20f,radius);return std::exp(-.5f/(r*r));};
                const float response=edgeWeight(std::max(.20f,upper));
                fineGainBase=std::clamp(280.f*edgeWeight(.4f)/std::max(.003f,response),15.f,1400.f);
                for(int c=0;c<3;c++){
                    std::vector<float> channel(n);for(size_t j=0;j<n;j++)channel[j]=r.pixels[j*3+c]/65535.f;
                    auto blur=Contrast::blur(channel,w,h,std::max(.20f,upper));fineRGB[c].resize(n);
                    std::vector<float> coeff;for(size_t j=0;j<n;j++){fineRGB[c][j]=channel[j]-blur[j];if(j%64==0&&y[j]>.002f)coeff.push_back(std::abs(fineRGB[c][j]));}
                    if(!coeff.empty()){auto it=coeff.begin()+coeff.size()/2;std::nth_element(coeff.begin(),it,coeff.end());fineNoiseRGB[c]=std::max(.000006f,*it*1.4826f);}
                }
            }
            if(k==1){
                for(int c=0;c<3;c++){
                    std::vector<float> channel(n);for(size_t j=0;j<n;j++)channel[j]=r.pixels[j*3+c]/65535.f;
                    auto loC=Contrast::blur(channel,w,h,std::max(.20f,std::min(lower,upper*.95f)));
                    auto hiC=Contrast::blur(channel,w,h,std::max(.20f,upper));mediumRGB[c].resize(n);
                    std::vector<float> coeff;for(size_t j=0;j<n;j++){mediumRGB[c][j]=loC[j]-hiC[j];if(j%64==0&&y[j]>.002f)coeff.push_back(std::abs(mediumRGB[c][j]));}
                    if(!coeff.empty()){auto it=coeff.begin()+coeff.size()/2;std::nth_element(coeff.begin(),it,coeff.end());mediumNoiseRGB[c]=std::max(.000006f,*it*1.4826f);}
                }
            }
            if(k==2){
                for(int c=0;c<3;c++){
                    std::vector<float> channel(n);for(size_t j=0;j<n;j++)channel[j]=r.pixels[j*3+c]/65535.f;
                    auto loC=Contrast::blur(channel,w,h,std::max(.20f,std::min(lower,upper*.95f)));
                    auto hiC=Contrast::blur(channel,w,h,std::max(.20f,upper));coarseRGB[c].resize(n);
                    std::vector<float> coeff;for(size_t j=0;j<n;j++){coarseRGB[c][j]=loC[j]-hiC[j];if(j%64==0&&y[j]>.002f)coeff.push_back(std::abs(coarseRGB[c][j]));}
                    if(!coeff.empty()){auto it=coeff.begin()+coeff.size()/2;std::nth_element(coeff.begin(),it,coeff.end());coarseNoiseRGB[c]=std::max(.000006f,*it*1.4826f);}
                }
            }
            previous=std::move(hi);
        }
    }
    float delta(size_t i,std::array<float,3> amount,std::array<float,3> denoise,std::array<float,3> sharp)const {
        const std::array<float,3> maxGain{fineGainBase,41.f,17.6f};
        float result=0;
        for(int k=0;k<3;++k){
            const float val=detail[k][i];
            const float threshold=std::clamp(denoise[k],0.f,1.f)*noise[k]*2.5f;
            const float clean=std::copysign(std::max(0.f,std::abs(val)-threshold),val);
            result+=maxGain[k]*std::clamp(amount[k],0.f,1.f)*std::clamp(sharp[k]*10.f,.1f,10.f)*clean+(clean-val);
        }
        return result;
    }
    std::array<uint16_t,3> apply(const stack::Result& r,size_t j,std::array<float,3> amount,std::array<float,3> denoise,std::array<float,3> sharp)const {
        auto src=&r.pixels[3*j];std::array<uint16_t,3> p{src[0],src[1],src[2]};
        float Y=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535.f;
        if(Y<=1.f/65535.f)return p; // no color or light invented in black background
        float target=std::max(0.f,Y+delta(j,amount,denoise,sharp));
        float gain=std::min(target/Y,65535.f/std::max(1.f,float(std::max({p[0],p[1],p[2]}))));
        // Preserve the broadband colour. Only fine signed chromatic residuals enter the micro-detail.
        const float amountFine=std::clamp(amount[0],0.f,1.f)*std::clamp(sharp[0]*10.f,.1f,10.f);
        const float no=std::clamp(denoise[0],0.f,1.f);
        const float fy=detail[0][j],fyc=std::copysign(std::max(0.f,std::abs(fy)-no*noise[0]*2.5f),fy);
        const float ld=(fineGainBase*amountFine+1.f)*fyc-fy;
        const float amountMedium=std::clamp(amount[1],0.f,1.f)*std::clamp(sharp[1]*10.f,.1f,10.f);
        const float mn=std::clamp(denoise[1],0.f,1.f);
        const float my=detail[1][j],myc=std::copysign(std::max(0.f,std::abs(my)-mn*noise[1]*2.5f),my);
        const float md=(41.f*amountMedium+1.f)*myc-my;
        const float amountCoarse=std::clamp(amount[2],0.f,1.f)*std::clamp(sharp[2]*10.f,.1f,10.f);
        const float cn=std::clamp(denoise[2],0.f,1.f);
        const float cy=detail[2][j],cyc=std::copysign(std::max(0.f,std::abs(cy)-cn*noise[2]*2.5f),cy);
        const float cdL=(17.6f*amountCoarse+1.f)*cyc-cy;
        constexpr float chromaMix=.75f;
        for(int c=0;c<3;c++){
            float v=fineRGB[c][j],vc=std::copysign(std::max(0.f,std::abs(v)-no*fineNoiseRGB[c]*2.5f),v);
            float cd=(fineGainBase*amountFine+1.f)*vc-v;
            float correction=chromaMix*(cd-ld*(p[c]/65535.f)/Y)*65535.f;
            float m=mediumRGB[c][j],mc=std::copysign(std::max(0.f,std::abs(m)-mn*mediumNoiseRGB[c]*2.5f),m);
            float mcd=(41.f*amountMedium+1.f)*mc-m;
            correction+=(mcd-md*(p[c]/65535.f)/Y)*65535.f;
            float co=coarseRGB[c][j],coc=std::copysign(std::max(0.f,std::abs(co)-cn*coarseNoiseRGB[c]*2.5f),co);
            float ccd=(17.6f*amountCoarse+1.f)*coc-co;
            correction+=(ccd-cdL*(p[c]/65535.f)/Y)*65535.f;
            p[c]=uint16_t(std::lround(std::clamp(p[c]*gain+correction,0.f,65535.f)));
        }
        return p;
    }
};
}
