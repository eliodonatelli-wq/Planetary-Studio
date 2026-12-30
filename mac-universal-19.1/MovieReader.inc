#import <AVFoundation/AVFoundation.h>
#include <span>

namespace {
using planetary::ser::Metadata;
std::runtime_error movieError(NSString *context,NSError *error=nil){
    NSString *s=error?[NSString stringWithFormat:@"%@: %@",context,error.localizedDescription]:context;
    return std::runtime_error(s.UTF8String);
}
#include "AviReader.inc"
struct MovieSource {
    AVURLAsset *__strong asset=nil;
    AVAssetTrack *__strong track=nil;
    std::vector<CMTime> time;
    Metadata meta{};
    CGAffineTransform inverse=CGAffineTransformIdentity;
    CGRect bounds=CGRectZero;
    explicit MovieSource(NSURL *url){
        asset=[AVURLAsset URLAssetWithURL:url options:@{AVURLAssetPreferPreciseDurationAndTimingKey:@YES}];
        track=[asset tracksWithMediaType:AVMediaTypeVideo].firstObject;
        if(!track)throw movieError(@"No video track found.");
        NSError *err=nil;
        auto indexer=[[AVAssetReader alloc] initWithAsset:asset error:&err];
        if(!indexer)throw movieError(@"Could not open video",err);
        // Compressed samples can include edit-list offsets different from display time.
        auto output=[[AVAssetReaderTrackOutput alloc] initWithTrack:track
            outputSettings:@{(NSString *)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)}];
        output.alwaysCopiesSampleData=NO;
        if(![indexer canAddOutput:output])throw movieError(@"Unsupported video stream.");
        [indexer addOutput:output];
        if(![indexer startReading])throw movieError(@"Could not index video",indexer.error);
        while(auto sample=[output copyNextSampleBuffer]){
            const CMTime t=CMSampleBufferGetPresentationTimeStamp(sample);
            const auto num=CMSampleBufferGetNumSamples(sample);
            CFRelease(sample);
            if(!num)continue;
            if(num!=1||!CMTIME_IS_NUMERIC(t))throw movieError(@"Video frame timing is not supported.");
            time.push_back(t);
            if(time.size()>1000000)throw movieError(@"Video has too many frames. Trim the clip and retry.");
        }
        if(indexer.status!=AVAssetReaderStatusCompleted)throw movieError(@"Could not index video",indexer.error);
        if(time.empty())throw movieError(@"No decodable frames were found.");
        std::sort(time.begin(),time.end(),[](CMTime a,CMTime b){return CMTimeCompare(a,b)<0;});
        for(size_t i=1;i<time.size();++i)
            if(CMTimeCompare(time[i-1],time[i])==0)throw movieError(@"Video has duplicate frame timestamps.");
        const CGSize native=track.naturalSize;
        const auto matrix=track.preferredTransform;
        bounds=CGRectApplyAffineTransform(CGRectMake(0,0,native.width,native.height),matrix);
        if(!std::isfinite(bounds.size.width)||!std::isfinite(bounds.size.height)||
           bounds.size.width<16||bounds.size.height<16||bounds.size.width*bounds.size.height>8400000)
            throw movieError(@"Video dimensions are not supported. Use a clip up to 4K UHD.");
        inverse=CGAffineTransformInvert(matrix);
        meta.width=uint32_t(std::lround(bounds.size.width));meta.height=uint32_t(std::lround(bounds.size.height));
        meta.frame_count=uint32_t(time.size());meta.color=planetary::ser::Color::rgb;
        meta.channels=3;meta.bit_depth=8;meta.frame_bytes=uint64_t(meta.width)*meta.height*3;
        meta.source_little_endian=true;
    }
};
struct MediaSource {
    std::shared_ptr<MovieSource> movie;
    std::shared_ptr<AviSource> avi;
    std::optional<planetary::ser::Color> bayer;
};
class FrameReader {
    Metadata aviMeta{};
    std::vector<uint8_t> mosaic;
    // Top-left parity is defined on the oriented frame returned by AviDecoder.
    void readMosaic(uint32_t index,std::span<uint8_t> dst){
        if(dst.size()!=aviMeta.frame_bytes)throw movieError(@"Invalid Bayer frame buffer.");
        aviDecoder->read(index,mosaic);
        constexpr int filters[4][4]={{0,1,1,2},{1,0,2,1},{1,2,0,1},{2,1,1,0}};
        auto pat=filters[int(*bayer)-8];
        int w=aviMeta.width,h=aviMeta.height;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int i=y*w+x,own=pat[2*(y&1)+(x&1)];
            int sum[3]={},n[3]={};
            for(int j=std::max(y-1,0);j<=std::min(y+1,h-1);j++)
                for(int k=std::max(x-1,0);k<=std::min(x+1,w-1);k++){
                    int c=pat[2*(j&1)+(k&1)];sum[c]+=mosaic[j*w+k];n[c]++;
                }
            for(int c=0;c<3;c++)dst[3*i+c]=c==own?mosaic[i]:sum[c]/n[c];
        }
    }
    std::unique_ptr<planetary::ser::Reader> ser;
    std::shared_ptr<MovieSource> movie;
    std::shared_ptr<AviSource> avi;
    std::unique_ptr<AviDecoder> aviDecoder;
    Metadata serMeta{};
    std::optional<planetary::ser::Color> bayer;
    AVAssetReader *__strong reader=nil;
    AVAssetReaderTrackOutput *__strong output=nil;
    int64_t last=-1;
    void start(uint32_t index){
        [reader cancelReading];
        NSError *err=nil;
        reader=[[AVAssetReader alloc] initWithAsset:movie->asset error:&err];
        if(!reader)throw movieError(@"Could not open decoder",err);
        output=[[AVAssetReaderTrackOutput alloc] initWithTrack:movie->track
            outputSettings:@{(NSString *)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)}];
        output.alwaysCopiesSampleData=NO;
        if(![reader canAddOutput:output])throw movieError(@"The Mac decoder does not support this video stream.");
        [reader addOutput:output];
        if(index){
            const auto range=movie->track.timeRange;
            const auto from=movie->time[index];
            const auto until=CMTimeRangeGetEnd(range);
            if(CMTimeCompare(from,until)<0)reader.timeRange=CMTimeRangeFromTimeToTime(from,until);
        }
        if(![reader startReading])throw movieError(@"Could not start decoding",reader.error);
        last=-1;
    }
    void unpack(CVPixelBufferRef pixel,std::span<uint8_t> dst){
        if(!pixel||CVPixelBufferGetPixelFormatType(pixel)!=kCVPixelFormatType_32BGRA)
            throw movieError(@"Decoder did not return an image.");
        if(CVPixelBufferLockBaseAddress(pixel,kCVPixelBufferLock_ReadOnly)!=kCVReturnSuccess)
            throw movieError(@"Could not access a decoded image.");
        const auto *source=static_cast<const uint8_t*>(CVPixelBufferGetBaseAddress(pixel));
        const int sw=int(CVPixelBufferGetWidth(pixel)),sh=int(CVPixelBufferGetHeight(pixel));
        const auto stride=CVPixelBufferGetBytesPerRow(pixel);
        const auto &m=movie->meta;
        const auto t=movie->inverse;
        if(CGAffineTransformIsIdentity(t)&&sw==int(m.width)&&sh==int(m.height)){
            for(unsigned y=0;y<m.height;y++){
                const auto *row=source+y*stride;auto *p=dst.data()+size_t(y)*m.width*3;
                for(unsigned x=0;x<m.width;x++,p+=3,row+=4){p[0]=row[2];p[1]=row[1];p[2]=row[0];}
            }
        } else {
            for(unsigned y=0;y<m.height;y++){
                auto xy=CGPointApplyAffineTransform(CGPointMake(movie->bounds.origin.x+.5,movie->bounds.origin.y+y+.5),t);
                auto *p=dst.data()+size_t(y)*m.width*3;
                for(unsigned x=0;x<m.width;x++,p+=3,xy.x+=t.a,xy.y+=t.b){
                    const int u=std::clamp(int(std::floor(xy.x)),0,sw-1),v=std::clamp(int(std::floor(xy.y)),0,sh-1);
                    const auto *q=source+v*stride+u*4;p[0]=q[2];p[1]=q[1];p[2]=q[0];
                }
            }
        }
        CVPixelBufferUnlockBaseAddress(pixel,kCVPixelBufferLock_ReadOnly);
    }
