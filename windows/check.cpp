#include "engine.cpp"
#include <iostream>
#include "color_tests.hpp"
int main(){
    colorTests();
    std::vector<uint16_t> in(96*96*3),out(in.size());
    for(int y=0;y<96;y++)for(int x=0;x<96;x++)
        if((x-48)*(x-48)+(y-48)*(y-48)<900)
            for(int c=0;c<3;c++)in[3*(96*y+x)+c]=30000+(x*y)%5000+c*3000;
    for(int i:{0,1,2,3,4,5,6,11}){
        int v[12]={};v[i]=i==4?14:60;
        auto err=process(96,96,in.data(),v,"release_rc_build9/palettes/Jupiter.cube",out.data());
        if(err||in==out){std::cerr<<i<<" "<<(err?err:"unchanged");return 1;}
        std::cout<<i<<" "<<std::accumulate(out.begin(),out.end(),0LL)<<"\n";
    }
    int v[12]={75,60,45,0,12,12};
    float params[272]={};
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
}
