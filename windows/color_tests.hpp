#pragma once
static void colorTests(){
    using namespace planetary;
    auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    quality::Frame disk{0,quality::Flag::valid,48,48,45,45};
    stack::Result raw{96,96,1,{}};
    // Equal chroma offsets at three luminances, all within the RGB gamut.
    const int levels[]={6554,32768,61603};
    for(int j=0;j<96*96;j++)raw.pixels.insert(raw.pixels.end(),3,uint16_t(levels[j%3]));
    auto photo=std::make_shared<colorref::Look>();
    for(auto& row:photo->palette)row={.02f,0,-.02f};
    auto image=colorref::apply(raw,disk,*photo,100);
    for(int i=0;i<3;i++){
        int chroma=int(image.pixels[3*i])-image.pixels[3*i+2];
        std::cout<<"R-B at "<<levels[i]<<" = "<<chroma<<"\n";
        require(std::abs(chroma-2176)<=2,"Shadow/highlight attenuation");
    }
    auto cube=colorref::loadCube("release_rc_build9/palettes/Jupiter.cube");
    finish::Pipeline cached(raw,disk);
    finish::Settings s;
    s.colorReference=cube;s.colorReferencePercent=85;
    auto baseline=cached.render(s);
    auto previous=baseline;
    for(auto wb:std::array<std::array<float,2>,3>{{{.32f,0},{.32f,-.28f},{0,0}}}){
        s.temperature=wb[0];s.tint=wb[1];
        finish::Settings neutral;
        neutral.temperature=s.temperature;neutral.tint=s.tint;
        auto balanced=finish::Pipeline(raw,disk).render(neutral);
        auto expected=colorref::apply(balanced,disk,*cube,85);
        auto actual=cached.render(s);
        require(actual.pixels==expected.pixels,"WB must run exactly once before LUT");
        require(actual.pixels!=previous.pixels,"Stale LUT after WB change");
        previous=std::move(actual);
    }
    require(previous.pixels==baseline.pixels,"WB reset");
    s.blackPoint=.04f;
    require(cached.render(s).pixels!=baseline.pixels,"Manual black point");
    std::cout<<"WB before LUT, temperature/tint cache, reset and black point OK\n";
}
