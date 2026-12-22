// FITS portion of release_rc_build9/Export.hpp, independent of PNG and zlib.
#pragma once
#include "Stack.hpp"
#include <string>
namespace planetary::file {
inline std::vector<uint8_t> fits(const stack::Result& r){
    std::string h;
    auto card=[&](std::string key,std::string val={}){
        key.resize(8,' ');if(!val.empty()){key+="= ";key+=std::string(20-val.size(),' ')+val;}key.resize(80,' ');h+=key;
    };
    card("SIMPLE","T");card("BITPIX","16");card("NAXIS","3");
    card("NAXIS1",std::to_string(r.w));card("NAXIS2",std::to_string(r.h));card("NAXIS3","3");
    card("BSCALE","1");card("BZERO","32768");card("NCOMBINE",std::to_string(r.count));card("END");
    h.resize((h.size()+2879)/2880*2880,' ');
    std::vector<uint8_t> out(h.begin(),h.end());
    out.reserve(h.size()+r.pixels.size()*2+2879);
    for(int c=0;c<3;c++)for(int y=r.h-1;y>=0;y--)for(int x=0;x<r.w;x++){
        uint16_t s=r.pixels[3*(size_t(y)*r.w+x)+c]^0x8000;
        out.push_back(s>>8);out.push_back(s&255);
    }
    out.resize((out.size()+2879)/2880*2880,0);
    return out;
}
}
