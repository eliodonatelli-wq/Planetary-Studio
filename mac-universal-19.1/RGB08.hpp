#pragma once
#include "Stack.hpp"
namespace rgb08 {
using Image=planetary::stack::Result;
using Shift=std::array<double,4>;
inline bool mono(const Image&r){
 for(size_t i=0;i<r.pixels.size();i+=3)if(r.pixels[i]!=r.pixels[i+1]||r.pixels[i]!=r.pixels[i+2])return false;
 return true;
}
inline Image apply(const Image&r,Shift s){
 Image out=r;
 for(int k:{0,2}){
  if(!s[k]&&!s[k+1])continue;
  for(int y=0;y<r.h;y++)for(int x=0;x<r.w;x++){
   double a=std::clamp(x-s[k],0.,r.w-1.),b=std::clamp(y-s[k+1],0.,r.h-1.);
   int u=int(a),v=int(b);a-=u;b-=v;
   auto row=[&](int j){size_t i=(size_t(j)*r.w+u)*3+k;return (1-a)*r.pixels[i]+a*r.pixels[i+(u+1<r.w?3:0)];};
   out.pixels[(size_t(y)*r.w+x)*3+k]=uint16_t(std::lround((1-b)*row(v)+b*row(std::min(r.h-1,v+1))));
  }
 }
 return out;
}
// Use the same gradient samples for every candidate. Independent quadrants must agree.
inline Shift estimate(const Image&r){
 Shift s{};int w=r.w,h=r.h,m=int(ceil(4*std::clamp(r.scale,1.f,2.f))),pad=m+3;
 if(w<48||h<48||mono(r))return s;
 int step=std::max(1,int(sqrt(double(w)*h/32000)));
 auto grad=[&](int i,int d){return double(r.pixels[i+d])-r.pixels[i-d];};
 struct Sample{int i,q;double x,y;};std::vector<Sample> samples;
 for(int y=pad;y<h-pad;y+=step)for(int x=pad;x<w-pad;x+=step){
  int i=3*(y*w+x);double a=grad(i+1,6),b=grad(i+1,6*w);
  if(a*a+b*b>128*128)samples.push_back({i,(x>=w/2)+2*(y>=h/2),a,b});
 }
 if(samples.size()<100)return s;
 for(int k:{0,2}){
  double score[17][17]={},peak[5]={};int px[5]={},py[5]={};
  for(int y=-m;y<=m;y++)for(int x=-m;x<=m;x++){
   double ab[5]={},aa[5]={},bb[5]={};int n[5]={};
   for(auto p:samples){
    int i=p.i+k-3*(y*w+x);double a=grad(i,6),b=grad(i,w*6);
    ab[p.q]+=a*p.x+b*p.y;aa[p.q]+=p.x*p.x+p.y*p.y;bb[p.q]+=a*a+b*b;n[p.q]++;
   }
   for(int q=0;q<5;q++){
    if(q<4){ab[4]+=ab[q];aa[4]+=aa[q];bb[4]+=bb[q];n[4]+=n[q];}
    double v=n[q]>=24?ab[q]/sqrt(aa[q]*bb[q]+1):0;
    if(v>peak[q]){peak[q]=v;px[q]=x;py[q]=y;}
    if(q==4)score[y+m][x+m]=v;
   }
  }
  int x=px[4],y=py[4],agree=0;
  if(abs(x)>=m||abs(y)>=m||peak[4]<.76)continue;
  for(int q=0;q<4;q++)if(peak[q]>.65&&hypot(px[q]-x,py[q]-y)<=1.42)agree++;
  if(agree<3)continue;
  auto f=[&](int dx,int dy){return score[y+m+dy][x+m+dx];};
  auto offset=[&](int dx,int dy){return planetary::stack::peak(f(-dx,-dy),f(0,0),f(dx,dy));};
  double dx=x+offset(1,0),dy=y+offset(0,1);
  if(hypot(dx,dy)<.23||(!x&&!y&&peak[4]>.998))continue;
  s[k]=round(dx*100)/100;s[k+1]=round(dy*100)/100;
 }
 return s;
}
}
