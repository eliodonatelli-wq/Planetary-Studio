#pragma once
namespace db11 {
using namespace std;
using Image=planetary::stack::Result;
using Color=std::array<double,3>;
static double linear(double v){return v<=.04045?v/12.92:pow((v+.055)/1.055,2.4);}
static double encoded(double v){v=clamp(v,0.,1.);return v<=.0031308?12.92*v:1.055*pow(v,1./2.4)-.055;}
static Color lab(Color v){
  double r=linear(v[0]),g=linear(v[1]),b=linear(v[2]);
  double l=cbrt(.4122214708*r+.5363325363*g+.0514459929*b);
  double m=cbrt(.2119034982*r+.6806995451*g+.1073969566*b);
  double s=cbrt(.0883024619*r+.2817188376*g+.6299787005*b);
  return {.2104542553*l+.7936177850*m-.0040720468*s,1.9779984951*l-2.4285922050*m+.4505937099*s,.0259040371*l+.7827717662*m-.8086757660*s};
}
static Color rgb(Color t){
  double l=t[0]+.3963377774*t[1]+.2158037573*t[2],m=t[0]-.1055613458*t[1]-.0638541728*t[2],s=t[0]-.0894841775*t[1]-1.2914855480*t[2];
  l=l*l*l;m=m*m*m;s=s*s*s;
  return {4.0767416621*l-3.3077115913*m+.2309699292*s,-1.2684380046*l+2.6097574011*m-.3413193965*s,-.0041960863*l-.7034186147*m+1.7076147010*s};
}
static bool fits(Color v){return all_of(v.begin(),v.end(),[](double c){return c>=-1e-8&&c<=1+1e-8;});}
using Map=vector<float>;
struct Pixel { uint16_t c[4]; };
struct Dab { double x,y,r,p; };
struct Settings {
    bool masked=false,balanced=false;
    double low=0,high=1,soft=1;
    int blur=0;
    bool operator==(const Settings&) const=default;
};
double smooth(double t){t=clamp(t,0.,1.);return t*t*(3-2*t);}
struct Photo {
    int w=0,h=0;

    vector<uint16_t> base;
    Map lum,guard,local,masks[2],current,selection;
    Settings cached;
    int cachedSide=-1;
    Map box(const Map& a,int r){
        vector<double> s((w+1)*(h+1));
        for(int y=0;y<h;y++){
            double sum=0;
            for(int x=0;x<w;x++){
                sum+=a[y*w+x];
                s[(y+1)*(w+1)+x+1]=sum+s[y*(w+1)+x+1];
            }
        }
        Map b(a.size());
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int l=max(0,x-r),u=max(0,y-r),right=min(w,x+r+1),d=min(h,y+r+1);
            b[y*w+x]=(s[d*(w+1)+right]-s[d*(w+1)+l]-s[u*(w+1)+right]+s[u*(w+1)+l])/((right-l)*(d-u));
        }
        return b;
    }

    void init(const Image& img){
        w=img.w;h=img.h;base=img.pixels;cachedSide=-1;
        int n=w*h;
        lum.resize(n);guard.resize(n);
        for(int i=0;i<n;i++){
            auto c=&base[3*i];
            lum[i]=(.2126*c[0]+.7152*c[1]+.0722*c[2])/65535.;
            guard[i]=smooth((lum[i]-.035)/.085);
        }
        int r=max(1,min(w,h)/45);
        auto coverage=box(guard,r);
        local=box(box(lum,2*r),2*r);
        for(int i=0;i<n;i++){
            int x=i%w,y=i/w;
            guard[i]*=smooth((coverage[i]-.86)/.139)*smooth((lum[i]-.065)/.17)
                      *smooth(double(min({x,y,w-1-x,h-1-y}))/r);
            local[i]=tanh((lum[i]-local[i])/.055);
        }
        for(auto& m:masks)m.assign(n,0);
        current.assign(n,0);
    }
    void select(Settings cfg,int side){
        if(cached==cfg && cachedSide==side)return;
        cached=cfg;cachedSide=side;
        selection.assign(w*h,1);
        if(!cfg.masked||side==2)return;
        for(int i=0;i<w*h;i++){
            double y=lum[i];
            double lo=cfg.low<=0?1:smooth((y-cfg.low+.04)/.08);
            double hi=cfg.high>=1?1:smooth((cfg.high-y+.04)/.08);
            double tone=cfg.balanced?.5+.5*(side?-1:1)*local[i]:1.;
            selection[i]=lo*hi*tone;
        }
        // Two box passes give a triangular spatial feather.
        if(cfg.blur)selection=box(box(selection,cfg.blur),cfg.blur);
    }
    void stamp(Dab a,int side,Settings cfg){
        select(cfg,side);
        for(int y=max(0,int(a.y-a.r));y<=min(h-1,int(a.y+a.r));y++)
        for(int x=max(0,int(a.x-a.r));x<=min(w-1,int(a.x+a.r));x++){
            double dx=(x-a.x)/a.r,dy=(y-a.y)/a.r;
            double dist=dx*dx+dy*dy;
            if(dist>=1)continue;
            double f=1-dist;
            // Keep the approved cubic falloff for balanced strokes.
            double weight=cfg.masked && !cfg.balanced?smooth((1-sqrt(dist))/.52):
                cfg.masked?f*f*f:pow(max(0.,1-pow(max(0.,sqrt(dist)-1+cfg.soft)/max(.001,cfg.soft),2)),3);
            int i=y*w+x;
            if(cfg.masked && cfg.balanced && !cfg.blur && cfg.low==0 && cfg.high==1){
                double gate=.5+.5*(side?-1:1)*local[i];
                current[i]=max(current[i],float(a.p*f*f*f*gate));
            }else current[i]=max(current[i],float(a.p*weight*selection[i]));
        }
    }
    void commit(int side){
        for(int i=0;i<w*h;i++){
            if(side==2){for(auto& mask:masks)mask[i]*=1-current[i];}
            else masks[side][i]+=current[i];
            current[i]=0;
        }
    }

