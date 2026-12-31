#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
namespace families10 {
// Keep each pixel's original coverage, including the confidence falloff at the limb.
inline std::vector<float> smooth(const unsigned char *m,int w,int h,int n){
 const size_t count=size_t(w)*h;
 std::vector<float> out(count*n,0),tmp(count);
 // Estimate equivalent disk diameter from confidence, independent of sky padding.
 double area=0;
 for(size_t i=0;i<count*n;i+=n){
  int sum=0;for(int k=0;k<n;k++)sum+=m[i+k];
  if(sum>=128)area++;
 }
 const int radius=std::clamp(int(std::round(.032*std::sqrt(4*area/3.14159265))),3,std::max(3,std::min(w,h)/16));
 // Three separable sliding boxes approximate a Gaussian. No RGB is sampled.
 std::vector<float> plane(count);
 auto pass=[&](const float* src,float* dst,int lines,int len,int step,int pitch){
  for(int row=0;row<lines;row++){
   const auto* a=src+size_t(row)*pitch;auto* b=dst+size_t(row)*pitch;
   double total=0;
   for(int j=0;j<std::min(radius,len);j++)total+=a[size_t(j)*step];
   for(int i=0;i<len;i++){
    if(i+radius<len)total+=a[size_t(i+radius)*step];
    if(i>radius)total-=a[size_t(i-radius-1)*step];
    b[size_t(i)*step]=std::max(0.,total)/(2*radius+1);
   }
  }
 };
 for(int k=0;k<n;k++){
  for(size_t i=0;i<count;i++)plane[i]=m[i*n+k];
  for(int j=0;j<3;j++){pass(plane.data(),tmp.data(),h,w,1,w);pass(tmp.data(),plane.data(),w,h,w,1);}
  for(size_t i=0;i<count;i++)out[i*n+k]=plane[i];
 }
 for(size_t i=0;i<count*n;i+=n){
  float coverage=0,sum=0;
  for(int k=0;k<n;k++){coverage+=m[i+k];sum+=out[i+k];}
  for(int k=0;k<n;k++){
   float fraction=sum>0?out[i+k]/sum:0;
   // Suppress isolated traces of distant families with a continuous taper.
   out[i+k]=fraction*std::min(1.f,fraction/.06f);
  }
  float norm=0;for(int k=0;k<n;k++)norm+=out[i+k];
  for(int k=0;k<n;k++)out[i+k]=norm>0?out[i+k]*coverage/norm:0;
 }
 return out;
}
}
