#pragma once
#include "Stack.hpp"
#include <fstream>
#include <sstream>
#include <memory>
#include <array>
#include <cmath>
namespace planetary::colorref {
using RGB=std::array<float,3>;
using Palette=std::array<RGB,5>;
inline constexpr RGB weights{.2126f,.7152f,.0722f};
inline float luma(RGB v){ return v[0]*weights[0]+v[1]*weights[1]+v[2]*weights[2]; }
struct Look {
    int size=0;
    RGB low{0,0,0},high{1,1,1};
    std::vector<RGB> table;
    Palette palette{};
    RGB at(RGB in)const {
        std::array<int,3> i; RGB t{},out{};
        for(int c=0;c<3;c++){
            float v=std::clamp((in[c]-low[c])/(high[c]-low[c]),0.f,1.f)*(size-1);
            i[c]=std::min(int(v),size-2);t[c]=v-i[c];
        }
        for(int b=0;b<2;b++)for(int g=0;g<2;g++)for(int r=0;r<2;r++){
            float w=(r?t[0]:1-t[0])*(g?t[1]:1-t[1])*(b?t[2]:1-t[2]);
            const auto v=table[(size_t(i[2]+b)*size+i[1]+g)*size+i[0]+r];
            for(int c=0;c<3;c++)out[c]+=w*v[c];
        }
        return out;
    }
};
inline std::shared_ptr<const Look> loadCube(const char* path){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<0||f.tellg()>32*1024*1024)throw std::runtime_error("Cannot read the LUT (32 MB limit).");
    f.seekg(0); auto p=std::make_shared<Look>();std::string row;
    while(std::getline(f,row)){
        if(row.size()>8192)throw std::runtime_error("Invalid LUT line.");
        if(auto pos=row.find('#');pos!=std::string::npos)row.erase(pos);
        std::istringstream s(row);s.imbue(std::locale::classic());std::string tag,extra;
        if(!(s>>tag)||tag=="TITLE")continue;
        if(tag=="LUT_3D_SIZE"){
            if(p->size||!(s>>p->size)||p->size<2||p->size>65||(s>>extra))throw std::runtime_error("Expected a 3D .cube LUT of size 2–65.");
            p->table.reserve(size_t(p->size)*p->size*p->size);
        }else if(tag=="DOMAIN_MIN"||tag=="DOMAIN_MAX"||tag=="LUT_3D_INPUT_RANGE"){
            auto& target=tag=="DOMAIN_MIN"?p->low:p->high;
            float v=0,w=0;
            if(tag=="LUT_3D_INPUT_RANGE"){
                if(!(s>>v>>w))throw std::runtime_error("Invalid LUT range.");
                p->low.fill(v);p->high.fill(w);
            }else if(!(s>>target[0]>>target[1]>>target[2]))throw std::runtime_error("Invalid LUT domain.");
        }else{
            if(!p->size||p->table.size()>=size_t(p->size)*p->size*p->size)throw std::runtime_error("Invalid 3D .cube entries.");
            RGB v; s.clear(); s.str(row);
            if(!(s>>v[0]>>v[1]>>v[2])||(s>>extra)||!std::all_of(v.begin(),v.end(),[](float x){return std::isfinite(x)&&std::abs(x)<100.f;}))throw std::runtime_error("Invalid LUT entry.");
            p->table.push_back(v);
        }
    }
    if(!p->size||p->table.size()!=size_t(p->size)*p->size*p->size)throw std::runtime_error("Incomplete 3D LUT.");
    for(int c=0;c<3;c++)if(!std::isfinite(p->low[c])||!std::isfinite(p->high[c])||p->high[c]-p->low[c]<1e-8f)throw std::runtime_error("Invalid LUT domain.");
    return p;
}
struct Samples {std::array<float,5> levels{};Palette chroma{};};
inline Samples summarize(std::vector<RGB>& p){
    if(p.size()<50)throw std::runtime_error("Not enough illuminated planet pixels to read a palette.");
    std::sort(p.begin(),p.end(),[](RGB a,RGB b){return luma(a)<luma(b);});
    Samples s;
    for(int j=0;j<5;j++){
        size_t a=p.size()*j/5,b=p.size()*(j+1)/5;
        s.levels[j]=luma(p[(a+b)/2]);
        for(int c=0;c<3;c++){
            std::vector<float> v;v.reserve(b-a);
            for(size_t k=a;k<b;k++)v.push_back(p[k][c]-luma(p[k]));
            auto m=v.begin()+v.size()/2;
            std::nth_element(v.begin(),m,v.end());s.chroma[j][c]=*m;
        }
    }
    return s;
}
inline std::shared_ptr<const Look> reference(std::vector<RGB> pixels){
    auto l=std::make_shared<Look>();l->palette=summarize(pixels).chroma;return l;
}
inline std::vector<RGB> diskSamples(const stack::Result& raw,const quality::Frame& disk){
    std::vector<RGB> p;
    const bool known=disk.rx>4&&disk.ry>4;
    int step=std::max(1,int(std::sqrt(double(raw.w)*raw.h/50000.)));
    for(int y=0;y<raw.h;y+=step)for(int x=0;x<raw.w;x+=step){
        if(known&&std::pow((x-disk.cx)/disk.rx,2)+std::pow((y-disk.cy)/disk.ry,2)>.70)continue;
        size_t k=(size_t(y)*raw.w+x)*3;
        RGB v{raw.pixels[k]/65535.f,raw.pixels[k+1]/65535.f,raw.pixels[k+2]/65535.f};
        if(luma(v)>.045f)p.push_back(v);
    }
    return p;
}
inline stack::Result apply(const stack::Result& raw,const quality::Frame& disk,const Look& look,int percent){
    auto out=raw;
    if(!percent)return out;
    Samples s;Palette shift{};
    if(!look.size){
        auto p=diskSamples(raw,disk);s=summarize(p);
        for(int j=0;j<5;j++){
            for(int c=0;c<3;c++)shift[j][c]=look.palette[j][c]-s.chroma[j][c];
            float neutral=luma(shift[j]);for(float& v:shift[j])v-=neutral;
        }
    }
    for(size_t k=0;k<out.pixels.size();k+=3){
        RGB v{raw.pixels[k]/65535.f,raw.pixels[k+1]/65535.f,raw.pixels[k+2]/65535.f},target=v;
        if(look.size)target=look.at(v);
        else {
            float l=luma(v);
            int i=0;while(i<3&&l>s.levels[i+1])++i;
            float t=std::clamp((l-s.levels[i])/std::max(1e-6f,s.levels[i+1]-s.levels[i]),0.f,1.f);
            constexpr float fade=.83f; // no luminance-dependent attenuation in this test
            RGB delta{};float fit=1;
            for(int c=0;c<3;c++){
                delta[c]=fade*std::lerp(shift[i][c],shift[i+1][c],t);
                if(delta[c]>0)fit=std::min(fit,(1-v[c])/delta[c]);
                if(delta[c]<0)fit=std::min(fit,-v[c]/delta[c]);
            }
            for(int c=0;c<3;c++)target[c]+=fit*delta[c];
        }
        for(int c=0;c<3;c++)out.pixels[k+c]=uint16_t(std::lround(65535.f*std::clamp(std::lerp(v[c],target[c],percent/100.f),0.f,1.f)));
    }
    return out;
}
}
