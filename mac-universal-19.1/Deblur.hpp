#pragma once
#include "Denoise.hpp"
#include "DeblurWeights.hpp"
#include "LunarWeights.hpp"
namespace planetary::finish {
inline constexpr size_t deblurMaxPixels=8000000;
inline bool allowDeblur(const stack::Result& r,const quality::Frame& disk){
    return r.w>=9&&r.h>=9&&size_t(r.w)*r.h<=deblurMaxPixels&&
        std::isfinite(disk.cx)&&std::isfinite(disk.cy)&&disk.rx>0&&disk.ry>0&&
        std::isfinite(disk.rx)&&std::isfinite(disk.ry);
}
inline stack::Result deblurBlock(const stack::Result& raw,bool lunar=false){
    using namespace deblur_weights;
    constexpr int tile=128;
    const int w=raw.w,h=raw.h,N=w*h;
    const int chans[]={1,20,20,20,20,1},dilation[]={1,2,2,1,1};
    const float* ws[]={lunar?lunar_weights::weight0:weight0,lunar?lunar_weights::weight1:weight1,lunar?lunar_weights::weight2:weight2,lunar?lunar_weights::weight3:weight3,lunar?lunar_weights::weight4:weight4};
    const float* bs[]={lunar?lunar_weights::bias0:bias0,lunar?lunar_weights::bias1:bias1,lunar?lunar_weights::bias2:bias2,lunar?lunar_weights::bias3:bias3,lunar?lunar_weights::bias4:bias4};
    std::vector<float> luma(N),row(N),src(N),dest,cols(tile*180);
    for(int i=0;i<N;++i){
        auto p=&raw.pixels[3*i];
        luma[i]=(.2126f*p[0]+.7152f*p[1]+.0722f*p[2])/65535.f;
    }
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        float v=0;
        for(int d=-4;d<=4;++d)v+=luma[y*w+reflectPixel(x+d,w)];
        row[y*w+x]=v;
    }
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        float v=0;
        for(int d=-4;d<=4;++d)v+=row[reflectPixel(y+d,h)*w+x];
        src[y*w+x]=48.f*(luma[y*w+x]-v/81.f);
    }
    for(int k=0;k<5;++k){
        int ci=chans[k],co=chans[k+1],step=dilation[k],kernel=ci*9;
        dest.resize(size_t(N)*co);
        for(int start=0;start<N;start+=tile){
            int m=std::min(tile,N-start);
            for(int t=0;t<m;++t){
                const int y=(start+t)/w,x=(start+t)%w;
                auto* a=&cols[t*kernel];
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                    const int off=3*(dy+1)+dx+1, yy=y+step*dy,xx=x+step*dx;
                    const float* p=(yy>=0&&yy<h&&xx>=0&&xx<w)?&src[(size_t(yy)*w+xx)*ci]:nullptr;
                    for(int c=0;c<ci;++c)a[c*9+off]=p?p[c]:0.f;
                }
            }
            float* dst=&dest[size_t(start)*co];
            cblas_sgemm(CblasRowMajor,CblasNoTrans,CblasTrans,m,co,kernel,1.f,cols.data(),kernel,ws[k],kernel,0.f,dst,co);
            for(int i=0;i<m;++i)for(int c=0;c<co;++c){
                auto& v=dst[i*co+c];v+=bs[k][c];if(k<4&&v<0.f)v*=.1f;
            }
        }
        src.swap(dest);
    }
    auto out=raw;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const int i=y*w+x;
        // Apply the same correction across the frame. No automatic limb taper.
        const float g=1.f+std::clamp(src[i]/48.f,-.025f,.025f)/std::max(luma[i],.025f);
        for(int c=0;c<3;++c)out.pixels[3*i+c]=uint16_t(std::lround(std::clamp(raw.pixels[3*i+c]*g,0.f,65535.f)));
    }
    return out;
}
inline stack::Result neuralDeblur(const stack::Result& raw,const quality::Frame& disk,bool lunar=false){
    if(!allowDeblur(raw,disk))return raw;
    constexpr int block=384;
    // 4 pixels from the box high-pass and 1+2+2+1+1 from the CNN.
    constexpr int halo=11;
    if(raw.w<=block&&raw.h<=block)return deblurBlock(raw,lunar);
    auto out=raw;
    for(int y=0;y<raw.h;y+=block)for(int x=0;x<raw.w;x+=block){
        int w=std::min(block,raw.w-x),h=std::min(block,raw.h-y);
        int x0=std::max(0,x-halo),y0=std::max(0,y-halo);
        int bw=std::min(raw.w,x+w+halo)-x0,bh=std::min(raw.h,y+h+halo)-y0;
        stack::Result input{bw,bh,raw.count};
        input.pixels.resize(size_t(bw)*bh*3);
        for(int row=0;row<bh;row++)
            std::copy_n(raw.pixels.data()+(size_t(y0+row)*raw.w+x0)*3,bw*3,
                        input.pixels.data()+size_t(row)*bw*3);
        auto filtered=deblurBlock(input,lunar);
        for(int row=0;row<h;row++)
            std::copy_n(filtered.pixels.data()+(size_t(y+row-y0)*bw+x-x0)*3,w*3,
                        out.pixels.data()+(size_t(y+row)*raw.w+x)*3);
    }
    return out;
}
}
