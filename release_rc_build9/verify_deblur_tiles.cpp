#include "Deblur.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
    using namespace planetary;
    if(argc!=2)return 2;
    quality::Frame disk{}; disk.cx=disk.cy=320;disk.rx=155;disk.ry=95;
    stack::Result sat{640,640,500};
    sat.pixels.resize(640*640*3);
    std::ifstream in(argv[1],std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(sat.pixels.data()),sat.pixels.size()*2))return 2;
    auto whole=finish::deblurBlock(sat), tiled=finish::neuralDeblur(sat,disk);
    int delta=0;
    for(size_t i=0;i<sat.pixels.size();i++)delta=std::max(delta,std::abs(int(whole.pixels[i])-tiled.pixels[i]));
    std::cout<<"Whole image vs tiled, worst delta "<<delta<<" / 65535\n";
    return delta>1;
}
