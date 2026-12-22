#pragma once
namespace planetary::stack {
class Drizzle {
    int w,h,ow,oh;
    float scale,drop;
    struct Span { int first,last;float weight[3]; };
    std::vector<Span> X,Y;
    std::vector<float> sums,weights;
    Span span(float center,int size) const {
        const float left=center-drop*scale/2,right=center+drop*scale/2;
        Span s{std::max(0,int(std::floor(left))),std::min(size,int(std::ceil(right))),{}};
        for(int p=s.first;p<s.last;p++)
            s.weight[p-s.first]=std::max(0.f,std::min(right,p+1.f)-std::max(left,float(p)));
        return s;
    }
public:
    Drizzle(int w_,int h_,float s,float pixfrac):w(w_),h(h_),ow(int(std::lround(w*s))),oh(int(std::lround(h*s))),scale(s),drop(pixfrac),
         X(w),Y(h),sums(size_t(ow)*oh*3),weights(size_t(ow)*oh){}
    void add(const std::vector<float>& rgb,float sx,float sy){
        for(int x=0;x<w;x++)X[x]=span((x+.5f-sx)*scale,ow);
        for(int y=0;y<h;y++)Y[y]=span((y+.5f-sy)*scale,oh);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            const auto &a=X[x],&b=Y[y];const auto* p=&rgb[(size_t(y)*w+x)*3];
            for(int v=b.first;v<b.last;v++)for(int u=a.first;u<a.last;u++){
                size_t j=size_t(v)*ow+u;
                const float f=a.weight[u-a.first]*b.weight[v-b.first];
                weights[j]+=f;
                sums[j*3]+=f*p[0];sums[j*3+1]+=f*p[1];sums[j*3+2]+=f*p[2];
            }
        }
    }
    void finish(Result& r) const {
        r.w=ow;r.h=oh;r.scale=scale;r.pixels.assign(size_t(ow)*oh*3,0);
        for(size_t j=0;j<weights.size();j++)if(weights[j]>0)
            for(int c=0;c<3;c++)r.pixels[j*3+c]=uint16_t(std::lround(std::clamp(sums[j*3+c]/weights[j],0.f,1.f)*65535.f));
    }
};
}
