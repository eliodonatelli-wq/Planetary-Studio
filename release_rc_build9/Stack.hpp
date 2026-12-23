#pragma once
#include "Quality.hpp"
#include <atomic>
#include <memory>
#include <limits>
#include <stdexcept>
namespace planetary::stack {
struct Result {
    int w,h;size_t count;
    std::vector<uint16_t> pixels;
    double maxShift=0;
    bool local=false; unsigned accepted=0;float scale=1.f,pixfrac=0.f;
};
}
#include "Drizzle.hpp"
namespace planetary::stack {
inline double peak(double a,double b,double c){
    double d=a-2*b+c;
    return d < -1e-8 ? std::clamp(.5*(a-c)/d,-.5,.5) : 0.;
}
template<class Source,class Report>
Result run(Source& reader,const std::vector<quality::Frame>& rank,size_t n,const std::atomic_bool& stop,Report report,bool local=false,float scale=1.f,float pixfrac=.78f,bool surface=false){
    const auto &m=reader.metadata();const int w=m.width,h=m.height,bw=w/2,bh=h/2;
    const unsigned depth=m.bit_depth,bytes=depth>8?2:1, channels=m.channels,kind=static_cast<int>(m.color);
    // Windows allows full 3840 x 2160 SER frames within the existing video budget.
#ifdef _WIN32
    constexpr uint64_t stackLimit=8400000;
#else
    const uint64_t stackLimit=reader.compressed()?8400000:8000000;
#endif
    if(w<16||h<16||uint64_t(w)*h>stackLimit)throw std::runtime_error("Image dimensions are not supported.");
    if(!n||n>rank.size())throw std::runtime_error("Invalid frame selection.");
    if(surface&&(local||scale!=1.f))throw std::runtime_error("Lunar Surface uses global alignment at native scale.");
    if(!(kind==0||(kind>=8&&kind<=11)||kind==100||kind==101))throw std::runtime_error("Unsupported mosaic format.");
    const size_t area=size_t(w)*h;const float norm=1.f/((1u<<depth)-1);
    Result out{w,h,n,{}};
    if(scale!=1.f&&scale!=1.5f&&scale!=2.f)throw std::runtime_error("Unsupported stack scale.");
    if(scale!=1.f&&(local||area>2500000))throw std::runtime_error("Drizzle requires global alignment and at most 2.5 MP.");
    if(scale!=1.f&&!(pixfrac>=.25f&&pixfrac<=1.f))throw std::runtime_error("Pixfrac must be between 0.25 and 1.00.");
    auto drizzle=scale!=1.f?std::make_unique<Drizzle>(w,h,scale,pixfrac):nullptr;
    std::vector<uint8_t> raw(m.frame_bytes);std::vector<float> rgb(area*3),sum(area*3),g(size_t(bw)*bh),ref;
    std::vector<float> feature(surface?g.size():0),refFeature;
    auto buildFeature=[&]{
        if(!surface)return;
        for(int y=2;y<bh-2;++y)for(int x=2;x<bw-2;++x){
            const auto j=size_t(y)*bw+x;
            feature[j]=g[j]-.25f*(g[j-2]+g[j+2]+g[j-2*bw]+g[j+2*bw]);
        }
    };
    std::vector<unsigned> coverage(area);
    constexpr int pattern[4][4]={{0,1,1,2},{1,0,2,1},{1,2,0,1},{2,1,1,0}};
    auto val=[&](size_t k){const size_t j=k*bytes;return unsigned(raw[j])+(bytes==2?(unsigned(raw[j+1])<<8):0);};
    auto fill=[&](){
       for(int y=0;y<bh;y++)for(int x=0;x<bw;x++){
          unsigned s=0;for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)for(unsigned c=0;c<channels;c++)s+=val((size_t(y*2+dy)*w+x*2+dx)*channels+c);
          g[y*bw+x]=s*norm/(4*channels);
       }
       for(int y=0;y<h;y++)for(int x=0;x<w;x++){
          int i=y*w+x;auto *p=&rgb[3*i];
          if(kind==0){p[0]=p[1]=p[2]=val(i)*norm;}
          else if(kind==100||kind==101){for(unsigned c=0;c<3;c++)p[c]=val(3*i+(kind==100?c:2-c))*norm;}
          else{
             auto pat=pattern[kind-8];unsigned v[3]={},k[3]={};
             for(int yy=std::max(0,y-1);yy<=std::min(h-1,y+1);yy++)
                 for(int xx=std::max(0,x-1);xx<=std::min(w-1,x+1);xx++){int c=pat[(yy&1)*2+(xx&1)];v[c]+=val(yy*w+xx);k[c]++;}
             int own=pat[(y&1)*2+(x&1)];
             for(int c=0;c<3;c++)p[c]=(c==own||!k[c]?val(i):float(v[c])/k[c])*norm;
          }
       }
    };
    const int cx=std::lround((rank[0].cx-.5)/2),cy=std::lround((rank[0].cy-.5)/2);
    const int dx=std::clamp(int(rank[0].rx*.55/2),5,64),dy=std::clamp(int(rank[0].ry*.55/2),5,64);
    if(cx<dx||cy<dy||cx+dx>=bw||cy+dy>=bh)throw std::runtime_error("Reference is too close to the frame edge.");
    out.local=local;
    // Six overlapping zones on the disk. Displacement falls smoothly back to
    // the global registration near the limb. Weak matches never drive a warp.
    const std::array<std::pair<float,float>,6> positions={{{-.46f,-.35f},{0,-.35f},{.46f,-.35f},{-.46f,.35f},{0,.35f},{.46f,.35f}}};
    const double rxb=rank[0].rx/2,ryb=rank[0].ry/2;
    const int patch=std::clamp(int(std::min(rxb,ryb)*.25),5,27);
    std::array<int,6> zx{},zy{};
    for(int k=0;k<6;k++){zx[k]=cx+std::lround(positions[k].first*rxb);zy[k]=cy+std::lround(positions[k].second*ryb);}
    const int step=8,gw=(w+step-1)/step+1,gh=(h+step-1)/step+1;
    std::vector<std::array<float,6>> weights(local?size_t(gw)*gh:0);
    std::vector<std::array<float,2>> field(weights.size());
    if(local)for(int y=0;y<gh;y++)for(int x=0;x<gw;x++){
        double nx=(x*step-2*cx)/(2*rxb),ny=(y*step-2*cy)/(2*ryb),rr=std::hypot(nx,ny);
        auto &q=weights[y*gw+x];double sum=0;
        for(int k=0;k<6;k++){double r=std::hypot(nx-positions[k].first,ny-positions[k].second)/.77;q[k]=r<1?float(std::pow(1-r*r,2)):0;sum+=q[k];}
        double edge=std::clamp((.97-rr)/.24,0.,1.);edge=edge*edge*(3-2*edge);
        for(auto &a:q)a*=float(edge/(sum+.2));
    }
    std::vector<quality::Frame> readOrder;
    if(reader.compressed()){
        readOrder.assign(rank.begin(),rank.begin()+n);
        if(n>1)std::sort(readOrder.begin()+1,readOrder.end(),[](const auto& a,const auto& b){return a.index<b.index;});
    }
    for(size_t i=0;i<n;i++){
       if(stop)return {};
       const auto f=readOrder.empty()?rank[i]:readOrder[i];reader.read_frame(f.index,raw);fill();buildFeature();
       float sx=0,sy=0;
       if(i==0){ref=g;if(surface)refFeature=feature;}
       else {
          int x0=std::lround((f.cx-.5)/2)-cx, y0=std::lround((f.cy-.5)/2)-cy;
          auto score=[&](int u,int v,bool useFeatures=false,int stride=3){
             const int border=useFeatures?2:0;
             if(cx+u-dx<border||cy+v-dy<border||cx+u+dx>=bw-border||cy+v+dy>=bh-border)return -2.;
             double a=0,b=0,c=0,d=0,e=0;int k=0;
             const auto& base=useFeatures?refFeature:ref;
             const auto& current=useFeatures?feature:g;
             for(int y=cy-dy;y<=cy+dy;y+=stride)for(int x=cx-dx;x<=cx+dx;x+=stride){
                float p=base[y*bw+x],q=current[(y+v)*bw+x+u];a+=p;b+=q;c+=p*p;d+=q*q;e+=p*q;k++;
             }
             return (k*e-a*b)/std::sqrt(std::max(1e-12,(k*c-a*a)*(k*d-b*b)));
          };
          double best=-2;int bx=x0,by=y0;
          if(surface){
              // A wide coarse search on structure, followed by crater/high-pass
              // correlation at every nearby shift and subpixel peak refinement.
              const int mx=std::max(0,std::min({64,cx-dx-3,bw-cx-dx-4}));
              const int my=std::max(0,std::min({64,cy-dy-3,bh-cy-dy-4}));
              for(int y=-my;y<=my;y+=4)for(int x=-mx;x<=mx;x+=4){
                  const double s=score(x,y,false,5);if(s>best){best=s;bx=x;by=y;}
              }
              const int coarseX=bx,coarseY=by;best=-2;
              for(int y=std::max(-my,coarseY-5);y<=std::min(my,coarseY+5);++y)
                  for(int x=std::max(-mx,coarseX-5);x<=std::min(mx,coarseX+5);++x){
                      const double s=score(x,y,true);if(s>best){best=s;bx=x;by=y;}
                  }
              // Never average an unregistered surface on top of the reference.
              if(best<.20){--out.count;if((i%24)==23)report(i+1,n);continue;}
          }else{
              for(int y=y0-3;y<=y0+3;y++)for(int x=x0-3;x<=x0+3;x++){
                  double s=score(x,y);if(s>best){best=s;bx=x;by=y;}
              }
              if(best<=-2)throw std::runtime_error("No overlap to align the disk.");
          }
          double al=score(bx-1,by,surface),ar=score(bx+1,by,surface),au=score(bx,by-1,surface),ad=score(bx,by+1,surface);
          sx=2*(bx+((al>-2&&ar>-2)?peak(al,best,ar):0));
          sy=2*(by+((au>-2&&ad>-2)?peak(au,best,ad):0));
       }
       out.maxShift=std::max(out.maxShift,double(std::hypot(sx,sy)));
       if(drizzle){drizzle->add(rgb,sx,sy);if((i%24)==23)report(i+1,n);continue;}
       if(local){
          std::array<float,6> lx{},ly{};
          const int bx=std::lround(sx/2),by=std::lround(sy/2);
          unsigned previously=out.accepted;
          if(i)for(int k=0;k<6;k++){
              auto corr=[&](int u,int v){
                  const int x0=zx[k]-patch,y0=zy[k]-patch,x1=zx[k]+patch,y1=zy[k]+patch;
                  if(x0<4||y0<4||x1+4>=bw||y1+4>=bh||x0+u<4||y0+v<4||x1+u+4>=bw||y1+v+4>=bh)return -2.;
                  auto hp=[&](const auto& a,int j){return a[j]-.25f*(a[j-4]+a[j+4]+a[j-4*bw]+a[j+4*bw]);};
                  double aa=0,bb=0,ab=0;int samples=0;
                  for(int y=y0;y<=y1;y+=2)for(int x=x0;x<=x1;x+=2){
                      float p=hp(ref,y*bw+x),q=hp(g,(y+v)*bw+x+u);aa+=p*p;bb+=q*q;ab+=p*q;samples++;
                  }
                  return aa/samples>3e-7&&bb/samples>3e-7?ab/std::sqrt(aa*bb):-2.;
              };
              double best=corr(bx,by);int ux=bx,uy=by;
              for(int v=by-2;v<=by+2;v++)for(int u=bx-2;u<=bx+2;u++){
                  double c=corr(u,v);if(c>best){best=c;ux=u;uy=v;}
              }
              if(best<.42||std::abs(ux-bx)==2||std::abs(uy-by)==2)continue;
              double l=corr(ux-1,uy),r=corr(ux+1,uy),u=corr(ux,uy-1),d=corr(ux,uy+1);
              if(std::min({l,r,u,d})<=-2)continue;
              const float trust=std::clamp(float((best-.42)/.30),0.f,1.f);
              lx[k]=std::clamp(float(2*(ux+peak(l,best,r))-sx),-3.f,3.f)*trust;
              ly[k]=std::clamp(float(2*(uy+peak(u,best,d))-sy),-3.f,3.f)*trust;out.accepted++;
          }
          if(out.accepted!=previously){
          for(size_t j=0;j<weights.size();j++){
              float tx=sx,ty=sy;for(int k=0;k<6;k++){tx+=weights[j][k]*lx[k];ty+=weights[j][k]*ly[k];}field[j]={tx,ty};
          }
          for(int y=0;y<h;y++)for(int x=0;x<w;x++){
              const int j=(y/step)*gw+x/step;const float gx=float(x%step)/step,gy=float(y%step)/step;
              auto shift=[&](int k){return (1-gy)*((1-gx)*field[j][k]+gx*field[j+1][k])+gy*((1-gx)*field[j+gw][k]+gx*field[j+gw+1][k]);};
              float fx=x+shift(0),fy=y+shift(1);int u=std::floor(fx),v=std::floor(fy);
              if(u<0||v<0||u+1>=w||v+1>=h)continue;
              float a=fx-u,b=fy-v;
              const int to=y*w+x,from=v*w+u;coverage[to]++;
              for(int c=0;c<3;c++){
                  const int j=3*from+c;
                  sum[3*to+c]+=(1-b)*((1-a)*rgb[j]+a*rgb[j+3])+b*((1-a)*rgb[j+3*w]+a*rgb[j+3*w+3]);
              }
          }
          if((i%24)==23)report(i+1,n);
          continue;
          }
       }
       if(surface){
           // Include the complete reference frame. Clamped neighbours at exact
           // borders avoid an artificial black line on lunar surface images.
           for(int y=0;y<h;++y)for(int x=0;x<w;++x){
               const float fx=x+sx,fy=y+sy;
               if(fx<0||fy<0||fx>w-1||fy>h-1)continue;
               const int u=std::floor(fx),v=std::floor(fy),u1=std::min(u+1,w-1),v1=std::min(v+1,h-1);
               const float a=fx-u,b=fy-v;
               const int k=y*w+x;coverage[k]++;
               for(int c=0;c<3;c++)
                   sum[3*k+c]+=(1-b)*((1-a)*rgb[3*(v*w+u)+c]+a*rgb[3*(v*w+u1)+c])+
                       b*((1-a)*rgb[3*(v1*w+u)+c]+a*rgb[3*(v1*w+u1)+c]);
           }
           if((i%24)==23)report(i+1,n);
           continue;
       }
       const int u=std::floor(sx),v=std::floor(sy);
       const float a=sx-u,b=sy-v,aa=1-a,bb=1-b;
       for(int y=std::max(0,-v);y<std::min(h,h-v-1);y++)for(int x=std::max(0,-u);x<std::min(w,w-u-1);x++){
          const int k=y*w+x,s=(y+v)*w+x+u;coverage[k]++;
          for(int c=0;c<3;c++){
              const int j=3*s+c;
              sum[3*k+c]+=bb*(aa*rgb[j]+a*rgb[j+3])+b*(aa*rgb[j+3*w]+a*rgb[j+3*w+3]);
          }
       }
       if((i%24)==23)report(i+1,n);
    }
    if(surface&&n>1&&out.count<2)throw std::runtime_error("No reliable surface overlap between frames.");
    if(drizzle){drizzle->finish(out);out.pixfrac=pixfrac;return out;}
    out.pixels.resize(area*3);
    for(size_t i=0;i<area;i++)if(coverage[i])for(int c=0;c<3;c++)out.pixels[3*i+c]=uint16_t(std::lround(std::clamp(sum[3*i+c]/coverage[i],0.f,1.f)*65535.f));
    return out;
}
}
namespace planetary::stack {
inline std::vector<uint8_t> tiff(const Result& r){
    std::vector<uint8_t> data;
    auto u16=[&](uint16_t v){data.push_back(v&255);data.push_back(v>>8);};
    auto u32=[&](uint32_t v){u16(v&65535);u16(v>>16);};
    constexpr unsigned fields=12, bits=8+2+fields*12+4, image=bits+6;
    data.reserve(image+r.pixels.size()*2);
    u16(0x4949);u16(42);u32(8);u16(fields);
    auto field=[&](unsigned tag,unsigned kind,unsigned n,unsigned value){u16(tag);u16(kind);u32(n);u32(value);};
    field(256,4,1,r.w);field(257,4,1,r.h);field(258,3,3,bits);
    field(259,3,1,1);field(262,3,1,2);field(273,4,1,image);
    field(274,3,1,1);field(277,3,1,3);field(278,4,1,r.h);
    field(279,4,1,r.pixels.size()*2);field(284,3,1,1);field(339,3,1,1);
    u32(0);u16(16);u16(16);u16(16);
    for(auto sample:r.pixels)u16(sample);
    return data;
}
}
