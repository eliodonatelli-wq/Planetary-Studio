#pragma once
#include "Stack.hpp"
#include "DenoiseWeights.hpp"
#include <Accelerate/Accelerate.h>
namespace planetary::finish {
enum class DenoiseMode {Off, Classical, Neural};
inline bool allowDenoise(const stack::Result& r) {
    return r.w>=6&&r.h>=6&&size_t(r.w)*r.h<=2400000;
}
inline int reflectPixel(int p,int n) {
    // All callers' offsets are at most seven pixels and n >= 6.
    while(p<0||p>=n)p=p<0?-p:2*n-p-2;
    return p;
}
inline stack::Result neuralDenoiseCore(const stack::Result& r){
    using namespace denoise_weights;
    const int w=r.w,h=r.h,N=w*h,tile=128;
    const int ns[]={3,24,24,24,24,3};
    const float* ws[]={weight0,weight1,weight2,weight3,weight4};
    const float* bs[]={bias0,bias1,bias2,bias3,bias4};
    std::vector<float> layers(size_t(N)*3), next, cols(tile*216);
    for(size_t i=0;i<layers.size();++i)layers[i]=(r.pixels[i]/65535.f)*factor;
    for(int k=0;k<5;++k){
        int ci=ns[k],co=ns[k+1],kernel=ci*9;
        next.resize(size_t(N)*co);
        for(int start=0;start<N;start+=tile){
            const int m=std::min(tile,N-start);
            for(int t=0;t<m;++t){
                const int y=(start+t)/w,x=(start+t)%w;
                auto* a=&cols[t*kernel];
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                    const int off=3*(dy+1)+dx+1;
                    const float* in=(y+dy>=0&&y+dy<h&&x+dx>=0&&x+dx<w)
                        ?&layers[(size_t(y+dy)*w+x+dx)*ci]:nullptr;
                    for(int c=0;c<ci;++c)a[c*9+off]=in?in[c]:0.f;
                }
            }
            float* dst=&next[size_t(start)*co];
            cblas_sgemm(CblasRowMajor,CblasNoTrans,CblasTrans,m,co,kernel,1.f,cols.data(),kernel,ws[k],kernel,0.f,dst,co);
            for(int t=0;t<m;++t)for(int c=0;c<co;++c){
                auto& d=dst[t*co+c];d+=bs[k][c];if(k<4)d=std::max(0.f,d);
            }
        }
        layers.swap(next);
    }
    auto out=r;
    // The exported model subtracts a high-pass RGB residual: reflect padded 5x5 mean.
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)for(int c=0;c<3;++c){
        float avg=0;
        for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx)
            avg+=layers[3*(size_t(reflectPixel(y+dy,h))*w+reflectPixel(x+dx,w))+c];
        const size_t j=3*(size_t(y)*w+x)+c;
        float z=(r.pixels[j]/65535.f)*factor-(layers[j]-avg/25.f);
        out.pixels[j]=uint16_t(std::lround(65535.f*std::clamp(std::clamp(z,0.f,1.f)/factor,0.f,1.f)));
    }
    return out;
}
inline stack::Result neuralDenoise(const stack::Result& r){
    if(!allowDenoise(r))throw std::runtime_error("Denoise Lab supports images up to 2.4 megapixels.");
    // Five radius-1 convolutions plus a radius-2 high-pass: supply seven
    // mirrored input pixels so no output pixel sees the zero-padded edge.
    constexpr int pad=7;
    stack::Result halo=r;
    halo.w+=2*pad;halo.h+=2*pad;halo.pixels.resize(size_t(halo.w)*halo.h*3);
    for(int y=0;y<halo.h;++y)for(int x=0;x<halo.w;++x){
        size_t src=3*(size_t(reflectPixel(y-pad,r.h))*r.w+reflectPixel(x-pad,r.w));
        size_t dst=3*(size_t(y)*halo.w+x);
        std::copy_n(r.pixels.data()+src,3,halo.pixels.data()+dst);
    }
    const auto full=neuralDenoiseCore(halo);
    auto out=r;
    for(int y=0;y<r.h;++y)
        std::copy_n(full.pixels.data()+3*(size_t(y+pad)*full.w+pad),size_t(r.w)*3,out.pixels.data()+3*size_t(y)*r.w);
    return out;
}
inline stack::Result classicalDenoise(const stack::Result& r){
    if(!allowDenoise(r))throw std::runtime_error("Denoise Lab supports images up to 2.4 megapixels.");
    const int w=r.w,h=r.h,ww=w+4,hh=h+4;
    constexpr int search=5;constexpr float inv=1.f/(.02f*.02f*25.f*3.f);
    auto out=r;std::vector<float> sum(r.pixels.begin(),r.pixels.end()),den(size_t(w)*h,1.f);
    std::vector<double> area(size_t(ww+1)*(hh+1));
    for(int dy=-search;dy<=search;++dy)for(int dx=-search;dx<=search;++dx){
        if(!dx&&!dy)continue;
        // Match the laboratory NLM: reflect edge for shifted RGB, then reflect the distance map for patches.
        for(int y=0;y<hh;++y){
            const int a=reflectPixel(y-2,h),b=reflectPixel(a+dy,h);double acc=0;
            for(int x=0;x<ww;++x){
                const int c=reflectPixel(x-2,w),d=reflectPixel(c+dx,w);
                const size_t j=3*(size_t(a)*w+c),u=3*(size_t(b)*w+d);
                float diff=0;
                for(int ch=0;ch<3;++ch){float q=(float(r.pixels[j+ch])-r.pixels[u+ch])/65535.f;diff+=q*q;}
                acc+=diff;area[size_t(y+1)*(ww+1)+x+1]=acc+area[size_t(y)*(ww+1)+x+1];
            }
        }
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            const size_t j=size_t(y)*w+x, u=size_t(reflectPixel(y+dy,h))*w+reflectPixel(x+dx,w);
            const size_t a=size_t(y)*(ww+1)+x,b=size_t(y+5)*(ww+1)+x;
            const float s=std::exp(-float(std::max(0.,area[b+5]-area[b]-area[a+5]+area[a]))*inv);
            den[j]+=s;for(int ch=0;ch<3;++ch)sum[3*j+ch]+=s*r.pixels[3*u+ch];
        }
    }
    for(size_t i=0;i<den.size();++i)for(int c=0;c<3;++c)
        out.pixels[3*i+c]=uint16_t(std::lround(std::clamp(sum[3*i+c]/den[i],0.f,65535.f)));
    return out;
}
}
