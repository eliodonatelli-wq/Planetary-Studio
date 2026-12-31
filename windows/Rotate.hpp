#pragma once
namespace turn {
inline double normalize(double a){return std::isfinite(a)?std::remainder(a,360.):0.;}
struct Map {
    int w,h,W,H;
    double c,s;
    Map(int x,int y,double degrees):w(x),h(y){
        const double a=normalize(degrees)*M_PI/180;
        c=cos(a);s=sin(a);
        if(fmod(degrees,90.)==0){c=round(c);s=round(s);}
        W=int(ceil(w*fabs(c)+h*fabs(s)));
        H=int(ceil(h*fabs(c)+w*fabs(s)));
    }
    std::pair<double,double> source(double x,double y)const{
        x=(x-.5)*W;y=(y-.5)*H;
        return std::make_pair(.5+(c*x+s*y)/w,.5+(-s*x+c*y)/h);
    }
};
inline void cubic(double t,double *a){
    a[0]=-.5*t*(1-t)*(1-t);a[1]=1+t*t*(1.5*t-2.5);
    a[2]=t*(.5+t*(2-1.5*t));a[3]=-.5*t*t*(1-t);
}
inline planetary::stack::Result apply(planetary::stack::Result a,double angle){
    if(!angle)return a;
    Map m(a.w,a.h,angle);
    if(size_t(m.W)*m.H>INT_MAX/8)throw std::runtime_error("Rotated canvas too large. Reduce the crop or angle.");
    std::vector<uint16_t> out(size_t(m.W)*m.H*3);
    const bool exact=fmod(angle,90.)==0;
    for(int y=0;y<m.H;y++)for(int x=0;x<m.W;x++){
        const double u=x+.5-m.W*.5,v=y+.5-m.H*.5;
        double i=m.c*u+m.s*v+(m.w-1)*.5,j=-m.s*u+m.c*v+(m.h-1)*.5;
        auto d=out.data()+3*(y*m.W+x);
        if(exact){std::copy_n(a.pixels.data()+3*(int(j)*m.w+int(i)),3,d);continue;}
        if(i<=-1||j<=-1||i>=m.w||j>=m.h)continue;
        double alpha=std::min({1.,i+1,m.w-i})*std::min({1.,j+1,m.h-j});
        int l=floor(i),t=floor(j);
        double wx[4],wy[4],sum[3]={};cubic(i-l,wx);cubic(j-t,wy);
        int lo[3]={65535,65535,65535},hi[3]={};
        for(int b=0;b<4;b++)for(int k=0;k<4;k++){
            auto p=a.pixels.data()+3*(std::clamp(t+b-1,0,m.h-1)*m.w+std::clamp(l+k-1,0,m.w-1));
            for(int z=0;z<3;z++){
                sum[z]+=wx[k]*wy[b]*p[z];
                if((b==1||b==2)&&(k==1||k==2)){lo[z]=std::min(lo[z],int(p[z]));hi[z]=std::max(hi[z],int(p[z]));}
            }
        }
        for(int z=0;z<3;z++)d[z]=uint16_t(lround(alpha*std::clamp(sum[z],double(lo[z]),double(hi[z]))));
    }
    a.pixels.swap(out);a.w=m.W;a.h=m.H;return a;
}
}
