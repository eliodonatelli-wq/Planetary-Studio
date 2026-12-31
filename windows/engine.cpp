#include <cstring>
#include <mutex>
#include <numeric>
#include <functional>
#include "FinishPipeline.hpp"
#include "Orientation.hpp"
#include "Auto.hpp"
#include "Fits.hpp"
using namespace planetary;
#ifdef _WIN32
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C"
#endif
struct Source:ser::Reader{
    ser::Metadata meta;
    Source(const std::filesystem::path& path,int bayer):Reader(path),meta(Reader::metadata()){
        if(bayer&&meta.channels==1)meta.color=bayer==1?ser::Color::mono:ser::Color(bayer+6);
    }
    const ser::Metadata& metadata()const{return meta;}
    bool compressed()const{return false;}
};
template<class F> const char* checked(F f){
    static thread_local std::string message;
    try{f();return nullptr;}
    catch(const std::exception&e){message=e.what();return message.c_str();}
}
#include "SelectionBridge.hpp"
#include "Damage.hpp"
#include "Dose.hpp"
#include "RGB08.hpp"
#include "Last.hpp"
#include <climits>
#include "Rotate.hpp"
#include "DB.hpp"
#include "Families.hpp"
static std::atomic_bool canceled{false};
API void cancelStack(int x){canceled=x!=0;}
// Decode the selected capture frame with the same sample and mosaic rules as Stack.hpp.
API const char* previewFrame(const wchar_t*path,int bayer,int index,int w,int h,uint16_t*out){
    return checked([&]{
        Source reader{std::filesystem::path(path),bayer};
        auto&m=reader.metadata();
        if(m.width!=w||m.height!=h||index<0||index>=m.frame_count)throw std::runtime_error("Capture changed");
        unsigned depth=m.bit_depth,bytes=depth>8?2:1,channels=m.channels,kind=unsigned(m.color);
        if(!(kind==0||(kind>=8&&kind<=11)||kind==100||kind==101))throw std::runtime_error("Unsupported mosaic format.");
        std::vector<uint8_t> raw(m.frame_bytes);reader.read_frame(index,raw);
        std::vector<float> rgb(size_t(w)*h*3);float norm=65535.f/((1u<<depth)-1);
    constexpr int pattern[4][4]={{0,1,1,2},{1,0,2,1},{1,2,0,1},{2,1,1,0}};
    auto val=[&](size_t k){const size_t j=k*bytes;return unsigned(raw[j])+(bytes==2?(unsigned(raw[j+1])<<8):0);};
       for(int y=0;y<h;y++)for(int x=0;x<w;x++){
          int i=y*w+x;auto *p=&rgb[3*i];
          if(kind==0){p[0]=p[1]=p[2]=val(i)*norm;}
          else if(kind==100||kind==101){for(unsigned c=0;c<3;c++)p[c]=val(3*i+(kind==100?c:2-c))*norm;}
          else{
             auto pat=pattern[kind-8];unsigned v[3]={},k[3]={};
             for(int yy=std::max(0,y-1);yy<=std::min(h-1,y+1);yy++)
                 for(int xx=std::max(0,x-1);xx<=std::min(w-1,x+1);xx++){int c=pat[(yy&1)*2+(xx&1)];v[c]+=val(yy*w+xx);k[c]++;}
             int own=pat[(y&1)*2+(x&1)];
             for(int c=0;c<3;c++)p[c]=(c==own||!k[c]?val(i):float(v[c])/k[c])*norm;
          }
       }
        std::transform(rgb.begin(),rgb.end(),out,[](float v){return uint16_t(std::clamp(v,0.f,65535.f)+.5f);});
    });
}
API const char* analyze(const wchar_t*path,int percent,int*info,uint16_t*out,float scale,float fraction,int local,float*scores,int surface=0,int bayer=0,int*order=nullptr,double*cache=nullptr,int valid=0,int total=0){
    return checked([&]{
        Source reader{std::filesystem::path(path),bayer};
        auto&m=reader.metadata();
        if(m.width<16||m.height<16||uint64_t(m.width)*m.height>32000000)
            throw std::runtime_error("Expected 16 px minimum and 32 MP maximum for capture analysis.");
        if(!order&&uint64_t(m.width)*m.height>8400000)
            throw std::runtime_error("Native stacking supports up to 8.4 MP. Use a smaller capture region.");
        if(scale!=1.f&&(uint64_t(m.width)*m.height>2500000||local))
            throw std::runtime_error("Drizzle requires global alignment and at most 2.5 MP.");
        int w=int(std::lround(m.width*scale)),h=int(std::lround(m.height*scale));
        if(!out){info[0]=w;info[1]=h;if(order){order[0]=m.frame_count;order[1]=m.bit_depth;}return;}
        if(info[0]!=w||info[1]!=h)throw std::runtime_error("Source dimensions changed.");
        quality::Analyzer q(m,surface!=0);
        std::vector<uint8_t> buf(m.frame_bytes);
        std::vector<quality::Frame> rank;
        if(cache&&total!=m.frame_count)throw std::runtime_error("Capture length changed");
        if(cache&&valid>0){
            for(int i=0;i<valid;i++){
                auto a=cache+i*6;
                rank.push_back({unsigned(a[0]),quality::Flag::valid,a[1],a[2],a[3],a[4],a[5]});
            }
        }else for(unsigned i=0;i<m.frame_count;i++){
            try{reader.read_frame(i,buf);}catch(const std::runtime_error&){if(order)order[i]=-1;continue;}
            if(damage::broken(m,buf)){if(order)order[i]=-2;continue;}
            auto f=q(i,buf);
            if(f.flag==quality::Flag::valid)rank.push_back(f);
        }
        if(rank.empty())throw std::runtime_error(surface?"Insufficient surface detail.":"No complete disk. Try Lunar Surface for a close-up.");
        if(!valid)std::stable_sort(rank.begin(),rank.end(),[](auto&a,auto&b){return a.score>b.score;});
        if(cache&&!valid)for(size_t i=0;i<rank.size();i++){
            auto&f=rank[i];auto a=cache+6*i;
            a[0]=f.index;a[1]=f.score;a[2]=f.cx;a[3]=f.cy;a[4]=f.rx;a[5]=f.ry;
        }
        if(order){
            if(info[4]!=m.frame_count)throw std::runtime_error("Frame count changed.");
            for(size_t i=0;i<rank.size();i++)order[rank[i].index]=int(i+1);
        }
        size_t count=percent<0?size_t(-int64_t(percent)):std::max<size_t>(1,rank.size()*percent/100);
        if(surface&&percent==0)throw std::runtime_error("Select a lunar frame percentage.");
        if(percent==0)count=autopick::run(reader,rank,canceled,[](auto,auto){}).choice.count;
        for(int i=0;i<256;i++)scores[i]=float(rank[i*(rank.size()-1)/255].score/std::max(1e-20,rank.front().score));
        if(order){info[3]=int(rank.size());info[2]=int(std::min(count,rank.size()));return;}
        auto r=stack::run(reader,rank,count,canceled,[](auto,auto){},local!=0,scale,fraction,surface!=0);
        std::copy(r.pixels.begin(),r.pixels.end(),out);
        info[5]=int(m.channels);info[6]=int(m.color);info[2]=int(r.count);info[3]=rank.size();info[4]=m.frame_count;
    });
}
#include <map>
// RC13 StillImage.inc primary FITS decoder, with a wide path and Windows frame budget.
static void decodeStillFITS(const wchar_t *path,int* dimensions,uint16_t* pixels){
    std::ifstream in(std::filesystem::path(path),std::ios::binary);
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
    // The first call reads only the header. The second writes directly to the
    // validated RGB48 buffer, retaining just one input row for each plane.
    if(!pixels){dimensions[0]=out.w;dimensions[1]=out.h;return;}
    if(out.w!=dimensions[0]||out.h!=dimensions[1])throw std::runtime_error("Image changed");
    std::vector<uint8_t> data(size_t(out.w)*bytes);
    for(int c=0;c<planes;c++)for(int y=0;y<out.h;y++){
        if(!in.read(reinterpret_cast<char*>(data.data()),data.size()))throw std::runtime_error("Incomplete FITS image.");
        for(int x=0;x<out.w;x++){
            size_t j=size_t(x)*bytes;uint32_t word=0;
            for(int b=0;b<bytes;b++)word=(word<<8)|data[j+b];
            double v=0;
            if(bits==8)v=(word*scale+zero)/255.;
            else if(bits==16)v=(double(int(word)-(word>=32768?65536:0))+(zero==0?0:32768))/65535.;
            else {
                float f=0;std::memcpy(&f,&word,4);v=std::isfinite(f)?f:0;
            }
            uint16_t q=uint16_t(std::lround(std::clamp(v,0.,1.)*65535.));
            const auto idx=(size_t(out.h-1-y)*out.w+x)*3;
            if(planes==1)pixels[idx]=pixels[idx+1]=pixels[idx+2]=q;
            else pixels[idx+c]=q;
        }
    }
}
API const char* readFits(const wchar_t* path,int* dims,uint16_t* pixels){
    return checked([&]{decodeStillFITS(path,dims,pixels);});
}
API const char* writeFits(const wchar_t*path,int w,int h,int count,uint16_t*data){
    return checked([&]{
        auto bytes=planetary::file::fits({w,h,size_t(count),{data,data+size_t(w)*h*3}});
        std::ofstream out(std::filesystem::path(path),std::ios::binary);
        out.exceptions(std::ios::badbit|std::ios::failbit);
        out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        out.close();
    });
}
API const char* referencePhoto(uint8_t*data,int count,float*colors){
    return checked([&]{
        using namespace colorref;
        std::vector<RGB> p;
        float peak=0;
        for(int i=0;i<count;i++,data+=4)if(data[3]>245){
            RGB v={data[2]/255.f,data[1]/255.f,data[0]/255.f};
            peak=std::max(peak,luma(v));p.push_back(v);
        }
        std::erase_if(p,[&](auto v){return luma(v)<=std::max(.055f,peak*.16f);});
        auto look=reference(std::move(p));
        for(int i=0;i<15;i++)colors[i]=look->palette[i/3][i%3];
    });
}
static void curve(finish::ToneCurve& c,const float* a,int n){
    if(n<4||n>32||n%2)throw std::runtime_error("Invalid curve size");
    c.points.clear();
    for(int i=0;i<n;i+=2){
        if(!(a[i]>=0&&a[i]<=1&&a[i+1]>=0&&a[i+1]<=1&&(!i||a[i]>a[i-2])))
            throw std::runtime_error("Invalid curve point");
        c.points.push_back({a[i],a[i+1]});
    }
}
API const char* table(int channel,float* points,int length,float* samples){
    return checked([&]{
        auto c=finish::ToneCurve::defaults().at(channel);
        curve(c,points,length);
        std::array<float,4097> values;
        c.makeTable(values);
        std::copy(values.begin(),values.end(),samples);
    });
}
// One working image shared across WPF worker threads. Pipeline borrows source.
namespace {
struct RenderCache {
    stack::Result source;
    std::array<int,4> bounds;
    std::array<double,4> geometry;
    std::shared_ptr<const colorref::Look> look;
    std::unique_ptr<finish::Pipeline> pipeline;
};
std::mutex cacheMutex;
RenderCache cache;
}
API const char* process(int w,int h,uint16_t*in,int*v,const char*lut,uint16_t*out,const float*params=nullptr,int*dims=nullptr,
    const float* layers=nullptr,int count=0,const uint8_t* masks=nullptr,int length=0,int active=0,int view=0,double* geometry=nullptr,double* opts=nullptr){
    return checked([&]{
        stack::Result raw{w,h,1,{in,in+size_t(w)*h*3}};
        quality::Frame disk{};
        if(geometry&&geometry[2]>0&&geometry[3]>0){
            disk={0,quality::Flag::valid,0,geometry[0],geometry[1],geometry[2],geometry[3]};
        }else{
        ser::Metadata m{};m.width=w;m.height=h;m.channels=3;m.bit_depth=16;
        std::vector<uint8_t> bytes(raw.pixels.size()*2);
        memcpy(bytes.data(),in,bytes.size());
        disk=quality::Analyzer(m)(0,bytes);
        if(disk.flag!=quality::Flag::valid)disk={0,quality::Flag::valid,0,w*.5,h*.5,w*.5,h*.5};
            if(geometry){geometry[0]=disk.cx;geometry[1]=disk.cy;geometry[2]=disk.rx;geometry[3]=disk.ry;}
        }
        finish::Settings s;
        if(params){
            s.blackPoint=params[0]/100.f;
            for(int i=0;i<21;i++)s.mixer.values[i/3][i%3]=params[1+i];
            if(count)selections(s,w,h,layers,count,masks,length,active);
            else if(params[25]){
                finish::SelectiveColor c;
                c.byLuma=true;c.temp=params[22];c.sat=params[23];c.tint=params[24];
                c.lo=params[26];c.hi=params[27];c.feather=params[28];c.range=params[29];
                s.selections.push_back(c);
            }
            for(int i=0;i<6;i++){
                auto ptr=params+45+i*33;
                curve(s.curves[i],ptr+1,int(*ptr));
            }
        }
        s.gaussianBands=true;s.fine=v[0]*.01f;s.medium=v[1]*.01f;s.contrast=v[2]*.01f;
        s.aiDeconvolution=v[3];
        if(opts){
          s.lunarDeblur=opts[0]!=0;s.syntheticModel=int(opts[1]);
          if(s.lunarDeblur)s.aiDeconvolution=int(lround(dose::lunar(v[3])));
          rgb08::Shift shift{opts[2],opts[3],opts[4],opts[5]};
          if(shift!=rgb08::Shift{}&&!rgb08::mono(raw))raw=rgb08::apply(raw,shift);
        }s.radiusTenths=v[4];
        s.denoiseMode=v[5]?finish::DenoiseMode::Neural:finish::DenoiseMode::Classical;
        s.denoiseAmount=v[5]+v[6];
        s.temperature=v[7]*.01f;s.tint=v[8]*.01f;s.saturation=v[9]*.01f;s.vibrance=v[10]*.01f;
        if(params&&dims){
            auto a=params+243;
            if(a[2]>0&&a[3]>0)s.mask={a[0]*w,a[1]*h,a[2]*w,a[3]*h,a[4]*.0174532925199433};
            s.feather=a[5]/100;
            for(int i=0;i<3;i++){
                s.bandRadius[i]=a[12+i]*.01f;s.bandCenter[i]=a[15+i]*.01f;
                s.gaussianSharp[i]=a[18+i]*.01f;
            }
            s.fineNoise=a[21]*.01f;s.mediumNoise=a[22]*.01f;s.coarseNoise=a[23]*.01f;
            s.finishAmount=a[24]*.01f;s.finishMasking=a[25]*.01f;
            s.limbProtection=a[26]*.01f;s.deconvolutionMixPercent=int(a[27]);
            s.gaussianBands=!a[28];
            s.claheAmount=a[29]/100.f;s.claheScale=a[30];s.claheLimit=a[31];
            s.claheBalance=(a[32]+100.f)/200.f;
            s.ortonAmount=a[33]/100.f;s.ortonRadius=a[34];
        }
        if(v[11]){
            auto name=std::filesystem::path(lut).filename();
            if(name=="Embedded"&&params){
                auto look=std::make_shared<colorref::Look>();
                for(int i=0;i<15;i++)look->palette[i/3][i%3]=params[30+i];
                s.colorReference=look;
            }else if(name=="Mars.txt"||name=="Saturn.txt"){
                auto look=std::make_shared<colorref::Look>();
                std::ifstream file(lut);
                for(auto& row:look->palette)for(auto& x:row)
                    if(!(file>>x)||!std::isfinite(x))throw std::runtime_error("Invalid color profile.");
                s.colorReference=look;
            }else s.colorReference=colorref::loadCube(lut);
            s.colorReferencePercent=v[11];
        }
        stack::Crop crop{};
        if(params&&dims){
            auto a=params+243;
            crop={a[6],a[7],a[8],a[9],a[8]>a[6]&&a[9]>a[7]};
        }
        auto region=stack::cropRegion(raw,crop);
        if(crop.active)raw=stack::cropped(raw,crop);
        auto localDisk=disk;localDisk.cx-=region.x0;localDisk.cy-=region.y0;
        if(v[3]&&!finish::allowDeblur(raw,localDisk))throw std::runtime_error("AI unavailable at this size.");
        if(s.denoiseAmount)finish::requireDenoise(raw);
        std::lock_guard<std::mutex> guard(cacheMutex);
        const std::array<int,4> bounds{region.x0,region.y0,w,h};
        const std::array<double,4> shape{disk.cx,disk.cy,disk.rx,disk.ry};
        // Managed buffers can move or be reused. Compare the actual ROI samples.
        if(!cache.pipeline || cache.bounds!=bounds || cache.geometry!=shape ||
           cache.source.w!=raw.w || cache.source.h!=raw.h || cache.source.pixels!=raw.pixels){
            cache.pipeline.reset();
            cache.source=std::move(raw);
            cache.bounds=bounds;
            cache.geometry=shape;
            cache.pipeline=std::make_unique<finish::Pipeline>(cache.source,disk,region.x0,region.y0,w,h);
        }
        // Mac retains the look object. Reuse its identity only for identical data.
        if(s.colorReference){
            const auto& a=cache.look;
            const auto& b=s.colorReference;
            if(a && a->size==b->size && a->low==b->low && a->high==b->high &&
               a->palette==b->palette && a->table==b->table)s.colorReference=a;
            else cache.look=b;
        }
        stack::Result r;
        try { r=cache.pipeline->render(s,finish::ColorView(view)); }
        catch(...) { cache.pipeline.reset(); throw; }
        if(params&&dims){
            auto a=params+243;
            if(!opts)r=stack::oriented(std::move(r),{},a[10]!=0,a[11]!=0);
            dims[0]=r.w;dims[1]=r.h;
        }
        std::copy(r.pixels.begin(),r.pixels.end(),out);
    });
}
#ifdef _WIN32
#include "RawAvi.hpp"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
static void requireMF(HRESULT hr){
    if(FAILED(hr))throw std::runtime_error("Media Foundation could not decode this video. Check installed codecs.");
}
API const char* video(const wchar_t*path,const wchar_t*temp){
    return checked([&]{
        if(!_wcsicmp(std::filesystem::path(path).extension().c_str(),L".avi")&&rawavi::mono(path,temp))return;
        requireMF(MFStartup(MF_VERSION));
        struct Cleanup{~Cleanup(){MFShutdown();}} cleanup;
        ComPtr<IMFAttributes> attrs;
        requireMF(MFCreateAttributes(&attrs,1));
        requireMF(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE));
        ComPtr<IMFSourceReader> reader;
        requireMF(MFCreateSourceReaderFromURL(path,attrs.Get(),&reader));
        const DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
        requireMF(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE));
        requireMF(reader->SetStreamSelection(stream,TRUE));
        ComPtr<IMFMediaType> type;
        requireMF(MFCreateMediaType(&type));
        requireMF(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
        requireMF(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
        requireMF(reader->SetCurrentMediaType(stream,nullptr,type.Get()));
        requireMF(reader->GetCurrentMediaType(stream,type.ReleaseAndGetAddressOf()));
        UINT32 w,h;
        requireMF(MFGetAttributeSize(type.Get(),MF_MT_FRAME_SIZE,&w,&h));
        if(w<16||h<16||uint64_t(w)*h>8400000)throw std::runtime_error("Video size unsupported.");
        LONG stride=LONG(MFGetAttributeUINT32(type.Get(),MF_MT_DEFAULT_STRIDE,UINT32(-4*w)));
        if(std::abs(int64_t(stride))<4*w)throw std::runtime_error("Invalid stride.");
        std::ofstream file(std::filesystem::path(temp),std::ios::binary);
        file.exceptions(std::ios::badbit|std::ios::failbit);
        char header[178]="LUCAM-RECORDER";
        UINT32 fields[]={0,101,0,w,h,8,0};
        memcpy(header+14,fields,sizeof fields);
        file.write(header,sizeof header);
        std::vector<char> frame(size_t(w)*h*3);
        for(;;){
            DWORD flags=0;
            ComPtr<IMFSample> sample;
            requireMF(reader->ReadSample(stream,0,nullptr,&flags,nullptr,&sample));
            if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
            if(flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED))
                throw std::runtime_error("Video stream changed.");
            if(!sample)continue;
            ComPtr<IMFMediaBuffer> buf;
            requireMF(sample->ConvertToContiguousBuffer(&buf));
            BYTE*base;DWORD length;
            requireMF(buf->Lock(&base,nullptr,&length));
            auto pitch=std::abs(int64_t(stride));
            bool valid=length>=pitch*(h-1)+4*w;
            if(valid)for(unsigned y=0;y<h;y++){
                auto row=base+pitch*(stride<0?h-1-y:y);
                for(unsigned x=0;x<w;x++)memcpy(frame.data()+3*(y*w+x),row+4*x,3);
            }
            buf->Unlock();
            if(!valid)throw std::runtime_error("Incomplete video frame.");
            file.write(frame.data(),frame.size());
            fields[6]++;
        }
        file.seekp(14);file.write(reinterpret_cast<char*>(fields),sizeof fields);file.close();
    });
}
#endif
API const char* autoRGB(int w,int h,uint16_t*in,float scale,double*out){
 return checked([&]{stack::Result r{w,h,1,{in,in+size_t(w)*h*3}};r.scale=scale;auto a=rgb08::estimate(r);std::copy(a.begin(),a.end(),out);});
}
API const char* touch(int*d,uint16_t*in,uint16_t*out,int capacity,double*opt,uint8_t*mask,int len,double*controls,double*strokes,int size,int mode,double*stats){
 return checked([&]{
  stack::Result r{d[0],d[1],1,{in,in+size_t(d[0])*d[1]*3}};
  r=cloud(std::move(r),mask,len,opt+20);
  last::Params t;std::copy_n(opt+8,10,t.begin());
  if(mode==3||mode==4||mode==5){
    auto hist=last::histogram(r);
    if(mode==3){std::copy(hist.begin(),hist.end(),stats);return;}
    if(mode==4?!last::automatic(hist,t):!last::white(r,int(stats[0]),int(stats[1]),t))throw std::runtime_error("Insufficient signal");
    std::copy(t.begin(),t.end(),stats);return;
  }
  if(t[0]>=t[1])throw std::runtime_error("Black must be below white");
  last::apply(r,t);
  r=turn::apply(stack::oriented(std::move(r),{},opt[18]!=0,opt[19]!=0),opt[7]);
  if(size_t(capacity)<r.pixels.size())throw std::runtime_error("Rotated canvas too large");
  if(mode!=1&&(size||mode==2)){
   db11::Photo photo;photo.init(r);
   auto config=[](const double*v){return db11::Settings{v[0]!=2&&v[1]!=0,v[1]==2,v[6]/100,v[7]/100,v[5]/100,int(v[8])};};
   for(int off=0;off<size;){
    const auto *v=strokes+off;
    if(size-off<12||!(v[11]>=1&&v[11]<=4096)||v[11]*2+12>size-off||!(v[0]>=0&&v[0]<=2)||!(v[2]>=1&&v[2]<=750))throw std::runtime_error("Invalid brush");
    int side=int(v[0]);double x=0,y=0;
    for(int i=0;i<int(v[11]);i++){
     double u=v[12+i*2]*r.w-.5,b=v[13+i*2]*r.h-.5;
     if(!i){x=u;y=b;}
     int n=std::max(1,int(ceil(hypot(u-x,b-y)/(.18*v[2]))));
     for(int j=1;j<=n;j++)photo.stamp({x+(u-x)*j/n,y+(b-y)*j/n,v[2],v[side==2?4:3]/100},side,config(v));
     x=u;y=b;
    }
    photo.commit(side);off+=12+int(v[11])*2;
   }
   if(mode==2)photo.select(config(controls),int(controls[0]));
   photo.finish(r,controls[9]/100,controls[10]/100,-1,mode==2);
  }
  d[0]=r.w;d[1]=r.h;std::copy(r.pixels.begin(),r.pixels.end(),out);
 });
}
