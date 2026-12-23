#pragma once
#include "planetary/ser_reader.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace planetary::quality {
enum class Flag { valid, clipped, missing };
struct Frame { unsigned index; Flag flag; double score=0; double cx=0,cy=0,rx=0,ry=0; };
class Analyzer {
 int w,h,channels,depth,bytes,sourceWidth;
 bool surface;
 std::vector<unsigned> gray;
 std::vector<int> rows,cols;
 public:
 explicit Analyzer(const ser::Metadata &m,bool surface_=false):w(m.width/2),h(m.height/2),channels(m.channels),depth(m.bit_depth),
 bytes(m.bit_depth>8?2:1),sourceWidth(m.width),surface(surface_),gray(w*h),rows(h),cols(w){}
 Frame operator()(unsigned index,const std::vector<uint8_t>& raw){
   Frame a{index,Flag::missing};
   if(w<8||h<8)return a;
   std::array<unsigned,256> histogram{};
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){
     unsigned v=0;
     for(int yy=0;yy<2;yy++)for(int xx=0;xx<2;xx++){
       size_t i=(size_t(2*y+yy)*sourceWidth+2*x+xx)*channels*bytes;
       for(int c=0;c<channels;c++,i+=bytes) v+=bytes==1?raw[i]:unsigned(raw[i])+(unsigned(raw[i+1])<<8);
     }
     v=std::min(255u,(v/(4*channels))*255u/((1u<<depth)-1));
     gray[y*w+x]=v;histogram[v]++;
   }
   auto quantile=[&](size_t n){size_t sum=0; for(unsigned i=0;i<256;i++){sum+=histogram[i];if(sum>n)return i;}return 255u;};
   unsigned bg=quantile(gray.size()/10), top=quantile(gray.size()*99/100);
   if(surface){
       // A lunar close-up may fill every pixel. Rank texture/contrast rather than
       // measuring an imaginary limb; preserve a stable registration reference.
       if(top<8||top<bg+4)return a;
       double energy=0,light=0;unsigned n=0;
       const unsigned gate=std::max(3u,top/16);
       for(int y=3;y<h-3;y+=2)for(int x=3;x<w-3;x+=2){
           const int i=y*w+x;if(gray[i]<gate)continue;
           auto g=[&](int j){return int(gray[j]);};
           const int dx=(g(i+2-w)+2*g(i+2)+g(i+2+w))-(g(i-2-w)+2*g(i-2)+g(i-2+w));
           const int dy=(g(i+2*w-1)+2*g(i+2*w)+g(i+2*w+1))-(g(i-2*w-1)+2*g(i-2*w)+g(i-2*w+1));
           energy+=double(dx)*dx+double(dy)*dy;light+=gray[i];++n;
       }
       if(n<32||light<=0||energy<=0)return a;
       a.cx=double(w)-.5;a.cy=double(h)-.5;a.rx=w-4;a.ry=h-4;
       a.flag=Flag::valid;a.score=energy*n/(light*light);
       return a;
   }
   if(top<bg+9)return a;
   unsigned gate=bg+std::max(5u,(top-bg)*18/100);
   std::fill(rows.begin(),rows.end(),0);std::fill(cols.begin(),cols.end(),0);
   for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(gray[y*w+x]>=gate){rows[y]++;cols[x]++;}
   auto extent=[](const std::vector<int>& v){
       int from=0,to=int(v.size())-1;while(from<=to&&v[from]<3)from++;while(to>=from&&v[to]<3)to--;return std::pair(from,to);
   };
   auto [x0,x1]=extent(cols);auto [y0,y1]=extent(rows);
   if(x1-x0<7||y1-y0<7)return a;
   a.cx=x0+x1+.5;a.cy=y0+y1+.5;a.rx=x1-x0;a.ry=y1-y0;
   if(x0==0||y0==0||x1==w-1||y1==h-1){a.flag=Flag::clipped;return a;}
   double rx=(x1-x0)*.43,ry=(y1-y0)*.43, cx=(x0+x1)*.5,cy=(y0+y1)*.5;
   double energy=0,light=0;unsigned n=0;
   // Two-bin gradient on the bright interior only: reject hot pixels and the limb
   // as primary sharpness signals. Bin 2×2 before scoring to reduce Bayer/noise.
   for(int y=std::max(2,y0);y<=std::min(h-3,y1);y++)
       for(int x=std::max(2,x0);x<=std::min(w-3,x1);x++){
          if(std::pow((x-cx)/rx,2)+std::pow((y-cy)/ry,2)>1) continue;
          int i=y*w+x;
          auto g=[&](int j){return int(gray[j]);};
          int dx=(g(i+2-w)+2*g(i+2)+g(i+2+w))-(g(i-2-w)+2*g(i-2)+g(i-2+w));
          int dy=(g(i+2*w-1)+2*g(i+2*w)+g(i+2*w+1))-(g(i-2*w-1)+2*g(i-2*w)+g(i-2*w+1));
          energy+=dx*dx+dy*dy;light+=gray[i];++n;
       }
   if(!n||light<=0)return a;
   a.flag=Flag::valid;a.score=energy*n/(light*light);
   return a;
 }
};
}
