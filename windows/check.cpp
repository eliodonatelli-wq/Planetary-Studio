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
}
