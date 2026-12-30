static planetary::stack::Result decodeStillSER(const planetary::ser::Metadata& m,const std::vector<uint8_t>& raw){
    const int w=m.width,h=m.height,k=int(m.color),bytes=m.bit_depth>8?2:1;
    if(w<2||h<2||uint64_t(w)*h>32000000)throw std::runtime_error("Image must have between 2 x 2 pixels and 32 megapixels.");
    if(!(k==0||(k>=8&&k<=11)||k==100||k==101))throw std::runtime_error("Unsupported SER Bayer pattern.");
    planetary::stack::Result out{w,h,1};out.pixels.resize(size_t(w)*h*3);
    const unsigned max=(1u<<m.bit_depth)-1;
    auto read=[&](size_t i)->unsigned{
        const size_t j=i*bytes;return std::min(max,unsigned(raw[j])+(bytes==2?(unsigned(raw[j+1])<<8):0));
    };
    constexpr int rgb[4][4]={{0,1,1,2},{1,0,2,1},{1,2,0,1},{2,1,1,0}};
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        const size_t i=size_t(y)*w+x;auto p=&out.pixels[3*i];
        auto convert=[&](double v){return uint16_t(std::lround(65535.*v/max));};
        if(k==0)p[0]=p[1]=p[2]=convert(read(i));
        else if(k==100||k==101)for(int c=0;c<3;c++)p[c]=convert(read(3*i+(k==100?c:2-c)));
        else{
            unsigned sum[3]={},n[3]={};const auto& pattern=rgb[k-8];
            for(int j=std::max(0,y-1);j<=std::min(h-1,y+1);j++)for(int l=std::max(0,x-1);l<=std::min(w-1,x+1);l++){
                auto c=pattern[(j&1)*2+(l&1)];sum[c]+=read(size_t(j)*w+l);n[c]++;
            }
            int own=pattern[(y&1)*2+(x&1)];
            for(int c=0;c<3;c++)p[c]=convert(c==own||!n[c]?read(i):double(sum[c])/n[c]);
        }
    }
    return out;
}
static planetary::stack::Result decodeStillFITS(const char *path){
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot read FITS.");
    std::map<std::string,std::string> cards;char row[80];size_t offset=0;bool end=false;
    while(offset<1024*1024&&in.read(row,sizeof row)){
        offset+=80;
        std::string key(row,8);key.erase(key.find_last_not_of(' ')+1);
        if(key=="END"){end=true;break;}
        if(row[8]=='=')cards[key]=std::string(row+10,70);
    }
    if(!end||!cards.count("SIMPLE")||cards["SIMPLE"].find_first_not_of(' ')==std::string::npos||cards["SIMPLE"][cards["SIMPLE"].find_first_not_of(' ')]!='T')
        throw std::runtime_error("Expected a standard primary FITS image.");
    auto num=[&](const char *name,double def){
        if(!cards.count(name))return def;
        auto s=cards[name];std::replace(s.begin(),s.end(),'D','E');
        return std::stod(s);
    };
    const double dims=num("NAXIS",0),w=num("NAXIS1",0),h=num("NAXIS2",0),bits=num("BITPIX",0);
    const int planes=dims==2?1:dims==3&&num("NAXIS3",0)==3?3:0;
    if(!(w>=2&&h>=2&&w*h<=32000000&&std::floor(w)==w&&std::floor(h)==h&&planes&&(bits==8||bits==16||bits==-32)))
        throw std::runtime_error("Use a mono or RGB FITS (8-bit, 16-bit or float, max. 32 MP).");
    const auto scale=num("BSCALE",1),zero=num("BZERO",0);
    if(!std::isfinite(scale)||!std::isfinite(zero))throw std::runtime_error("Invalid FITS scaling.");
    if(bits==-32&&(scale!=1||zero!=0))throw std::runtime_error("Use normalized floating-point FITS, or export a 16-bit TIFF.");
    if(bits==16&&(scale!=1||(zero!=0&&zero!=32768)))throw std::runtime_error("Use standard 16-bit FITS or export a 16-bit TIFF.");
    in.seekg((offset+2879)/2880*2880);
    planetary::stack::Result out{int(w),int(h),1};
    const int bytes=std::abs(int(bits))/8;
    const size_t area=size_t(out.w)*out.h;
    out.pixels.resize(area*3);
    std::vector<uint8_t> data(area*bytes);
    for(int c=0;c<planes;c++){
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()))throw std::runtime_error("Incomplete FITS image.");
        for(int y=0;y<out.h;y++)for(int x=0;x<out.w;x++){
            size_t j=(size_t(y)*out.w+x)*bytes;uint32_t word=0;
            for(int b=0;b<bytes;b++)word=(word<<8)|data[j+b];
            double v=0;
            if(bits==8)v=(word*scale+zero)/255.;
            else if(bits==16)v=(double(int(word)-(word>=32768?65536:0))+(zero==0?0:32768))/65535.;
            else {
                float f=0;std::memcpy(&f,&word,4);v=std::isfinite(f)?f:0;
            }
            uint16_t q=uint16_t(std::lround(std::clamp(v,0.,1.)*65535.));
            const auto idx=(size_t(out.h-1-y)*out.w+x)*3;
            if(planes==1)out.pixels[idx]=out.pixels[idx+1]=out.pixels[idx+2]=q;
            else out.pixels[idx+c]=q;
        }
    }
    return out;
}
static planetary::stack::Result decodeStillImage(NSURL *url,NSData *verified=nil){
    auto src=verified?CGImageSourceCreateWithData((__bridge CFDataRef)verified,nullptr):CGImageSourceCreateWithURL((__bridge CFURLRef)url,nullptr);
    if(!src)throw std::runtime_error("Image format not recognized by macOS.");
    auto dict=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(src,0,nullptr));
    auto p=(NSDictionary*)dict;
    size_t w=[p[(__bridge NSString*)kCGImagePropertyPixelWidth] unsignedIntegerValue];
    size_t h=[p[(__bridge NSString*)kCGImagePropertyPixelHeight] unsignedIntegerValue];
    if(w<2||h<2||w>32000000/h){CFRelease(src);throw std::runtime_error("Image must have between 2 x 2 pixels and 32 megapixels.");}
    auto im=CGImageSourceCreateImageAtIndex(src,0,nullptr);CFRelease(src);
    if(!im)throw std::runtime_error("Cannot decode this image.");
    std::vector<uint16_t> rgba(w*h*4);
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(rgba.data(),w,h,16,w*8,cs,kCGBitmapByteOrder16Host|(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if(!ctx){CGImageRelease(im);throw std::runtime_error("Cannot create 16-bit working pixels.");}
    CGContextSetInterpolationQuality(ctx,kCGInterpolationNone);
    CGContextDrawImage(ctx,CGRectMake(0,0,w,h),im);CGContextRelease(ctx);CGImageRelease(im);
    const NSInteger exif=[p[(__bridge NSString*)kCGImagePropertyOrientation] integerValue];
    const bool swapped=exif>=5&&exif<=8;
    planetary::stack::Result out{int(swapped?h:w),int(swapped?w:h),1};out.pixels.resize(w*h*3);
    for(size_t y=0;y<h;y++)for(size_t x=0;x<w;x++){
        size_t a=x,b=y;
        switch(exif){
        case 2:a=w-1-x;break;case 3:a=w-1-x;b=h-1-y;break;case 4:b=h-1-y;break;
        case 5:a=y;b=x;break;case 6:a=h-1-y;b=x;break;case 7:a=h-1-y;b=w-1-x;break;case 8:a=y;b=w-1-x;break;
        }
        std::copy_n(&rgba[(y*w+x)*4],3,&out.pixels[(b*out.w+a)*3]);
    }
    return out;
}
static planetary::quality::Frame diskForStill(const planetary::stack::Result& out){
    using namespace planetary;
    ser::Metadata m{};m.width=out.w;m.height=out.h;m.channels=3;m.bit_depth=8;
    std::vector<uint8_t> raw(out.pixels.size());
    std::transform(out.pixels.begin(),out.pixels.end(),raw.begin(),[](uint16_t v){return uint8_t((unsigned(v)+128)/257);});
    auto disk=quality::Analyzer(m)(0,raw);
    if(disk.rx<=0||disk.ry<=0){disk.cx=(out.w-1)*.5;disk.cy=(out.h-1)*.5;disk.rx=out.w*.5;disk.ry=out.h*.5;}
    return disk;
}
