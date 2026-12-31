#include "Softness.hpp"
static stack::Result cloud(stack::Result r,const unsigned char*p,int len,const double*t){
 if(!p||!len||!t[0]||!t[1])return r;
 size_t area=size_t(r.w)*r.h;
 if(*p<1||*p>7||1+3*(*p)+area*(*p+2)!=len)throw std::runtime_error("Analyze families again");
 std::vector<float> _cloudBlur;
 const double mix=t[1]/100.;
int n=*p;p+=1+3*n;
 double U[7],V[7];bool changed=false;
 for(int k=0;k<n;k++){
  double angle=t[4+2*k]*M_PI/180,scale=1+t[5+2*k]/100;
  U[k]=scale*cos(angle)-1;V[k]=scale*sin(angle);changed|=angle!=0||scale!=1;
 }
 // Same scalar on the three channels, applied before the hue rotation.
 if(t[3]>0){
  std::vector<uint16_t> limb(area);memcpy(limb.data(),p+area*n,area*2);auto g=limb.data();
  double strength=mix*t[3]*.005/65535.;
  for(size_t i=0;i<r.pixels.size();i+=3){
   if(!g[i/3])continue;
   auto z=r.pixels.data()+i;
   double peak=std::max({z[0],z[1],z[2]})/65535.;
   double head=std::clamp((1.-peak)/.50,0.,1.);
   double scale=1+strength*g[i/3]*head*head*(3-2*head);
   for(int j=0;j<3;j++)z[j]=uint16_t(std::min(65535L,lround(z[j]*scale)));
  }
 }
 if(!changed)return r;
 double softness=t[2]*.01;
 if(softness>0&&_cloudBlur.empty())_cloudBlur=families10::smooth(p,r.w,r.h,n);
 auto linear=[](double a){a/=65535;return a<=.04045?a/12.92:pow((a+.055)/1.055,2.4);};
 auto enc=[](double a){return (uint16_t)std::clamp(lround(65535*(a<=.0031308?12.92*a:1.055*pow(a,1/2.4)-.055)),0L,65535L);};
 for(size_t i=0;i<r.pixels.size();i+=3,p+=n){
  auto z=r.pixels.data()+i;
  double u=1,v=0;
  for(int k=0;k<n;k++){
   double weight=p[k];
   if(softness>0)weight+=softness*(_cloudBlur[(i/3)*n+k]-weight);
   u+=U[k]*weight/255;v+=V[k]*weight/255;
  }
  if(u==1&&v==0)continue;
  double a=linear(z[0]),b=linear(z[1]),c=linear(z[2]),y=.2126*a+.7152*b+.0722*c;
  double x=(a-y)/1.5748,h=(c-y)/1.8556,R=1.5748*(u*x-v*h),B=1.8556*(u*h+v*x),G=-(.2126*R+.0722*B)/.7152;
  double q=std::min({1.,(1-y)/std::max({1e-12,R,G,B}),y/std::max({1e-12,-R,-G,-B})});
  double rr=y+q*R,gg=y+q*G,bb=y+q*B;
  if(mix<1){rr=a+mix*(rr-a);gg=b+mix*(gg-b);bb=c+mix*(bb-c);}
  z[0]=enc(rr);z[1]=enc(gg);z[2]=enc(bb);
 }
 return r;
}
