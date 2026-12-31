#pragma once
#include "Quality.hpp"
namespace damage {
struct Report { std::vector<unsigned char> flags; unsigned decode=0, stripes=0; };
inline bool broken(const planetary::ser::Metadata&m,const std::vector<uint8_t>&a){
 const int w=m.width,h=m.height,b=m.bit_depth>8?2:1,c=m.channels;
 if(w<48||h<48)return false;
 // Abrupt channel discontinuities in RGB can cancel out in luminance.
 if(c==3){
  int step=std::max(1,w/160),last=-10,hits=0;
  double prev[3]={};
  for(int y=0;y<h;y++){
   double line[3]={},lo=1e6,hi=-1e6;
   for(int x=0;x<w;x+=step)for(int k=0;k<3;k++){
    int i=((y*w+x)*3+k)*b;line[k]+=b==1?a[i]:a[i+1];
   }
   for(int k=0;k<3;k++){
    line[k]/=((w+step-1)/step);double d=line[k]-prev[k];prev[k]=line[k];
    lo=std::min(lo,d);hi=std::max(hi,d);
   }
   if(y>0){
    if(lo>11||hi< -11)return true;
    if(hi-lo>7.5&&y-last>6){last=y;if(++hits>=2)return true;}
   }
  }
 }
 const int phase=4;
 // Coherent colour or intensity step on a single scan boundary, not local texture.
 for(int axis=0;axis<2;++axis){
  int len=axis?h:w,lines=axis?w:h,step=std::max(1,len/90),pitch=(axis?1:w)*c*b*phase;
  for(int y=2*phase;y+phase<lines;y++){
   int votes[6]={};
   for(int x=0;x<len;x+=step){
    int i=(axis?x*w+y:y*w+x)*c*b;
    for(int k=0;k<c;k++,i+=b){
     auto v=[&](int j){return b==1?int(a[j]):((int(a[j])+(a[j+1]<<8))>>8);};
     int u=v(i),t=v(i-pitch),d=u-t;
     if(abs(d)<23||abs(d)<(abs(u-v(i+pitch))+abs(t-v(i-2*pitch)))+12)continue;
     ++votes[k*2+(d>0)];
    }
   }
   for(int k=0;k<c;k++)if(std::max(votes[2*k],votes[2*k+1])>=std::max(19,(len/step)*31/100)){
    auto mean=[&](int y){double sum=0;int samples=0;for(int x=0;x<len;x+=step){
      int i=(axis?x*w+y:y*w+x)*c*b+k*b;
      auto v=[&](int j){return b==1?int(a[j]):((int(a[j])+(a[j+1]<<8))>>8);};
      sum+=v(i);samples++;
      if(c==1&&int(m.color)!=0){sum+=v(i+(axis?1:w)*b);samples++;}
    }return sum/samples;};
    if(y+phase+1>=lines)continue;
    auto u=mean(y),t=mean(y-phase);
    if(fabs(u-t)>15+2*(fabs(u-mean(y+phase))+fabs(t-mean(y-2*phase))))return true;
   }
  }
 }
 return false;
}
}
