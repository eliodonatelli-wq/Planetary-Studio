#include "FinishPipeline.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char**argv){
   using namespace planetary::finish;
   if(argc!=2)return 2;
   std::string p=argv[1];
   planetary::quality::Frame disk{};
   planetary::stack::Result base{};
   std::ifstream(p+"/shape.txt")>>base.h>>base.w>>disk.cx>>disk.cy>>disk.rx>>disk.ry;
   base.count=1200;
   base.pixels.resize(size_t(base.w)*base.h*3);
   std::ifstream raw(p+"/soft_base.rgb16",std::ios::binary);
   if(!raw.read((char*)base.pixels.data(),base.pixels.size()*2))return 2;
   auto exact=base.pixels;
   std::ifstream ref(p+"/deblur_ai.rgb16",std::ios::binary);
   if(!ref.read((char*)exact.data(),exact.size()*2))return 2;
   Pipeline pipe(base,disk);
   Settings s;
   if(pipe.render(s).pixels!=base.pixels)return 3;
   s.aiDeconvolution=100;
   auto full=pipe.render(s);
   int maxDiff=0;
   size_t restored=0,ring=0;
   for(int y=0;y<base.h;++y)for(int x=0;x<base.w;++x){
       double rho=std::hypot((x-disk.cx)/disk.rx,(y-disk.cy)/disk.ry);
       size_t j=3*(size_t(y)*base.w+x);
       if(rho<.685)for(int c=0;c<3;c++)
           maxDiff=std::max(maxDiff,std::abs(int(exact[j+c])-full.pixels[j+c]));
       if(rho>.90&&rho<.98){
           ++ring;
           restored+=full.pixels[j+1]!=base.pixels[j+1];
       }
   }
   if(maxDiff>2||restored<ring/2||!ring)return 4;
   std::cout<<"Near-limb pixels now corrected: "<<restored<<" / "<<ring<<"; centre unchanged within "<<maxDiff<<"/65535\n";
   s.aiDeconvolution=50;
   auto half=pipe.render(s);
   for(size_t j=0;j<exact.size();++j)if(half.pixels[j]!=(unsigned(full.pixels[j])+base.pixels[j]+1)/2)return 5;
   s.aiDeconvolution=800;
   const auto boost=pipe.render(s);
   uint64_t fullDiff=0,boostDiff=0;
   for(size_t j=0;j<exact.size();++j){
       int d=int(full.pixels[j])-base.pixels[j];
       if(boost.pixels[j]!=std::clamp(int(base.pixels[j])+8*d,0,65535))return 10;
       fullDiff+=std::abs(d);
       boostDiff+=std::abs(int(boost.pixels[j])-base.pixels[j]);
   }
   if(boostDiff<6*fullDiff)return 11;
   std::cout<<"Visible correction ratio: "<<double(boostDiff)/fullDiff<<"x\n";
   s.aiDeconvolution=1600;
   const auto wider=pipe.render(s);
   uint64_t widerDiff=0;
   for(size_t j=0;j<exact.size();++j){
       int d=int(full.pixels[j])-base.pixels[j];
       if(wider.pixels[j]!=std::clamp(int(base.pixels[j])+16*d,0,65535))return 12;
       widerDiff+=std::abs(int(wider.pixels[j])-base.pixels[j]);
   }
   if(widerDiff*10<19*boostDiff)return 13;
   std::cout<<"1600% vs 800% pixel change: "<<double(widerDiff)/boostDiff<<"x\n";
   s.aiDeconvolution=3200;
   auto max=pipe.render(s);
   uint64_t maxChange=0;
   for(size_t j=0;j<exact.size();++j){
       int d=int(full.pixels[j])-base.pixels[j];
       if(max.pixels[j]!=std::clamp(int(base.pixels[j])+32*d,0,65535))return 14;
       maxChange+=std::abs(int(max.pixels[j])-base.pixels[j]);
   }
   if(maxChange*10<19*widerDiff)return 15;
   std::cout<<"3200% vs 1600% pixel change: "<<double(maxChange)/widerDiff<<"x\n";
   s.aiDeconvolution=100;s.denoiseMode=DenoiseMode::Neural;s.denoiseAmount=50;
   auto together=pipe.render(s);auto noise=neuralDenoise(full);
   for(size_t j=0;j<exact.size();++j)if(together.pixels[j]!=(unsigned(full.pixels[j])+noise.pixels[j]+1)/2)return 6;
   s.medium=s.fine=1;
   auto after=pipe.render(s);
   if(after.pixels==together.pixels)return 7;
   s.aiDeconvolution=0;s.denoiseAmount=0;s.radiusTenths=16;
   auto wiener=pipe.render(s);
   Pipeline clean(base,disk);
   if(wiener.pixels!=clean.render(s).pixels||wiener.pixels==after.pixels)return 8;
   s.aiDeconvolution=100;s.denoiseAmount=50;s.radiusTenths=0;
   if(pipe.render(s).pixels!=after.pixels)return 9;
   std::cout<<"Native vs prototype maximum error: "<<maxDiff<<"/65535; zero, mix, denoise order, wavelets and Wiener switching pass.\n";
}
