#pragma once
#include "Stack.hpp"
#include "DenoiseWeights.hpp"
#include "Synthetic4Weights.hpp"
#include <Accelerate/Accelerate.h>
namespace planetary::finish {
enum class DenoiseMode {Off, Classical, Neural};
inline bool allowDenoise(const stack::Result& r) {
    return r.w>=6&&r.h>=6&&size_t(r.w)<=r.pixels.max_size()/3/r.h&&r.pixels.size()==size_t(r.w)*r.h*3;
}
inline int reflectPixel(int p,int n) {
    // All callers' offsets are at most seven pixels and n >= 6.
    while(p<0||p>=n)p=p<0?-p:2*n-p-2;
    return p;
}
inline stack::Result neuralDenoiseCore(const stack::Result& r,bool detail=false){
    using namespace denoise_weights;
    const int w=r.w,h=r.h,N=w*h,tile=128;
    const int ns[]={3,24,24,24,24,3};
    const float* ws[]={weight0,weight1,weight2,weight3,weight4};
    const float* bs[]={bias0,bias1,bias2,bias3,bias4};
    static_assert(synthetic4_weights::factor==factor);
    if(detail){
        const float* altW[]={synthetic4_weights::weight0,synthetic4_weights::weight1,synthetic4_weights::weight2,synthetic4_weights::weight3,synthetic4_weights::weight4};
        const float* altB[]={synthetic4_weights::bias0,synthetic4_weights::bias1,synthetic4_weights::bias2,synthetic4_weights::bias3,synthetic4_weights::bias4};
        std::copy_n(altW,5,ws);std::copy_n(altB,5,bs);
    }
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
        out.pixels[j]=uint16_t(std::lround(65535.f*std::clamp(z/factor,0.f,1.f)));
    }
    return out;
}
inline void requireDenoise(const stack::Result& r){
    if(!allowDenoise(r))throw std::runtime_error("Denoise requires a valid RGB image at least 6 pixels per side.");
}
inline stack::Result neuralDenoise(const stack::Result& r,bool detail=false)try{
    requireDenoise(r);
    // Five radius-one convolutions plus radius-two residual. Mirror only
    // at real image edges and copy each output pixel from exactly one core.
    constexpr int pad=7,block=512;
    auto out=r;
    for(int64_t y=0;y<r.h;y+=block)for(int64_t x=0;x<r.w;x+=block){
        int w=std::min<int64_t>(block,r.w-x),h=std::min<int64_t>(block,r.h-y);
        stack::Result tile{w+2*pad,h+2*pad,r.count};
        tile.pixels.resize(size_t(tile.w)*tile.h*3);
        auto mirror=[](int64_t i,int n){
            while(i<0||i>=n)i=i<0?-i:2LL*n-i-2;
            return size_t(i);
        };
        for(int j=0;j<tile.h;j++){
            auto row=mirror(y+j-pad,r.h)*r.w;
            for(int i=0;i<tile.w;i++)
                std::copy_n(r.pixels.data()+3*(row+mirror(x+i-pad,r.w)),3,tile.pixels.data()+3*(j*tile.w+i));
        }
        auto filtered=neuralDenoiseCore(tile,detail);
        for(int j=0;j<h;j++)
            std::copy_n(filtered.pixels.data()+3*((j+pad)*tile.w+pad),3*w,out.pixels.data()+3*((y+j)*r.w+x));
    }
    return out;
}catch(const std::bad_alloc&){throw std::runtime_error("Insufficient memory for AI denoise. Close other images or crop the image.");}
inline stack::Result classicalDenoise(const stack::Result& r)try{
    requireDenoise(r);
    if(r.w>std::numeric_limits<int>::max()/2-8||r.h>std::numeric_limits<int>::max()/2-8)
        throw std::runtime_error("Image dimensions exceed the NLM reflection index range.");
    // NLM reads 5 search pixels + 2 patch pixels. Full-width strips keep
    // the original left-to-right sums. Carry one prefix row per shift to
    // preserve IEEE rounding at strip boundaries, recomputing 4 patch rows.
    constexpr int search=5;
    constexpr float inv=1.f/(.02f*.02f*25.f*3.f);
    const int w=r.w,h=r.h,ww=w+4;
    const size_t stride=size_t(ww)+1;
    const int rows=std::max(1,std::min(256,1048576/w));
    auto out=r;
    std::vector<double> carry(120*stride),area(stride*(rows+5));
    for(int first=0;first<h;){
        const int height=std::min(rows,h-first);
        auto begin=r.pixels.begin()+3*size_t(first)*w;
        std::vector<float> sum(begin,begin+3*size_t(height)*w),den(size_t(height)*w,1.f);
        size_t shift=0;
        for(int dy=-search;dy<=search;++dy)for(int dx=-search;dx<=search;++dx){
            if(!dx&&!dy)continue;
            double* prefix=carry.data()+stride*shift++;
            std::copy_n(prefix,stride,area.data());
            for(int y=0;y<height+4;++y){
                int a=reflectPixel(first+y-2,h),b=reflectPixel(a+dy,h);
                double acc=0;
                for(int x=0;x<ww;++x){
                    int c=reflectPixel(x-2,w),d=reflectPixel(c+dx,w);
                    size_t j=3*(size_t(a)*w+c),u=3*(size_t(b)*w+d);
                    float diff=0;
                    for(int ch=0;ch<3;ch++){float q=(float(r.pixels[j+ch])-r.pixels[u+ch])/65535.f;diff+=q*q;}
                    acc+=diff;area[(y+1)*stride+x+1]=acc+area[y*stride+x+1];
                }
            }
            std::copy_n(area.data()+height*stride,stride,prefix);
            for(int y=0;y<height;y++)for(int x=0;x<w;x++){
                size_t j=size_t(y)*w+x,u=size_t(reflectPixel(first+y+dy,h))*w+reflectPixel(x+dx,w);
                size_t a=y*stride+x,b=(y+5)*stride+x;
                float s=std::exp(-float(std::max(0.,area[b+5]-area[b]-area[a+5]+area[a]))*inv);
                den[j]+=s;for(int ch=0;ch<3;ch++)sum[3*j+ch]+=s*r.pixels[3*u+ch];
            }
        }
        for(size_t i=0;i<den.size();++i)for(int c=0;c<3;c++)
            out.pixels[3*(size_t(first)*w+i)+c]=uint16_t(std::lround(std::clamp(sum[3*i+c]/den[i],0.f,65535.f)));
        first+=height;
    }
    return out;
}catch(const std::bad_alloc&){throw std::runtime_error("Insufficient memory for classical denoise. Close other images or crop the image.");}
}