    void finish(Image& img,double mix,double chroma,int active,bool mask){
        for(int i=0;i<w*h;i++){
            auto a=&base[i*3],out=&img.pixels[i*3];
            double peak=max({a[0],a[1],a[2]})/65535.;
            if(mask){
                fill_n(out,3,lround(65535*selection[i]*guard[i]*smooth((1-peak)/.24)));
                continue;
            }
            double v=double(masks[0][i])-masks[1][i];
            if(active==2)v*=1-current[i];
            else if(active>=0)v+=(active?-1:1)*current[i];
            if(!mix||!v||!guard[i])continue;
            double gain=.18*tanh(v/.18)*guard[i]*smooth((1-peak)/.24);
            uint16_t b[3];
            for(int k=0;k<3;k++)b[k]=lround(a[k]*(1+gain));
            if(equal(a,a+3,b))continue;
            if(a[0]!=a[1]||a[1]!=a[2]){
                Color x{},y{};
                for(int k=0;k<3;k++){x[k]=a[k]/65535.;y[k]=b[k]/65535.;}
                auto c=lab(x),d=lab(y);
                double comp=1+chroma*min(.28,3.8*max(0.,(c[0]-d[0])/max(.15,c[0])));
                Color t{d[0],c[1]*comp,c[2]*comp};auto v=rgb(t);
                if(!fits(v)){
                    double lo=0,hi=1;
                    for(int j=0;j<20;j++){
                        double m=(lo+hi)/2;
                        if(fits(rgb({t[0],t[1]*m,t[2]*m})))lo=m;else hi=m;
                    }
                    v=rgb({t[0],t[1]*lo,t[2]*lo});
                }
                for(int k=0;k<3;k++)b[k]=lround(65535*encoded(v[k]));
            }
            for(int k=0;k<3;k++)out[k]=lround((1-mix)*a[k]+mix*b[k]);
        }
    }
};
inline NSDictionary* defaults(){
    return @{@"tool":@"dodge",@"mode":@"balanced",@"radius_px":@55,@"opacity":@1.5,@"erase_opacity":@100,
             @"softness":@100,@"min_luma":@0,@"max_luma":@100,@"blur_px":@2,@"mix":@60,@"chroma":@100};
}
inline NSArray* fields(){return @[@"radius_px",@"opacity",@"erase_opacity",@"softness",@"min_luma",@"max_luma",@"blur_px",@"chroma",@"mix"];}
constexpr double low[]={1,.1,1,0,0,0,0,0,0},high[]={750,12,100,100,100,100,60,100,100};
inline bool number(id n,double a,double b){
    return [n isKindOfClass:NSNumber.class]&&CFGetTypeID((__bridge CFTypeRef)n)!=CFBooleanGetTypeID()
        &&[n doubleValue]>=a&&[n doubleValue]<=b;
}
inline bool valid(NSDictionary* c){
    if(![c isKindOfClass:NSDictionary.class]||c.count!=11||!c[@"tool"]||!c[@"mode"]||
      ![@[@"dodge",@"burn",@"erase"] containsObject:c[@"tool"]]||
      ![@[@"free",@"mask",@"balanced"] containsObject:c[@"mode"]])return false;
    int i=0;
    for(NSString* key in fields()){
        if(!number(c[key],low[i],high[i]))return false;
        i++;
    }
    return [c[@"min_luma"] doubleValue]<=[c[@"max_luma"] doubleValue]&&[c[@"blur_px"] doubleValue]==[c[@"blur_px"] intValue];
}
inline bool points(id list){
    if(![list isKindOfClass:NSArray.class]||![list count]||[list count]>4096)return false;
    for(NSArray* pt in list)if(![pt isKindOfClass:NSArray.class]||pt.count!=2||!number(pt[0],0,1)||!number(pt[1],0,1))return false;
    return true;
}
inline int side(NSDictionary* c){return [c[@"tool"] isEqual:@"erase"]?2:[c[@"tool"] isEqual:@"burn"]?1:0;}
inline Settings config(NSDictionary* c){
    return {side(c)!=2&&![c[@"mode"] isEqual:@"free"],bool([c[@"mode"] isEqual:@"balanced"]),
      [c[@"min_luma"] doubleValue]/100,[c[@"max_luma"] doubleValue]/100,[c[@"softness"] doubleValue]/100,[c[@"blur_px"] intValue]};
}
inline void paint(Photo& p,NSDictionary* c,NSArray* path){
    int s=side(c);
    auto cfg=config(c);
    double r=[c[@"radius_px"] doubleValue],power=[c[s==2?@"erase_opacity":@"opacity"] doubleValue]/100;
    double x=0,y=0;bool first=true;
    for(NSArray* pt in path){
        double u=[pt[0] doubleValue]*p.w-.5,v=[pt[1] doubleValue]*p.h-.5;
        if(first){x=u;y=v;first=false;}
        int n=max(1,int(ceil(hypot(u-x,v-y)/(.18*r))));
        for(int i=1;i<=n;i++)p.stamp({x+(u-x)*i/n,y+(v-y)*i/n,r,power},s,cfg);
        x=u;y=v;
    }
}
} // namespace db11
