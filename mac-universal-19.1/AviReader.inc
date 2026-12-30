#import <ImageIO/ImageIO.h>
#include <bit>
#include <fstream>
#include <functional>
#include <optional>

constexpr uint32_t aviTag(char a,char b,char c,char d){
    return uint32_t(a)|uint32_t(b)<<8|uint32_t(c)<<16|uint32_t(d)<<24;
}
constexpr uint32_t aviU32(const uint8_t *p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
class AviFile {
    std::ifstream input;
public:
    uint64_t size;
    explicit AviFile(NSURL *url):input(safe09::Read(url).name(),std::ios::binary){
        if(!input)throw movieError(@"Could not open AVI.");
        input.seekg(0,std::ios::end);auto end=input.tellg();
        if(end<12)throw movieError(@"Incomplete AVI file.");size=uint64_t(end);
    }
    void get(uint64_t at,std::span<uint8_t> bytes){
        if(at>size||bytes.size()>size-at)throw movieError(@"Incomplete AVI chunk.");
        input.clear();input.seekg(std::streamoff(at));
        if(!input.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())))
            throw movieError(@"Could not read AVI frame data.");
    }
    struct Chunk{uint32_t id,n;uint64_t at;};
    template<class Callback>void walk(uint64_t start,uint64_t end,Callback fn){
        while(end-start>=8){
            std::array<uint8_t,8> h{};get(start,h);
            const uint32_t n=aviU32(h.data()+4);const auto at=start+8;
            if(n>end-at)throw movieError(@"Incomplete AVI chunk.");
            fn(Chunk{aviU32(h.data()),n,at});
            start=at+n;
            if(n&1&&start<end)++start;
        }
    }
    uint32_t tag(uint64_t at){std::array<uint8_t,4> h{};get(at,h);return aviU32(h.data());}
};
struct AviSource {
    Metadata meta{};
    bool jpeg=false,rawMono=false,topDown=false;
    unsigned bits=0;
    std::vector<std::array<uint8_t,3>> palette;
    std::vector<AviFile::Chunk> frames;
    explicit AviSource(NSURL *url){
        AviFile f(url);
        int stream=0,video=-1;uint32_t codec=0;bool header=false;
        constexpr auto list=aviTag('L','I','S','T');
        std::function<void(uint64_t,uint64_t,int)> findFrames=[&](uint64_t at,uint64_t end,int depth){
            if(depth>10)throw movieError(@"AVI nesting is too deep.");
            f.walk(at,end,[&](AviFile::Chunk c){
                if(c.id==list&&c.n>=4){if(f.tag(c.at)==aviTag('r','e','c',' '))findFrames(c.at+4,c.at+c.n,depth+1);return;}
                const auto a=c.id&255,b=(c.id>>8)&255;
                if(video<0||a<'0'||a>'9'||b<'0'||b>'9'||int((a-'0')*10+b-'0')!=video)return;
                const auto suffix=c.id>>16;
                if(suffix==('p'|('c'<<8)))throw movieError(@"AVI palette changes are not supported.");
                if(c.n&& (suffix==('d'|('b'<<8))||suffix==('d'|('c'<<8)))){
                    if(frames.size()>=1000000||c.n>64000000)throw movieError(@"AVI has too many frames or a frame is too large.");
                    frames.push_back(c);
                }
            });
        };
        f.walk(0,f.size,[&](AviFile::Chunk riff){
            if(riff.id!=aviTag('R','I','F','F')||riff.n<4)return;
            const auto form=f.tag(riff.at);
            if(form!=aviTag('A','V','I',' ')&&form!=aviTag('A','V','I','X'))return;
            f.walk(riff.at+4,riff.at+riff.n,[&](AviFile::Chunk c){
                if(c.id!=list||c.n<4)return;
                const auto type=f.tag(c.at);
                if(type==aviTag('h','d','r','l')&&!header){
                    header=true;
                    f.walk(c.at+4,c.at+c.n,[&](AviFile::Chunk l){
                        if(l.id!=list||l.n<4||f.tag(l.at)!=aviTag('s','t','r','l'))return;
                        bool vids=false;AviFile::Chunk format{};
                        f.walk(l.at+4,l.at+l.n,[&](AviFile::Chunk h){
                            if(h.id==aviTag('s','t','r','h')&&h.n>=8)vids=f.tag(h.at)==aviTag('v','i','d','s');
                            if(h.id==aviTag('s','t','r','f'))format=h;
                        });
                        const auto index=stream++;
                        if(video>=0||!vids||format.n<40)return;
                        video=index;
                        std::array<uint8_t,40> fmt{};f.get(format.at,fmt);
                        const auto off=aviU32(fmt.data());
                        if(off<40||off>format.n)throw movieError(@"Unsupported AVI bitmap header.");
                        const auto w=std::bit_cast<int32_t>(aviU32(fmt.data()+4));
                        const auto h=std::bit_cast<int32_t>(aviU32(fmt.data()+8));
                        if(w<16||h==INT32_MIN||std::abs(h)<16||int64_t(w)*std::abs(h)>8400000)
                            throw movieError(@"AVI video dimensions are not supported.");
                        topDown=h<0;meta.width=uint32_t(w);meta.height=uint32_t(std::abs(h));
                        bits=unsigned(fmt[14])|(unsigned(fmt[15])<<8);codec=aviU32(fmt.data()+16);
                        jpeg=codec==aviTag('M','J','P','G')||codec==aviTag('m','j','p','g')||codec==aviTag('J','P','E','G');
                        rawMono=bits==8&&(codec==aviTag('Y','8','0','0')||codec==aviTag('Y','8',' ',' ')||codec==aviTag('G','R','E','Y'));
                        if(rawMono)topDown=true; // FOURCC Y8 is stored top-to-bottom.
                        if(!jpeg&&!rawMono&&!(codec==0&&(bits==8||bits==24||bits==32)))
                            throw movieError(@"Unsupported AVI codec. Use uncompressed RGB, 8-bit grayscale or MJPEG.");
                        if(codec==0&&bits==8){
                            const auto declared=aviU32(fmt.data()+32);
                            const auto n=declared?declared:256u;
                            if(n>256||uint64_t(off)+4*n>format.n)throw movieError(@"Unsupported AVI palette.");
                            std::vector<uint8_t> p(4*n);f.get(format.at+off,p);
                            for(unsigned i=0;i<n;++i)palette.push_back({p[4*i+2],p[4*i+1],p[4*i]});
                            rawMono=std::all_of(palette.begin(),palette.end(),[](auto p){return p[0]==p[1]&&p[1]==p[2];});
                        }
                    });
                }else if(type==aviTag('m','o','v','i'))findFrames(c.at+4,c.at+c.n,0);
            });
        });
        if(!header||video<0||frames.empty())throw movieError(@"No supported AVI video track was found.");
        meta.frame_count=uint32_t(frames.size());meta.color=rawMono?planetary::ser::Color::mono:planetary::ser::Color::rgb;
        meta.channels=rawMono?1:3;meta.bit_depth=8;meta.source_little_endian=true;
        meta.frame_bytes=uint64_t(meta.width)*meta.height*meta.channels;
    }
};
class AviDecoder {
    AviFile file;
    std::shared_ptr<AviSource> info;
    std::vector<uint8_t> buffer,rgba;
public:
    AviDecoder(NSURL *url,std::shared_ptr<AviSource> source):file(url),info(std::move(source)){}
    void read(uint32_t frame,std::span<uint8_t> dst){
        const auto &m=info->meta;
        if(frame>=m.frame_count||dst.size()!=m.frame_bytes)throw movieError(@"AVI frame index or buffer size is invalid.");
        const auto fr=info->frames[frame];buffer.resize(fr.n);file.get(fr.at,buffer);
        const size_t w=m.width,h=m.height;
        if(info->jpeg){
            NSData *data=[NSData dataWithBytesNoCopy:buffer.data() length:buffer.size() freeWhenDone:NO];
            auto source=CGImageSourceCreateWithData((__bridge CFDataRef)data,nullptr);
            auto img=source?CGImageSourceCreateImageAtIndex(source,0,nullptr):nullptr;
            if(source)CFRelease(source);
            if(!img)throw movieError(@"Could not decode the AVI MJPEG frame.");
            if(CGImageGetWidth(img)!=w||CGImageGetHeight(img)!=h){CGImageRelease(img);throw movieError(@"AVI MJPEG frame dimensions changed.");}
            rgba.resize(w*h*4);
            auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            auto ctx=CGBitmapContextCreate(rgba.data(),w,h,8,w*4,cs,kCGImageAlphaNoneSkipLast);
            CGColorSpaceRelease(cs);
            if(!ctx){CGImageRelease(img);throw movieError(@"Could not read AVI color channels.");}
            CGContextDrawImage(ctx,CGRectMake(0,0,w,h),img);
            CGContextRelease(ctx);CGImageRelease(img);
            for(size_t i=0;i<w*h;i++)for(size_t c=0;c<3;c++)dst[i*3+c]=rgba[i*4+c];
            return;
        }
        const size_t pixel=info->bits/8;
        size_t stride=(w*pixel+3)&~size_t(3);
        if(info->rawMono&&buffer.size()==w*h)stride=w;
        if(buffer.size()<stride*h)throw movieError(@"Incomplete uncompressed AVI frame.");
        for(size_t y=0;y<h;y++){
            const auto *r=buffer.data()+(info->topDown?y:h-1-y)*stride;
            auto *p=dst.data()+y*w*m.channels;
            if(info->rawMono){
                if(info->palette.empty())std::copy_n(r,w,p);
                else for(size_t x=0;x<w;++x){
                    if(r[x]>=info->palette.size())throw movieError(@"Invalid grayscale AVI palette index.");
                    p[x]=info->palette[r[x]][0];
                }
                continue;
            }
            for(size_t x=0;x<w;x++,p+=3,r+=pixel){
                if(pixel==1){
                    if(*r>=info->palette.size())throw movieError(@"Invalid AVI palette index.");
                    std::copy_n(info->palette[*r].data(),3,p);
                }else{p[0]=r[2];p[1]=r[1];p[2]=r[0];}
            }
        }
    }
};
