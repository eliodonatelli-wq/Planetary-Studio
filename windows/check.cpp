#include "engine.cpp"
#include <iostream>
#include <chrono>
#include "color_tests.hpp"
int main(){
    colorTests();
    ser::Metadata m{}; m.width=m.height=96;m.bit_depth=8;m.channels=3;m.color=ser::Color::rgb;
    quality::Analyzer assess(m);
    for(int i=0;i<6;i++){
        std::vector<uint8_t> hard,soft;
        for(int y=0;y<96;y++)for(int x=0;x<96;x++){
            double r=hypot(x-48-i%2,y-43);
            for(int c=0;c<3;c++){
                hard.push_back(r<30?115+(x*y+i)%32+c*5:0);
                soft.push_back(uint8_t((125+6*c+(x*y+i)%9)*std::clamp((32-r)/6,0.,1.)*(1-.28*pow(std::min(1.,r/30),2))));
            }
        }
        if(assess(i,hard).flag!=quality::Flag::valid || !damage::broken(m,hard))
            throw std::runtime_error("Re-evaluate shared hard-edge false positive");
        if(damage::broken(m,soft)||assess(i,soft).flag!=quality::Flag::valid)throw std::runtime_error("Natural limb rejected");
        std::fill(soft.begin()+30*96*3,soft.begin()+51*96*3,230);
        if(!damage::broken(m,soft))throw std::runtime_error("Missed corrupted rows");
    }
    std::cout<<"RGB shared false positive 6/6 hard, natural limb passed 6/6, corruption rejected 6/6\n";
    std::vector<uint16_t> in(96*96*3),out(in.size());
    for(int y=0;y<96;y++)for(int x=0;x<96;x++)
        if((x-48)*(x-48)+(y-48)*(y-48)<900)
            for(int c=0;c<3;c++)in[3*(96*y+x)+c]=30000+(x*y)%5000+(x<48?c*3000:(2-c)*6000);
    for(int i:{0,1,2,3,4,5,6,11}){
        int v[12]={};v[i]=i==4?14:60;
        auto err=process(96,96,in.data(),v,"release_rc_build9/palettes/Jupiter.cube",out.data());
        if(err||in==out){std::cerr<<i<<" "<<(err?err:"unchanged");return 1;}
        std::cout<<i<<" "<<std::accumulate(out.begin(),out.end(),0LL)<<"\n";
    }
    int v[12]={75,60,45,0,12,12};
    float params[278]={};
    for(int c=0;c<6;c++){auto q=params+45+c*33;q[0]=4;q[2]=c==5?.5f:0;q[3]=1;q[4]=c==5?.5f:1;}
    double disk[4]={48,48,30,30};
    auto render=[&]{
        auto error=process(96,96,in.data(),v,"",out.data(),params,nullptr,nullptr,0,nullptr,0,0,0,disk);
        if(error)throw std::runtime_error(error);
        return out;
    };
    for(int step=0;step<4;step++){
        auto previous=render();
        if(step==0){params[45]=6;params[48]=.5f;params[49]=.6f;params[50]=params[51]=1;}
        if(step==1)v[5]=45;
        if(step==2)v[4]=17;
        if(step==3)for(auto& pixel:in)pixel/=2;
        auto warm=render();
        cache.pipeline.reset();
        if(warm!=render() || warm==previous)throw std::runtime_error("Cache mismatch "+std::to_string(step));
    }
    std::cout<<"Cache matches cold renders: luminance, denoise, Wiener, replacement image\n";
    // Run the same exported entry as the desktop app. Compare warm edits
    // with a fresh pipeline and time one full-resolution slider change.
    constexpr int w=1024,h=720;
    in.resize(w*h*3);out.resize(in.size());
    for(size_t i=0;i<in.size();i++)in[i]=uint16_t(8000+((i*1777u) % 41000));
    double geometry[]={512,360,500,355};int dims[2]={};
    int settings[12]={75,60,45,0,12};
    auto a=params+243;
    a[12]=a[13]=a[14]=100;a[18]=a[19]=a[20]=10;a[24]=25;a[27]=100;
    a[29]=25;a[30]=12.5f;a[31]=2;a[32]=-40;a[33]=20;a[34]=6;
    auto calculate=[&](){
        auto start=std::chrono::steady_clock::now();
        if(auto err=process(w,h,in.data(),settings,"",out.data(),params,dims,nullptr,0,nullptr,0,0,0,geometry))throw std::runtime_error(err);
        return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    };
    auto cold=calculate();auto old=out;a[24]=35;
    auto hot=calculate();auto warm=out;
    cache.pipeline.reset();calculate();
    if(out!=warm||old==warm)throw std::runtime_error("Final Sharpen cache");
    settings[0]=12;calculate();auto upstream=out;
    cache.pipeline.reset();calculate();
    if(out!=upstream||out==warm)throw std::runtime_error("Band invalidation");
    std::cout<<"Build16 1024x720 Wiener bands CLAHE Orton cold ms "<<cold<<" sharp edit ms "<<hot<<" cold/warm pixels identical\n";
    // Cross both internal boundaries on the AI and NLM paths.
    stack::Result tile{531,529,1,{in.begin(),in.begin()+531*529*3}};
    auto ai=finish::neuralDenoise(tile),nlm=finish::classicalDenoise(tile);
    if(ai.pixels==tile.pixels||nlm.pixels==tile.pixels)throw std::runtime_error("Denoise bypass");
    stack::Result large{3840,2160,1};large.pixels.resize(size_t(large.w)*large.h*3);
    if(!finish::allowDenoise(large))throw std::runtime_error("Denoise cap");
}
