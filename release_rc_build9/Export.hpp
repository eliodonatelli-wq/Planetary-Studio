#pragma once
#include "Stack.hpp"
#include <zlib.h>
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
inline std::vector<uint8_t> png(const stack::Result& r) {
    std::vector<uint8_t> out={137,80,78,71,13,10,26,10};
    auto be=[](auto& v,uint32_t n){for(int i=3;i>=0;i--)v.push_back((n>>(i*8))&255);};
    auto chunk=[&](const char *name,const std::vector<uint8_t>& v){
        be(out,v.size());size_t at=out.size();
        out.insert(out.end(),name,name+4);out.insert(out.end(),v.begin(),v.end());
        be(out,static_cast<uint32_t>(crc32(0,out.data()+at,out.size()-at)));
    };
    std::vector<uint8_t> ih;be(ih,r.w);be(ih,r.h);ih.insert(ih.end(),{16,2,0,0,0});
    chunk("IHDR",ih);
    std::vector<uint8_t> raw;raw.reserve((size_t(r.w)*6+1)*r.h);
    for(int y=0;y<r.h;y++){
        raw.push_back(0);
        for(int x=0;x<r.w;x++)for(int c=0;c<3;c++){
            auto s=r.pixels[3*(size_t(y)*r.w+x)+c];raw.push_back(s>>8);raw.push_back(s&255);
        }
    }
    uLongf caps=compressBound(raw.size());std::vector<uint8_t> zip(caps);
    if(compress2(zip.data(),&caps,raw.data(),raw.size(),Z_DEFAULT_COMPRESSION)!=Z_OK)throw std::runtime_error("PNG compression failed.");
    zip.resize(caps);chunk("IDAT",zip);chunk("IEND",{});
    return out;
}
}
