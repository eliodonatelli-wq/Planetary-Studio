#pragma once
#include "Contrast.hpp"
#include <Accelerate/Accelerate.h>
namespace planetary::finish {
class Wiener {
    int w,h,nx=1,ny=1,ox,oy;vDSP_Length lx=0,ly=0;
    FFTSetup setup=nullptr;
    std::vector<float> original,sr,si,wr,wi,rho;
    static constexpr float pi=3.14159265358979323846f;
    static float sCurve(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
    static int mirror(int x,int n){int p=2*(n-1);x=(x%p+p)%p;return x<n?x:p-x;}
    void fft(std::vector<float>&r,std::vector<float>&i,FFTDirection dir){
        DSPSplitComplex z={r.data(),i.data()};
        vDSP_fft2d_zip(setup,&z,1,0,lx,ly,dir);
    }
public:
    Wiener(const stack::Result& r,const quality::Frame& f):w(r.w),h(r.h),original(size_t(w)*h),rho(original.size()){
        if(w<2||h<2||w>2048||h>2048)throw std::runtime_error("Wiener is limited to 2048 pixels per side.");
        while(nx<w+48){nx*=2;lx++;}while(ny<h+48){ny*=2;ly++;}
        ox=(nx-w)/2;oy=(ny-h)/2;
        sr.resize(size_t(nx)*ny);si.resize(sr.size());wr.resize(sr.size());wi.resize(sr.size());
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            size_t k=size_t(y)*w+x;auto p=&r.pixels[3*k];
            original[k]=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535;
            rho[k]=std::hypot((x-f.cx)/std::max(1.,f.rx),(y-f.cy)/std::max(1.,f.ry));
        }
        for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
            const int d=std::min({x,y,nx-1-x,ny-1-y});
            sr[size_t(y)*nx+x]=original[size_t(mirror(y-oy,h))*w+mirror(x-ox,w)]*sCurve(d/16.f);
        }
        setup=vDSP_create_fftsetup(std::max(lx,ly),kFFTRadix2);
        if(!setup)throw std::runtime_error("Could not prepare deconvolution.");
        fft(sr,si,FFT_FORWARD);
    }
    Wiener(const Wiener&)=delete;
    ~Wiener(){if(setup)vDSP_destroy_fftsetup(setup);}
    std::vector<float> gains(float sigma,bool full=false){
        std::vector<float> result(original.size(),0);
        if(sigma<=0)return result;
        constexpr float noise=.012f;
        const float k=2*pi*pi*sigma*sigma;
        std::vector<float> hx(nx),hy(ny);
        for(int x=0;x<nx;x++){float u=float(std::min(x,nx-x))/nx;hx[x]=std::exp(-k*u*u);}
        for(int y=0;y<ny;y++){float v=float(std::min(y,ny-y))/ny;hy[y]=std::exp(-k*v*v);}
        for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
            float psf=hx[x]*hy[y];
            float filter=(1+noise)*psf/(psf*psf+noise);
            size_t j=size_t(y)*nx+x;wr[j]=sr[j]*filter;wi[j]=si[j]*filter;
        }
        fft(wr,wi,FFT_INVERSE);
        const float norm=1.f/(nx*ny);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            auto j=size_t(y)*w+x;const float Y=original[j];
            const float taper=full?1.f:sCurve((.985f-rho[j])/.12f);
            if(taper==0)continue;
            const float restored=wr[size_t(y+oy)*nx+x+ox]*norm;
            result[j]=taper*std::clamp((restored-Y)/std::max(.025f,Y),-.45f,.45f);
        }
        return result;
    }
};
}