public:
    explicit FrameReader(NSURL *url,MediaSource shared={}){
        NSString *ext=url.pathExtension.lowercaseString;
        if([ext isEqualToString:@"ser"]){
            ser=std::make_unique<planetary::ser::Reader>(safe09::Read(url).name());
            serMeta=ser->metadata();
            bayer=shared.bayer;
            if(bayer&&serMeta.channels==1)serMeta.color=*bayer;
        }else if([ext isEqualToString:@"avi"]){
            avi=shared.avi?std::move(shared.avi):std::make_shared<AviSource>(url);
            aviDecoder=std::make_unique<AviDecoder>(url,avi);
            aviMeta=avi->meta;
            if(avi->rawMono&&shared.bayer){
                bayer=shared.bayer;
                if(int(*bayer)>=8&&int(*bayer)<=11){
                    mosaic.resize(aviMeta.frame_bytes);
                    aviMeta.color=planetary::ser::Color::rgb;
                    aviMeta.channels=3;aviMeta.frame_bytes*=3;
                }
            }
        }else movie=shared.movie?std::move(shared.movie):std::make_shared<MovieSource>(url);
    }
    const Metadata& metadata()const {return ser?serMeta:(avi?aviMeta:movie->meta);}
    MediaSource source()const {return {movie,avi,bayer};}
    bool compressed()const{return bool(movie)||bool(avi);}
    bool canSetBayer()const{return (ser&&serMeta.channels==1)||(avi&&avi->rawMono);}
    void read_frame(uint32_t index,std::span<uint8_t> dst){
        if(ser){ser->read_frame(index,dst);return;}
        if(avi){if(mosaic.empty())aviDecoder->read(index,dst);else readMosaic(index,dst);return;}
        if(index>=movie->time.size()||dst.size()!=movie->meta.frame_bytes)
            throw movieError(@"Frame index or buffer size is invalid.");
        const auto t=movie->time[index];
        // Reuse a sequential decoder for analysis/stacking. For distant seeks
        // ask the decoder to seek, with an exact stream-from-start fallback.
        uint32_t seek=(reader&&int64_t(index)>last&&int64_t(index)-last<=90)?UINT32_MAX:index;
        for(int attempt=0;attempt<(index?2:1);++attempt){
            if(seek!=UINT32_MAX)start(attempt?0:seek);
            while(auto sample=[output copyNextSampleBuffer]){
                const int cmp=CMTimeCompare(CMSampleBufferGetPresentationTimeStamp(sample),t);
                if(cmp==0){
                    try{unpack(CMSampleBufferGetImageBuffer(sample),dst);}
                    catch(...){CFRelease(sample);throw;}
                    CFRelease(sample);last=index;return;
                }
                CFRelease(sample);
                if(cmp>0)break;
            }
            seek=0;
        }
        throw movieError(@"The requested video frame could not be decoded",reader.error);
    }
};
}
