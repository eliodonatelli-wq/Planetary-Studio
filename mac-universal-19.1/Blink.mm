#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <CommonCrypto/CommonDigest.h>
#include "Softness.hpp"
#include "Dose.hpp"
#import <Cocoa/Cocoa.h>
#include "planetary/ser_reader.hpp"
#include "Safe09.hpp"
#include "MovieReader.inc"
#include "Quality.hpp"
#include "Auto.hpp"
#include "Stack.hpp"
#include "Damage.hpp"
#include "RGB08.hpp"
#include "Contrast.hpp"
#include "Wavelet.hpp"
#include "Wiener.hpp"
#include "FinishPipeline.hpp"
#include "Orientation.hpp"
#include "Color.hpp"
#include "Export.hpp"
#include "DB.hpp"
#include "OrtonPresetState.inc"
#include <atomic>
#include <chrono>
#include <algorithm>
#include <memory>
#include <vector>
#include <stdexcept>
using namespace planetary::ser;
static NSString *smoke, *initial;
static int projectVideoSmoke=0;
static bool abTest,abTrial;
static bool gaussianTrial,gaussianSmoke;
static bool presetThumbTrial, presetThumbSaturn;
static bool lunarSurfaceTrial,lunarSurfaceSmoke,portablePresetSmoke,brushWheelSmoke,manualBrushSmoke,liveBrushSmoke,cropProcessingSmoke,historySmoke,importSmoke,projectSmoke,projectTrial,presetTrial,presetSmoke,stillTrial,stillSmoke,slateTrial,deblurDrizzleSmoke,deblurDrizzleTrial,deblurTrial,referenceTrial,referenceSmoke;
static bool brushSmoke,brushTrial,actualPixelsSmoke,denoiseTrial,denoiseSmoke,selectiveTrial,selectiveSmoke,detailLaunch,detailSmoke,colorLaunch,colorSmoke,exportSmoke,waveSmoke,wienerTrial,wienerSmoke,chainSmoke,finishedSmoke,noiseSmoke,drizzleSmoke,cropSmoke,alignmentSmoke,pixfracSmoke,orientationSmoke,maskSmoke,deconvMixSmoke,colorMixerSmoke,autoAnalysisSmoke,curvesSmoke,finalSharpenSmoke;
static bool sliderResetSmoke,colorCurvesSmoke,ortonSmoke,ortonTrial,claheTrial,claheSmoke;
static bool bayerOverrideSmoke,detailBandsSmoke;
static bool familySmoke;
static bool initialStack, initialZones, background, startZoom, initialFinish;
#include <map>
#include "StillImage.inc"
static NSImage *preview(const Metadata &m, const std::vector<uint8_t> &raw) {
    auto kind = static_cast<unsigned>(m.color);
    auto w = int(m.width), h = int(m.height);
    NSBitmapImageRep *bmp = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*3 bitsPerPixel:24];
    if (!bmp) throw std::runtime_error("Could not create the preview.");
    auto out = bmp.bitmapData;
    auto sample = [&](int i)->int {
        if (m.bit_depth == 8) return raw[i];
        unsigned v = m.bit_depth < 8 ? raw[i] : unsigned(raw[2*i]) | (unsigned(raw[2*i+1])<<8);
        unsigned scale = (1u<<m.bit_depth)-1;
        return int(std::min(v,scale)*255u/scale);
    };
    constexpr int rgb[4][4]={{0,1,1,2},{1,0,2,1},{1,2,0,1},{2,1,1,0}};
    for(int y=0;y<h;y++) for(int x=0;x<w;x++){
        int i=y*w+x;
        if(kind==0){out[3*i]=out[3*i+1]=out[3*i+2]=sample(i);}
        else if(kind==100||kind==101){for(int c=0;c<3;c++)out[3*i+c]=sample(3*i+(kind==100?c:2-c));}
        else {
            auto pattern=rgb[kind-8];
            int sum[3]={},n[3]={};
            for(int j=std::max(0,y-1);j<=std::min(h-1,y+1);j++)
                for(int k=std::max(0,x-1);k<=std::min(w-1,x+1);k++){
                    int c=pattern[(j&1)*2+(k&1)];sum[c]+=sample(j*w+k);n[c]++;
                }
            const int c=pattern[(y&1)*2+(x&1)];
            for(int q=0;q<3;q++)out[3*i+q]=q==c||!n[q]?sample(i):sum[q]/n[q];
        }
    }
    NSImage *im=[[NSImage alloc] initWithSize:NSMakeSize(w,h)];
    [im addRepresentation:bmp]; return im;
}
// Preserve AppKit's ordinary drag and keyboard behavior; only intercept double-click.
@interface ResettableSlider : NSSlider
@property(nonatomic) double initialValue;
@end
@implementation ResettableSlider
-(void)mouseDown:(NSEvent *)event {
    if(self.enabled && event.clickCount==2){
        self.doubleValue=self.initialValue;
        [self sendAction:self.action to:self.target];
        return;
    }
    [super mouseDown:event];
}
@end
static ResettableSlider *makeResettableSlider(double value,double minimum,double maximum,id target,SEL action){
    auto slider=[[ResettableSlider alloc] initWithFrame:NSZeroRect];
    slider.minValue=minimum;
    slider.maxValue=maximum;
    slider.initialValue=value;
    slider.doubleValue=value;
    slider.target=target;
    slider.action=action;
    slider.continuous=YES;
    return slider;
}
@interface FamilySlider : ResettableSlider {
 NSTimeInterval _lastPress;
 NSPoint _press;
}
@end
@implementation FamilySlider
-(BOOL)ignoresMultiClick {return NO;}
-(void)mouseDown:(NSEvent*)e {
 NSPoint pt=e.locationInWindow;
 if(self.enabled && (e.clickCount==2 || (_lastPress>0 && e.timestamp-_lastPress<=NSEvent.doubleClickInterval && hypot(pt.x-_press.x,pt.y-_press.y)<5))){
   _lastPress=0;self.doubleValue=self.initialValue;[self sendAction:self.action to:self.target];return;
 }
 _press=pt;_lastPress=e.timestamp;[super mouseDown:e];
}
@end
#include "Rotate.hpp"
@interface BlinkView : NSView
@property double turnRadians;
@property NSSize turnSource;
@property(strong) NSImage *image;
@property(copy) void (^step)(NSInteger);
@property(copy) void (^zoomChanged)(void);
@property(copy) void (^pickWhite)(double x,double y);
@property(copy) void (^pickColor)(double x,double y);
@property(copy) void (^brushColor)(NSPoint from,NSPoint to,BOOL begins);
@property(copy) void (^brushEnded)(void);
@property(copy) void (^brushOpacityWheel)(double delta);
@property(copy) void (^brushAdjustment)(double dx,double dy);
@property(copy) void (^dbPoint)(NSPoint,int);
@property double dbDiameter;
@property double brushDiameter; // actual source/crop pixels
@property double brushSoftness;
@property double brushOpacity;
-(BOOL)brushPreviewFilled;
-(double)brushPreviewAlphaAt:(double)rho;
-(NSRect)brushCursorRect;
-(bool)dCopyPixels:(planetary::stack::Result&)view;
-(bool)previewMatches:(const planetary::stack::Result&)r;
@property double zoom;
@property BOOL cropMode;
@property BOOL ellipseMode;
@property double ellipseRotation;
@property(copy) void (^cropChanged)(void);
-(planetary::stack::Crop)cropSelection;
-(void)setCropSelection:(planetary::stack::Crop)c;
-(NSRect)imageRect;
-(void)setImage:(NSImage*)im sourcePixels:(CGImageRef)pixels;
-(size_t)previewBits;
-(bool)previewHasIntermediateTones;
-(void)panX:(CGFloat)x y:(CGFloat)y;
-(void)wheelSteps:(double)delta at:(NSPoint)anchor;
-(void)dispatchWheelSteps:(double)delta modifiers:(NSEventModifierFlags)mods at:(NSPoint)anchor;
@end
@implementation BlinkView {
    NSPoint _pan;
    double _zoom;
    NSImage *_image;
    CGImageRef _pixels;
    BOOL _cropMode,_drawingCrop;NSPoint _anchor,_pointer;
    planetary::stack::Crop _draft;
    NSRect _original;
    int _edgeX,_edgeY;
    bool _moving,_resizing,_paintingColor;NSPoint _lastBrushPoint;
    NSTrackingArea *_brushTracking;
    void (^_brushColor)(NSPoint,NSPoint,BOOL);
    BOOL _brushHover;
    NSPoint _brushPointer;
    double _brushDiameter,_brushSoftness,_brushOpacity;
    BOOL _shiftBrushPreview,_adjustingBrush;
    NSPoint _adjustBrushLast;
    id _brushModifierMonitor;
}
-(void)setBrushShift:(BOOL)pressed {
    if(_shiftBrushPreview==pressed)return;
    _shiftBrushPreview=pressed;
    auto q=[self brushCursorRect];
    if(!NSIsEmptyRect(q))[self setNeedsDisplayInRect:NSInsetRect(q,-3,-3)];
}
-(void (^)(NSPoint,NSPoint,BOOL))brushColor{return _brushColor;}
-(void)setBrushColor:(void (^)(NSPoint,NSPoint,BOOL))block {
    _brushColor=[block copy];
    if(!block){
        _paintingColor=false;_brushHover=NO;_adjustingBrush=NO;_shiftBrushPreview=NO;
        if(_brushModifierMonitor){[NSEvent removeMonitor:_brushModifierMonitor];_brushModifierMonitor=nil;}
    }
    else if(self.window){
        [self setBrushShift:(NSEvent.modifierFlags&NSEventModifierFlagShift)!=0];
        if(!_brushModifierMonitor){
            __weak BlinkView *weakSelf=self;
            _brushModifierMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskFlagsChanged handler:^NSEvent*(NSEvent *e){
                [weakSelf setBrushShift:(e.modifierFlags&NSEventModifierFlagShift)!=0];
                return e;
            }];
        }
        _brushPointer=[self convertPoint:self.window.mouseLocationOutsideOfEventStream fromView:nil];
        _brushHover=NSPointInRect(_brushPointer,self.bounds);
    }
    [self setNeedsDisplay:YES];
}
-(double)brushDiameter{return _brushDiameter;}
-(void)setBrushDiameter:(double)pixels {
    if(_brushDiameter==pixels)return;
    const auto previous=[self brushCursorRect];
    _brushDiameter=pixels;
    const auto next=[self brushCursorRect];
    if(!NSIsEmptyRect(previous))[self setNeedsDisplayInRect:NSInsetRect(previous,-3,-3)];
    if(!NSIsEmptyRect(next))[self setNeedsDisplayInRect:NSInsetRect(next,-3,-3)];
}
-(double)brushSoftness{return _brushSoftness;}
-(void)setBrushSoftness:(double)v {
    if(_brushSoftness==v)return;_brushSoftness=v;
    if(_shiftBrushPreview){auto q=[self brushCursorRect];if(!NSIsEmptyRect(q))[self setNeedsDisplayInRect:NSInsetRect(q,-3,-3)];}
}
-(double)brushOpacity{return _brushOpacity;}
-(void)setBrushOpacity:(double)v {
    if(_brushOpacity==v)return;_brushOpacity=v;
    if(_shiftBrushPreview){auto q=[self brushCursorRect];if(!NSIsEmptyRect(q))[self setNeedsDisplayInRect:NSInsetRect(q,-3,-3)];}
}
-(BOOL)brushPreviewFilled {return _shiftBrushPreview&&_brushColor&&!_cropMode&&!NSIsEmptyRect([self brushCursorRect]);}
-(double)brushPreviewAlphaAt:(double)rho {
    // Match the stroke's actual smoothstep profile, including its half-pixel minimum feather.
    const double r=_brushDiameter*.5,fade=std::max(.5,r*std::clamp(_brushSoftness,0.,1.));
    return .55*std::clamp(_brushOpacity,0.,1.)*planetary::finish::Balance::soft(float((1.-rho)*r/fade));
}
-(NSRect)brushCursorRect {
    if((!_brushColor&&!self.dbPoint)||_cropMode||!_pixels||!_brushHover||(_brushColor?_brushDiameter:self.dbDiameter)<=0)return NSZeroRect;
    const auto image=[self imageRect];
    if(!NSPointInRect(_brushPointer,NSIntersectionRect(image,self.bounds)))return NSZeroRect;
    const double d=(_brushColor?_brushDiameter:self.dbDiameter)*NSWidth(image)/CGImageGetWidth(_pixels);
    return NSMakeRect(_brushPointer.x-d/2,_brushPointer.y-d/2,d,d);
}
-(void)updateBrushPointer:(NSEvent*)e visible:(BOOL)visible {
    const auto previous=[self brushCursorRect];
    _brushPointer=[self convertPoint:e.locationInWindow fromView:nil];_brushHover=visible;
    [self setBrushShift:(e.modifierFlags&NSEventModifierFlagShift)!=0];
    const auto next=[self brushCursorRect];
    if(!NSIsEmptyRect(previous))[self setNeedsDisplayInRect:NSInsetRect(previous,-3,-3)];
    if(!NSIsEmptyRect(next))[self setNeedsDisplayInRect:NSInsetRect(next,-3,-3)];
}
-(void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_brushTracking)[self removeTrackingArea:_brushTracking];
    _brushTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseEnteredAndExited|NSTrackingMouseMoved|NSTrackingActiveInActiveApp|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:_brushTracking];
}
-(void)mouseEntered:(NSEvent*)e { [self updateBrushPointer:e visible:YES]; }
-(void)mouseMoved:(NSEvent*)e { [self updateBrushPointer:e visible:YES]; }
-(void)mouseExited:(NSEvent*)e { [self updateBrushPointer:e visible:NO]; }
-(void)flagsChanged:(NSEvent*)e {
    [self setBrushShift:(e.modifierFlags&NSEventModifierFlagShift)!=0];
    [super flagsChanged:e];
}
-(BOOL)cropMode{return _cropMode;}
-(void)setCropMode:(BOOL)x{_cropMode=x;_drawingCrop=NO;if(!x)_draft={};[self setNeedsDisplay:YES];}
-(planetary::stack::Crop)cropSelection{return _draft;}
-(void)setCropSelection:(planetary::stack::Crop)c{_draft=c;[self setNeedsDisplay:YES];if(self.cropChanged)self.cropChanged();}
-(NSRect)sourceRect {
    NSRect r=[self imageRect];
    if(!self.turnRadians||!_pixels)return r;
    double w=NSWidth(r)*self.turnSource.width/CGImageGetWidth(_pixels);
    double h=NSHeight(r)*self.turnSource.height/CGImageGetHeight(_pixels);
    return NSMakeRect(NSMidX(r)-w/2,NSMidY(r)-h/2,w,h);
}
-(NSPoint)sourcePoint:(NSPoint)p {
    if(!self.turnRadians)return p;
    NSRect r=[self imageRect];double x=p.x-NSMidX(r),y=p.y-NSMidY(r);
    double c=cos(self.turnRadians),s=sin(self.turnRadians);
    return NSMakePoint(NSMidX(r)+c*x-s*y,NSMidY(r)+s*x+c*y);
}
-(NSRect)draftRectangle{
    if(!_draft.active)return NSZeroRect;
    auto r=[self sourceRect];
    return NSMakeRect(NSMinX(r)+_draft.l*r.size.width,NSMaxY(r)-_draft.b*r.size.height,
                      (_draft.r-_draft.l)*r.size.width,(_draft.b-_draft.t)*r.size.height);
}
-(NSRect)dragRectangle{
    const auto r=[self sourceRect];
    if(_moving){
        auto x=std::clamp(_original.origin.x+_pointer.x-_anchor.x,NSMinX(r),std::max(NSMinX(r),NSMaxX(r)-_original.size.width));
        auto y=std::clamp(_original.origin.y+_pointer.y-_anchor.y,NSMinY(r),std::max(NSMinY(r),NSMaxY(r)-_original.size.height));
        return NSMakeRect(x,y,_original.size.width,_original.size.height);
    }
    if(_resizing){
        auto l=NSMinX(_original),rr=NSMaxX(_original),b=NSMinY(_original),t=NSMaxY(_original);
        auto dx=_pointer.x-_anchor.x,dy=_pointer.y-_anchor.y;
        if(_edgeX<0)l=std::clamp(l+dx,NSMinX(r),std::max(NSMinX(r),rr-4));
        if(_edgeX>0)rr=std::clamp(rr+dx,std::min(NSMaxX(r),l+4),NSMaxX(r));
        if(_edgeY<0)b=std::clamp(b+dy,NSMinY(r),std::max(NSMinY(r),t-4));
        if(_edgeY>0)t=std::clamp(t+dy,std::min(NSMaxY(r),b+4),NSMaxY(r));
        return NSMakeRect(l,b,rr-l,t-b);
    }
    return NSIntersectionRect(r,NSMakeRect(std::min(_anchor.x,_pointer.x),
        std::min(_anchor.y,_pointer.y),std::abs(_pointer.x-_anchor.x),std::abs(_pointer.y-_anchor.y)));
}
-(double)zoom {return _zoom;}
-(void)setZoom:(double)z {_zoom=z;if(z<=0)_pan=NSZeroPoint;[self setNeedsDisplay:YES];}
-(void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if(_zoom!=0)[self setNeedsDisplay:YES];
}
-(NSRect)imageRect {
    if(!self.image)return NSZeroRect;
    NSSize n=self.image.size;NSRect b=self.bounds;
    double scale=std::min(NSWidth(b)/n.width,NSHeight(b)/n.height);
    if(!(scale>0))return NSZeroRect;
    double w=n.width*scale,h=n.height*scale;
    const bool actual=_zoom<0&&_pixels;
    if(_zoom!=0){
        const NSSize unit=[self convertSizeToBacking:NSMakeSize(1,1)];
        const double factor=_zoom>0?_zoom:1.;
        w=(_pixels?CGImageGetWidth(_pixels)/unit.width:n.width)*factor;
        h=(_pixels?CGImageGetHeight(_pixels)/unit.height:n.height)*factor;
    }
    double px=std::max(0.,(w-NSWidth(b))/2),py=std::max(0.,(h-NSHeight(b))/2);
    auto rect=NSMakeRect(NSMidX(b)-w/2+std::clamp(_pan.x,-px,px),NSMidY(b)-h/2+std::clamp(_pan.y,-py,py),w,h);
    if(actual){
        auto backing=[self convertRectToBacking:rect];
        backing.origin.x=std::round(backing.origin.x);backing.origin.y=std::round(backing.origin.y);
        return [self convertRectFromBacking:backing];
    }
    return rect;
}
-(NSImage*)image {return _image;}
-(BOOL)isOpaque {return YES;}
-(void)dealloc {if(_brushModifierMonitor)[NSEvent removeMonitor:_brushModifierMonitor];if(_pixels)CGImageRelease(_pixels);}
-(size_t)previewBits {return _pixels?CGImageGetBitsPerComponent(_pixels):0;}
-(bool)dCopyPixels:(planetary::stack::Result&)view {
 if(!_pixels||[self previewBits]!=16)return false;
 size_t w=CGImageGetWidth(_pixels),h=CGImageGetHeight(_pixels);
 if(!w||!h||w*h>4000000||CGImageGetBytesPerRow(_pixels)!=8*w)return false;
 view.w=w;view.h=h;view.pixels.resize(3*w*h);
 auto bytes=CGDataProviderCopyData(CGImageGetDataProvider(_pixels));if(!bytes)return false;
 bool ok=CFDataGetLength(bytes)>=8*w*h;
 if(ok){
    auto p=(const uint16_t*)CFDataGetBytePtr(bytes);
    for(size_t i=0;i<w*h;++i)for(int c=0;c<3;++c)view.pixels[3*i+c]=p[4*i+c];
 }
 CFRelease(bytes);return ok;
}
-(bool)previewMatches:(const planetary::stack::Result&)r {
    if(!_pixels||[self previewBits]!=16||CGImageGetWidth(_pixels)!=r.w||CGImageGetHeight(_pixels)!=r.h)return false;
    auto data=CGDataProviderCopyData(CGImageGetDataProvider(_pixels));
    if(!data)return false;
    const uint16_t* p=reinterpret_cast<const uint16_t*>(CFDataGetBytePtr(data));
    bool ok=CFDataGetLength(data)>=r.w*r.h*8;
    for(size_t j=0;ok&&j<r.pixels.size()/3;++j)for(int c=0;c<3;c++)ok=ok&&p[4*j+c]==r.pixels[3*j+c];
    CFRelease(data);return ok;
}
-(bool)previewHasIntermediateTones {
    if([self previewBits]!=16)return false;
    auto data=CGDataProviderCopyData(CGImageGetDataProvider(_pixels));
    if(!data)return false;
    const auto* p=CFDataGetBytePtr(data);
    bool intermediate=false;
    for(CFIndex k=0;k+7<CFDataGetLength(data);k+=8)
        if(p[k]!=p[k+1]||p[k+2]!=p[k+3]||p[k+4]!=p[k+5]){intermediate=true;break;}
    CFRelease(data);return intermediate;
}
-(void)setImage:(NSImage*)im {
    [self setImage:im sourcePixels:im?[im CGImageForProposedRect:nullptr context:nil hints:nil]:nullptr];
}
-(BOOL)lastMatches:(const planetary::stack::Result&)r {
    if(!_pixels||CGImageGetWidth(_pixels)!=r.w||CGImageGetHeight(_pixels)!=r.h)return NO;
    auto data=CGDataProviderCopyData(CGImageGetDataProvider(_pixels));
    if(!data)return NO;
    auto q=(const uint16_t*)CFDataGetBytePtr(data);bool ok=true;
    for(size_t i=0;i<r.pixels.size();i++)if(q[i/3*4+i%3]!=r.pixels[i]){ok=false;break;}
    CFRelease(data);return ok;
}
-(void)setImage:(NSImage*)im sourcePixels:(CGImageRef)next {
    NSImage *previous=_image;
    if(!previous||!im||!NSEqualSizes(previous.size,im.size))_pan=NSZeroPoint;
    _image=im;
    if(next)CGImageRetain(next);
    if(_pixels)CGImageRelease(_pixels);
    _pixels=next;
    [self setNeedsDisplay:YES];
}
-(void)drawRect:(NSRect)dirty {
    [[NSColor blackColor] setFill];NSRectFill(dirty);
    if(_pixels){
        [NSGraphicsContext saveGraphicsState];
        NSRectClip(self.bounds);
        CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
        CGContextSetInterpolationQuality(ctx,(_zoom<0)?kCGInterpolationNone:kCGInterpolationHigh);
        CGContextDrawImage(ctx,NSRectToCGRect([self imageRect]),_pixels);
        if(_cropMode&&(_drawingCrop||_draft.active)){
            CGContextSaveGState(ctx);
            auto frame=[self imageRect];
            CGContextTranslateCTM(ctx,NSMidX(frame),NSMidY(frame));
            CGContextRotateCTM(ctx,-self.turnRadians);
            CGContextTranslateCTM(ctx,-NSMidX(frame),-NSMidY(frame));
            auto rect=_drawingCrop?[self dragRectangle]:[self draftRectangle];
            if(self.ellipseMode){
                CGContextSaveGState(ctx);CGContextTranslateCTM(ctx,NSMidX(rect),NSMidY(rect));
                CGContextRotateCTM(ctx,-self.ellipseRotation);
                auto ellipse=CGRectMake(-rect.size.width/2,-rect.size.height/2,rect.size.width,rect.size.height);
                CGContextSetFillColorWithColor(ctx,[NSColor.systemTealColor colorWithAlphaComponent:.18].CGColor);
                CGContextSetStrokeColorWithColor(ctx,NSColor.systemTealColor.CGColor);
                CGContextSetLineWidth(ctx,2);CGContextFillEllipseInRect(ctx,ellipse);CGContextStrokeEllipseInRect(ctx,ellipse);
                CGContextRestoreGState(ctx);
            }else{
                [[NSColor.systemTealColor colorWithAlphaComponent:.15] setFill];NSRectFillUsingOperation(rect,NSCompositingOperationSourceOver);
            }
            [[NSColor whiteColor] setFill];NSFrameRectWithWidth(rect,1);
            if(rect.size.width>=4&&rect.size.height>=4)
                for(int y=0;y<3;y++)for(int x=0;x<3;x++)if(x!=1||y!=1)
                    NSRectFill(NSMakeRect(NSMinX(rect)+x*rect.size.width/2-3,NSMinY(rect)+y*rect.size.height/2-3,6,6));
            CGContextRestoreGState(ctx);
        }
        const auto cursor=[self brushCursorRect];
        if(!NSIsEmptyRect(cursor)){
            if([self brushPreviewFilled]&&_brushOpacity>0){
                constexpr int n=14;
                CGFloat components[n*4],positions[n];
                const double r=_brushDiameter*.5,fade=std::max(.5,r*std::clamp(_brushSoftness,0.,1.));
                const double start=std::max(0.,1.-fade/std::max(.5,r));
                positions[0]=0;
                for(int i=1;i<n;i++)positions[i]=std::lerp(start,1.,double(i-1)/(n-2));
                for(int i=0;i<n;i++){
                    components[4*i]=1;components[4*i+1]=.08;components[4*i+2]=.12;
                    components[4*i+3]=[self brushPreviewAlphaAt:positions[i]];
                }
                auto space=CGColorSpaceCreateDeviceRGB();
                auto gradient=CGGradientCreateWithColorComponents(space,components,positions,n);
                CGColorSpaceRelease(space);
                if(gradient){
                    auto center=CGPointMake(NSMidX(cursor),NSMidY(cursor));
                    CGContextDrawRadialGradient(ctx,gradient,center,0,center,NSWidth(cursor)*.5,kCGGradientDrawsBeforeStartLocation);
                    CGGradientRelease(gradient);
                }
            }
            // Two concentric strokes remain legible on both bright and dark terrain.
            CGContextSetStrokeColorWithColor(ctx,NSColor.blackColor.CGColor);CGContextSetLineWidth(ctx,2.4);
            CGContextStrokeEllipseInRect(ctx,NSRectToCGRect(cursor));
            CGContextSetStrokeColorWithColor(ctx,NSColor.whiteColor.CGColor);CGContextSetLineWidth(ctx,1.0);
            CGContextStrokeEllipseInRect(ctx,NSRectToCGRect(cursor));
        }
        [NSGraphicsContext restoreGraphicsState];
    }
}
-(void)panX:(CGFloat)x y:(CGFloat)y {
    NSRect rect=[self imageRect],b=self.bounds;
    double px=std::max(0.,(NSWidth(rect)-NSWidth(b))/2),py=std::max(0.,(NSHeight(rect)-NSHeight(b))/2);
    _pan.x=std::clamp(NSMidX(rect)-NSMidX(b)+x,-px,px);
    _pan.y=std::clamp(NSMidY(rect)-NSMidY(b)+y,-py,py);
    [self setNeedsDisplay:YES];
}
-(void)wheelSteps:(double)delta at:(NSPoint)anchor {
    NSRect old=[self imageRect], b=self.bounds;
    if(!self.image||NSIsEmptyRect(old)||delta==0)return;
    const auto unit=[self convertSizeToBacking:NSMakeSize(1,1)];
    const auto n=_pixels?NSMakeSize(CGImageGetWidth(_pixels)/unit.width,CGImageGetHeight(_pixels)/unit.height):self.image.size;
    double fit=std::min(NSWidth(b)/n.width,NSHeight(b)/n.height);
    double current=NSWidth(old)/n.width;
    const double floor=std::min(.0625,fit*.20);
    const double z=std::clamp(current*std::pow(1.30,std::clamp(delta,-4.,4.)),floor,std::max(8.,fit));
    if(std::abs(z-current)<1e-10)return;
    const double ratio=z/current;
    _zoom=z;
    _pan=NSMakePoint(anchor.x+(NSMidX(old)-anchor.x)*ratio-NSMidX(b),anchor.y+(NSMidY(old)-anchor.y)*ratio-NSMidY(b));
    [self setNeedsDisplay:YES];
    if(self.zoomChanged)self.zoomChanged();
}
-(void)dispatchWheelSteps:(double)d modifiers:(NSEventModifierFlags)mods at:(NSPoint)anchor {
    if(d==0)return;
    if(self.brushColor&&!_cropMode){
        [self setBrushShift:(mods&NSEventModifierFlagShift)!=0];
        if(self.brushOpacityWheel&&(mods&NSEventModifierFlagShift)){self.brushOpacityWheel(d);return;}
    }
    [self wheelSteps:d at:anchor];
}
-(void)scrollWheel:(NSEvent*)e {
    if(_drawingCrop||e.momentumPhase!=NSEventPhaseNone)return;
    double d=e.hasPreciseScrollingDeltas?e.scrollingDeltaY/20.:e.deltaY;
    // Some devices/macOS map Shift+wheel to horizontal scrolling.
    if(self.brushColor&&!_cropMode&&(e.modifierFlags&NSEventModifierFlagShift)){
        const double x=e.hasPreciseScrollingDeltas?e.scrollingDeltaX/20.:e.deltaX;
        if(std::abs(x)>std::abs(d))d=x;
    }
    [self dispatchWheelSteps:d modifiers:e.modifierFlags at:[self convertPoint:e.locationInWindow fromView:nil]];
}
-(void)rightMouseDown:(NSEvent*)e {
    NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    if(self.brushColor&&!_cropMode&&self.brushAdjustment&&(e.modifierFlags&NSEventModifierFlagShift)&&NSPointInRect(p,[self imageRect])){
        _adjustingBrush=YES;_adjustBrushLast=p;[self updateBrushPointer:e visible:YES];return;
    }
    [super rightMouseDown:e];
}
-(void)rightMouseDragged:(NSEvent*)e {
    if(_adjustingBrush){
        auto p=[self convertPoint:e.locationInWindow fromView:nil];
        [self updateBrushPointer:e visible:YES];
        if((e.modifierFlags&NSEventModifierFlagShift)&&self.brushAdjustment)
            self.brushAdjustment(p.x-_adjustBrushLast.x,p.y-_adjustBrushLast.y);
        _adjustBrushLast=p;return;
    }
    [super rightMouseDragged:e];
}
-(void)rightMouseUp:(NSEvent*)e {
    if(_adjustingBrush){_adjustingBrush=NO;[self updateBrushPointer:e visible:YES];return;}
    [super rightMouseUp:e];
}
-(BOOL)acceptsFirstMouse:(NSEvent*)e {return self.pickWhite!=nil||self.pickColor!=nil||self.brushColor!=nil||self.dbPoint!=nil;}
-(void)resetCursorRects {
    [super resetCursorRects];
    if(self.brushColor||self.dbPoint)[self addCursorRect:NSIntersectionRect([self imageRect],self.bounds) cursor:NSCursor.crosshairCursor];
}
-(NSPoint)colorBrushPoint:(NSEvent*)e {
    NSRect r=[self imageRect];NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    return NSMakePoint(std::clamp((p.x-NSMinX(r))/NSWidth(r),0.,1.),std::clamp((NSMaxY(r)-p.y)/NSHeight(r),0.,1.));
}
-(void)mouseDown:(NSEvent*)e {
    [self.window makeFirstResponder:self];
    if(self.pickWhite||self.pickColor){
        const NSRect r=[self imageRect];
        const NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
        if(NSPointInRect(p,r)){
            auto pick=self.pickWhite?:self.pickColor;
            pick((p.x-NSMinX(r))/NSWidth(r),(NSMaxY(r)-p.y)/NSHeight(r));
        }
        return;
    }
    if(self.brushColor&&!_cropMode){
        [self updateBrushPointer:e visible:YES];
        if(NSPointInRect([self convertPoint:e.locationInWindow fromView:nil],[self imageRect])){
            _paintingColor=true;_lastBrushPoint=[self colorBrushPoint:e];
            self.brushColor(_lastBrushPoint,_lastBrushPoint,YES);
        }
        return;
    }
    if(self.dbPoint&&!_cropMode){
        if(NSPointInRect([self convertPoint:e.locationInWindow fromView:nil],[self imageRect]))self.dbPoint([self colorBrushPoint:e],0);
        return;
    }
    if(!_cropMode)return;
        _anchor=_pointer=[self sourcePoint:[self convertPoint:e.locationInWindow fromView:nil]];
        _drawingCrop=NSPointInRect(_anchor,NSInsetRect([self sourceRect],-5,-5));
        _original=[self draftRectangle];_resizing=_moving=false;_edgeX=_edgeY=0;
        if(_draft.active){
            double best=81;
            for(int y=0;y<3;y++)for(int x=0;x<3;x++)if(x!=1||y!=1){
                auto dx=_anchor.x-(NSMinX(_original)+x*_original.size.width/2);
                auto dy=_anchor.y-(NSMinY(_original)+y*_original.size.height/2);
                const double d=dx*dx+dy*dy;
                if(d<best){best=d;_resizing=true;_edgeX=x-1;_edgeY=y-1;}
            }
            _moving=!_resizing&&NSPointInRect(_anchor,_original);
        }
        [self setNeedsDisplay:YES];
}
-(void)mouseDragged:(NSEvent*)e {
    if(self.brushColor&&!_cropMode){
        [self updateBrushPointer:e visible:YES];
        if(_paintingColor){auto next=[self colorBrushPoint:e];self.brushColor(_lastBrushPoint,next,NO);_lastBrushPoint=next;}
        return;
    }
    if(self.dbPoint&&!_cropMode){[self updateBrushPointer:e visible:YES];self.dbPoint([self colorBrushPoint:e],1);return;}
    if(_cropMode){
        if(_drawingCrop){_pointer=[self sourcePoint:[self convertPoint:e.locationInWindow fromView:nil]];[self setNeedsDisplay:YES];}
    }else [self panX:e.deltaX y:(self.isFlipped?e.deltaY:-e.deltaY)];
}
-(void)mouseUp:(NSEvent*)e {
    if(_paintingColor){_paintingColor=false;[self updateBrushPointer:e visible:YES];if(self.brushEnded)self.brushEnded();return;}
    if(self.dbPoint&&!_cropMode){self.dbPoint(NSZeroPoint,2);return;}
    if(!_drawingCrop)return;
    _pointer=[self sourcePoint:[self convertPoint:e.locationInWindow fromView:nil]];
    _drawingCrop=NO;[self setNeedsDisplay:YES];
    const auto box=[self dragRectangle],image=[self sourceRect];
    if(box.size.width<4||box.size.height<4)return;
    [self setCropSelection:{(NSMinX(box)-NSMinX(image))/image.size.width,
        (NSMaxY(image)-NSMaxY(box))/image.size.height,(NSMaxX(box)-NSMinX(image))/image.size.width,
        (NSMaxY(image)-NSMinY(box))/image.size.height,true}];
}

-(BOOL)acceptsFirstResponder {return YES;}
-(void)keyDown:(NSEvent*)e {
    if(e.keyCode==123 || e.keyCode==124){if(self.step)self.step(e.keyCode==123?-1:1);}
    else [super keyDown:e];
}
@end
using Rank = std::vector<planetary::quality::Frame>;
@interface QualityCurve : NSView
@property(copy) void (^pick)(NSUInteger);
-(void)setRank:(std::shared_ptr<Rank>)rank;
-(void)selectRank:(NSInteger)i;
-(void)setKept:(NSUInteger)n;
-(void)pickAt:(CGFloat)x;
@end
@implementation QualityCurve {
    std::shared_ptr<Rank> _rank;
    NSInteger _selected;
    NSUInteger _kept;
}
-(void)setRank:(std::shared_ptr<Rank>)rank {_rank=std::move(rank);_selected=-1;_kept=0;[self setNeedsDisplay:YES];}
-(void)selectRank:(NSInteger)i {_selected=i;[self setNeedsDisplay:YES];}
-(void)setKept:(NSUInteger)n {_kept=n;[self setNeedsDisplay:YES];}
-(void)drawRect:(NSRect)dirty {
    [[NSColor controlBackgroundColor] setFill];
    NSRectFill(self.bounds);
    if(!_rank||_rank->empty())return;
    CGFloat l=18, r=NSWidth(self.bounds)-18,b=14,t=NSHeight(self.bounds)-10;
    auto &v=*_rank;
    auto point=[&](size_t i){
        return NSMakePoint(l+(r-l)*i/std::max<size_t>(1,v.size()-1),b+(t-b)*v[i].score/std::max(.000001,v.front().score));
    };
    if(_kept){
        CGFloat cutoff=_kept==v.size()?r:point(_kept-1).x;
        [[[NSColor systemTealColor] colorWithAlphaComponent:.15] setFill];
        NSRectFill(NSMakeRect(l,b,std::max<CGFloat>(2,cutoff-l),t-b));
        if(_kept<v.size()){
            NSBezierPath *marker=[NSBezierPath bezierPath];CGFloat dash[]={4,3};[marker setLineDash:dash count:2 phase:0];
            [[NSColor systemOrangeColor] setStroke];[marker moveToPoint:NSMakePoint(cutoff,b)];[marker lineToPoint:NSMakePoint(cutoff,t)];[marker stroke];
        }
    }
    [[NSColor separatorColor] setStroke];[NSBezierPath strokeLineFromPoint:NSMakePoint(l,b) toPoint:NSMakePoint(r,b)];
    NSBezierPath *path=[NSBezierPath bezierPath];path.lineWidth=1.6;
    [path moveToPoint:point(0)];for(size_t i=1;i<v.size();i++)[path lineToPoint:point(i)];
    [[NSColor systemTealColor] setStroke];[path stroke];
    if(_selected>=0&&size_t(_selected)<v.size()){
        NSPoint p=point(_selected);[[NSColor labelColor] setStroke];
        [NSBezierPath strokeLineFromPoint:NSMakePoint(p.x,b) toPoint:NSMakePoint(p.x,t)];
        [[NSColor systemTealColor] setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x-4,p.y-4,8,8)] fill];
    }
}
-(void)pickAt:(CGFloat)x {
    if(!_rank||_rank->empty()||!self.pick)return;
    const auto f=std::clamp((x-18)/std::max<CGFloat>(1,NSWidth(self.bounds)-36),CGFloat(0),CGFloat(1));
    self.pick(size_t(std::llround(f*(_rank->size()-1))));
}
-(void)mouseDown:(NSEvent*)e {[self pickAt:[self convertPoint:e.locationInWindow fromView:nil].x];}
-(void)mouseDragged:(NSEvent*)e {[self mouseDown:e];}
@end
@interface WorkbenchPanel : NSView
@end
@implementation WorkbenchPanel
-(BOOL)isFlipped {return YES;}
@end
@interface StudioPrimaryButton : NSButton
@property(nonatomic) BOOL stackAction;
@end
@implementation StudioPrimaryButton
-(void)drawRect:(NSRect)dirty {
    const BOOL active=self.enabled;
    const CGFloat gain=self.highlighted?.78:1.;
    NSColor *fill=active?(self.stackAction?[NSColor colorWithSRGBRed:.16*gain green:.42*gain blue:.28*gain alpha:1]:
        [NSColor colorWithSRGBRed:.16*gain green:.31*gain blue:.39*gain alpha:1]):[NSColor colorWithSRGBRed:.13 green:.16 blue:.19 alpha:1];
    NSColor *edge=active?(self.stackAction?[NSColor colorWithSRGBRed:.30 green:.56 blue:.40 alpha:1]:
        [NSColor colorWithSRGBRed:.28 green:.45 blue:.54 alpha:1]):[NSColor colorWithSRGBRed:.21 green:.25 blue:.30 alpha:1];
    auto rect=NSInsetRect(self.bounds,.5,1.5);
    NSBezierPath *path=[NSBezierPath bezierPathWithRoundedRect:rect xRadius:6 yRadius:6];
    [fill setFill];[path fill];[edge setStroke];[path stroke];
    NSDictionary *attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightSemibold],
       NSForegroundColorAttributeName:active?NSColor.whiteColor:NSColor.secondaryLabelColor};
    NSSize n=[self.title sizeWithAttributes:attrs];
    [self.title drawAtPoint:NSMakePoint(NSMidX(rect)-n.width/2,NSMidY(rect)-n.height/2) withAttributes:attrs];
}
@end
static NSColor *slateHeading() {
    return [NSColor colorWithSRGBRed:.55 green:.82 blue:.63 alpha:1];
}
static void styleSlatePanel(NSPanel *panel) {
    panel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    panel.backgroundColor=[NSColor colorWithSRGBRed:.10 green:.12 blue:.15 alpha:1];
    NSView *body=panel.contentView;
    body.wantsLayer=YES;body.layer.backgroundColor=panel.backgroundColor.CGColor;
    const auto top=NSMakePoint(NSMinX(panel.frame),NSMaxY(panel.frame));
    const auto size=body.bounds.size;
    constexpr CGFloat sx=.965,sy=.93;
    body.autoresizesSubviews=NO;
    [panel setContentSize:NSMakeSize(std::ceil(size.width*sx),std::ceil(size.height*sy))];
    for(NSView *v in body.subviews){
        auto r=v.frame;
        v.frame=NSMakeRect(std::round(r.origin.x*sx),std::round(r.origin.y*sy),std::round(r.size.width*sx),std::round(r.size.height*sy));
        if([v isKindOfClass:NSControl.class]){
            NSControl *c=(NSControl*)v;
            if(NSFont *font=c.font)if(font.pointSize>11)
                c.font=[NSFont fontWithDescriptor:font.fontDescriptor size:std::max<CGFloat>(11,font.pointSize-.7)];
        }
    }
    body.autoresizesSubviews=YES;
    [panel setFrameTopLeftPoint:top];
}
#include "Levels.inc"
#include "CurvePanel.inc"
@interface Browser : NSObject <NSApplicationDelegate,NSToolbarDelegate,NSTextFieldDelegate>
-(void)updateRankLabel;
-(void)pickRank:(NSUInteger)i;
-(IBAction)changeExact:(id)sender;
@end
@implementation Browser {
    std::optional<double> _previousTurn,_previousSharp;
    dispatch_block_t _cUndo; NSUInteger _cRev; NSString *_cNote;
    NSDictionary *_dbConfig;
    NSMutableArray *_dbPaths,*_dbPath;
    NSArray *_dbGeo;
    std::weak_ptr<planetary::stack::Result> _dbOwner;
    std::unique_ptr<db11::Photo> _dbEngine;
    NSUInteger _dbCount,_dbPainted;
    NSMutableArray *_dbLive;
    NSURL *_dbLegacyURL;
    int _dbView; BOOL _dbThumbnail;
    NSPanel *_dbPanel;
    NSSegmentedControl *_dbTool,*_dbMode,*_dbCompare;
    NSSlider *_dbSliders[9];
    NSTextField *_dbValues[9],*_dbInfo;
    NSMenuItem *_remember09;
    NSDictionary *_finished09,*_pending09;
    NSArray *_next09;
    NSUInteger _mcpRender;
    std::weak_ptr<const planetary::stack::Result> _dOwner,_legacyOwner;
    NSString *_dID;
    NSDictionary *_dPrev;
    NSUInteger _dRev;
    NSToolbarItem *_mcpButton; NSTimer *_mcpTimer; int _mcpSocket; NSString *_mcpPath;
    NSWindow *_win;
    NSSegmentedControl *_stage;
    NSScrollView *_stageScroll;
    NSArray<NSView*> *_panels;
    BlinkView *_image;
    NSSlider *_slider;
    NSTextField *_info, *_number, *_total;
    NSButton *_back, *_next;
    std::shared_ptr<FrameReader> _reader;
    NSUInteger _openRequest;
    NSFileHandle *_input09,*_output09;NSMenuItem *_inMenu09,*_outMenu09;BOOL _mcpLoading; NSString *_mcpIO;

    std::weak_ptr<const planetary::stack::Result> _serOutput;
    std::shared_ptr<std::atomic_bool> _serJob;
    size_t _serSelected;
    NSString *_serReceipt;
    BOOL _stillMode;
    bool _surfaceMode;
    NSSegmentedControl *_targetMode;
    NSPopUpButton *_bayerPopup;
    std::vector<uint8_t> _raw;
    NSInteger _index;
    NSURL *_url;
    NSTextField *_qualityInfo,*_badInfo,*_rgbVal[4],*_rgbNote;
    NSPanel *_rgbPanel;NSButton *_rgbButton;NSSlider *_rgbSl[4];NSString *_rgbReason;
    std::shared_ptr<damage::Report> _damage;
    rgb08::Shift _rgbOffset;
    std::shared_ptr<rgb08::Image> _rgbAligned;
    QualityCurve *_curve;
    std::shared_ptr<Rank> _rank;
    std::vector<int> _rankByIndex;
    std::shared_ptr<std::atomic_bool> _cancel;
    bool _busy;
    CFTimeInterval _began;
    NSSlider *_keep;
    NSTextField *_keptLabel, *_exact;
    bool _useExact;
    NSUInteger _desiredCount;
    NSUInteger _kept;
    NSString *_qualitySummary;
    NSButton *_autoButton;
    NSTextField *_autoInfo;
    std::shared_ptr<std::atomic_bool> _autoStop;
    NSButton *_stackButton,*_toggleStack,*_saveStack,*_saveFinished,*_cropButton,*_clearCrop,*_applyCrop,*_flipH,*_flipV;
    planetary::stack::Crop _crop;
    planetary::finish::DetailMask _detailMask;
    NSButton *_maskButton,*_applyMask,*_clearMask;
    NSSlider *_maskFeather,*_maskAngle;
    NSTextField *_maskFeatherValue,*_maskAngleValue;
    BOOL _editingMask;
    NSSegmentedControl *_stackMode; NSInteger _manualScale,_manualAlignment; BOOL _forcedScale;
    NSPopUpButton *_scalePopup,*_alignment;
    NSSlider *_pixfrac;NSTextField *_pixfracValue,*_pixfracLabel;
    planetary::quality::Frame _nativeStackReference;
    std::shared_ptr<planetary::stack::Result> _pixfracBaseline;
    NSTextField *_stackInfo, *_viewLabel;
    NSButton *_zoomMinus,*_zoomPlus,*_zoomFit;
    NSTextField *_zoomValue;
    std::shared_ptr<std::atomic_bool> _stackStop;
    std::shared_ptr<planetary::stack::Result> _stackResult,_globalResult,_localResult;
    BOOL _showingStack;
    NSSavePanel *_exportPanel;
    CFTimeInterval _stackStart;
    NSSlider *_contrast,*_fine,*_medium,*_limb,*_fineNoise,*_temp,*_tint,*_sat,*_vib,*_black;
    NSTextField *_tempValue,*_tintValue,*_satValue,*_vibValue,*_blackValue;
    NSTextField *_contrastValue,*_fineValue,*_mediumValue,*_limbValue,*_fineNoiseValue;
    NSButton *_bandsButton,*_denoiseButton;
    NSPanel *_denoisePanel;
    BOOL _settingPreset;
    NSMutableArray<NSDictionary*> *_undoStates,*_redoStates; BOOL _historyMute,_historyGesture;
    NSURL *_projectURL; NSString *_projectSource; NSDictionary *_projectVideoState;
    std::shared_ptr<planetary::stack::Result> _projectTestRaw;
    NSPanel *_presetPanel;
    NSButton *_presetSave,*_presetUpdate,*_presetDelete,*_resetAll;
    NSPopUpButton *_presetPicker;
    NSImageView *_presetPreview;
    NSTextField *_presetHint,*_presetStrengthValue;
    NSSlider *_presetStrength;
    NSSegmentedControl *_presetScope;
    NSScrollView *_presetScroll;
    NSView *_presetGrid;
    NSMutableArray<NSButton*> *_presetCards;
    NSMutableArray<NSDictionary*> *_presetRows;
    NSURL *_presetTestURL;
    NSSegmentedControl *_denoiseMode,*_aiModel;
    NSSlider *__strong _denoiseAmount[2];
    NSTextField *__strong _denoiseReadout[2];
    NSPanel *_bandsPanel;
    bool _gaussianBands; std::array<float,3> _gaussianSharp; NSStepper *__strong _sharpStep[3]; NSTextField *__strong _sharpField[3]; NSSegmentedControl *_bandsAlgorithm; NSTextField *_coarseTitle;
    NSSlider *__strong _bandRadius[3], *__strong _bandCenter[3];
    NSTextField *__strong _bandRadiusText[3], *__strong _bandCenterText[3];
    NSSlider *_mediumNoise,*_coarseNoise,*_claheAmount,*_claheScale,*_claheLimit;
    NSTextField *_claheAmountText,*_claheScaleText,*_claheLimitText;
    NSSlider *_claheBalance;NSTextField *_claheBalanceText;
    NSTextField *_mediumNoiseText,*_coarseNoiseText;
    NSButton *_beforeAfter,*_mixerButton,*_selectiveButton,*_curvesButton,*_finalSharpButton;
    NSPanel *_finalSharpPanel,*_lastPanel;
    FinishGraph *_lastGraph;
    NSSlider *_lastSlider[10];
    NSTextField *_lastValue[10],*_lastNote;
    NSButton *_whiteButton;
    last::Params _last;
    last::Hist _lastBins;
    std::optional<last::Image> _lastBase;
    BOOL _lastOnly;
    double _turnDegrees;
    NSPanel *_turnPanel;
    NSButton *_turnButton;
    NSSlider *_turnSlider;
    NSTextField *_turnField;
    NSSlider *_finalAmount,*_finalMasking,*_ortonAmount,*_ortonRadius;
    NSTextField *_finalAmountValue,*_finalMaskingValue,*_ortonAmountValue,*_ortonRadiusValue;
    NSPanel *_curvesPanel;
    ToneCurveView *_curvesGraph;
    NSSegmentedControl *_curvesMode;
    std::array<planetary::finish::ToneCurve,6> _curves;
    NSTextField *_curveHelp;
    int _curveIndex;
    NSPanel *_mixerPanel;
    NSMutableArray<NSSlider*> *_mixerControls;
    NSMutableArray<NSTextField*> *_mixerReadouts;
    planetary::finish::ColorMixer _mixer;
    std::vector<planetary::finish::SelectiveColor> _selections;
    size_t _selectedColor;
    NSPopUpButton *_selectionPicker;
    NSButton *_selectionEnabled,*_selectionRemove;
    NSSegmentedControl *_colorBrushMode,*_colorSelectionType;
    NSSlider *_colorBrushSize,*_colorBrushSoftness,*_colorBrushOpacity;
    NSTextField *_colorBrushSizeValue,*_colorBrushSoftnessValue,*_colorBrushOpacityValue;
    std::unique_ptr<planetary::finish::ColorBrush::Gesture> _liveBrushGesture;
    double _brushOpacityScrollRemainder,_brushAdjustSizeRemainder,_brushAdjustSoftnessRemainder;
    NSButton *_clearColorBrush;
    NSPanel *_selectivePanel;
    NSButton *_pickColorButton,*_colorLumaOnly,*_showColorMask,*_invertColorMask;
    NSTextField *_selectiveSwatch,*_selectiveHint;
    NSSlider *__strong _selectiveSliders[9];
    NSTextField *__strong _selectiveReadouts[9];
    BOOL _selectiveMask;
    std::optional<planetary::stack::Result> _samplePixels;
    planetary::finish::Contrast _contrastMap;
    planetary::finish::Wavelet _waveletMap,_gaussMap;
    NSButton *_waveChoice;
    bool _gaussian;
    std::shared_ptr<planetary::stack::Result> _contrastBasis;
    std::shared_ptr<planetary::stack::Result> _croppedBasis;
    planetary::stack::CropRegion _pipelineRegion,_cloudRegion;
    planetary::quality::Frame _stackReference;
    bool _familyTransfer;
    NSData *_familyTestMasks;
    std::vector<uint16_t> _familyTestRGB;
    NSData *_familyLimbMap; FamilySlider *_familyLimb; NSTextField *_familyLimbLabel; NSData *_cloudBase,*_cloudData;
    int _cloudWidth;
    NSPanel *_cloudPanel;
    NSButton *_cloudOn; std::vector<float> _cloudBlur; FamilySlider *_soft; NSTextField *_softLabel; FamilySlider *_cloudAmount; NSTextField *_cloudPercent;
    NSImageView *_cloudThumb; NSView *_cloudRows;
    NSTextField *_cloudValue[14];
    NSTextField *_cloudNote;
    double _cloudHue[7],_cloudSat[7];
    bool _after;
    NSSegmentedControl *_deconvMethod,*_aiSubject;
    NSSlider *_aiDeconv;
    double _otherAIAmount; NSInteger _displayedSubject;
    NSPopUpButton *_referencePopup;
    NSSlider *_referenceAmount;
    NSTextField *_referenceValue;
    NSInteger _referenceIndex;
    std::shared_ptr<const planetary::colorref::Look> _referenceLook,_customLook;
    NSTextField *_aiDeconvValue;
    NSView *_wienerLabel,*_wienerMixLabel,*_aiDeconvLabel;
    NSSlider *_radius,*_deconvMix;
    NSTextField *_radiusValue,*_deconvMixValue;
    std::unique_ptr<planetary::finish::Wiener> _wiener;
    std::vector<float> _wGain;
    NSInteger _lastRadius;
    std::unique_ptr<planetary::finish::Pipeline> _pipeline;
}
-(NSArray<NSToolbarItemIdentifier>*)toolbarAllowedItemIdentifiers:(NSToolbar*)toolbar {return @[@"fit",@"minus",@"actual",@"two",@"four",@"mcpAccess"];}
-(NSArray<NSToolbarItemIdentifier>*)toolbarDefaultItemIdentifiers:(NSToolbar*)toolbar {return [self toolbarAllowedItemIdentifiers:toolbar];}
-(NSToolbarItem*)toolbar:(NSToolbar*)toolbar itemForItemIdentifier:(NSToolbarItemIdentifier)ident willBeInsertedIntoToolbar:(BOOL)flag {
    NSToolbarItem *it=[[NSToolbarItem alloc] initWithItemIdentifier:ident];
    if([ident isEqualToString:@"mcpAccess"]){
        it.label=_mcpTimer?@"🟢 MCP ON":@"🔴 MCP OFF";it.paletteLabel=@"MCP";
        it.target=self;it.action=@selector(mcpToggle:);it.visibilityPriority=NSToolbarItemVisibilityPriorityUser;
        it.toolTip=@"Local access · Planetary Studio MCP · off at startup";
        it.autovalidates=NO;it.enabled=YES;if(flag)_mcpButton=it;return it;
    }
    it.label=[ident isEqualToString:@"actual"]?@"100%":([ident isEqualToString:@"four"]?@"4×":([ident isEqualToString:@"two"]?@"2×":@"Fit"));
    if([ident isEqualToString:@"minus"]){it.label=@"−";it.toolTip=@"Zoom out, even below Fit";}
    else if([ident isEqualToString:@"actual"])it.toolTip=@"Actual Pixels: one image pixel per screen pixel";
    else if([ident isEqualToString:@"two"]||[ident isEqualToString:@"four"])it.toolTip=@"Magnify the current image from actual pixels, including drizzle.";
    it.paletteLabel=it.label;it.target=self;it.action=@selector(toolbarZoom:);return it;
}
-(IBAction)toolbarZoom:(NSToolbarItem*)sender {
    NSString *ident=sender.itemIdentifier;
    if([ident isEqualToString:@"minus"]){
        NSRect b=_image.bounds;
        [_image wheelSteps:-1 at:NSMakePoint(NSMidX(b),NSMidY(b))];
    }else
    _image.zoom=[ident isEqualToString:@"actual"]?-1:([ident isEqualToString:@"four"]?4:([ident isEqualToString:@"two"]?2:0));
    [self syncZoom];[_win makeFirstResponder:_image];
}
-(void)syncZoom {
    double z=_image.zoom;BOOL available=_image.image!=nil;
    _zoomValue.stringValue=z<0?@"Zoom: 100%":(z>0?[NSString stringWithFormat:@"Zoom: %.0f%%",z*100]:@"Zoom: Fit");
    _zoomMinus.enabled=available&&z>0;_zoomPlus.enabled=available&&z<8;_zoomFit.enabled=available&&z!=0;
    _win.title=@"Planetary Studio 19.6.1";
}
-(IBAction)changeZoom:(NSButton*)sender {
    double z=_image.zoom;
    if(sender.tag==0)z=0;
    else if(sender.tag>0)z=(z<2?2:std::min(8.,z*2));
    else z=(z<=1?0:z/2);
    _image.zoom=z;[self syncZoom];[_win makeFirstResponder:_image];
}
-(IBAction)switchWavelet:(id)sender {
    if(!_stackResult)return;_gaussian=!_gaussian;[self showStackResult];
}
#include "Cloud.inc"
-(void)refreshColorMixer {
    for(NSSlider *s in _mixerControls){
        const auto i=s.tag;
        s.integerValue=std::lround(_mixer.values[i/3][i%3]*100.f);
        _mixerReadouts[i].stringValue=s.integerValue?[NSString stringWithFormat:@"%+ld",(long)s.integerValue]:@"0";
        s.enabled=_stackResult!=nullptr;
    }
    _mixerButton.title=_mixer.active()?@"Mixer •":@"Mixer";
}
-(IBAction)changeColorMixer:(NSSlider*)sender {
    if(!_stackResult)return;
    const auto i=sender.tag;
    _mixer.values[i/3][i%3]=sender.integerValue/100.f;
    [self refreshColorMixer];[self contrastMove:nil];
}
-(IBAction)resetColorMixer:(id)sender {
    _mixer={};[self refreshColorMixer];[self contrastMove:nil];
}
#include "SelectivePanel.inc"
-(IBAction)openColorMixer:(id)sender {
    if(!_stackResult)return;
    if(!_mixerPanel){
        _mixerPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,590,345)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        _mixerPanel.title=@"Color Mixer";_mixerPanel.releasedWhenClosed=NO;
        _mixerPanel.floatingPanel=YES;_mixerPanel.hidesOnDeactivate=YES;_mixerPanel.becomesKeyOnlyIfNeeded=YES;
        _mixerControls=[NSMutableArray new];_mixerReadouts=[NSMutableArray new];
        NSView *body=_mixerPanel.contentView;
        NSArray<NSString*> *axes=@[@"Hue",@"Saturation",@"Brightness"];
        NSArray<NSString*> *bands=@[@"Red",@"Orange",@"Yellow",@"Green",@"Cyan",@"Blue",@"Magenta"];
        auto label=[&](NSString *s,NSRect f){
            auto v=[NSTextField labelWithString:s];v.frame=f;[body addSubview:v];return v;
        };
        for(int j=0;j<3;++j){auto title=label(axes[j],NSMakeRect(101+j*160,309,146,19));title.font=[NSFont boldSystemFontOfSize:12];title.textColor=slateHeading();}
        constexpr float hue[]={0,.125f,.20833f,.33333f,.5f,.66667f,.83333f};
        for(int i=0;i<7;++i){
            const CGFloat y=275-i*34;
            auto dot=label(@"●",NSMakeRect(16,y,16,19));
            dot.textColor=[NSColor colorWithHue:hue[i] saturation:.79 brightness:.84 alpha:1];
            label(bands[i],NSMakeRect(35,y,65,19));
            for(int j=0;j<3;++j){
                const CGFloat x=101+j*160;
                auto s=makeResettableSlider(0,-100,100,self,@selector(changeColorMixer:));
                s.frame=NSMakeRect(x,y-2,111,22);s.tag=i*3+j;s.continuous=YES;
                s.accessibilityLabel=[NSString stringWithFormat:@"%@ %@",bands[i],axes[j]];
                [body addSubview:s];[_mixerControls addObject:s];
                auto v=label(@"0",NSMakeRect(x+113,y,33,19));
                v.alignment=NSTextAlignmentRight;v.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
                [_mixerReadouts addObject:v];
            }
        }
        auto selective=[NSButton buttonWithTitle:@"Selective Color…" target:self action:@selector(openSelectiveColor:)];
        selective.frame=NSMakeRect(12,10,145,27);[body addSubview:selective];
        auto reset=[NSButton buttonWithTitle:@"Reset Colors" target:self action:@selector(resetColorMixer:)];
        reset.frame=NSMakeRect(460,10,114,27);[body addSubview:reset];
        const NSRect f=_win.frame;
        const NSRect visible=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        const CGFloat left=NSMinX(f)-NSMinX(visible),right=NSMaxX(visible)-NSMaxX(f);
        const CGFloat x=right>=590?NSMaxX(f):left>=590?NSMinX(f)-590:NSMaxX(visible)-596;
        if(!NSIsEmptyRect(visible))[_mixerPanel setFrameTopLeftPoint:NSMakePoint(x,NSMaxY(visible)-40)];
        else [_mixerPanel center];
        styleSlatePanel(_mixerPanel);
    }
    [self refreshColorMixer];[_mixerPanel makeKeyAndOrderFront:nil];
}
-(BOOL)curvesActive {
    return std::any_of(_curves.begin(),_curves.end(),[](const auto& c){return c.active();});
}
-(IBAction)changeCurveMode:(id)sender {
    _curveIndex=(int)std::clamp<NSInteger>(_curvesMode.selectedSegment,0,5);
    [_curvesGraph showCurves:_curves channel:_curveIndex];
    _curveHelp.stringValue=_curveIndex==4?@"Input Chroma → Output Chroma"
        :_curveIndex==5?@"Shadows → Highlights · center = unchanged"
                      :@"Click to add  ·  Drag to adjust  ·  Right-click to remove";
}
-(IBAction)resetCurves:(id)sender {
    _curves=planetary::finish::ToneCurve::defaults();[self changeCurveMode:nil];[self contrastMove:nil];
}
-(IBAction)openCurves:(id)sender {
    if(!_stackResult)return;
    if(!_curvesPanel){
        _curvesPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,440,374)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        _curvesPanel.title=@"Curves";_curvesPanel.releasedWhenClosed=NO;
        _curvesPanel.floatingPanel=YES;_curvesPanel.hidesOnDeactivate=YES;_curvesPanel.becomesKeyOnlyIfNeeded=YES;
        NSView *body=_curvesPanel.contentView;
        _curvesGraph=[[ToneCurveView alloc] initWithFrame:NSMakeRect(16,54,408,266)];
        __weak Browser *weakSelf=self;
        _curvesGraph.edited=^(const planetary::finish::ToneCurve& c){
            Browser *s=weakSelf;
            if(!s||!s->_stackResult)return;
            s->_curves[s->_curveIndex]=c;[s contrastMove:nil];
        };
        _curvesMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Luminance",@"Red",@"Green",@"Blue",@"Chroma",@"Saturation"]
            trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeCurveMode:)];
        _curvesMode.frame=NSMakeRect(16,329,408,24);_curvesMode.selectedSegment=0;
        auto help=[NSTextField labelWithString:@""];_curveHelp=help;
        help.frame=NSMakeRect(16,16,307,18);help.textColor=NSColor.secondaryLabelColor;help.font=[NSFont systemFontOfSize:11];
        auto reset=[NSButton buttonWithTitle:@"Reset All" target:self action:@selector(resetCurves:)];
        reset.frame=NSMakeRect(325,10,99,28);
        for(NSView *v in @[_curvesGraph,_curvesMode,help,reset])[body addSubview:v];
        const NSRect f=_win.frame,visible=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        const CGFloat left=NSMinX(f)-NSMinX(visible),right=NSMaxX(visible)-NSMaxX(f);
        const CGFloat x=right>=440?NSMaxX(f):left>=440?NSMinX(f)-440:std::max(NSMinX(visible),NSMaxX(visible)-446);
        if(!NSIsEmptyRect(visible))[_curvesPanel setFrameTopLeftPoint:NSMakePoint(x,NSMaxY(visible)-40)];
        else [_curvesPanel center];
        styleSlatePanel(_curvesPanel);
    }
    [self changeCurveMode:nil];[_curvesPanel makeKeyAndOrderFront:nil];
}
-(IBAction)finalSharpenChanged:(id)sender {
    _finalAmountValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_finalAmount.integerValue];
    _finalMaskingValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_finalMasking.integerValue];
    _ortonAmountValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_ortonAmount.integerValue];
    _ortonRadiusValue.stringValue=[NSString stringWithFormat:@"%ld px",(long)_ortonRadius.integerValue];
    [self contrastMove:nil];
}
#include "Rotate.inc"
#include "LastPanel.inc"
#include "DB.inc"
-(IBAction)openFinalSharpen:(id)sender {
    if(!_stackResult)return;
    if(!_finalSharpPanel){
        _finalSharpPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,290,300)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        _finalSharpPanel.title=@"Final Touch";_finalSharpPanel.releasedWhenClosed=NO;
        _finalSharpPanel.floatingPanel=YES;_finalSharpPanel.hidesOnDeactivate=YES;_finalSharpPanel.becomesKeyOnlyIfNeeded=YES;
        auto body=_finalSharpPanel.contentView;
        auto label=[&](NSString *name,CGFloat x,CGFloat y,CGFloat w){
            auto v=[NSTextField labelWithString:name];v.frame=NSMakeRect(x,y,w,18);[body addSubview:v];return v;
        };
        auto slider=[&](NSString *name,CGFloat y){
            auto v=makeResettableSlider(0,0,100,self,@selector(finalSharpenChanged:));
            v.frame=NSMakeRect(15,y,260,22);v.accessibilityLabel=name;v.continuous=YES;[body addSubview:v];return v;
        };
        auto section=[&](NSString *name,CGFloat y){auto l=label(name,16,y,258);l.font=[NSFont boldSystemFontOfSize:12];l.textColor=[NSColor colorWithRed:.35 green:.78 blue:.46 alpha:1];};
        section(@"FINAL SHARPEN",272);
        label(@"Amount",16,245,150);_finalAmountValue=label(@"0%",235,245,38);_finalAmount=slider(@"Amount",220);
        label(@"Masking",16,197,150);_finalMaskingValue=label(@"0%",235,197,38);_finalMasking=slider(@"Masking",172);
        section(@"ORTON EFFECT",142);
        label(@"Intensity",16,115,150);_ortonAmountValue=label(@"0%",235,115,38);_ortonAmount=slider(@"Orton Intensity",90);
        label(@"Radius",16,65,150);_ortonRadiusValue=label(@"6 px",225,65,48);
        _ortonRadius=makeResettableSlider(6,1,24,self,@selector(finalSharpenChanged:));_ortonRadius.frame=NSMakeRect(15,40,260,22);_ortonRadius.accessibilityLabel=@"Orton Radius";_ortonRadius.continuous=YES;[body addSubview:_ortonRadius];
        _ortonAmountValue.alignment=_ortonRadiusValue.alignment=NSTextAlignmentRight;
        _finalAmountValue.alignment=_finalMaskingValue.alignment=NSTextAlignmentRight;
        _finalMasking.toolTip=@"Higher values give more weight to visible edges and protect smoother areas.";
        auto lastButton=[NSButton buttonWithTitle:@"Levels, Tone & Color…" target:self action:@selector(openLast:)];
        lastButton.frame=NSMakeRect(5,6,151,28);lastButton.title=@"Levels & Color…";[body addSubview:lastButton];
        auto db=[NSButton buttonWithTitle:@"Dodge & Burn…" target:self action:@selector(openDB:)];
        db.frame=NSMakeRect(155,6,131,28);[body addSubview:db];
        _ortonAmount.toolTip=@"Soft luminous finish. Intensity 0 bypasses it.";
        auto visible=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        if(!NSIsEmptyRect(visible))[_finalSharpPanel setFrameTopLeftPoint:NSMakePoint(std::max(NSMinX(visible),NSMaxX(visible)-302),NSMaxY(visible)-45)];
        else [_finalSharpPanel center];
        styleSlatePanel(_finalSharpPanel);
    }
    if(!_settingPreset)[_finalSharpPanel makeKeyAndOrderFront:nil];
}
#include "DenoisePanel.inc"
#include "DetailBands.inc"
#include "Presets.inc"
#include "History.inc"
#include "Project.inc"
#include "ColorReferencePanel.inc"
-(IBAction)changeAISubject:(id)sender {
    if(_displayedSubject!=_aiSubject.selectedSegment){
        double last=_aiDeconv.doubleValue;
        _aiDeconv.doubleValue=_otherAIAmount;
        _otherAIAmount=last;
        _displayedSubject=_aiSubject.selectedSegment;
    }
    [self contrastMove:sender];
}
-(IBAction)contrastMove:(id)sender {
    _after=true;[self showStackResult];
}
-(IBAction)toggleContrast:(id)sender {
    if(!_stackResult)return;[self cancelColorPreview];_after=!_after;[self showStackResult];
}
-(void)resetStack {
    _image.dbPoint=nil;[_dbPanel orderOut:nil];[self dbClear];_dbLegacyURL=nil;
    _cUndo=nil;_cNote=nil;_mcpLoading=NO;_mcpIO=nil;_serJob.reset();_serReceipt=nil;_previousSharp.reset();_previousTurn.reset();
    [self stopWhite];_last=last::neutral;_lastBase.reset();_lastBins={};[_lastPanel orderOut:nil];
    _stackMode.selectedSegment=0;_forcedScale=NO;
    if(_cloudBase)[self cloudClear];
    if(_stackStop)*_stackStop=true;
    _detailMask={};_editingMask=NO;_image.ellipseMode=NO;
    _maskButton.title=@"Mask…";_maskButton.enabled=_applyMask.enabled=_clearMask.enabled=_maskAngle.enabled=_maskFeather.enabled=NO;
    _turnDegrees=0;[self syncTurn];[_turnPanel orderOut:nil];_turnButton.enabled=NO;_crop={};_flipH.state=_flipV.state=NSControlStateValueOff;_flipH.enabled=_flipV.enabled=NO;_image.cropMode=NO;_cropButton.title=@"Crop…";_cropButton.enabled=_clearCrop.enabled=NO;_applyCrop.hidden=YES;
    [self clearProcessingHistory];
    _stackStop.reset();[_scalePopup selectItemAtIndex:0];_scalePopup.enabled=YES;_stackResult.reset();[self forgetRGB08];_globalResult.reset();_localResult.reset();_showingStack=NO;
    [_alignment selectItemAtIndex:0];_pixfrac.integerValue=78;[self alignmentChanged:nil];
    _pipeline.reset();_contrastBasis.reset();_croppedBasis.reset();_pipelineRegion={};_wiener.reset();_radius.enabled=_deconvMix.enabled=NO;_contrastMap={};_waveletMap={};_gaussMap={};_waveChoice.enabled=NO;_temp.enabled=NO;_tint.enabled=NO;_sat.enabled=NO;_vib.enabled=_black.enabled=NO;_contrast.enabled=NO;_fine.enabled=NO;_fineNoise.enabled=NO;_limb.enabled=_medium.enabled=NO;_beforeAfter.enabled=NO;
    _referenceAmount.enabled=NO;
    _bandsButton.enabled=NO;[_bandsPanel orderOut:nil];
    _denoiseButton.enabled=NO;_denoiseButton.title=@"Denoise Lab…";[_denoisePanel orderOut:nil];
    _aiSubject.selectedSegment=(!_stillMode&&_surfaceMode)?1:0;_aiSubject.hidden=YES;_displayedSubject=_aiSubject.selectedSegment;_otherAIAmount=0;
    _deconvMethod.selectedSegment=0;_deconvMethod.enabled=NO;_aiDeconv.integerValue=0;_aiDeconv.enabled=NO;
    _aiModel.selectedSegment=0;_denoiseMode.selectedSegment=0;
    for(int k=0;k<2;++k)_denoiseAmount[k].integerValue=0;
    [self syncDenoisePanel];
    _selections.assign(1,{});_selectedColor=0;
    [self cancelColorPreview];[self loadSelectionControls];[_selectivePanel orderOut:nil];
    _mixerButton.enabled=_selectiveButton.enabled=_curvesButton.enabled=_finalSharpButton.enabled=NO;[_finalSharpPanel orderOut:nil];[_mixerPanel orderOut:nil];[_curvesPanel orderOut:nil];[self refreshColorMixer];
    _stackButton.title=@"Calculate Stack";_stackButton.enabled=NO;
    _toggleStack.enabled=NO;_saveStack.enabled=NO;_saveFinished.enabled=NO;_resetAll.enabled=NO;
    _stackInfo.stringValue=@"Raw stack: global alignment, no finishing.";
}
-(planetary::finish::Settings)finishSettings {
    planetary::finish::Settings settings{int(_radius.integerValue),_contrast.integerValue/100.f,_fine.integerValue/100.f,_medium.integerValue/100.f,
        _temp.integerValue/100.f,_tint.integerValue/100.f,_sat.integerValue/100.f,_vib.integerValue/100.f,_limb.integerValue/100.f,_fineNoise.integerValue/100.f,_detailMask,_maskFeather.integerValue/100.f,float(_black.doubleValue/100.),int(_deconvMix.integerValue),_mixer,_curves,_finalAmount.integerValue/100.f,_finalMasking.integerValue/100.f};
    for(int k=0;k<3;++k){
        settings.bandRadius[k]=_bandRadius[k].integerValue/100.f;
        settings.bandCenter[k]=_bandCenter[k].integerValue/100.f;
    }
    settings.mediumNoise=_mediumNoise.integerValue/100.f;settings.coarseNoise=_coarseNoise.integerValue/100.f;
    settings.colorReference=_referenceLook;settings.colorReferencePercent=int(_referenceAmount.integerValue);
    settings.selections=_selections;settings.selectedColor=_selectedColor;
    if(_deconvMethod.selectedSegment==1){
        settings.radiusTenths=0;
        settings.lunarDeblur=_aiSubject.selectedSegment==1;
        settings.aiDeconvolution=settings.lunarDeblur?int(std::lround(dose::lunar(_aiDeconv.doubleValue))):int(_aiDeconv.integerValue);
    }
    if(_denoiseMode&&_denoiseMode.selectedSegment>0){
        const auto mode=_denoiseMode.selectedSegment;
        settings.denoiseMode=mode==1?planetary::finish::DenoiseMode::Classical:planetary::finish::DenoiseMode::Neural;
        settings.syntheticModel=mode==2&&_aiModel.selectedSegment==1;settings.denoiseAmount=int(_denoiseAmount[mode-1].integerValue);
    }
    settings.claheBalance=_claheBalance?float((_claheBalance.doubleValue+100.)/200.):.5f;
    settings.claheAmount=_claheAmount.doubleValue/100.f;settings.claheScale=_claheScale?_claheScale.doubleValue:12.5;settings.claheLimit=_claheLimit?_claheLimit.doubleValue:2;
    settings.ortonAmount=_ortonAmount.integerValue/100.f;settings.ortonRadius=_ortonRadius?_ortonRadius.integerValue:6;
    settings.gaussianBands=_gaussianBands;settings.gaussianSharp=_gaussianSharp;
    return settings;
}
-(NSData*)finishedExport:(const planetary::stack::Result&)r reference:(planetary::quality::Frame)ref settings:(planetary::finish::Settings)set format:(NSInteger)format crop:(planetary::stack::Crop)crop {
    return [self finishedExport:r reference:ref settings:set format:format crop:crop flipH:NO flipV:NO];
}
-(NSData*)finishedExport:(const planetary::stack::Result&)r reference:(planetary::quality::Frame)ref settings:(planetary::finish::Settings)set format:(NSInteger)format crop:(planetary::stack::Crop)crop flipH:(BOOL)horizontal flipV:(BOOL)vertical {
    using namespace planetary;
    auto finishLast=[&](last::Image a){last::apply(a,_last);a=turn::apply(stack::oriented(std::move(a),{},horizontal,vertical),_turnDegrees);
        if(_stackResult.get()==&r&&_dbPaths.count&&!_dbThumbnail){
            if([self dbSuspended]||horizontal!=bool(_flipH.state)||vertical!=bool(_flipV.state)||stack::cropRegion(r,crop)!=stack::cropRegion(r,_crop))
                throw std::runtime_error("Dodge & Burn paused. Restore geometry or clear strokes before export.");
            [self dbApply:a view:1];
        }
        return a;};
    const auto region=stack::cropRegion(r,crop);
    if(_pipeline&&_contrastBasis.get()==&r&&_pipelineRegion==region)
        return [self exportData:finishLast([self cloudRender:_pipeline->render(set) preview:NO]) format:format];
    const auto& src=(_rgbAligned&&_stackResult.get()==&r)?*_rgbAligned:r;
    if(region.w()==r.w&&region.h()==r.h){
        finish::Pipeline pipeline(src,ref);
        return [self exportData:finishLast([self cloudRender:pipeline.render(set) preview:NO]) format:format];
    }
    auto work=stack::cropped(src,crop);
    finish::Pipeline pipeline(work,ref,region.x0,region.y0,r.w,r.h);
    return [self exportData:finishLast([self cloudRender:pipeline.render(set) preview:NO]) format:format];
}
-(NSRect)maskSourceArea {
    if(!_stackResult)return NSZeroRect;
    int w=_stackResult->w,h=_stackResult->h;
    if(!_crop.active)return NSMakeRect(0,0,w,h);
    int l=std::clamp(int(std::lround(_crop.l*w)),0,w-1),t=std::clamp(int(std::lround(_crop.t*h)),0,h-1);
    int r=std::clamp(int(std::lround(_crop.r*w)),l+1,w),b=std::clamp(int(std::lround(_crop.b*h)),t+1,h);
    return NSMakeRect(l,t,r-l,b-t);
}
-(double)maskAngleSign {
    return (_flipH.state==NSControlStateValueOn)!=(_flipV.state==NSControlStateValueOn)?-1.:1.;
}
-(IBAction)maskRotate:(id)sender {
    _image.ellipseRotation=_maskAngle.doubleValue*std::acos(-1.)/180.;
    _maskAngleValue.stringValue=[NSString stringWithFormat:@"%ld°",long(_maskAngle.integerValue)];
    [_image setNeedsDisplay:YES];
}
-(void)closeMaskEditor {
    _editingMask=NO;_image.cropMode=NO;_image.ellipseMode=NO;
}
-(IBAction)toggleMask:(id)sender {
    if(!_showingStack||!_stackResult||(_image.cropMode&&!_editingMask))return;
    if(_editingMask){[self closeMaskEditor];[self showStackResult];return;}
    [self stopWhite];_editingMask=YES;_image.cropMode=YES;_image.ellipseMode=YES;
    _maskAngle.doubleValue=_detailMask.active()?_detailMask.angle*[self maskAngleSign]*180./std::acos(-1.):0.;
    [self maskRotate:nil];
    if(_detailMask.active()){
        auto a=[self maskSourceArea];
        planetary::stack::Crop c{(_detailMask.x-_detailMask.rx-a.origin.x)/a.size.width,
            (_detailMask.y-_detailMask.ry-a.origin.y)/a.size.height,(_detailMask.x+_detailMask.rx-a.origin.x)/a.size.width,
            (_detailMask.y+_detailMask.ry-a.origin.y)/a.size.height,true};
        if(c.l>=0&&c.t>=0&&c.r<=1&&c.b<=1)
            [_image setCropSelection:planetary::stack::sourceCrop(c,_flipH.state==NSControlStateValueOn,_flipV.state==NSControlStateValueOn)];
    }
    [self showStackResult];
}
-(IBAction)applyMask:(id)sender {
    auto c=[_image cropSelection];
    if(!_editingMask||!c.active||!_stackResult)return;
    c=planetary::stack::sourceCrop(c,_flipH.state==NSControlStateValueOn,_flipV.state==NSControlStateValueOn);
    auto a=[self maskSourceArea];
    _detailMask={a.origin.x+(c.l+c.r)*a.size.width/2,a.origin.y+(c.t+c.b)*a.size.height/2,
        (c.r-c.l)*a.size.width/2,(c.b-c.t)*a.size.height/2,_image.ellipseRotation*[self maskAngleSign]};
    [self closeMaskEditor];_after=YES;[self showStackResult];
}
-(IBAction)clearMask:(id)sender {
    _detailMask={};if(_editingMask)[self closeMaskEditor];
    if(_showingStack){_after=YES;[self showStackResult];}
}
-(IBAction)toggleCrop:(id)sender {
    if(!_showingStack||!_stackResult||_editingMask)return;
    [self stopWhite];[self cancelColorPreview];_image.cropMode=!_image.cropMode;_image.zoom=0;
    if(_image.cropMode)[_image setCropSelection:planetary::stack::sourceCrop(_crop,_flipH.state==NSControlStateValueOn,_flipV.state==NSControlStateValueOn)];
    [self showStackResult];[self syncZoom];
}
-(IBAction)applyCrop:(id)sender {
    auto c=[_image cropSelection];if(c.active)[self acceptCrop:c];
}
-(void)acceptCrop:(planetary::stack::Crop)c {
    if(!_showingStack||!_image.cropMode)return;
    _crop=planetary::stack::sourceCrop(c,_flipH.state==NSControlStateValueOn,_flipV.state==NSControlStateValueOn);_image.cropMode=NO;_image.zoom=0;
    [self showStackResult];[self syncZoom];
}
-(IBAction)clearCrop:(id)sender {
    _crop={};_image.cropMode=NO;_image.zoom=0;
    if(_showingStack)[self showStackResult];[self syncZoom];
}
-(IBAction)changeOrientation:(id)sender {
    if(_showingStack&&!_image.cropMode)[self showStackResult];
}
-(void)showStackResult {
    if(_dbPaths.count&&_dbOwner.lock()!=_stackResult){[self dbClear];[self clearProcessingHistory];_stackInfo.stringValue=@"New stack · Dodge & Burn strokes cleared";}
    if(!_familyTransfer&&_contrastBasis!=_stackResult&&_cloudBase)[self cloudClear];
    if(!_stackResult)return;
    using planetary::finish::ColorView;
    if(_image.cropMode&&(_image.pickColor||_selectiveMask||_image.brushColor))[self cancelColorPreview];
    const auto colorView=_after&&_image.pickColor?ColorView::Sample:
        _after&&_selectiveMask&&_selections[_selectedColor].ready()?ColorView::MaskOverlay:ColorView::Normal;
    const auto& full=_rgbAligned?*_rgbAligned:*_stackResult;
    const auto workCrop=(_image.cropMode&&!_editingMask)?planetary::stack::Crop{}:_crop;
    const auto region=planetary::stack::cropRegion(full,workCrop);
    if(!_familyTransfer&&_cloudBase&&!_image.cropMode&&_cloudRegion!=region)[self cloudClear];
    if(!_pipeline||_contrastBasis!=_stackResult||_pipelineRegion!=region){
        _lastBase.reset();
        // Rebuild only when the source or accepted crop changes; slider updates reuse the ROI.
        _pipeline.reset();
        _croppedBasis.reset();
        if(region.w()!=full.w||region.h()!=full.h)
            _croppedBasis=std::make_shared<planetary::stack::Result>(planetary::stack::cropped(full,workCrop));
        _contrastBasis=_stackResult;_pipelineRegion=region;
        const auto& work=_croppedBasis?*_croppedBasis:full;
        _pipeline=std::make_unique<planetary::finish::Pipeline>(work,_stackReference,region.x0,region.y0,full.w,full.h);
    }
    const auto& r=_croppedBasis?*_croppedBasis:full;
    CGImageRef preview=nullptr;int pw=r.w,ph=r.h;
    const BOOL useAI=_deconvMethod.selectedSegment==1;
    const NSInteger radius=_after&&!useAI&&_deconvMix.integerValue>0?_radius.integerValue:0;
    const BOOL showAI=_after&&useAI&&[self finishSettings].aiDeconvolution>0&&planetary::finish::allowDeblur(r,_stackReference);
    _deconvMethod.enabled=YES;
    [_deconvMethod setEnabled:planetary::finish::allowDeblur(r,_stackReference) forSegment:1];
    _aiSubject.hidden=_aiDeconv.hidden=_aiDeconvLabel.hidden=_aiDeconvValue.hidden=!useAI;
    _wienerLabel.hidden=_wienerMixLabel.hidden=_radius.hidden=_radiusValue.hidden=_deconvMix.hidden=_deconvMixValue.hidden=useAI;
    _aiSubject.enabled=_aiDeconv.enabled=planetary::finish::allowDeblur(r,_stackReference);
    _deconvMethod.toolTip=_aiDeconv.enabled?@"Switch methods without changing wavelets or denoise.":@"AI requires an identified disk and a stack no larger than 8 megapixels.";
    _aiDeconv.toolTip=_aiSubject.selectedSegment==1?@"Lunar Surface remembers its own amount. Start at 10–30%. 40% matches about 9.8% on the previous scale.":@"Planet remembers its own amount. Linear scale, 0–100%.";
    _aiDeconvValue.stringValue=[NSString stringWithFormat:@"%.1f%%",_aiDeconv.doubleValue/32.0];
    const float amount=_after?_contrast.integerValue/100.f:0,fine=_after?_fine.integerValue/100.f:0,medium=_after?_medium.integerValue/100.f:0;
    const float temp=_after?_temp.integerValue/100.f:0,tint=_after?_tint.integerValue/100.f:0,sat=_after?_sat.integerValue/100.f:0,vib=_after?_vib.integerValue/100.f:0;
    auto set=_after?[self finishSettings]:planetary::finish::Settings{};
    try {
        const bool normal=!_familyTransfer&&_after&&colorView==ColorView::Normal&&!_image.cropMode;
        const bool reuse=normal&&_lastOnly&&_lastBase&&_lastBase->w==r.w&&_lastBase->h==r.h;
        if(!reuse){_lastBase.reset();++last::passes;}
        auto after=(!_after&&_rgbAligned)?planetary::stack::cropped(*_stackResult,workCrop):(reuse?*_lastBase:_pipeline->render(set,colorView));
        if(normal){
            if(!reuse){
                if(_cloudBase)after=[self cloudRender:std::move(after) preview:YES];
                if(_lastPanel||_turnPanel||_dbPanel)_lastBase=after;
            }
            last::apply(after,_last);
            if(_lastPanel){_lastBins=last::histogram(after);[self syncLast];}
        }
        if(_flipH.state==NSControlStateValueOn||_flipV.state==NSControlStateValueOn)
            after=planetary::stack::oriented(std::move(after),{},
                _flipH.state==NSControlStateValueOn,_flipV.state==NSControlStateValueOn);
        if(colorView==ColorView::Sample)_samplePixels=after;else _samplePixels.reset();
        after=turn::apply(std::move(after),_turnDegrees);
        if(normal && (_dbPaths.count||_dbPath||_dbView==2))[self dbApply:after view:_dbView];
        pw=after.w;ph=after.h;
        NSMutableData *bytes=[NSMutableData dataWithLength:size_t(pw)*ph*8];
        if(!bytes)throw std::runtime_error("Cannot allocate the 16-bit preview.");
        auto* dst=static_cast<uint16_t*>(bytes.mutableBytes);
        for(size_t k=0;k<after.pixels.size()/3;k++){
            dst[4*k]=after.pixels[3*k];dst[4*k+1]=after.pixels[3*k+1];
            dst[4*k+2]=after.pixels[3*k+2];dst[4*k+3]=65535;
        }
        auto provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)bytes);
        auto space=CGColorSpaceCreateDeviceRGB();
        if(provider&&space)preview=CGImageCreate(pw,ph,16,64,size_t(pw)*8,space,
            kCGBitmapByteOrder16Little|kCGImageAlphaNoneSkipLast,provider,nullptr,true,kCGRenderingIntentDefault);
        if(provider)CGDataProviderRelease(provider);
        if(space)CGColorSpaceRelease(space);
        if(!preview)throw std::runtime_error("macOS could not create the 16-bit preview.");
        _image.turnSource=NSMakeSize(r.w,r.h);_image.turnRadians=_turnDegrees*M_PI/180;
    } catch (const std::exception& e) {
        _stackInfo.stringValue=[NSString stringWithFormat:@"Finishing failed: %s",e.what()];
        return;
    }
    NSImage *img=[[NSImage alloc] initWithCGImage:preview size:NSMakeSize(pw/r.scale,ph/r.scale)];
    [_image setImage:img sourcePixels:preview];++_mcpRender;CGImageRelease(preview);_showingStack=YES;_toggleStack.title=@"Show Frame";
    _viewLabel.stringValue=((_after&&_last!=last::neutral)||amount>0||fine>0||medium>0||temp!=0||tint!=0||sat!=0||vib!=0||radius>0||showAI||(_after&&((set.colorReference&&set.colorReferencePercent>0)||set.fineNoise>0||set.mediumNoise>0||set.blackPoint>0||set.denoiseAmount>0||set.mixer.active()||set.selectiveActive()||set.finishAmount>0||set.claheActive()||set.ortonAmount>0||[self curvesActive])))?[NSString stringWithFormat:@"AFTER · %@ · %@ stack · %zu frames",showAI?@"AI → Finish":radius>0?@"Wiener → Finish":@"Finish",r.local?@"local":@"global",r.count]:[NSString stringWithFormat:@"BEFORE · %@ stack · %zu frames",r.local?@"local":@"global",r.count];
    _contrastValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_contrast.integerValue)];
    _waveChoice.enabled=YES;_waveChoice.title=_gaussian?@"Show Spline":@"Show Gaussian";
    _fineValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_fine.integerValue)];
    _fineNoiseValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_fineNoise.integerValue)];_fineNoise.enabled=YES;
    _limbValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_limb.integerValue)];
    _mediumValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_medium.integerValue)];
    _tempValue.stringValue=[NSString stringWithFormat:@"%+ld",long(_temp.integerValue)];_tintValue.stringValue=[NSString stringWithFormat:@"%+ld",long(_tint.integerValue)];
    _satValue.stringValue=[NSString stringWithFormat:@"%+ld",long(_sat.integerValue)];
    _vibValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_vib.integerValue)];
    _blackValue.stringValue=_black.doubleValue>0?[NSString stringWithFormat:@"%.2f%%",_black.doubleValue]:@"Off";
    _temp.enabled=YES;_tint.enabled=YES;_sat.enabled=YES;_vib.enabled=_black.enabled=YES;
    _contrast.enabled=YES;_fine.enabled=YES;_limb.enabled=_medium.enabled=YES;
    const BOOL wienerOK=r.w>=2&&r.h>=2&&r.w<=2048&&r.h<=2048;
    _radius.enabled=wienerOK;_deconvMix.enabled=wienerOK&&_radius.integerValue>0;
    _radius.toolTip=wienerOK?@"Blur radius in pixels. Zero turns deconvolution off; maximum 14.0 px.":@"Wiener is limited to 2048 pixels per side. Other processing can still be used.";
    [_deconvMethod setEnabled:wienerOK forSegment:0];
    _deconvMixValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_deconvMix.integerValue];
    _radiusValue.stringValue=_radius.integerValue?[[NSString stringWithFormat:@"%.1f px",_radius.integerValue/10.] stringByReplacingOccurrencesOfString:@"," withString:@"."]:@"Off";
    _denoiseButton.enabled=planetary::finish::allowDenoise(r);
    _denoiseButton.toolTip=_denoiseButton.enabled?@"Compare the classical and AI filters before sharpening.":@"Denoise Lab requires a valid RGB image at least 6 pixels per side.";
    _denoiseButton.title=[self finishSettings].denoiseAmount>0?@"Denoise Lab •":@"Denoise Lab…";
    _referenceAmount.enabled=bool(_referenceLook);
    _referenceValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_referenceAmount.integerValue)];
    _bandsButton.enabled=YES;
    _bandsButton.title=(_fine.integerValue||_medium.integerValue||_contrast.integerValue||_fineNoise.integerValue||_mediumNoise.integerValue||[self finishSettings].claheActive())?@"Detail Bands •":@"Detail Bands…";
    _mixerButton.enabled=_selectiveButton.enabled=_curvesButton.enabled=_finalSharpButton.enabled=YES;
    _finalSharpButton.title=(_finalAmount.integerValue>0||_ortonAmount.integerValue>0)?@"Final Touch •":@"Final Touch…";[self refreshColorMixer];
    _curvesButton.title=[self curvesActive]?@"Curves •":@"Curves";
    [self refreshSelectiveColor];
    [self syncRGB08];_beforeAfter.enabled=_dbPaths.count||bool(_rgbAligned)||(_last!=last::neutral)||(_cloudOn.state)||(_referenceLook&&_referenceAmount.integerValue>0)||(useAI&&[self finishSettings].aiDeconvolution>0)||[self finishSettings].denoiseAmount>0||colorView!=ColorView::Normal||std::any_of(_selections.begin(),_selections.end(),[](const auto& c){return c.active();})||_finalAmount.integerValue>0||[self finishSettings].claheActive()||_ortonAmount.integerValue>0||[self curvesActive]||_mixer.active()||((_deconvMix.integerValue>0?_radius.integerValue:0)+_contrast.integerValue+_fine.integerValue+_medium.integerValue+_fineNoise.integerValue+_mediumNoise.integerValue+std::abs(_temp.integerValue)+std::abs(_tint.integerValue)+std::abs(_sat.integerValue)+_vib.integerValue)>0||_black.doubleValue>0;
    _beforeAfter.title=_after?@"Show Before":@"Show After";
    if(_presetPanel)[self choosePreset:nil];
    _resetAll.enabled=YES;
    const BOOL editingCrop=_image.cropMode&&!_editingMask;
    _maskButton.title=_editingMask?@"Cancel":(_detailMask.active()?@"Edit Mask…":@"Mask…");
    _maskButton.enabled=!editingCrop;_clearMask.enabled=_detailMask.active()&&!_editingMask;
    _applyMask.enabled=_editingMask&&[_image cropSelection].active;
    _maskAngle.enabled=_editingMask;
    _maskFeather.enabled=_limb.enabled=_detailMask.active()&&!_editingMask;
    _maskFeatherValue.stringValue=[NSString stringWithFormat:@"%ld%%",long(_maskFeather.integerValue)];
    _cropButton.enabled=!_editingMask;_clearCrop.enabled=_crop.active&&!_editingMask;
    _turnButton.enabled=_flipH.enabled=_flipV.enabled=!_image.cropMode;
    _cropButton.title=editingCrop?@"Cancel Crop":@"Crop…";
    _applyCrop.hidden=!editingCrop;_applyCrop.enabled=editingCrop&&[_image cropSelection].active;
    if(_stillMode)_viewLabel.stringValue=[NSString stringWithFormat:@"%@ · Image · %d × %d",_after&&_beforeAfter.enabled?@"AFTER":@"ORIGINAL",pw,ph];
    if(_editingMask)_viewLabel.stringValue=@"Draw an ellipse, adjust handles or Rotation, then Apply";
    else if(editingCrop)_viewLabel.stringValue=@"Draw or adjust the rectangle, then Apply Crop";
    else if(_crop.active)_viewLabel.stringValue=[_viewLabel.stringValue stringByAppendingFormat:@" · Crop %d × %d",pw,ph];
    if(r.scale!=1.f)_viewLabel.stringValue=[_viewLabel.stringValue stringByAppendingFormat:@" · Drizzle %g× · Pixfrac %.2f",r.scale,r.pixfrac];
    if(colorView==ColorView::Sample)_viewLabel.stringValue=@"PICK COLOR · Click the stack preview";
    else if(colorView==ColorView::MaskOverlay)_viewLabel.stringValue=@"COLOR MASK · Red = selected";
    if([self dbSuspended])_viewLabel.stringValue=@"Dodge & Burn suspended · restore geometry · orient before painting";
    else if(_after&&!_image.cropMode&&colorView==ColorView::Normal&&(_dbPaths.count||_image.dbPoint))
        _viewLabel.stringValue=_dbView==2?@"DODGE & BURN · MASK":_dbView==0?@"BEFORE DODGE & BURN":[NSString stringWithFormat:@"DODGE & BURN · Mix %.1f%%",[_dbConfig[@"mix"] doubleValue]];
    [self dbSync];
    _viewLabel.textColor=NSColor.systemTealColor;
    [self recordProcessingHistory];
}
-(IBAction)toggleStack:(id)sender {
    if(_stillMode)return;
    if(_showingStack)[self showIndex:_index];else [self showStackResult];
}
-(NSArray<NSString*>*)fileExtensions {return @[@"tiff",@"fits",@"png",@"jpg"];}
-(NSData*)exportData:(const planetary::stack::Result&)r format:(NSInteger)format {
    if(format==3){
        NSBitmapImageRep *bmp=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:r.w pixelsHigh:r.h bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:r.w*3 bitsPerPixel:24];
        if(!bmp)return nil;
        auto dst=bmp.bitmapData;
        for(size_t i=0;i<r.pixels.size();i++)dst[i]=uint8_t((unsigned(r.pixels[i])+128)/257);
        return [bmp representationUsingType:NSBitmapImageFileTypeJPEG properties:@{NSImageCompressionFactor:@0.95}];
    }
    std::vector<uint8_t> raw;
    if(format==1)raw=planetary::file::fits(r);
    else if(format==2)raw=planetary::file::png(r);
    else raw=planetary::stack::tiff(r);
    return [NSData dataWithBytes:raw.data() length:raw.size()];
}
-(IBAction)changeExportFormat:(NSPopUpButton*)sender {
    if(!_exportPanel)return;
    const auto ext=[self fileExtensions][sender.selectedItem.tag];
    NSString *name=_exportPanel.nameFieldStringValue;
    auto previous=name.pathExtension.lowercaseString;
    if([[self fileExtensions] containsObject:previous]||[previous isEqualToString:@"fit"]||[previous isEqualToString:@"jpeg"])name=name.stringByDeletingPathExtension;
    _exportPanel.allowedFileTypes=@[ext];
    _exportPanel.nameFieldStringValue=[name stringByAppendingPathExtension:ext];
}
-(IBAction)saveStack:(id)sender { [self presentImageSave:NO]; }
-(IBAction)saveFinished:(id)sender { [self presentImageSave:YES]; }
-(void)presentImageSave:(BOOL)finished {
    auto result=_stackResult;if(!result)return;
    const auto set=[self finishSettings];const auto reference=_stackReference;const auto crop=_crop;
    const BOOL horizontal=_flipH.state==NSControlStateValueOn,vertical=_flipV.state==NSControlStateValueOn;
    NSSavePanel *panel=[NSSavePanel savePanel];_exportPanel=panel;panel.title=finished?@"Export Image":@"Save Raw Stack";
    NSPopUpButton *format=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,195,26) pullsDown:NO];
    [format addItemWithTitle:@"TIFF · 16 bit"];format.lastItem.tag=0;
    if(!finished){[format addItemWithTitle:@"FITS · 16 bit"];format.lastItem.tag=1;}
    [format addItemWithTitle:@"PNG · 16 bit"];format.lastItem.tag=2;
    [format addItemWithTitle:@"JPEG · 8 bit"];format.lastItem.tag=3;
    format.target=self;format.action=@selector(changeExportFormat:);
    NSView *access=[[NSView alloc] initWithFrame:NSMakeRect(0,0,305,56)];
    NSTextField *tag=[NSTextField labelWithString:@"Format:"];
    NSTextField *note=[NSTextField labelWithString:finished?@"Includes your current finishing settings.":@"Alignment and stacking only."];
    note.font=[NSFont systemFontOfSize:11];note.textColor=NSColor.secondaryLabelColor;
    tag.frame=NSMakeRect(0,30,73,18);format.frame=NSMakeRect(77,26,210,27);note.frame=NSMakeRect(0,5,300,17);
    [access addSubview:tag];[access addSubview:format];[access addSubview:note];panel.accessoryView=access;
    panel.allowedFileTypes=@[@"tiff"];
    panel.nameFieldStringValue=[NSString stringWithFormat:@"%@_%@_%zu.tiff",finished?@"Finished":@"Stack",result->local?@"local":@"global",result->count];
    [panel beginSheetModalForWindow:_win completionHandler:^(NSModalResponse response){
        self->_exportPanel=nil;
        if(response!=NSModalResponseOK)return;
        if([panel.URL.URLByResolvingSymlinksInPath.path isEqual:self->_url.URLByResolvingSymlinksInPath.path]||[panel.URL.URLByResolvingSymlinksInPath.path isEqual:self->_projectSource.stringByResolvingSymlinksInPath]){self->_stackInfo.stringValue=@"Choose a new file to protect the original.";return;}
        try{
            const auto code=format.selectedItem.tag;
            NSData *bytes=finished?[self finishedExport:*result reference:reference settings:set format:code crop:crop flipH:horizontal flipV:vertical]:[self exportData:*result format:code];
            NSError *error=nil;
            if(!bytes||![bytes writeToURL:panel.URL options:NSDataWritingAtomic error:&error]){
                self->_stackInfo.stringValue=[NSString stringWithFormat:@"Export failed: %@",error.localizedDescription?:@"no encoded image data"];
            }else self->_stackInfo.stringValue=[NSString stringWithFormat:@"%@ saved as %@",finished?@"Finished image":@"Raw stack",[[self fileExtensions][code] uppercaseString]];
        }catch(const std::exception& e){self->_stackInfo.stringValue=[NSString stringWithFormat:@"Export failed: %s",e.what()];}
    }];
}
-(void)selectStackVariant:(std::shared_ptr<planetary::stack::Result>)r {
    if(_stackResult!=r){[self forgetRGB08];[self clearProcessingHistory];}
    if(_legacyOwner.lock()!=r){_previousSharp.reset();_previousTurn.reset();_legacyOwner=r;}
    _stackResult=r;_stackReference=_nativeStackReference;
    const auto s=r->scale;
    _stackReference.cx=(_stackReference.cx+.5)*s-.5;
    _stackReference.cy=(_stackReference.cy+.5)*s-.5;
    _stackReference.rx*=s;_stackReference.ry*=s;
    [self showStackResult];
}
-(IBAction)pixfracChanged:(id)sender {
    _pixfracValue.stringValue=[[NSString stringWithFormat:@"%.2f",_pixfrac.integerValue/100.] stringByReplacingOccurrencesOfString:@"," withString:@"."];
}
-(IBAction)scaleChanged:(id)sender {
    const bool visible=_scalePopup.indexOfSelectedItem>0&&_alignment.indexOfSelectedItem==0;
    _pixfrac.hidden=_pixfracLabel.hidden=_pixfracValue.hidden=!visible;
    _pixfrac.enabled=visible&&!_stackStop;
    [self pixfracChanged:nil];
    if(sender)_stackInfo.stringValue=@"Click Calculate Stack to apply the selected scale.";
}
-(IBAction)changeTargetMode:(id)sender {
    const bool surface=_targetMode.selectedSegment==1;
    if(surface==_surfaceMode)return;
    if(_stackStop){_targetMode.selectedSegment=_surfaceMode?1:0;return;}
    _surfaceMode=surface;
    if(!_reader||_stillMode)return;
    if(_cancel)*_cancel=true;
    _cancel.reset();_busy=false;_rank.reset();_damage.reset();_badInfo.stringValue=@"";_rankByIndex.clear();
    [_curve setRank:nullptr];_curve.toolTip=nil;
    [self resetAuto];[self resetStack];[self syncSelection];
    [self showIndex:_index];[self analyze:nil];
}
-(void)applyStackStart {
    NSInteger mode=_stackMode.selectedSegment;
    if(mode<1)return;
    NSInteger subject=mode-1;
    if(_displayedSubject!=subject)_otherAIAmount=_aiDeconv.doubleValue;
    _displayedSubject=subject;_aiSubject.selectedSegment=subject;
    _deconvMethod.selectedSegment=1;_aiDeconv.integerValue=subject?1280:1920;
    _after=true;
}
-(IBAction)changeStackMode:(id)sender {
    if(_stackMode.selectedSegment==0){
        if(_forcedScale){[_scalePopup selectItemAtIndex:_manualScale];[_alignment selectItemAtIndex:_manualAlignment];}
        _forcedScale=NO;[self alignmentChanged:nil];
        _stackInfo.stringValue=@"Manual · current edits retained";return;
    }
    if(!_forcedScale){
        _manualScale=_scalePopup.indexOfSelectedItem;_manualAlignment=_alignment.indexOfSelectedItem;
        _forcedScale=YES;
    }
    [self alignmentChanged:nil];
    if(_stackResult&&_stackResult->scale==2.f&&_stackResult->count==_kept&&
        std::abs(_stackResult->pixfrac-_pixfrac.integerValue/100.f)<.0001f){
        [self applyStackStart];[self contrastMove:sender];
        _stackInfo.stringValue=@"2× stack reused · AI editable in Detail";
    }else _stackInfo.stringValue=@"Global 2× · click Calculate Stack";
}
-(IBAction)alignmentChanged:(id)sender {
    _stackMode.enabled=!_surfaceMode&&!_stillMode&&!_stackStop&&bool(_reader);
    if(_forcedScale){[_alignment selectItemAtIndex:0];[_scalePopup selectItemAtIndex:2];}
    if(_surfaceMode){[_alignment selectItemAtIndex:0];[_scalePopup selectItemAtIndex:0];}
    bool local=_alignment.indexOfSelectedItem==1;
    if(local)[_scalePopup selectItemAtIndex:0];
    _alignment.enabled=!_forcedScale&&!_surfaceMode&&!_stackStop;
    _scalePopup.enabled=!_forcedScale&&!local&&!_surfaceMode&&!_stackStop;[self scaleChanged:nil];
    _alignment.toolTip=_surfaceMode?@"Lunar Surface uses global structural registration at native scale.":@"Global centers the whole disk. Local also adjusts zones and uses native scale.";
    if(sender)_stackInfo.stringValue=local?@"Local alignment uses 1×. Click Calculate Stack.":@"Global alignment selected. Click Calculate Stack.";
}
-(IBAction)computeStack:(id)sender {
    if(_stackStop){*_stackStop=true;_stackInfo.stringValue=@"Canceling…";return;}
    if(!_url||!_rank||!_kept)return;
    const bool surface=_surfaceMode;
    const bool local=!surface&&_alignment.indexOfSelectedItem==1;
    if(_forcedScale){
        const auto &m=_reader->metadata();
        if(surface||local||_scalePopup.indexOfSelectedItem!=2||size_t(m.width)*m.height>planetary::finish::deblurMaxPixels/4){
            _stackInfo.stringValue=@"Auto needs Global 2× and ≤2 MP input. Use Manual.";return;
        }
    }
    const auto selected=_scalePopup.indexOfSelectedItem;
    const float scale=(local||surface)?1.f:(selected==1?1.5f:(selected==2?2.f:1.f));
    const float pixfrac=_pixfrac.integerValue/100.f;
    if(_autoStop)[self resetAuto];
    const bool firstStack=!_stackResult;
    auto sourceReader=_reader;
    auto rank=_rank;const size_t count=_kept;NSURL *url=_url;auto movieSource=_reader->source();
    _stackMode.enabled=NO;_alignment.enabled=NO;_scalePopup.enabled=NO;_pixfrac.enabled=NO;_targetMode.enabled=NO;
    _stackStop=std::make_shared<std::atomic_bool>(false);
    auto token=_stackStop;_stackStart=CFAbsoluteTimeGetCurrent();
    _stackButton.title=@"Cancel Stack";
    _stackInfo.stringValue=[NSString stringWithFormat:@"Aligning and averaging %zu frames…",count];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        auto result=std::make_shared<planetary::stack::Result>();NSString *error=nil;
        try {
            FrameReader reader(url,movieSource);
            auto report=^(size_t k,size_t total){
                dispatch_async(dispatch_get_main_queue(),^{
                    if(self->_stackStop==token&&!*token)self->_stackInfo.stringValue=[NSString stringWithFormat:@"Stack: %zu / %zu",k,total];
                });
            };
            *result=planetary::stack::run(reader,*rank,count,*token,[report](size_t k,size_t total){report(k,total);},local,scale,pixfrac,surface);
        } catch(const std::exception& e){error=[NSString stringWithFormat:@"%s",e.what()];}
        dispatch_async(dispatch_get_main_queue(),^{
            if(self->_stackStop!=token)return;
            self->_stackStop.reset();self->_stackButton.title=@"Calculate Stack";self->_alignment.enabled=YES;self->_targetMode.enabled=YES;[self alignmentChanged:nil];
            if(*token||error||result->pixels.empty()){
                self->_stackInfo.stringValue=*token?@"Stacking canceled.":(error?:@"No stack available.");
                if(smoke||drizzleSmoke||pixfracSmoke)exit(1);return;
            }
            if(self->_reader!=sourceReader||![url isEqual:self->_url])return;
            auto old=self->_stackResult,oldLocal=self->_localResult,oldGlobal=self->_globalResult;
            auto oldRef=self->_nativeStackReference;auto oldDetail=self->_detailMask;
            bool carry=self->_cloudBase&&old;
            if(carry&&self->_image.cropMode){
                self->_stackInfo.stringValue=@"Finish cropping before restacking. Previous stack retained.";return;
            }
            bool exact=carry&&old->w==result->w&&old->h==result->h&&old->scale==result->scale&&
                self->_cloudRegion==planetary::stack::cropRegion(*result,self->_crop)&&old->pixels==result->pixels;
            bool wasAfter=self->_after;
            self->_familyTransfer=carry;
            self->_stackReference=self->_nativeStackReference=rank->front();
            if(local)self->_localResult=result;
            else {self->_globalResult=result;self->_localResult.reset();}
            self->_detailMask={};[self closeMaskEditor];
            auto previousRGB=self->_rgbAligned;auto previousShift=self->_rgbOffset;NSString* previousReason=self->_rgbReason;
            [self forgetRGB08];self->_stackResult=result;self->_toggleStack.enabled=YES;self->_saveStack.enabled=YES;self->_saveFinished.enabled=YES;
            if(initialFinish&&!local){initialFinish=false;self->_contrast.integerValue=0;self->_fine.integerValue=detailLaunch?60:35;self->_medium.integerValue=0;self->_after=true;}
            self->_stackInfo.stringValue=surface?[NSString stringWithFormat:@"Lunar stack · %zu/%zu frames · %.2f s",result->count,count,CFAbsoluteTimeGetCurrent()-self->_stackStart]:
                [NSString stringWithFormat:@"%@ · %.2f s",local?@"Local stack":@"Global stack",CFAbsoluteTimeGetCurrent()-self->_stackStart];
            if(firstStack&&colorLaunch&&!wienerTrial){
                self->_contrast.integerValue=20;
                self->_fine.integerValue=80;
                self->_medium.integerValue=70;
                self->_after=true;
            }
            if(wienerTrial&&!local&&self->_radius.integerValue==0){self->_radius.integerValue=70;self->_after=true;}
            if(!carry)[self applyStackStart];
            [self selectStackVariant:result];
            if(carry){
                auto oldMasks=self->_cloudData;
                if(!exact&&self->_pipeline&&self->_contrastBasis==result)[self cloudAnalyze:nil];
                if(!exact&&self->_cloudData==oldMasks){
                    self->_globalResult=oldGlobal;self->_localResult=oldLocal;
                    self->_nativeStackReference=oldRef;self->_detailMask=oldDetail;
                    [self forgetRGB08];self->_rgbAligned=previousRGB;self->_rgbOffset=previousShift;self->_rgbReason=previousReason;
                    self->_stackResult=old;self->_after=wasAfter;
                    [self selectStackVariant:old];self->_familyTransfer=false;
                    [self showStackResult];
                    self->_stackInfo.stringValue=@"Families mismatch · Previous stack and edits retained";
                    self->_cloudNote.stringValue=@"No safe match · Previous stack kept";
                    if(projectVideoSmoke)exit(4);
                    return;
                }
                self->_familyTransfer=false;self->_after=wasAfter;[self applyStackStart];
                [self showStackResult];
            }
            if(self->_serJob==token&&self->_showingStack&&self->_stackResult==result&&result->count){
                bool raw=![self mcpEdited]&&[self->_image previewMatches:*result];
                self->_serOutput=result;
                self->_serReceipt=[NSString stringWithFormat:@"DONE %zu stacked / %zu selected / %zu valid · %.3f%% · %@ %@ %.1fx %dx%d RGB16 · %@ · %.2fs · %@",size_t(result->count),count,rank->size(),100.*count/rank->size(),surface?@"Surface":@"Planet",local?@"Local":@"Global",scale,result->w,result->h,raw?@"raw preview verified":@"preview not verified as raw",CFAbsoluteTimeGetCurrent()-self->_stackStart,[NSUUID.UUID.UUIDString substringToIndex:8]];
                if(!surface)self->_serReceipt=[self->_serReceipt stringByAppendingString:[self serStats]];
            }
            if(claheTrial&&!local){claheTrial=false;[self openDetailBands:nil];}
            if(ortonTrial&&!local){ortonTrial=false;[self openFinalSharpen:nil];}
            if(lunarSurfaceSmoke){
                bool ok=surface&&self->_aiSubject.selectedSegment==1&&self->_rank->size()==304&&result->w==480&&result->h==360&&result->count>1&&!result->local&&self->_stackButton.enabled&&self->_saveStack.enabled;
                // Ensure every rank and stack frame corresponds to the real source.
                printf("Lunar UI: %zu ranked, %zu/%zu aligned, %dx%d, shift %.2f px: %s\n",self->_rank->size(),result->count,count,result->w,result->h,result->maxShift,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(projectVideoSmoke){[self smokeVideoProject:result];return;}
            if(firstStack&&(deblurDrizzleTrial||deblurDrizzleSmoke)&&result->scale<2){
                [self->_scalePopup selectItemAtIndex:2];[self computeStack:nil];
                return;
            }
            if((deblurDrizzleTrial||deblurDrizzleSmoke)&&result->scale==2){
                bool ok=[self->_deconvMethod isEnabledForSegment:1]&&result->w==1280&&result->h==1280;
                self->_deconvMethod.selectedSegment=1;self->_aiDeconv.integerValue=800;
                [self contrastMove:nil];
                if(deblurDrizzleSmoke){
                    auto t=[self finishSettings];
                    auto out=self->_pipeline->render(t);
                    ok=ok&&t.aiDeconvolution==800&&out.pixels!=result->pixels;
                    auto exp=[self finishedExport:*result reference:self->_stackReference settings:t format:0 crop:planetary::stack::Crop{}];
                    ok=ok&&[exp isEqualToData:[self exportData:out format:0]];
                    double sizes[3]={};int zi=0;
                    for(NSString *ident in @[@"actual",@"two",@"four"]){
                        for(NSToolbarItem *it in self->_win.toolbar.items)if([it.itemIdentifier isEqualToString:ident]){
                            [self toolbarZoom:it];
                            auto box=[self->_image convertRectToBacking:[self->_image imageRect]];
                            sizes[zi]=NSWidth(box);
                            ok=ok&&std::abs(NSHeight(box)-result->h*(1<<zi))<.01;++zi;break;
                        }
                    }
                    ok=ok&&zi==3&&sizes[0]==1280&&sizes[1]==2560&&sizes[2]==5120;
                    printf("Drizzle zoom widths at 100%% / 2x / 4x: %.0f / %.0f / %.0f\n",sizes[0],sizes[1],sizes[2]);
                    printf("Saturn drizzle 2x %dx%d: AI enabled, working and TIFF matches: %s\n",result->w,result->h,ok?"OK":"FAIL");
                    fflush(stdout);exit(ok?0:1);
                }
                deblurDrizzleTrial=false;
                for(NSToolbarItem *it in self->_win.toolbar.items)if([it.itemIdentifier isEqualToString:@"actual"]){[self toolbarZoom:it];break;}
            }
            if(firstStack&&(referenceTrial||referenceSmoke)){
                [self selectReferenceAt:1];
                if(slateTrial){slateTrial=false;[self openDetailBands:nil];}
                if(referenceSmoke){
                    using namespace planetary::finish;
                    Pipeline pipeline(*result,self->_stackReference);
                    auto setting=[self finishSettings];
                    auto with=pipeline.render(setting);
                    auto origin=result->pixels;
                    bool ok=self->_beforeAfter.enabled&&setting.colorReferencePercent==100&&with.pixels!=origin;
                    NSUInteger pixels=origin.size();int change=0,more=0;
                    self->_referenceAmount.integerValue=200;[self contrastMove:nil];
                    auto strong=pipeline.render([self finishSettings]);
                    for(NSUInteger i=0;i<pixels;i++){
                        if(with.pixels[i]!=origin[i])++change;
                        if(std::abs(int(strong.pixels[i])-origin[i])>std::abs(int(with.pixels[i])-origin[i]))++more;
                    }
                    ok=ok&&change>0&&more>change/2;
                    self->_referenceAmount.integerValue=0;[self contrastMove:nil];
                    ok=ok&&pipeline.render([self finishSettings]).pixels==origin&&!self->_beforeAfter.enabled;
                    self->_referenceAmount.integerValue=100;
                    [self selectReferenceAt:2];auto sat=pipeline.render([self finishSettings]);
                    [self selectReferenceAt:3];auto mars=pipeline.render([self finishSettings]);
                    ok=ok&&sat.pixels!=origin&&mars.pixels!=origin&&sat.pixels!=mars.pixels;
                    auto url=[NSBundle.mainBundle URLForResource:@"Jupiter" withExtension:@"cube" subdirectory:@"palettes"];
                    self->_customLook=[self readColorReference:url];[self selectReferenceAt:4];
                    ok=ok&&pipeline.render([self finishSettings]).pixels==with.pixels;
                    auto path=[[[NSProcessInfo processInfo] environment] objectForKey:@"REFERENCE_TEST_IMAGE"];
                    if(path){
                        self->_customLook=[self readColorReference:[NSURL fileURLWithPath:path]];[self selectReferenceAt:4];
                        ok=ok&&pipeline.render([self finishSettings]).pixels!=origin;
                    }
                    [self selectReferenceAt:1];self->_fine.integerValue=40;[self contrastMove:nil];
                    auto set=[self finishSettings];
                    auto view=pipeline.render(set);set.colorReference.reset();
                    Pipeline afterColor(with,self->_stackReference);
                    ok=ok&&view.pixels==afterColor.render(set).pixels;
                    auto exported=[self finishedExport:*result reference:self->_stackReference settings:[self finishSettings] format:0 crop:planetary::stack::Crop{}];
                    ok=ok&&[exported isEqualToData:[self exportData:view format:0]]&&result->pixels==origin;
                    [self selectReferenceAt:0];
                    ok=ok&&pipeline.render([self finishSettings]).pixels==Pipeline(*result,self->_stackReference).render(set).pixels;
                    printf("Color Reference: 0/100/200, 3 presets, custom cube and photo, before/after, first-stage order, TIFF, raw unchanged: %s (%d strengthened)\n",ok?"OK":"FAIL",more);
                    fflush(stdout);exit(ok?0:1);
                }
            }
            if(drizzleSmoke&&!local){
                NSInteger choice=self->_scalePopup.indexOfSelectedItem;
                const int w[]={656,984,1312},h[]={424,636,848};
                bool ok=choice>=0&&choice<=2&&result->w==w[choice]&&result->h==h[choice]
                    &&result->count==1875&&[self->_image previewBits]==16
                    &&self->_alignment.indexOfSelectedItem==0&&self->_scalePopup.numberOfItems==3;
                if(!ok||choice==2){
                    printf("Single scale stack: %dx%d, %zu frames; native, 1.5x and 2x sequential: %s\n",result->w,result->h,result->count,ok?"OK":"FAIL");
                    fflush(stdout);exit(ok?0:1);
                }
                [self->_scalePopup selectItemAtIndex:choice+1];
                [self computeStack:nil];
            }
            if(brushSmoke&&!local){
                using namespace planetary::finish;
                [self openSelectiveColor:nil];
                self->_colorLumaOnly.state=NSControlStateValueOn;[self changeSelectiveColor:self->_colorLumaOnly];
                self->_selectiveSliders[7].integerValue=60;[self changeSelectiveColor:self->_selectiveSliders[7]];
                auto set=[self finishSettings];
                Pipeline pipe(*result,self->_stackReference);
                const auto before=pipe.render(set);
                auto mask=pipe.render(set,ColorView::Mask);
                bool ok=[self->_selectivePanel isVisible]&&before.pixels!=result->pixels;
                double x=(self->_stackReference.cx+.5)/result->w,y=(self->_stackReference.cy+.5)/result->h;
                auto click=[&](double u,double v){
                    NSRect rect=[self->_image imageRect];
                    NSPoint pos=NSMakePoint(NSMinX(rect)+u*NSWidth(rect),NSMaxY(rect)-v*NSHeight(rect));
                    pos=[self->_image convertPoint:pos toView:nil];
                    auto e=[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:pos modifierFlags:0 timestamp:0
                            windowNumber:self->_win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
                    [self->_image mouseDown:e];[self->_image mouseUp:e];
                };
                self->_colorBrushMode.selectedSegment=1;[self changeColorBrush:self->_colorBrushMode];
                click(x,y);
                auto cut=[self finishSettings];auto cutMask=pipe.render(cut,ColorView::Mask);auto edited=pipe.render(cut);
                const auto overlay=pipe.render(cut,ColorView::MaskOverlay);
                const auto colorBase=pipe.render(cut,ColorView::Sample);
                bool retainsPlanet=false;
                for(size_t j=0;j<overlay.pixels.size();++j){
                    const float alpha=.22f*cutMask.pixels[j]/65535.f;
                    constexpr std::array<float,3> red{65535.f,4500.f,5500.f};
                    ok=ok&&overlay.pixels[j]==uint16_t(std::lround(std::lerp(float(colorBase.pixels[j]),red[j%3],alpha)));
                    if(!cutMask.pixels[j])ok=ok&&overlay.pixels[j]==colorBase.pixels[j];
                    retainsPlanet=retainsPlanet||overlay.pixels[j]!=cutMask.pixels[j];
                }
                ok=ok&&retainsPlanet&&!self->_selectiveMask&&[self->_image previewMatches:edited];
                self->_showColorMask.state=NSControlStateValueOn;[self changeSelectiveColor:self->_showColorMask];
                ok=ok&&[self->_viewLabel.stringValue isEqualToString:@"COLOR MASK · Red = selected"]&&self->_image.brushColor;
                self->_showColorMask.state=NSControlStateValueOff;[self changeSelectiveColor:self->_showColorMask];
                ok=ok&&self->_image.brushColor&&[self->_image previewMatches:edited];
                auto brush=cut.selections[0].brush;
                if(!brush){puts("Color Brush: no stroke recorded");fflush(stdout);exit(1);}
                size_t removed=0,partial=0,untouched=0,outsideChanged=0;
                for(size_t j=0;j<cutMask.pixels.size()/3;j++){
                    if(brush->alpha[j]==0&&mask.pixels[3*j]>0){
                        ++removed;
                        ok=ok&&cutMask.pixels[3*j]==0&&std::equal(edited.pixels.begin()+3*j,edited.pixels.begin()+3*j+3,result->pixels.begin()+3*j);
                    }
                    if(brush->alpha[j]>0&&brush->alpha[j]<255)++partial;
                    if(brush->alpha[j]==255){
                        ++untouched;if(!std::equal(edited.pixels.begin()+3*j,edited.pixels.begin()+3*j+3,before.pixels.begin()+3*j))++outsideChanged;
                    }
                }
                auto tiff=[self finishedExport:*result reference:self->_stackReference settings:cut format:0 crop:planetary::stack::Crop{}];
                ok=ok&&removed>0&&partial>0&&untouched>0&&outsideChanged==0&&[tiff isEqualToData:[self exportData:edited format:0]];
                self->_colorBrushSize.integerValue=66;self->_colorBrushSoftness.integerValue=10;self->_colorBrushMode.selectedSegment=2;[self changeColorBrush:self->_colorBrushMode];click(x,y);
                auto restored=[self finishSettings];
                ok=ok&&pipe.render(restored).pixels==before.pixels&&pipe.render(restored,ColorView::Mask).pixels==mask.pixels;
                ok=ok&&pipe.render(cut,ColorView::Mask).pixels==cutMask.pixels;
                [self addSelectiveLayer:nil];ok=ok&&[self finishSettings].selections.size()==2&&![self finishSettings].selections[1].brush;
                [self->_selectionPicker selectItemAtIndex:0];[self chooseSelectiveLayer:self->_selectionPicker];
                [self clearColorBrush:nil];ok=ok&&![self finishSettings].selections[0].brush;
                auto clean=[self finishSettings];clean.selections[0].lo=35;clean.selections[0].hi=65;
                self->_selections[0]=clean.selections[0];[self loadSelectionControls];
                auto positive=pipe.render(clean,ColorView::Mask);
                self->_invertColorMask.state=NSControlStateValueOn;[self invertSelectiveMask:self->_invertColorMask];
                auto inverted=[self finishSettings];auto negative=pipe.render(inverted,ColorView::Mask);
                auto reverseEdit=pipe.render(inverted);
                auto reverseTIFF=[self finishedExport:*result reference:self->_stackReference settings:inverted format:0 crop:planetary::stack::Crop{}];
                ok=ok&&inverted.selections[0].inverted&&!inverted.selections[1].inverted
                    &&reverseEdit.pixels!=pipe.render(clean).pixels&&[reverseTIFF isEqualToData:[self exportData:reverseEdit format:0]];
                for(size_t j=0;j<positive.pixels.size();j+=3)
                    if(result->pixels[j]||result->pixels[j+1]||result->pixels[j+2])
                        ok=ok&&std::abs(int(positive.pixels[j])+int(negative.pixels[j])-65535)<=1;
                self->_invertColorMask.state=NSControlStateValueOff;[self invertSelectiveMask:self->_invertColorMask];
                ok=ok&&pipe.render([self finishSettings],ColorView::Mask).pixels==positive.pixels;

                printf("Color Brush: %zu excluded, %zu feathered, %zu changed outside brush; red veil, per-selection inversion, Restore and TIFF: %s\n",
                    removed,partial,outsideChanged,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(brushTrial&&!local){
                brushTrial=false;[self openColorMixer:nil];[self openSelectiveColor:nil];
                [self pickSelectiveColor:nil];
                [self sampleSelectiveX:(self->_stackReference.cx+.5)/result->w y:(self->_stackReference.cy+.5)/result->h];
            }
            if(denoiseTrial&&!local){
                denoiseTrial=false;[self openDenoiseLab:nil];
                if(deblurTrial&&planetary::finish::allowDeblur(*self->_stackResult,self->_stackReference)){
                    deblurTrial=false;self->_deconvMethod.selectedSegment=1;self->_aiDeconv.integerValue=1600;
                    self->_denoiseMode.selectedSegment=2;self->_denoiseAmount[1].integerValue=50;
                    [self syncDenoisePanel];[self contrastMove:nil];
                }
            }
            if(actualPixelsSmoke&&!local){
                NSToolbarItem *actual=nil;
                for(NSToolbarItem *item in self->_win.toolbar.items)if([item.itemIdentifier isEqualToString:@"actual"])actual=item;
                [self toolbarZoom:actual];
                const auto px=[&]{return [self->_image convertRectToBacking:[self->_image imageRect]];};
                auto a=px();
                auto correct=[&](NSRect q){return std::abs(NSWidth(q)-result->w)<.001&&std::abs(NSHeight(q)-result->h)<.001&&
                    std::abs(NSMinX(q)-std::round(NSMinX(q)))<.001&&std::abs(NSMinY(q)-std::round(NSMinY(q)))<.001;};
                auto before=self->_win.contentView.frame.size;
                [self->_win setContentSize:NSMakeSize(before.width+137,before.height+93)];
                [self->_win.contentView layoutSubtreeIfNeeded];
                auto b=px();
                auto fit=self->_win.toolbar.items.firstObject;
                [self toolbarZoom:fit];bool fitOK=self->_image.zoom==0;
                [self toolbarZoom:self->_win.toolbar.items.lastObject];
                bool ok=actual&&fitOK&&self->_image.zoom==4&&correct(a)&&correct(b);
                [self toolbarZoom:fit];const auto fitSize=px();
                NSToolbarItem *minus=nil;
                for(NSToolbarItem *it in self->_win.toolbar.items)if([it.itemIdentifier isEqualToString:@"minus"])minus=it;
                [self toolbarZoom:minus];auto below=px();
                auto vb=self->_image.bounds;
                [self->_image wheelSteps:-1 at:NSMakePoint(NSMidX(vb),NSMidY(vb))];auto smaller=px();
                ok=ok&&minus&&NSWidth(smaller)<NSWidth(below)&&NSWidth(below)<NSWidth(fitSize);
                [self toolbarZoom:actual];[self toolbarZoom:minus];ok=ok&&NSWidth(px())<result->w;
                [self toolbarZoom:fit];ok=ok&&self->_image.zoom==0&&NSWidth(px())==NSWidth(fitSize);
                printf("Zoom out: fit %.0f, minus %.0f, wheel %.0f. ",NSWidth(fitSize),NSWidth(below),NSWidth(smaller));
                printf("Actual Pixels: %.0f × %.0f before resize, %.0f × %.0f after; backing scale %.1f, Fit and 4x retained: %s\n",
                    NSWidth(a),NSHeight(a),NSWidth(b),NSHeight(b),self->_win.backingScaleFactor,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(denoiseSmoke&&!local){
                [self openDenoiseLab:nil];
                auto baseSet=[self finishSettings];auto base=self->_pipeline->render(baseSet);
                auto start=CFAbsoluteTimeGetCurrent();
                self->_denoiseAmount[1].integerValue=55;[self changeDenoiseLab:self->_denoiseAmount[1]];
                auto aiTime=CFAbsoluteTimeGetCurrent()-start;
                auto aiSet=[self finishSettings];auto ai=self->_pipeline->render(aiSet);
                start=CFAbsoluteTimeGetCurrent();
                self->_denoiseAmount[0].integerValue=60;[self changeDenoiseLab:self->_denoiseAmount[0]];
                auto nlmTime=CFAbsoluteTimeGetCurrent()-start;
                auto nlm=self->_pipeline->render([self finishSettings]);
                self->_fine.integerValue=52;[self contrastMove:nil];
                auto tuned=[self finishSettings];auto nlmSharp=self->_pipeline->render(tuned);
                self->_denoiseMode.selectedSegment=2;[self changeDenoiseLab:self->_denoiseMode];
                auto aiSharpSet=[self finishSettings];auto aiSharp=self->_pipeline->render(aiSharpSet);
                auto bytes=[self finishedExport:*result reference:self->_stackReference settings:aiSharpSet format:0 crop:planetary::stack::Crop{}];
                self->_denoiseMode.selectedSegment=0;[self changeDenoiseLab:self->_denoiseMode];
                self->_fine.integerValue=0;[self contrastMove:nil];
                bool ok=self->_denoisePanel.visible&&base.pixels==result->pixels&&ai.pixels!=base.pixels
                    &&nlm.pixels!=base.pixels&&ai.pixels!=nlm.pixels&&nlmSharp.pixels!=nlm.pixels&&aiSharp.pixels!=ai.pixels
                    &&aiSharpSet.denoiseAmount==55&&tuned.denoiseAmount==60
                    &&[bytes isEqualToData:[self exportData:aiSharp format:0]]
                    &&self->_pipeline->render([self finishSettings]).pixels==base.pixels;
                printf("Denoise Lab: AI %.3fs, NLM %.3fs (initial compute + preview); Off identity, independent sliders, same Fine and TIFF: %s\n",
                    aiTime,nlmTime,ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
            }
            if(selectiveTrial&&!local){selectiveTrial=false;[self openSelectiveColor:nil];}
            if(selectiveSmoke&&!local){
                using namespace planetary::finish;
                [self->_mixerButton performClick:nil];[self->_selectiveButton performClick:nil];
                bool directButtons=self->_mixerPanel.visible&&self->_selectivePanel.visible&&self->_selectiveButton.enabled;
                [self->_selectivePanel close];
                directButtons=directButtons&&self->_mixerPanel.visible;
                [self->_selectiveButton performClick:nil];
                directButtons=directButtons&&self->_mixerPanel.visible&&self->_selectivePanel.visible;
                printf("Independent color panels, direct controls and reopen: %s\n",directButtons?"OK":"FAIL");
                Pipeline pipe(*result,self->_stackReference);
                const auto base=pipe.render([self finishSettings]);
                [self pickSelectiveColor:nil];
                bool ok=directButtons&&self->_selectivePanel.visible&&self->_samplePixels.has_value()&&base.pixels==result->pixels;
                if(!ok){puts("Selective Color: no sample preview or neutral identity");fflush(stdout);exit(1);}
                const auto& pick=*self->_samplePixels;
                size_t best=0;float bestScore=0;
                for(int y=3;y<pick.h-3;++y)for(int x=3;x<pick.w-3;++x){
                    const size_t j=size_t(y)*pick.w+x;
                    SelectiveColor::Pixel p={pick.pixels[3*j],pick.pixels[3*j+1],pick.pixels[3*j+2]};
                    const float score=SelectiveColor::hsv(p).s*std::sqrt(SelectiveColor::luma(p));
                    if(score>bestScore){bestScore=score;best=j;}
                }
                std::array<unsigned,3> ref{};
                for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
                    size_t j=best+dy*pick.w+dx;
                    for(int c=0;c<3;c++)ref[c]+=pick.pixels[3*j+c];
                }
                const auto box=[self->_image imageRect];
                auto point=NSMakePoint(NSMinX(box)+(best%pick.w+.5)/pick.w*NSWidth(box),
                    NSMaxY(box)-(best/pick.w+.5)/pick.h*NSHeight(box));
                point=[self->_image convertPoint:point toView:nil];
                auto click=[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:point modifierFlags:0
                    timestamp:0 windowNumber:self->_win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
                [self->_image mouseDown:click];
                ok=ok&&!self->_image.pickColor&&!self->_selectiveMask&&self->_selections[self->_selectedColor].sampled&&!self->_selections[self->_selectedColor].byLuma;
                self->_showColorMask.state=NSControlStateValueOn;[self changeSelectiveColor:self->_showColorMask];
                for(int c=0;c<3;c++)ok=ok&&self->_selections[self->_selectedColor].sample[c]==(ref[c]+12)/25;
                self->_selectiveSliders[0].integerValue=9;[self changeSelectiveColor:self->_selectiveSliders[0]];
                self->_selectiveSliders[4].integerValue=27;[self changeSelectiveColor:self->_selectiveSliders[4]];
                auto set=[self finishSettings];auto after=pipe.render(set);
                auto mask=pipe.render(set,ColorView::Mask);
                size_t selected=0,changed=0,outsideChanged=0;
                for(size_t j=0;j<mask.pixels.size();j+=3){
                    bool differs=!std::equal(base.pixels.begin()+j,base.pixels.begin()+j+3,after.pixels.begin()+j);
                    if(mask.pixels[j]){++selected;changed+=differs;}
                    else outsideChanged+=differs;
                }
                self->_showColorMask.state=NSControlStateValueOn;[self changeSelectiveColor:self->_showColorMask];
                auto tiff=[self finishedExport:*result reference:self->_stackReference settings:[self finishSettings] format:0 crop:planetary::stack::Crop{}];
                ok=ok&&self->_selectiveMask&&[self->_viewLabel.stringValue hasPrefix:@"COLOR MASK"]&&selected>0&&selected<mask.pixels.size()/3&&changed>0&&outsideChanged==0
                    &&[tiff isEqualToData:[self exportData:after format:0]]&&![tiff isEqualToData:[self exportData:mask format:0]];
                auto luma=set;luma.selections[0].byLuma=true;luma.selections[0].lo=30;luma.selections[0].hi=70;
                luma.selections[0].feather=0;luma.selections[0].tint=.3f;luma.selections[0].hue=0;
                auto lmask=pipe.render(luma,ColorView::Mask),lafter=pipe.render(luma);
                size_t tonic=0;
                for(size_t j=0;j<lmask.pixels.size();j+=3){
                    const SelectiveColor::Pixel p={base.pixels[j],base.pixels[j+1],base.pixels[j+2]};
                    const float y=SelectiveColor::luma(p)/655.35f;
                    if(y<29.99f||y>70.01f)ok=ok&&lmask.pixels[j]==0&&std::equal(p.begin(),p.end(),lafter.pixels.begin()+j);
                    if(lmask.pixels[j])++tonic;
                }
                [self addSelectiveLayer:nil];
                ok=ok&&self->_selectedColor==1&&self->_selections.size()==2&&
                    self->_selectiveSliders[4].integerValue==0&&pipe.render([self finishSettings]).pixels==after.pixels;
                // Sample a second hue from the same uncorrected source while the first edit is active.
                [self pickSelectiveColor:nil];
                const auto& secondPick=*self->_samplePixels;
                const float firstHue=SelectiveColor::hsv(self->_selections[0].sample).h;
                best=0;bestScore=0;
                for(int y=3;y<secondPick.h-3;++y)for(int x=3;x<secondPick.w-3;++x){
                    const size_t j=size_t(y)*secondPick.w+x;
                    SelectiveColor::Pixel p={secondPick.pixels[3*j],secondPick.pixels[3*j+1],secondPick.pixels[3*j+2]};
                    const auto h=SelectiveColor::hsv(p);
                    const float distance=std::abs(std::remainder(h.h-firstHue,360.f));
                    const float score=distance>45?h.s*std::sqrt(SelectiveColor::luma(p)):0;
                    if(score>bestScore){bestScore=score;best=j;}
                }
                [self sampleSelectiveX:(best%secondPick.w+.5)/secondPick.w y:(best/secondPick.w+.5)/secondPick.h];
                self->_selectiveSliders[0].integerValue=13;[self changeSelectiveColor:self->_selectiveSliders[0]];
                self->_selectiveSliders[8].integerValue=-60;[self changeSelectiveColor:self->_selectiveSliders[8]];
                auto two=[self finishSettings];
                const auto combined=pipe.render(two);
                const auto secondMask=pipe.render(two,ColorView::Mask);
                auto firstAgain=two;firstAgain.selectedColor=0;
                ok=ok&&self->_selections[1].sampled&&!self->_selections[1].byLuma&&
                    std::abs(std::remainder(SelectiveColor::hsv(two.selections[1].sample).h-firstHue,360.f))>25&&
                    pipe.render(firstAgain,ColorView::Mask).pixels==mask.pixels&&combined.pixels!=after.pixels&&secondMask.pixels!=mask.pixels;
                [self toggleSelectiveLayer:nil];
                ok=ok&&!self->_selections[1].enabled&&pipe.render([self finishSettings]).pixels==after.pixels;
                [self toggleSelectiveLayer:nil];
                ok=ok&&pipe.render([self finishSettings]).pixels==combined.pixels;
                [self->_selectionPicker selectItemAtIndex:0];[self chooseSelectiveLayer:self->_selectionPicker];
                ok=ok&&self->_selectiveSliders[4].integerValue==27&&pipe.render([self finishSettings]).pixels==combined.pixels;
                [self->_selectivePanel close];[self openSelectiveColor:nil];
                ok=ok&&tonic>0&&!self->_selectiveMask&&[self finishSettings].selections.size()==2;
                auto combinedTIFF=[self finishedExport:*result reference:self->_stackReference settings:[self finishSettings] format:0 crop:planetary::stack::Crop{}];
                ok=ok&&[combinedTIFF isEqualToData:[self exportData:combined format:0]];
                [self->_selectionPicker selectItemAtIndex:1];[self chooseSelectiveLayer:self->_selectionPicker];
                [self removeSelectiveLayer:nil];
                ok=ok&&self->_selections.size()==1&&pipe.render([self finishSettings]).pixels==after.pixels;
                [self resetSelectiveColor:nil];ok=ok&&pipe.render([self finishSettings]).pixels==base.pixels;
                printf("Color Selections: sampled two hues, independent masks, enable/bypass, remove, TIFF and reset: %s (%zu affected outside first mask)\n",ok?"OK":"FAIL",outsideChanged);
                fflush(stdout);exit(ok?0:1);
            }
            if(detailBandsSmoke&&!local){
                using namespace planetary::finish;
                [self openDetailBands:nil];
                Pipeline pipe(*result,self->_stackReference);
                auto baseline=pipe.render([self finishSettings]);
                self->_medium.integerValue=70;[self contrastMove:nil];
                auto original=pipe.render([self finishSettings]);
                self->_bandCenter[1].integerValue=-55;[self bandChanged:nil];
                auto finer=pipe.render([self finishSettings]);
                self->_bandRadius[1].integerValue=60;[self bandChanged:nil];
                auto narrow=pipe.render([self finishSettings]);
                self->_mediumNoise.integerValue=85;[self bandChanged:nil];
                auto settings=[self finishSettings];auto quiet=pipe.render(settings);
                auto written=[self finishedExport:*result reference:self->_stackReference settings:settings format:0 crop:planetary::stack::Crop{}];
                bool ok=self->_bandsPanel.visible&&baseline.pixels==result->pixels
                    &&original.pixels!=baseline.pixels&&finer.pixels!=original.pixels
                    &&narrow.pixels!=finer.pixels&&quiet.pixels!=narrow.pixels&&[written isEqualToData:[self exportData:quiet format:0]];
                [self->_bandsPanel close];[self openDetailBands:nil];
                ok=ok&&[self finishSettings].bandRadius==settings.bandRadius&&[self finishSettings].bandCenter==settings.bandCenter;
                [self resetBands:nil];ok=ok&&pipe.render([self finishSettings]).pixels==baseline.pixels;
                puts(ok?"Detail Bands: Amount, Center, Radius, Denoise, close/reopen, TIFF and reset OK":"Detail Bands: FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(sliderResetSmoke&&!local){
                auto click=[](NSSlider *slider,double changed,double expected){
                    if(![slider isKindOfClass:ResettableSlider.class] || !slider.enabled)return false;
                    slider.doubleValue=changed;
                    NSEvent *event=[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                        location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:slider.window.windowNumber
                        context:nil eventNumber:0 clickCount:2 pressure:1.0];
                    [slider mouseDown:event];
                    return slider.doubleValue==expected;
                };
                self->_radius.integerValue=16;[self contrastMove:nil];
                bool ok=click(self->_deconvMix,17,100) && [self->_deconvMixValue.stringValue isEqualToString:@"100%"];
                ok=click(self->_keep,50,20) && !self->_useExact && ok;
                ok=click(self->_fine,70,0) && [self->_fineValue.stringValue isEqualToString:@"0%"] && ok;
                [self->_scalePopup selectItemAtIndex:1];[self scaleChanged:nil];
                ok=click(self->_pixfrac,50,78)&&[self->_pixfracValue.stringValue isEqualToString:@"0.78"]&&ok;
                ok=click(self->_radius,16,0)&&!self->_deconvMix.enabled&&ok;
                [self openFinalSharpen:nil];
                self->_finalAmount.integerValue=75; self->_finalMasking.integerValue=40; [self finalSharpenChanged:nil];
                ok=click(self->_finalAmount,75,0)&&self->_finalMasking.integerValue==40
                    &&[self->_finalAmountValue.stringValue isEqualToString:@"0%"]&&ok;
                ok=click(self->_finalMasking,40,0)&&ok;
                [self openColorMixer:nil];
                unsigned mixerCount=0;
                for(NSSlider *slider in self->_mixerControls){
                    slider.doubleValue=45;[self changeColorMixer:slider];
                    ok=click(slider,45,0)&&[self->_mixerReadouts[slider.tag].stringValue isEqualToString:@"0"]&&ok;
                    ++mixerCount;
                }
                ok=ok&&mixerCount==21;
                puts(ok?"Slider double-click: Amount, Masking, Mix, Fine, selection and all 21 mixer controls OK":"Slider double-click: FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(claheSmoke&&!local){
                using namespace planetary::finish;
                [self openDetailBands:nil];auto initialSettings=[self finishSettings];auto baseline=self->_pipeline->render(initialSettings);
                bool ok=initialSettings.claheAmount==0&&initialSettings.claheScale==12.5&&initialSettings.claheLimit==2&&initialSettings.claheBalance==.5f;
                self->_claheAmount.doubleValue=25;[self->_claheAmount sendAction:self->_claheAmount.action to:self];
                auto center=[self finishSettings];auto mid=self->_pipeline->render(center);ok=ok&&center.claheBalance==.5f&&mid.pixels!=baseline.pixels;
                auto bandView=self->_bandsPanel.contentView;[bandView layoutSubtreeIfNeeded];[bandView displayIfNeeded];
                auto bitmap=[bandView bitmapImageRepForCachingDisplayInRect:bandView.bounds];if(bitmap){[bandView cacheDisplayInRect:bandView.bounds toBitmapImageRep:bitmap];[[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"/tmp/CLAHE-RC15-DetailBands.png" atomically:YES];}
                self->_claheBalance.doubleValue=-100;[self->_claheBalance sendAction:self->_claheBalance.action to:self];auto left=[self finishSettings];auto luma=self->_pipeline->render(left);ok=ok&&left.claheBalance==0&&luma.pixels!=mid.pixels;
                self->_claheBalance.doubleValue=100;[self->_claheBalance sendAction:self->_claheBalance.action to:self];auto right=[self finishSettings];auto chroma=self->_pipeline->render(right);ok=ok&&right.claheBalance==1&&chroma.pixels!=luma.pixels;
                auto exportRight=[self finishedExport:*result reference:self->_stackReference settings:right format:0 crop:planetary::stack::Crop{}];ok=ok&&[exportRight isEqualToData:[self exportData:chroma format:0]]&&self->_beforeAfter.enabled;
                self->_claheBalance.doubleValue=30;self->_claheScale.doubleValue=40;self->_claheLimit.doubleValue=6;[self->_claheLimit sendAction:self->_claheLimit.action to:self];
                auto changed=self->_pipeline->render([self finishSettings]);auto full=[self snapshotPreset];auto portable=[self snapshotPortablePreset];ok=ok&&[portable[@"sliders"][@"claheBalance"] intValue]==30;
                auto path=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"CLAHE-Balance-UI-Smoke.psproj"]];
                ok=ok&&[self writeProject:path]&&[self readProject:path]&&[[self snapshotPreset] isEqual:full]&&self->_pipeline->render([self finishSettings]).pixels==changed.pixels;
                printf("CLAHE Balance core UI & project roundtrip: %s\n",ok?"PASS":"FAIL");fflush(stdout);
                self->_presetTestURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"CLAHE-Balance-Preset-%@.plist",NSUUID.UUID.UUIDString]]];
                [self openPresets:nil];self->_claheAmount.doubleValue=25;self->_claheBalance.doubleValue=30;self->_claheScale.doubleValue=40;self->_claheLimit.doubleValue=6;[self bandChanged:nil];
                ok=ok&&[self saveNewProcessingPreset:@"CLAHE Balance Disposable"];auto row=self->_presetRows.lastObject;
                ok=ok&&[row[@"state"][@"sliders"][@"claheBalance"] intValue]==30&&[row[@"state"][@"sliders"][@"claheAmount"] intValue]==25;
                self->_claheAmount.doubleValue=44;self->_claheBalance.doubleValue=-20;[self bandChanged:nil];ok=ok&&[self replacePresetRow:row];row=self->_presetRows.lastObject;
                ok=ok&&[row[@"state"][@"sliders"][@"claheBalance"] intValue]==-20&&[row[@"state"][@"sliders"][@"claheAmount"] intValue]==44;
                [self->_presetPicker selectItemAtIndex:self->_presetRows.count-1];self->_presetStrength.doubleValue=50;
                self->_claheAmount.doubleValue=11;self->_claheBalance.doubleValue=70;self->_claheScale.doubleValue=22;self->_claheLimit.doubleValue=3;
                self->_presetScope.selectedSegment=1;[self applyPreset:nil];ok=ok&&self->_claheAmount.doubleValue==11&&self->_claheBalance.doubleValue==70&&self->_claheScale.doubleValue==22&&self->_claheLimit.doubleValue==3;
                self->_presetScope.selectedSegment=0;[self applyPreset:nil];ok=ok&&self->_claheAmount.doubleValue==22&&self->_claheBalance.doubleValue==-20&&self->_claheScale.doubleValue==40&&self->_claheLimit.doubleValue==6;
                printf("CLAHE Balance preset Add/Update/both scopes: %s\n",ok?"PASS":"FAIL");fflush(stdout);
                auto legacy=[full mutableCopy];auto sliders=[full[@"sliders"] mutableCopy];[sliders removeObjectForKey:@"claheBalance"];sliders[@"claheLuma"]=@YES;sliders[@"claheChroma"]=@NO;legacy[@"sliders"]=sliders;
                ok=ok&&[self applyPresetState:legacy]&&[self finishSettings].claheBalance==0;sliders[@"claheLuma"]=@NO;sliders[@"claheChroma"]=@YES;
                ok=ok&&[self applyPresetState:legacy]&&[self finishSettings].claheBalance==1;sliders[@"claheLuma"]=@YES;
                ok=ok&&[self applyPresetState:legacy]&&[self finishSettings].claheBalance==.5f;sliders[@"claheLuma"]=@NO;sliders[@"claheChroma"]=@NO;
                ok=ok&&[self applyPresetState:legacy]&&[self finishSettings].claheAmount==0;
                [sliders removeObjectForKey:@"claheLuma"];[sliders removeObjectForKey:@"claheChroma"];[sliders removeObjectForKey:@"claheAmount"];[sliders removeObjectForKey:@"claheScale"];[sliders removeObjectForKey:@"claheLimit"];
                ok=ok&&[self applyPresetState:legacy]&&[self finishSettings].claheAmount==0&&[self finishSettings].claheBalance==.5f;
                [self resetBands:nil];ok=ok&&self->_claheAmount.doubleValue==0&&self->_claheBalance.doubleValue==0&&self->_claheScale.doubleValue==12.5&&self->_claheLimit.doubleValue==2;
                printf("CLAHE Balance slider, endpoints, center, TIFF, portable recipe, project, reset, legacy modes: %s\n",ok?"PASS":"FAIL");fflush(stdout);exit(ok?0:1);
            }
            if(ortonSmoke&&!local){
                using namespace planetary::finish;
                Pipeline pipe(*result,self->_stackReference);
                Settings initialSettings;initialSettings.finishAmount=.12f;initialSettings.blackPoint=.008f;
                auto baseline=pipe.render(initialSettings);
                auto zero=initialSettings;zero.ortonRadius=24;
                bool ok=pipe.render(zero).pixels==baseline.pixels;
                [self openFinalSharpen:nil];
                self->_finalAmount.integerValue=12;self->_black.doubleValue=.8;
                self->_ortonAmount.integerValue=25;self->_ortonRadius.integerValue=6;
                [self->_ortonAmount sendAction:self->_ortonAmount.action to:self];
                auto settings=[self finishSettings];auto changed=self->_pipeline->render(settings);
                auto noEffect=settings;noEffect.ortonAmount=0;auto off=self->_pipeline->render(noEffect);
                size_t black=0,blackChanged=0,lit=0,differ=0;double sum=0,absSum=0;
                for(size_t j=0;j<off.pixels.size();j+=3){
                    const auto src=&off.pixels[j], dst=&changed.pixels[j];bool delta=src[0]!=dst[0]||src[1]!=dst[1]||src[2]!=dst[2];
                    if(src[0]==0&&src[1]==0&&src[2]==0){black++;blackChanged+=delta;}
                    if(src[1]>8000){lit++;differ+=delta;sum+=int(dst[1])-int(src[1]);absSum+=std::abs(int(dst[1])-int(src[1]));}
                }
                auto radiusChanged=settings;radiusChanged.ortonRadius=18;
                auto exp=[self finishedExport:*result reference:self->_stackReference settings:settings format:0 crop:planetary::stack::Crop{}];
                auto snapshot=[self snapshotPreset];auto portable=[self snapshotPortablePreset];
                ok=ok&&settings.ortonAmount==.25f&&settings.ortonRadius==6&&[self->_ortonAmountValue.stringValue isEqual:@"25%"]&&[self->_ortonRadiusValue.stringValue isEqual:@"6 px"]&&black>0&&blackChanged==0&&lit>0&&differ>lit/2&&sum>0&&self->_pipeline->render(radiusChanged).pixels!=changed.pixels&&[exp isEqualToData:[self exportData:changed format:0]]&&!portable[@"sliders"][@"ortonAmount"]&&!portable[@"sliders"][@"ortonRadius"];
                NSString *target=[initial.lastPathComponent hasPrefix:@"Saturn"]?@"Saturn":@"Jupiter";
                auto baseURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Orton-%@-base.tiff",target]]];
                auto changedURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Orton-%@-25.tiff",target]]];
                [[self exportData:off format:0] writeToURL:baseURL atomically:YES];[exp writeToURL:changedURL atomically:YES];
                auto proj=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Orton-%@-roundtrip.psproj",target]]];
                ok=ok&&[self writeProject:proj]&&[self readProject:proj]&&[[self snapshotPreset] isEqual:snapshot]&&self->_pipeline->render([self finishSettings]).pixels==changed.pixels;
                auto legacy=[snapshot mutableCopy];auto sliders=[snapshot[@"sliders"] mutableCopy];[sliders removeObjectForKey:@"ortonAmount"];[sliders removeObjectForKey:@"ortonRadius"];legacy[@"sliders"]=sliders;
                ok=ok&&[self applyPresetState:legacy]&&[self finishSettings].ortonAmount==0&&[self finishSettings].ortonRadius==6&&self->_pipeline->render([self finishSettings]).pixels==off.pixels;
                // Exercise the real Add/Update and scope actions using a disposable preset file.
                self->_presetTestURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Orton-Preset-%@.plist",NSUUID.UUID.UUIDString]]];
                [self openPresets:nil];self->_ortonAmount.integerValue=31;self->_ortonRadius.integerValue=11;[self finalSharpenChanged:nil];
                auto thumb=[self presetThumbnail];self->_ortonAmount.integerValue=80;[self finalSharpenChanged:nil];
                ok=ok&&[thumb isEqualToData:[self presetThumbnail]];
                self->_ortonAmount.integerValue=31;[self finalSharpenChanged:nil];
                ok=ok&&[self saveNewProcessingPreset:@"Orton smoke disposable"];
                auto row=self->_presetRows.lastObject;ok=ok&&!row[@"state"][@"sliders"][@"ortonAmount"]&&!row[@"state"][@"sliders"][@"ortonRadius"];
                self->_ortonAmount.integerValue=45;self->_ortonRadius.integerValue=14;[self finalSharpenChanged:nil];
                ok=ok&&[self replacePresetRow:row];row=self->_presetRows.lastObject;
                ok=ok&&!row[@"state"][@"sliders"][@"ortonAmount"]&&!row[@"state"][@"sliders"][@"ortonRadius"];
                auto existing=[row mutableCopy];auto existingState=[row[@"state"] mutableCopy];auto oldSliders=[existingState[@"sliders"] mutableCopy];oldSliders[@"ortonAmount"]=@99;oldSliders[@"ortonRadius"]=@24;oldSliders[@"sat"]=@20;existingState[@"sliders"]=oldSliders;existing[@"state"]=existingState;self->_presetRows[self->_presetRows.count-1]=existing;
                [self->_presetPicker selectItemAtIndex:self->_presetRows.count-1];self->_presetStrength.doubleValue=50;
                for(int scope=0;scope<2;scope++){self->_presetScope.selectedSegment=scope;self->_ortonAmount.integerValue=45;self->_ortonRadius.integerValue=14;[self applyPreset:nil];ok=ok&&self->_ortonAmount.integerValue==45&&self->_ortonRadius.integerValue==14&&self->_sat.integerValue==10;}
                ok=ok&&[existingState[@"sliders"][@"ortonAmount"] intValue]==99;
                [self resetAllProcessing:nil];ok=ok&&self->_ortonAmount.integerValue==0&&self->_ortonRadius.integerValue==6;
                printf("Orton %s %dx%d: zero identity, black %zu changed %zu, lit %zu changed %zu, mean green increase %.2f mean abs %.2f; radius, UI, TIFF, portable recipe, project and legacy roundtrip: %s\n",target.UTF8String,result->w,result->h,black,blackChanged,lit,differ,sum/std::max<size_t>(1,lit),absSum/std::max<size_t>(1,lit),ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
            }
            if(finalSharpenSmoke&&!local){
                using namespace planetary::finish;
                Pipeline pipe(*result,self->_stackReference);
                Settings s;s.curves[0].points={{0,0},{.4f,.48f},{1,1}};s.blackPoint=.008f;
                auto base=pipe.render(s);
                s.finishMasking=1.f;bool ok=pipe.render(s).pixels==base.pixels;
                s.finishAmount=.65f;s.finishMasking=0;auto all=pipe.render(s);
                s.finishMasking=.85f;auto edges=pipe.render(s);
                double ungated=0,gated=0;
                for(size_t j=0;j<edges.pixels.size();j++){
                    ungated+=std::abs(int(all.pixels[j])-int(base.pixels[j]));
                    gated+=std::abs(int(edges.pixels[j])-int(base.pixels[j]));
                }
                ok=ok&&gated>0&&gated<ungated;
                const auto before=[self->_image imageRect];
                [self openFinalSharpen:nil];
                self->_finalAmount.integerValue=65;self->_finalMasking.integerValue=85;[self finalSharpenChanged:nil];
                auto ui=[self finishSettings];
                self->_finalAmount.integerValue=100;self->_finalMasking.integerValue=0;
                [self->_finalAmount sendAction:self->_finalAmount.action to:self];
                const auto maxUI=[self finishSettings];
                auto extreme=pipe.render(maxUI);
                const auto disk=self->_stackReference;
                size_t visible=0,interior=0;
                for(int y=0;y<result->h;++y)for(int x=0;x<result->w;++x){
                    if(std::hypot((x-disk.cx)/disk.rx,(y-disk.cy)/disk.ry)>.85)continue;
                    const size_t j=(size_t(y)*result->w+x)*3;
                    ++interior;
                    if(std::abs(int(extreme.pixels[j+1])-int(result->pixels[j+1]))>=257)++visible;
                }
                printf("Preview strength: %zu / %zu inner-disk pixels differ by at least 1 level of 8-bit green at 100%%.\n",visible,interior);
                ok=ok&&maxUI.finishAmount==1&&self->_beforeAfter.enabled&&interior>0&&visible>interior/2;
                self->_finalAmount.integerValue=65;self->_finalMasking.integerValue=85;[self finalSharpenChanged:nil];
                auto expected=[self exportData:pipe.render(ui) format:0];
                auto written=[self finishedExport:*result reference:self->_stackReference settings:ui format:0 crop:planetary::stack::Crop{}];
                ok=ok&&ui.finishAmount==.65f&&ui.finishMasking==.85f&&[written isEqualToData:expected]
                    &&NSEqualRects(before,[self->_image imageRect]);
                [self->_finalSharpPanel close];[self openFinalSharpen:nil];
                ok=ok&&self->_finalAmount.integerValue==65&&self->_finalMasking.integerValue==85;
                puts(ok?"Final Sharpen: zero identity, edge mask reduces total boost, preview/export and persistence OK":"Final Sharpen: FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(colorCurvesSmoke&&!local){
                using namespace planetary::finish;
                [self openCurves:nil];
                auto graph=self->_curvesGraph;
                auto place=[&](CGFloat x,CGFloat y){
                    NSRect rect=[graph plot];
                    NSPoint pos=[graph convertPoint:NSMakePoint(NSMinX(rect)+x*NSWidth(rect),NSMinY(rect)+y*NSHeight(rect)) toView:nil];
                    [graph mouseDown:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:pos modifierFlags:0
                        timestamp:0 windowNumber:self->_curvesPanel.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1]];
                };
                Pipeline pipe(*result,self->_stackReference);
                const auto clean=pipe.render([self finishSettings]);
                self->_curvesMode.selectedSegment=4;[self changeCurveMode:nil];place(.25,.55);
                const auto chroma=pipe.render([self finishSettings]);
                self->_curvesMode.selectedSegment=5;[self changeCurveMode:nil];place(.2,.8);place(.75,.2);
                const auto settings=[self finishSettings];
                const auto both=pipe.render(settings);
                auto written=[self finishedExport:*result reference:self->_stackReference settings:settings format:0 crop:planetary::stack::Crop{}];
                bool ok=clean.pixels==result->pixels&&chroma.pixels!=clean.pixels&&both.pixels!=chroma.pixels
                    &&[written isEqualToData:[self exportData:both format:0]]
                    &&settings.curves[5].points.size()==4&&settings.curves[5].points[1].y>settings.curves[5].points[2].y;
                std::array<float,ToneCurve::steps+1> lut;
                settings.curves[5].makeTable(lut);
                std::array<uint16_t,3> gray={26000,26000,26000},shadow={19000,14000,12000},high={55000,50000,48000};
                ToneCurve::applyColor(gray,nullptr,&lut);ToneCurve::applyColor(shadow,nullptr,&lut);ToneCurve::applyColor(high,nullptr,&lut);
                ok=ok&&gray==std::array<uint16_t,3>{26000,26000,26000}&&shadow[0]-shadow[2]>7000&&high[0]-high[2]<7000;
                [self->_curvesPanel close];[self openCurves:nil];
                ok=ok&&[self finishSettings].curves[5].points==settings.curves[5].points;
                [self resetCurves:nil];
                ok=ok&&![self curvesActive]&&pipe.render([self finishSettings]).pixels==clean.pixels;
                puts(ok?"Chroma and Saturation: live, independent, neutral-safe, persistent, TIFF and reset OK":"Color curves: FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(curvesSmoke&&!local){
                using namespace planetary::finish;
                auto before=[self->_image imageRect];
                auto frame=self->_win.frame;
                [self openCurves:nil];
                auto graph=self->_curvesGraph;
                auto place=[&](CGFloat x,CGFloat y){
                    NSRect rect=[graph plot];
                    NSPoint pos=[graph convertPoint:NSMakePoint(NSMinX(rect)+x*NSWidth(rect),NSMinY(rect)+y*NSHeight(rect)) toView:nil];
                    [graph mouseDown:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:pos modifierFlags:0
                        timestamp:0 windowNumber:self->_curvesPanel.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1]];
                };
                place(.45,.58);
                self->_curvesMode.selectedSegment=3;[self changeCurveMode:nil];
                place(.55,.45);
                bool overlays=[graph referenceChannels]==1u;
                self->_curvesMode.selectedSegment=1;[self changeCurveMode:nil];
                overlays=overlays&&[graph referenceChannels]==((1u<<0)|(1u<<3));
                self->_curvesMode.selectedSegment=5;[self changeCurveMode:nil];
                overlays=overlays&&[graph referenceChannels]==0;
                self->_curvesMode.selectedSegment=3;[self changeCurveMode:nil];
                auto settings=[self finishSettings];
                Pipeline pipe(*result,self->_stackReference);
                auto out=pipe.render(settings);
                auto expected=[self exportData:out format:0];
                auto exported=[self finishedExport:*result reference:self->_stackReference settings:settings format:0 crop:planetary::stack::Crop{}];
                bool ok=overlays&&settings.curves[0].active()&&settings.curves[3].active()&&!settings.curves[1].active()&&
                    self->_curvesPanel.visible&&NSEqualRects(before,[self->_image imageRect])&&NSEqualRects(frame,self->_win.frame)
                    &&out.pixels!=result->pixels&&[exported isEqualToData:expected];
                std::array<float,ToneCurve::steps+1> lut;
                settings.curves[0].makeTable(lut);
                ok=ok&&std::is_sorted(lut.begin(),lut.end())&&lut.front()==0&&lut.back()==1;
                std::array<uint16_t,3> gray={26000,26000,26000};
                ToneCurve::apply(gray,lut);
                ok=ok&&gray[0]>26000&&gray[0]==gray[1]&&gray[1]==gray[2];
                [self->_curvesPanel close];[self openCurves:nil];
                ok=ok&&[self finishSettings].curves[3].points==settings.curves[3].points;
                auto drag=[&](CGFloat x,CGFloat y){
                    NSRect rect=[graph plot];
                    NSPoint pos=[graph convertPoint:NSMakePoint(NSMinX(rect)+x*NSWidth(rect),NSMinY(rect)+y*NSHeight(rect)) toView:nil];
                    [graph mouseDragged:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDragged location:pos modifierFlags:0
                        timestamp:0 windowNumber:self->_curvesPanel.windowNumber context:nil eventNumber:2 clickCount:1 pressure:1]];
                };
                place(0,0);drag(.08,.02);
                place(1,1);drag(.91,.97);
                auto endpoints=[self finishSettings].curves[3];
                endpoints.makeTable(lut);
                ok=ok&&endpoints.points.front().x>.07f&&endpoints.points.back().x<.92f&&
                    lut.front()>.01f&&lut.back()<.98f&&std::is_sorted(lut.begin(),lut.end());
                [self resetCurves:nil];
                ok=ok&&![self curvesActive]&&[graph referenceChannels]==0&&pipe.render([self finishSettings]).pixels==result->pixels;
                printf("Curves: channel overlays, independent edits, neutral gray, no tonal reversal, preview, TIFF and reset: %s\n",ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(colorMixerSmoke&&!local){
                using namespace planetary::finish;
                ColorMixer localMixer;localMixer.values[1][1]=.55f;localMixer.values[2][2]=.35f;
                std::array<uint16_t,3> neutral={35000,35000,35000},cold={9000,23000,43000},orange={45000,35625,7500};
                const auto n=neutral,c=cold,o=orange;
                localMixer.apply(neutral);localMixer.apply(cold);localMixer.apply(orange);
                auto before=[self->_image imageRect];
                auto beforeFrame=self->_win.frame;
                [self openColorMixer:nil];
                self->_mixerControls[4].integerValue=55;[self changeColorMixer:self->_mixerControls[4]];
                self->_mixerControls[8].integerValue=35;[self changeColorMixer:self->_mixerControls[8]];
                auto settings=[self finishSettings];
                Pipeline p(*result,self->_stackReference);
                auto adjusted=p.render(settings);
                auto old=p.render({});
                auto expected=[self exportData:adjusted format:0];
                auto exportImage=[self finishedExport:*result reference:self->_stackReference settings:settings format:0 crop:planetary::stack::Crop{}];
                bool ok=neutral==n&&cold==c&&orange!=o&&adjusted.pixels!=old.pixels&&old.pixels==result->pixels
                    &&self->_mixerControls.count==21&&self->_mixerPanel.visible&&NSEqualRects(before,[self->_image imageRect])
                    &&NSEqualRects(beforeFrame,self->_win.frame)&&[exportImage isEqualToData:expected];
                [self->_mixerPanel close];
                ok=ok&&!self->_mixerPanel.visible&&[self finishSettings].mixer.values==settings.mixer.values;
                [self openColorMixer:nil];
                ok=ok&&self->_mixerControls[4].integerValue==55&&self->_mixerControls[8].integerValue==35;
                [self resetColorMixer:nil];
                ok=ok&&![self finishSettings].mixer.active()&&p.render([self finishSettings]).pixels==old.pixels;
                printf("Jupiter Color Mixer: seven bands, gray/cold protection, close/reopen, unchanged preview geometry, TIFF and reset: %s\n",ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(deconvMixSmoke&&!local){
                using namespace planetary::finish;
                Pipeline p(*result,self->_stackReference);
                Settings z;z.radiusTenths=16;z.deconvolutionMixPercent=0;
                auto bypass=p.render(z);
                z.deconvolutionMixPercent=100;auto full=p.render(z);
                z.deconvolutionMixPercent=20;auto light=p.render(z);
                bool ok=bypass.pixels==result->pixels&&full.pixels!=result->pixels&&light.pixels!=full.pixels;
                for(size_t k=0;k<light.pixels.size();++k)
                    ok=ok&&light.pixels[k]==(uint32_t(result->pixels[k])*80+uint32_t(full.pixels[k])*20+50)/100;
                Settings fine;fine.fine=.6f;auto fineOnly=p.render(fine);
                z.fine=fine.fine;
                Pipeline afterBlend(light,self->_stackReference);
                ok=ok&&p.render(z).pixels==afterBlend.render(fine).pixels;
                z.deconvolutionMixPercent=0;
                ok=ok&&p.render(z).pixels==fineOnly.pixels;
                auto beforeControl=[self->_image imageRect];
                self->_radius.integerValue=16;self->_deconvMix.integerValue=20;[self contrastMove:nil];
                auto ui=[self finishSettings];
                auto bytes=[self finishedExport:*result reference:self->_stackReference settings:ui format:0 crop:planetary::stack::Crop{}];
                auto expected=[self exportData:light format:0];
                ok=ok&&self->_deconvMix.enabled&&[self->_deconvMixValue.stringValue isEqualToString:@"20%"]
                    &&NSEqualRects(beforeControl,[self->_image imageRect])&&[bytes isEqualToData:expected];
                self->_radius.integerValue=70;self->_deconvMix.integerValue=100;[self contrastMove:nil];
                auto oldLimit=p.render([self finishSettings]);
                self->_radius.integerValue=140;[self contrastMove:nil];
                const auto maxSet=[self finishSettings];
                auto newLimit=p.render(maxSet);
                auto maxTIFF=[self finishedExport:*result reference:self->_stackReference settings:maxSet format:0 crop:planetary::stack::Crop{}];
                ok=ok&&maxSet.radiusTenths==140&&[self->_radiusValue.stringValue isEqualToString:@"14.0 px"]
                    &&newLimit.pixels!=oldLimit.pixels&&[maxTIFF isEqualToData:[self exportData:newLimit format:0]];
                printf("Saturn Wiener: mix, wavelets, 7.0 vs 14.0 px and TIFF: %s\n",ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(maskSmoke){
                using namespace planetary;
                auto d=self->_stackReference;
                finish::Pipeline pipe(*result,d);
                finish::Settings t;t.contrast=.2;t.fine=.85;t.medium=.7;t.radiusTenths=16;
                auto full=pipe.render(t);
                size_t outsideOld=0;
                for(size_t j=0;j<full.pixels.size()/3;j++)
                    if(std::hypot((j%full.w-d.cx)/d.rx,(j/full.w-d.cy)/d.ry)>1.03&&result->pixels[3*j]>6000&&
                       full.pixels[3*j]!=result->pixels[3*j])outsideOld++;
                self->_crop={.15,.17,.85,.86,true};self->_flipH.state=NSControlStateValueOn;
                [self showStackResult];[self toggleMask:nil];
                [self->_image setCropSelection:{.18,.25,.83,.76,true}];
                self->_maskAngle.doubleValue=33;[self maskRotate:nil];[self applyMask:nil];
                t.mask=self->_detailMask;auto m=t.mask;
                auto masked=pipe.render(t);
                size_t outside=0,inside=0;
                for(size_t j=0;j<full.pixels.size()/3;j++){
                    double dx=j%full.w+.5-m.x,dy=j/full.w+.5-m.y,cs=std::cos(m.angle),sn=std::sin(m.angle);
                    double rho=std::hypot((cs*dx+sn*dy)/m.rx,(-sn*dx+cs*dy)/m.ry);
                    if(rho>1.001&&masked.pixels[3*j]!=result->pixels[3*j])outside++;
                    if(rho<.6&&masked.pixels[3*j]==full.pixels[3*j]&&full.pixels[3*j]!=result->pixels[3*j])inside++;
                }
                auto exported=[self finishedExport:*result reference:d settings:t format:0 crop:self->_crop flipH:YES flipV:NO];
                auto region=stack::cropRegion(*result,self->_crop);
                auto work=stack::cropped(*result,self->_crop);
                finish::Pipeline roi(work,d,region.x0,region.y0,result->w,result->h);
                auto expected=[self exportData:stack::oriented(roi.render(t),{},true,false) format:0];
                [self clearMask:nil];
                bool ok=outsideOld>50&&outside==0&&inside>100&&m.active()&&std::abs(m.angle+.57596)<.001&&
                    [exported isEqualToData:expected]&&!self->_detailMask.active();
                printf("Saturn: %zu bright pixels outside old ellipse processed, %zu masked exterior changed, %zu interior; TIFF and reset: %s\n",outsideOld,outside,inside,ok?"OK":"FAIL");
                exit(ok?0:1);
            }
            if(orientationSmoke){
                using namespace planetary::stack;
                auto raw=[self exportData:*result format:0];
                auto imageBytes=[&](BOOL h,BOOL v,Crop crop){
                    return [self finishedExport:*result reference:self->_stackReference settings:planetary::finish::Settings{} format:0 crop:crop flipH:h flipV:v];
                };
                auto base=imageBytes(NO,NO,{});
                auto h=imageBytes(YES,NO,{}),v=imageBytes(NO,YES,{}),hv=imageBytes(YES,YES,{});
                auto samples=[](NSData *d,size_t j){auto p=static_cast<const uint8_t*>(d.bytes)+164+j*6;return std::array<uint8_t,6>{p[0],p[1],p[2],p[3],p[4],p[5]};};
                bool ok=[base isEqualToData:raw]&&![h isEqualToData:v]&&![hv isEqualToData:base];
                for(int y=0;y<result->h;y+=17)for(int x=0;x<result->w;x+=17){
                    size_t j=y*result->w+x,a=y*result->w+result->w-1-x,b=(result->h-1-y)*result->w+x,c=(result->h-1-y)*result->w+result->w-1-x;
                    ok=ok&&samples(h,j)==samples(base,a)&&samples(v,j)==samples(base,b)&&samples(hv,j)==samples(base,c);
                }
                [self->_flipH performClick:nil];[self->_flipV performClick:nil];[self toggleCrop:nil];
                ok=ok&&self->_image.cropMode&&!self->_flipH.enabled&&!self->_flipV.enabled;
                Crop drawn{.125,.25,.5,.75,true};
                [self->_image setCropSelection:drawn];[self->_applyCrop performClick:nil];
                ok=ok&&self->_crop.active&&self->_crop.l==.5&&self->_crop.r==.875
                    &&[self->_image previewBits]==16&&self->_flipH.enabled&&self->_flipV.enabled;
                auto croppedHV=imageBytes(YES,YES,self->_crop);
                auto allHV=imageBytes(YES,YES,{});
                for(int y=0;y<212;y+=17)for(int x=0;x<246;x+=17)
                    ok=ok&&samples(croppedHV,y*246+x)==samples(allHV,(106+y)*656+82+x);
                ok=ok&&[[self exportData:*result format:0] isEqualToData:raw];
                printf("Flip H, V and both: exact 16-bit pixel mappings, visual crop and unchanged raw export: %s\n",ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(pixfracSmoke){
                bool visible=!self->_pixfrac.hidden&&self->_pixfrac.enabled;
                bool ok=visible&&result->w==984&&result->h==636&&result->count==240&&result->scale==1.5f&&std::abs(result->pixfrac-pixfrac)<1e-6;
                if(!ok)exit(1);
                if(!self->_pixfracBaseline){
                    if(std::abs(pixfrac-.78f)>1e-6)exit(1);
                    self->_pixfracBaseline=result;self->_pixfrac.integerValue=55;
                    [self pixfracChanged:nil];[self computeStack:self->_stackButton];return;
                }
                size_t changed=0;
                for(size_t j=0;j<result->pixels.size();j++)if(result->pixels[j]!=self->_pixfracBaseline->pixels[j])changed++;
                ok=changed>1000&&std::abs(pixfrac-.55f)<1e-6;
                [self->_scalePopup selectItemAtIndex:0];[self scaleChanged:nil];ok=ok&&self->_pixfrac.hidden&&!self->_pixfrac.enabled;
                printf("Pixfrac 0.78 versus 0.55 at 1.5x with 240 frames: %zu RGB samples differ; hidden at native scale: %s\n",changed,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1); 
            }
            if(alignmentSmoke){
                if(!local){
                    if(result->local||result->count!=1875||self->_alignment.indexOfSelectedItem!=0)exit(1);
                    self->_exact.integerValue=240;[self changeExact:self->_exact];
                    [self->_scalePopup selectItemAtIndex:2];[self->_alignment selectItemAtIndex:1];
                    [self alignmentChanged:self->_alignment];
                    if(self->_scalePopup.enabled||self->_scalePopup.indexOfSelectedItem!=0)exit(1);
                    [self computeStack:self->_stackButton];return;
                }
                bool ok=result->local&&result->count==240&&result->accepted>0&&result->scale==1.f
                    &&[self->_viewLabel.stringValue containsString:@"local stack"]&&self->_alignment.numberOfItems==2;
                printf("Direct Global 1875 then Local %zu, %u local matches, native limit: %s\n",result->count,result->accepted,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(cropSmoke&&!local){
                auto original=result->pixels;
                [self toggleCrop:nil];
                auto r=[self->_image imageRect];
                auto a=[self->_image convertPoint:NSMakePoint(NSMinX(r)+r.size.width*.25,NSMaxY(r)-r.size.height*.125) toView:nil];
                auto b=[self->_image convertPoint:NSMakePoint(NSMinX(r)+r.size.width*.75,NSMaxY(r)-r.size.height*.625) toView:nil];
                auto ev=[&](NSEventType type,NSPoint p){return [NSEvent mouseEventWithType:type location:p modifierFlags:0 timestamp:0 windowNumber:self->_win.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];};
                [self->_image mouseDown:ev(NSEventTypeLeftMouseDown,a)];
                [self->_image mouseDragged:ev(NSEventTypeLeftMouseDragged,b)];
                [self->_image mouseUp:ev(NSEventTypeLeftMouseUp,b)];
                bool staged=self->_image.cropMode&&!self->_crop.active&&self->_applyCrop.enabled&&[self->_image image].size.width==656;
                auto handle=[self->_image convertPoint:NSMakePoint(NSMinX(r)+r.size.width*.875,NSMaxY(r)-r.size.height*.625) toView:nil];
                [self->_image mouseDown:ev(NSEventTypeLeftMouseDown,b)];
                [self->_image mouseDragged:ev(NSEventTypeLeftMouseDragged,handle)];
                [self->_image mouseUp:ev(NSEventTypeLeftMouseUp,handle)];
                staged=staged&&!self->_crop.active&&[self->_image cropSelection].r>.87;
                [self->_applyCrop performClick:nil];
                const auto crop=self->_crop;
                const auto sub=planetary::stack::cropped(*result,crop);
                NSData *encoded=[self finishedExport:*result reference:self->_stackReference settings:planetary::finish::Settings{} format:0 crop:crop];
                NSData *unaltered=[self exportData:*result format:0];
                NSBitmapImageRep *im=[NSBitmapImageRep imageRepWithData:encoded],*full=[NSBitmapImageRep imageRepWithData:unaltered];
                auto pixels=[self->_image image].size;
                bool ok=staged&&crop.active&&!self->_image.cropMode&&pixels.width==410&&pixels.height==212
                    &&im.pixelsWide==410&&im.pixelsHigh==212&&im.bitsPerSample==16
                    &&full.pixelsWide==656&&full.pixelsHigh==424&&result->pixels==original
                    &&sub.pixels[0]==original[(size_t(53)*656+164)*3];
                [self clearCrop:nil];ok=ok&&!self->_crop.active&&[self->_image image].size.width==656;
                printf("Mouse crop: %ldx%ld %ld-bit TIFF, raw %ldx%ld unchanged, reset: %s\n",(long)im.pixelsWide,(long)im.pixelsHigh,(long)im.bitsPerSample,(long)full.pixelsWide,(long)full.pixelsHigh,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(noiseSmoke&&!local){
                using namespace planetary::finish;
                auto settings=[self finishSettings];
                settings.radiusTenths=16;settings.fine=.9f;
                auto base=self->_pipeline->render(settings);
                auto raw=result->pixels;
                self->_radius.integerValue=16;self->_fine.integerValue=90;self->_fineNoise.integerValue=100;
                [self contrastMove:nil];
                auto strong=[self finishSettings];
                auto reduced=self->_pipeline->render(strong);
                size_t changed=0,limb=0;
                for(size_t j=0;j<raw.size()/3;j++){
                    if(base.pixels[3*j]==reduced.pixels[3*j])continue;
                    changed++;
                    auto d=self->_stackReference;
                    if(std::hypot((j%result->w-d.cx)/d.rx,(j/result->w-d.cy)/d.ry)>=.97)limb++;
                }
                bool ok=changed>100&&limb==0&&strong.fineNoise==1.f&&self->_fineNoise.enabled&&[self->_fineNoiseValue.stringValue isEqualToString:@"100%"];
                self->_fineNoise.integerValue=0;[self contrastMove:nil];
                ok=ok&&self->_pipeline->render([self finishSettings]).pixels==base.pixels;
                strong.fine=0;
                auto noFine=self->_pipeline->render(strong);
                strong.fineNoise=0;
                ok=ok&&noFine.pixels!=self->_pipeline->render(strong).pixels&&raw==result->pixels;
                [self->_win setContentSize:NSMakeSize(930,640)];
                [self->_win.contentView layoutSubtreeIfNeeded];
                auto rect=[self->_fineNoise convertRect:self->_fineNoise.bounds toView:self->_win.contentView];
                ok=ok&&NSContainsRect(self->_win.contentView.bounds,rect)&&NSWidth(rect)>=180;
                printf("Fine Noise: %zu changed interior pixels, %zu at protected limb; zero restored, works without Fine, raw unchanged, UI %s\n",changed,limb,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(finishedSmoke&&!local){
                auto set=[self finishSettings];const auto ref=self->_stackReference;
                auto original=[self exportData:*result format:0];
                auto expected=planetary::finish::Pipeline(*result,ref).render(set);
                auto made=[self finishedExport:*result reference:ref settings:set format:0 crop:planetary::stack::Crop{}];
                auto expectedBytes=[self exportData:expected format:0];
                [self toggleContrast:nil];
                auto whileBefore=[self finishedExport:*result reference:ref settings:[self finishSettings] format:0 crop:planetary::stack::Crop{}];
                auto menu=[[NSApp.mainMenu itemWithTitle:@"File"].submenu itemWithTitle:@"Export Image…"];
                bool ok=menu&&[self validateMenuItem:menu]&&self->_saveFinished.enabled&&[made isEqualToData:expectedBytes]&&![made isEqualToData:original]&&[made isEqualToData:whileBefore]&&[[self exportData:*result format:0] isEqualToData:original];
                NSString *p=[NSTemporaryDirectory() stringByAppendingPathComponent:@"PS_finished_smoke.tiff"];
                ok=ok&&[made writeToFile:p atomically:YES];
                printf("Exported current finishing settings at 16 bit while showing Before; raw stack byte-identical: %s\n%s\n",ok?"OK":"FAIL",p.fileSystemRepresentation);
                fflush(stdout);exit(ok?0:1);
            }
            if(chainSmoke&&!local){
                using namespace planetary::finish;
                auto base=self->_pipeline->render({});
                bool ok=base.pixels==result->pixels;
                auto off=self->_pipeline->render({0,.20,.80,.70});
                auto just=self->_pipeline->render({16});
                auto chained=self->_pipeline->render({16,.20,.80,.70});
                Pipeline check(just,self->_stackReference);
                auto explicitStages=check.render({0,.20,.80,.70});
                auto repeatedZero=self->_pipeline->render({0,.20,.80,.70});
                ok=ok&&off.pixels!=chained.pixels&&just.pixels!=chained.pixels&&chained.pixels==explicitStages.pixels&&off.pixels==repeatedZero.pixels;
                auto view=[self->_image imageRect];self->_radius.integerValue=16;[self contrastMove:nil];
                ok=ok&&[self->_viewLabel.stringValue containsString:@"Wiener"];
                [self toggleContrast:nil];ok=ok&&[self->_viewLabel.stringValue containsString:@"BEFORE"]&&NSEqualRects(view,[self->_image imageRect]);
                [self->_win setContentSize:NSMakeSize(930,640)];
                [self->_win.contentView layoutSubtreeIfNeeded];
                auto original=[self->_image imageRect];
                auto bounds=self->_win.contentView.bounds;
                std::array<NSView*,13> controls={self->_slider,self->_keep,self->_stackButton,self->_saveStack,self->_radius,self->_contrast,self->_fine,self->_medium,self->_limb,self->_temp,self->_tint,self->_sat,self->_vib};
                for(auto control:controls){
                    NSRect rect=[control convertRect:control.bounds toView:self->_win.contentView];
                    ok=ok&&!control.isHidden&&control.window==self->_win&&NSContainsRect(bounds,rect);
                    if([control isKindOfClass:NSSlider.class]&&control!=self->_keep)ok=ok&&NSWidth(rect)>=180;
                }
                std::array<NSSlider*,4> color={self->_temp,self->_tint,self->_sat,self->_vib};
                for(auto control:color)ok=ok&&control.enabled;
                self->_tint.integerValue=36; self->_sat.integerValue=25;[self contrastMove:nil];
                ok=ok&&NSEqualRects(original,[self->_image imageRect])&&[self->_tintValue.stringValue isEqualToString:@"+36"]&&[self->_satValue.stringValue isEqualToString:@"+25"];
                auto fileMenu=[NSApp.mainMenu itemWithTitle:@"File"].submenu;
                auto save=[fileMenu itemWithTitle:@"Save Stack…"];auto open=[fileMenu itemWithTitle:@"Open Video…"];
                ok=ok&&save&&open&&[save.keyEquivalent isEqualToString:@"s"]&&[open.keyEquivalent isEqualToString:@"o"]&&[self validateMenuItem:save];
                printf("One view: all control groups visible, no tabs; full-width color sliders, minimum 930x640.\n");
                printf("Chain %zu frames: radius 0 passthrough, explicit Wiener then finisher identical, return to zero stable, GUI: %s\n",result->count,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(waveSmoke&&!local){
                size_t different=0, protectedChanged=0;
                for(size_t k=0;k<result->pixels.size()/3;k++){
                    auto a=self->_waveletMap.gain(k,.8,.7),b=self->_gaussMap.gain(k,.8,.7);
                    if(self->_contrastMap.at(*result,k,0,0,a)!=self->_contrastMap.at(*result,k,0,0,b)){
                        different++;
                        double x=k%result->w,y=k/result->w;
                        if(std::hypot((x-self->_stackReference.cx)/self->_stackReference.rx,(y-self->_stackReference.cy)/self->_stackReference.ry)>=.97)protectedChanged++;
                    }
                }
                auto initial=[self->_image imageRect];
                [self->_waveChoice performClick:nil];
                bool ok=self->_gaussian&&[self->_viewLabel.stringValue containsString:@"Gaussian"]&&NSEqualRects(initial,[self->_image imageRect])&&protectedChanged==0&&different>1000&&result->count==1875;
                [self->_waveChoice performClick:nil];ok=ok&&!self->_gaussian&&[self->_viewLabel.stringValue containsString:@"Spline"];
                printf("Wavelet A/B same 1875-frame stack: %zu distinct interior pixels, %zu altered protected pixels, Gaussian matched coefficients %.3f %.3f, result %s\n",different,protectedChanged,self->_gaussMap.matched[0],self->_gaussMap.matched[1],ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(exportSmoke&&!local){
                bool ok=true;
                for(int fmt=0;fmt<4;fmt++){
                    NSData *bytes=[self exportData:*result format:fmt];
                    NSString *name=[@"PS_stack_check" stringByAppendingPathExtension:[self fileExtensions][fmt]];
                    NSString *file=[NSTemporaryDirectory() stringByAppendingPathComponent:name];
                    ok=ok&&bytes.length>100&&[bytes writeToFile:file atomically:YES];
                    printf("EXPORT %s\n",file.fileSystemRepresentation);
                }
                fflush(stdout);exit(ok?0:1);
            }
            if(colorSmoke&&!local){
                using planetary::finish::Balance;
                std::array<uint16_t,3> gray={26000,26000,26000},zero={},warm=gray,magenta=gray,test=gray;
                Balance(0,0).apply(test);Balance(.50,0).apply(warm);Balance(0,.50).apply(magenta);Balance(1,1).apply(zero);
                auto Y=[](auto p){return .2126*p[0]+.7152*p[1]+.0722*p[2];};
                std::array<uint16_t,3> chroma={39000,27000,18000},saturated=chroma,mono=chroma;
                Balance(0,0,.5).apply(saturated);Balance(0,0,-1).apply(mono);
                std::array<uint16_t,3> quiet={30000,28000,25000},strong={50000,16000,6000},quietV=quiet,strongV=strong,neutralV=gray;
                Balance(0,0,0,1).apply(quietV);Balance(0,0,0,1).apply(strongV);Balance(0,0,0,1).apply(neutralV);
                bool ok=(quietV[0]-quietV[2]>1.5*(quiet[0]-quiet[2]))&&strongV==strong&&neutralV==gray&&std::abs(Y(quietV)-Y(quiet))<1&&(saturated[0]-saturated[2]>chroma[0]-chroma[2])&&mono[0]==mono[1]&&mono[1]==mono[2]&&std::abs(Y(saturated)-Y(chroma))<1&&test==gray&&zero==std::array<uint16_t,3>{}&&warm[0]>warm[2]&&magenta[0]>magenta[1]&&std::abs(Y(warm)-Y(gray))<1&&std::abs(Y(magenta)-Y(gray))<1;
                ok=ok&&result->count==1875&&self->_contrast.integerValue==20&&self->_fine.integerValue==80&&self->_medium.integerValue==70;
                self->_temp.integerValue=45;[self contrastMove:nil];self->_tint.integerValue=-30;[self contrastMove:nil];
                [self->_win.contentView layoutSubtreeIfNeeded];
                auto rt=[self->_temp convertRect:self->_temp.bounds toView:self->_win.contentView];
                auto ri=[self->_tint convertRect:self->_tint.bounds toView:self->_win.contentView];
                ok=ok&&self->_temp.enabled&&self->_tint.enabled&&NSWidth(rt)>65&&NSWidth(ri)>65&&NSContainsRect(self->_win.contentView.bounds,rt)&&NSContainsRect(self->_win.contentView.bounds,ri);
                auto rs=[self->_sat convertRect:self->_sat.bounds toView:self->_win.contentView];
                ok=ok&&self->_sat.enabled&&NSWidth(rs)>65&&NSContainsRect(self->_win.contentView.bounds,rs);
                self->_vib.integerValue=75;[self contrastMove:nil];
                auto rv=[self->_vib convertRect:self->_vib.bounds toView:self->_win.contentView];
                ok=ok&&self->_vib.enabled&&NSWidth(rv)>65&&NSContainsRect(self->_win.contentView.bounds,rv)&&[self->_vibValue.stringValue isEqualToString:@"75%"];
                [self toggleContrast:nil];ok=ok&&[self->_viewLabel.stringValue containsString:@"BEFORE"];
                printf("Color: %zu frames; 20/80/70; vibrance changes muted color but not neutral/strong; luma; real control bounds; before/after: %s\n",result->count,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(detailSmoke&&!local){
                double base=0,strong=0,unchanged=0;unsigned border=0;
                for(size_t j=0;j<result->pixels.size()/3;j++){
                    int x=j%result->w,y=j/result->w;
                    auto b=self->_waveletMap.band(0,j);
                    auto v=result->pixels[j*3];
                    auto old=self->_contrastMap.at(*result,j,0,0,b*6);
                    auto now=self->_contrastMap.at(*result,j,0,0,self->_waveletMap.gain(j,1,0));
                    base+=std::abs(int(old)-int(v));strong+=std::abs(int(now)-int(v));
                    float old60=.60f+5.f*std::pow((.60f-1.f/3)/(2.f/3),2);
                    unchanged+=std::abs(self->_waveletMap.gain(j,.60f,0)-b*old60);
                    if(now!=v&&std::hypot((x-self->_stackReference.cx)/self->_stackReference.rx,(y-self->_stackReference.cy)/self->_stackReference.ry)>=.97)border++;
                }
                bool exact=result->count==1762&&self->_kept==1762;
                bool ok=exact&&base>0&&strong/base>1.5&&unchanged<.001&&border==0;
                printf("47%% = %zu frames. Fine new/old at max %.2fx; difference at 60%% %.6g; protected pixels modified %u. Verdict %s\n",result->count,strong/std::max(1.,base),unchanged,border,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
            if(local&&startZoom){startZoom=false;self->_image.zoom=4;[self syncZoom];}
            if(!local && (initialZones||smoke)){initialZones=false;[self->_alignment selectItemAtIndex:1];[self alignmentChanged:nil];[self computeStack:self->_stackButton];return;}
            if(smoke){
                bool ok=local&&self->_globalResult&&result->count==240&&result->accepted>0&&result->pixels!=self->_globalResult->pixels;
                size_t changed=0, protectedChanged=0;
                for(size_t j=0;j<result->pixels.size()/3;j++){
                    int x=j%result->w,y=j/result->w;
                    auto old=result->pixels[j*3];
                    auto v=self->_contrastMap.at(*result,j,0,.7f);
                    if(self->_contrastMap.at(*result,j,0,0)!=old)ok=false;
                    if(v!=old){changed++;if(std::hypot((x-self->_stackReference.cx)/self->_stackReference.rx,(y-self->_stackReference.cy)/self->_stackReference.ry)>=.90)protectedChanged++;}
                }
                self->_contrast.integerValue=70;[self contrastMove:nil];
                ok=ok&&changed>1000&&protectedChanged==0&&[self->_viewLabel.stringValue containsString:@"AFTER"];
                [self toggleContrast:nil];ok=ok&&[self->_viewLabel.stringValue containsString:@"BEFORE"];
                printf("Contrast changed %zu interior pixels, protected changed %zu\n",changed,protectedChanged);
                self->_contrast.integerValue=0;[self contrastMove:nil];
                size_t fineChanged=0,midChanged=0,edgeChanged=0;
                double oldSum=0,newSum=0,smallDelta=0,oldFine=0,newFine=0,smallFineDelta=0;
                for(size_t j=0;j<result->pixels.size()/3;j++){
                    auto a=self->_waveletMap.gain(j,1,0),b=self->_waveletMap.gain(j,0,1);
                    auto base=result->pixels[3*j];
                    auto last=self->_waveletMap.band(1,j),prevFine=self->_waveletMap.band(0,j);
                    oldFine+=std::abs(int(self->_contrastMap.at(*result,j,0,0,prevFine))-int(base));
                    newFine+=std::abs(int(self->_contrastMap.at(*result,j,0,0,a))-int(base));
                    smallFineDelta+=std::abs(self->_waveletMap.gain(j,.30f,0)-prevFine*.30f);
                    int oldV=self->_contrastMap.at(*result,j,0,0,last);
                    int newV=self->_contrastMap.at(*result,j,0,0,b);
                    oldSum+=std::abs(oldV-int(base));newSum+=std::abs(newV-int(base));
                    smallDelta+=std::abs(self->_waveletMap.gain(j,0,.30f)-last*.30f);
                    if(self->_contrastMap.at(*result,j,0,0,a)!=base)fineChanged++;
                    if(self->_contrastMap.at(*result,j,0,0,b)!=base)midChanged++;
                    if(std::hypot((int(j%result->w)-self->_stackReference.cx)/self->_stackReference.rx,(int(j/result->w)-self->_stackReference.cy)/self->_stackReference.ry)>=.97 && (a||b))edgeChanged++;
                }
                self->_fine.integerValue=70;[self contrastMove:nil];
                ok=ok&&fineChanged>1000&&midChanged>1000&&edgeChanged==0&&[self->_viewLabel.stringValue containsString:@"AFTER"];
                [self toggleContrast:nil];ok=ok&&[self->_viewLabel.stringValue containsString:@"BEFORE"];
                printf("Wavelet fine changed %zu, medium %zu, protected limb %zu.\n",fineChanged,midChanged,edgeChanged);
                self->_fine.integerValue=0;[self contrastMove:nil];
                ok=ok&&smallDelta<.0001&&oldSum>0&&newSum/oldSum>2.9;
                ok=ok&&smallFineDelta<.0001&&oldFine>0&&newFine/oldFine>5.5;
                printf("Fine: same first third, max amplitude %.2fx; low residual %.8g.\n",newFine/std::max(1.,oldFine),smallFineDelta);
                printf("Medium: identical at 30%%, max mean absolute response %.2fx; limb still protected (low residual %.8g).\n",newSum/std::max(1.,oldSum),smallDelta);
                ok=ok&&[self->_viewLabel.stringValue containsString:@"Local stack"];
                [self->_win.contentView layoutSubtreeIfNeeded];
                auto render=[&](){
                    auto bounds=self->_image.bounds;
                    auto bitmap=[self->_image bitmapImageRepForCachingDisplayInRect:bounds];
                    if(!bitmap)return size_t(0);
                    [self->_image cacheDisplayInRect:bounds toBitmapImageRep:bitmap];
                    size_t bright=0;
                    for(NSInteger y=0;y<bitmap.pixelsHigh;y+=4)for(NSInteger x=0;x<bitmap.pixelsWide;x+=4){
                       NSUInteger channels[8]={};
                       [bitmap getPixel:channels atX:x y:y];
                       if(channels[0]>35&&channels[1]>35&&channels[2]>35)bright++;
                    }
                    return bright;
                };
                size_t fit=render();
                NSRect vb=self->_image.bounds;
                NSPoint middle=NSMakePoint(NSMidX(vb),NSMidY(vb));
                [self->_image wheelSteps:4 at:middle];[self->_image wheelSteps:4 at:middle];
                size_t enlarged=render();
                printf("Wheel path, rendered bright samples %zu -> %zu\n",fit,enlarged);
                ok=ok&&fit>30&&enlarged>fit*2&&self->_image.zoom>0&&self->_win.toolbar.items.count==5;
                for(int idx=0;idx<4;idx++)[self->_image wheelSteps:-4 at:middle];
                ok=ok&&self->_image.zoom>0;
                [self toolbarZoom:self->_win.toolbar.items.firstObject];
                size_t reset=render();
                ok=ok&&self->_image.zoom==0&&reset==fit;
                [self toolbarZoom:self->_win.toolbar.items.lastObject];
                [self->_image panX:216 y:90];NSRect before=[self->_image imageRect];
                [self selectStackVariant:self->_globalResult];ok=ok&&[self->_viewLabel.stringValue containsString:@"global stack"]&&NSEqualRects(before,[self->_image imageRect])&&NSWidth([self->_image convertRectToBacking:before])==4*result->w;
                [self selectStackVariant:self->_localResult];ok=ok&&[self->_viewLabel.stringValue containsString:@"local stack"];
                [self toggleStack:nil];ok=ok&&[self->_viewLabel.stringValue containsString:@"Single frame"];
                printf("Zone A/B UI: %zu frames, %u local matches, labels, 4x zoom, preserved pan and switch: %s\n",result->count,result->accepted,ok?"OK":"FAIL");
                fflush(stdout);exit(ok?0:1);
            }
        });
    });
}
-(void)resetAuto {
    if(_autoStop)*_autoStop=true;
    _autoStop.reset();
    _autoButton.title=@"Auto";_autoButton.enabled=!_surfaceMode&&_rank && _rank->size()>=32;
    _autoInfo.stringValue=_surfaceMode?@"Lunar Surface: choose a frame count or percentage.":@"Auto selects how many frames to keep.";
}
-(void)controlTextDidChange:(NSNotification*)note {
    if(note.object==_exact && _autoStop)[self resetAuto];
}
-(IBAction)runAuto:(id)sender {
    if(_autoStop){ *_autoStop=true;_autoInfo.stringValue=@"Canceling…";return; }
    if(_surfaceMode||!_rank||_rank->size()<32||!_url)return;
    const auto rank=_rank; NSURL *url=_url;auto movieSource=_reader->source();
    _autoStop=std::make_shared<std::atomic_bool>(false);
    auto token=_autoStop;
    _autoButton.title=@"Cancel Auto";_autoInfo.stringValue=@"Comparing two mini-stacks at each cutoff…";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        planetary::autopick::Advice advice;NSString *error=nil;
        try {
            FrameReader reader(url,movieSource);
            auto report=^(size_t k,size_t total){
                dispatch_async(dispatch_get_main_queue(),^{
                    if(self->_autoStop==token && !*token)self->_autoInfo.stringValue=[NSString stringWithFormat:@"Measuring: %zu / %zu",k,total];
                });
            };
            advice=planetary::autopick::run(reader,*rank,*token,[report](size_t k,size_t total){report(k,total);});
        } catch(const std::exception& e){error=[NSString stringWithFormat:@"%s",e.what()];}
        dispatch_async(dispatch_get_main_queue(),^{
            if(self->_autoStop!=token)return;
            self->_autoStop.reset();self->_autoButton.title=@"Auto";
            if(*token||error||!advice.choice.count){
                self->_autoInfo.stringValue=*token?@"Estimate canceled.":(error?:@"No estimate available.");
                if(smoke)exit(1);return;
            }
            auto chosen=advice.choice;
            self->_desiredCount=chosen.count;
            self->_useExact=true;
            [self syncSelection];
            NSString *why=advice.met?@"test threshold reached":(advice.limited?@"stopped before losing detail":@"threshold not reached");
            NSString *noise=[[NSString stringWithFormat:@"%.2f",100*chosen.noise] stringByReplacingOccurrencesOfString:@"," withString:@"."];
            self->_autoInfo.stringValue=[NSString stringWithFormat:@"Auto: %zu · estimated noise %@%% · %@",chosen.count,noise,why];
            if(smoke){
                bool ok=self->_kept==chosen.count && self->_exact.integerValue==chosen.count;
                printf("Auto GUI: suggestion %zu, noise %.4f%%, applied: %s\n",chosen.count,100*chosen.noise,ok?"OK":"FAIL");
                fflush(stdout);if(!ok)exit(1);[self computeStack:nil];

            }
        });
    });
}
-(void)syncSelection {
    const auto n=_rank?_rank->size():0;
    _kept=n?(_useExact?std::clamp<size_t>(_desiredCount,1,n):std::max<size_t>(1,(n*size_t(_keep.integerValue)+50)/100)):0;
    _keep.enabled=n>0;_exact.enabled=n>0;_stackButton.enabled=n>0;
    if(n && _useExact)_keep.doubleValue=100.0*_kept/n;
    _exact.stringValue=n?[NSString stringWithFormat:@"%zu",size_t(_kept)]:@"";
    NSString *pct=_useExact&&n?[[NSString stringWithFormat:@"%.1f",100.0*_kept/n] stringByReplacingOccurrencesOfString:@"," withString:@"."]:[NSString stringWithFormat:@"%ld",long(_keep.integerValue)];
    _keptLabel.stringValue=n?[NSString stringWithFormat:@"%@%% · of %zu",pct,n]:@"—";
    [_curve setKept:_kept];
    if(_rank && !_rankByIndex.empty())[self updateRankLabel];
}
-(IBAction)changeSelection:(id)sender { if(_autoStop)[self resetAuto];_useExact=false;[self syncSelection]; }
-(IBAction)changeExact:(id)sender {
    NSString *v=[_exact.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if(v.length && [v rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789"] invertedSet]].location==NSNotFound){
        if(_autoStop)[self resetAuto];
        _desiredCount=size_t(std::max<long long>(1,v.longLongValue));_useExact=true;
    }
    [self syncSelection];[_win makeFirstResponder:_image];
}
-(void)updateRankLabel {
    if(!_rank || _busy)return;
    int pos=_rankByIndex.at(size_t(_index));
    [_curve selectRank:pos];
    if(pos<0&&_damage&&_index<_damage->flags.size()&&_damage->flags[_index]){_qualityInfo.stringValue=_damage->flags[_index]==1?@"Excluded: decode failed":@"Excluded: abrupt stripe";return;}
    if(pos<0){_qualityInfo.stringValue=_surfaceMode?@"Excluded: insufficient surface detail.":@"Excluded: disk clipped or not detected.";return;}
    NSString *flag=size_t(pos)<_kept?@"included":@"excluded";
    _qualityInfo.stringValue=[NSString stringWithFormat:@"Rank %d of %zu  ·  Frame %ld  ·  %@",pos+1,_rank->size(),long(_index+1),flag];
}
-(void)pickRank:(NSUInteger)i {
    if(_rank && i<_rank->size())[self showIndex:(*_rank)[i].index];
    [_win makeFirstResponder:_image];
}
-(void)finishRank:(std::shared_ptr<Rank>)rank clipped:(unsigned)c missing:(unsigned)m error:(NSString*)error {
    _busy=false;_cancel.reset();
    if(error){
        _qualityInfo.stringValue=[error stringByAppendingString:@" Reopen the video to retry."];
        if(autoAnalysisSmoke){fprintf(stderr,"%s\n",error.UTF8String);exit(1);}
        return;
    }
    _rank=std::move(rank);[_curve setRank:_rank];
    _rankByIndex.assign(_reader->metadata().frame_count,-1);
    for(size_t i=0;i<_rank->size();i++)_rankByIndex[(*_rank)[i].index]=int(i);
    _qualitySummary=[NSString stringWithFormat:@"%zu valid · %u clipped · %u not detected · %.1f s",_rank->size(),c,m,CFAbsoluteTimeGetCurrent()-_began];
    _curve.toolTip=_qualitySummary;[self syncSelection];[self resetAuto];
    _qualityInfo.stringValue=_qualitySummary;
    if(!_surfaceMode&&_rank->empty()&&c>0)_qualityInfo.stringValue=@"No full disks found. Try Lunar Surface for Moon close-ups.";
    if(lunarSurfaceSmoke){
        if(!_surfaceMode){
            if(_aiSubject.selectedSegment!=0)exit(1);
            if(!_rank->empty()){puts("Expected zero disk frames in lunar film");exit(1);}
            _targetMode.selectedSegment=1;[self changeTargetMode:_targetMode];return;
        }
        if(_rank->size()!=304||!_stackButton.enabled){printf("Lunar rank failed: %zu valid\n",_rank->size());exit(1);}
        _exact.integerValue=61;[self changeExact:_exact];[self computeStack:nil];return;
    }
    if(bayerOverrideSmoke){
        static int step=0;
        if(step==0&&_reader->metadata().color==Color::mono&&_bayerPopup.enabled&&!_bayerPopup.hidden){
            ++step;[_bayerPopup selectItemAtIndex:2];[self changeBayer:nil];return;
        }
        if(step==1&&_reader->metadata().color==Color::rggb&&_bayerPopup.indexOfSelectedItem==2&&!_rank->empty()){
            ++step;[_bayerPopup selectItemAtIndex:0];[self changeBayer:nil];return;
        }
        const bool ok=step==2&&_reader->metadata().color==Color::mono&&!_rank->empty();
        puts(ok?"Bayer override: Mono -> RGGB -> Auto works through the menu and reruns analysis":"Bayer override: FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(autoAnalysisSmoke){
        auto ranked=_rank.get();const auto valid=_rank->size();
        bool ok=valid>0&&!_busy&&!_cancel&&_stackButton.enabled&&_exact.enabled&&!_stackResult;
        [self analyze:nil]; // A second trigger on the same loaded SER must be a no-op.
        _exact.stringValue=@"100";[self changeExact:_exact];
        ok=ok&&_rank.get()==ranked&&_kept==std::min<size_t>(100,valid)&&!_busy;
        printf("Video open: %zu frames automatically ranked; manual count reuses ranking; no automatic stack: %s\n",valid,ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(projectVideoSmoke==1){
        _exact.integerValue=120;[self changeExact:_exact];[_scalePopup selectItemAtIndex:2];_pixfrac.integerValue=72;[self scaleChanged:nil];[self computeStack:nil];return;
    }
    if(initialStack && _rank->size()>=((denoiseTrial||brushTrial)?1:240)){
        initialStack=false;
        if(pixfracSmoke){[_scalePopup selectItemAtIndex:1];[self scaleChanged:nil];}
        if(colorLaunch||detailLaunch){_keep.integerValue=colorLaunch?50:47;[self changeSelection:_keep];}
        else if(denoiseTrial||brushTrial){_keep.integerValue=6;[self changeSelection:_keep];}

        else {_exact.integerValue=240;[self changeExact:_exact];}
        [self computeStack:nil];
    }
    if(smoke){
        bool ok=!_rank->empty();
        if(ok){[_curve pickAt:18];ok=_index==_rank->front().index;[_curve pickAt:NSWidth(_curve.bounds)-18];ok=ok&&_index==_rank->back().index;}
        auto base=_rank.get(); auto valid=_rank->size();
        _keep.integerValue=20;[self changeSelection:_keep];const auto count20=_kept;
        if(_kept)[self pickRank:_kept-1];
        ok=ok&&count20==std::max<size_t>(1,(valid*20+50)/100)&&_index==(*_rank)[count20-1].index;
        _exact.stringValue=@"100";[self changeExact:_exact];if(_kept)[self pickRank:_kept-1];
        ok=ok&&_kept==std::min<size_t>(100,valid)&&_index==(*_rank)[_kept-1].index;
        _keep.integerValue=30;[self changeSelection:_keep];ok=ok&&_kept==(valid*30+50)/100;
        _keep.integerValue=80;[self changeSelection:_keep];ok=ok&&_kept==(valid*80+50)/100;
        _keep.integerValue=1;[self changeSelection:_keep];ok=ok&&_kept==std::max<size_t>(1,(valid+50)/100);
        _keep.integerValue=100;[self changeSelection:_keep];ok=ok&&_kept==valid&&_rank.get()==base;
        printf("Selection: 1%% / 20%% (%zu) / 30%% / 80%% / 100%%, exact 100, cutoff and unchanged ranking: %s\n",size_t(count20),ok?"OK":"FAIL");
        printf("GUI quality: %zu valid, %u clipped, %u absent; graph endpoints: %s\n",_rank->size(),c,m,ok?"OK":"FAIL");
        fflush(stdout);if(!ok)exit(1);[self runAuto:nil];
    }
}
-(void)analyze:(id)sender {
    if(_busy||_rank||!_url||!_reader)return;
    _busy=true;_began=CFAbsoluteTimeGetCurrent();
    const bool surface=_surfaceMode;
    _qualityInfo.stringValue=[NSString stringWithFormat:@"Analyzing: 0 / %u",_reader->metadata().frame_count];
    _cancel=std::make_shared<std::atomic_bool>(false);
    auto token=_cancel; NSURL *url=_url;auto movieSource=_reader->source();
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        auto damageLog=std::make_shared<damage::Report>();auto rank=std::make_shared<Rank>(); unsigned clipped=0,missing=0;
        NSString *error=nil;
        try {
            FrameReader reader(url,movieSource);
            planetary::quality::Analyzer q(reader.metadata(),surface);
            std::vector<uint8_t> buf(reader.metadata().frame_bytes);
            const unsigned total=reader.metadata().frame_count;rank->reserve(total);damageLog->flags.resize(total);
            for(unsigned i=0;i<total && !*token;i++){
                try{reader.read_frame(i,buf);}catch(const std::runtime_error&){damageLog->flags[i]=1;damageLog->decode++;continue;}
                if(damage::broken(reader.metadata(),buf)){damageLog->flags[i]=2;damageLog->stripes++;continue;}
                auto f=q(i,buf);
                if(f.flag==planetary::quality::Flag::valid)rank->push_back(f);
                else if(f.flag==planetary::quality::Flag::clipped)clipped++;
                else missing++;
                if((i%192)==191)dispatch_async(dispatch_get_main_queue(),^{
                    if(self->_cancel==token && !*token)self->_qualityInfo.stringValue=[NSString stringWithFormat:@"Analyzing: %u / %u",i+1,total];
                });
            }
            if(!*token)std::stable_sort(rank->begin(),rank->end(),[](const auto& a,const auto& b){return a.score>b.score;});
            else error=@"Analysis canceled.";
        } catch(const std::exception& e){error=[NSString stringWithFormat:@"Analysis failed: %s",e.what()];}
        dispatch_async(dispatch_get_main_queue(),^{
            if(self->_cancel==token){
                if(smoke && error){fprintf(stderr,"%s\n",error.UTF8String);exit(1);}
                if(!error){self->_damage=damageLog;self->_badInfo.stringValue=[NSString stringWithFormat:@"Skipped · %u decode · %u stripes",damageLog->decode,damageLog->stripes];}
                [self finishRank:rank clipped:clipped missing:missing error:error];
            }
        });
    });
}
-(BOOL)showIndex:(NSInteger)i {
    if(!_reader) return NO;
    auto &m=_reader->metadata();
    i=std::clamp<NSInteger>(i,0,NSInteger(m.frame_count)-1);
    try {
        _reader->read_frame(uint32_t(i),_raw);
        [self cancelColorPreview];_image.image=preview(m,_raw);_showingStack=NO;[self syncRGB08];[self closeMaskEditor];
        _maskButton.enabled=_applyMask.enabled=_clearMask.enabled=_maskAngle.enabled=_maskFeather.enabled=_limb.enabled=NO;_turnButton.enabled=_cropButton.enabled=_clearCrop.enabled=_flipH.enabled=_flipV.enabled=NO;_applyCrop.hidden=YES;_toggleStack.title=@"Show Stack";
        _viewLabel.stringValue=[NSString stringWithFormat:@"Single frame %ld of %u",long(i+1),m.frame_count];
        _viewLabel.textColor=NSColor.labelColor;
        _index=i;
        _slider.integerValue=i+1; _number.integerValue=i+1;
        _back.enabled=i>0;_next.enabled=i+1<m.frame_count;
        [self updateRankLabel];
        return YES;
    } catch (const std::exception &e) {
        _info.stringValue=[NSString stringWithFormat:@"Read error: %s",e.what()];
        return NO;
    }
}
-(void)installVideo:(NSURL*)url reader:(std::shared_ptr<FrameReader>)candidate image:(NSImage*)first pixels:(std::shared_ptr<std::vector<uint8_t>>)pixels {
        if(![self commitImport09:url])return;
        const auto m=candidate->metadata();
        _stillMode=NO;_alignment.enabled=YES;_targetMode.enabled=YES;
        if(lunarSurfaceTrial){lunarSurfaceTrial=false;_surfaceMode=true;_targetMode.selectedSegment=1;}
        if(_cancel)*_cancel=true;_cancel.reset();_rank.reset();_damage.reset();_badInfo.stringValue=@"";_rankByIndex.clear();_busy=false;
        _projectURL=nil;_projectSource=nil;_projectVideoState=nil;_url=url;_useExact=false;_keep.integerValue=20;
        [_curve setRank:nullptr];_curve.toolTip=nil;[self syncSelection];[self resetAuto];[self resetStack];
        _image.zoom=0;
        _viewLabel.stringValue=[NSString stringWithFormat:@"Single frame 1 of %u",m.frame_count];
        _viewLabel.textColor=NSColor.labelColor;
        _image.image=first;[self syncZoom]; _reader=candidate;_stackMode.enabled=!_surfaceMode; _raw=std::move(*pixels); _index=0;
        [self describeBayer];_bayerPopup.hidden=!candidate->canSetBayer();
    if(objc_getAssociatedObject(url,&safe09::tag))_mcpIO=[NSString stringWithFormat:@"OPENED request %lu",(unsigned long)_openRequest];_bayerPopup.enabled=candidate->canSetBayer();
        auto mode=candidate->source().bayer;
        [_bayerPopup selectItemAtIndex:!mode?0:*mode==Color::mono?1:NSInteger(*mode)-6];
        _slider.maxValue=m.frame_count; _slider.integerValue=1; _slider.enabled=m.frame_count>1;
        _number.enabled=YES; _number.integerValue=1; _back.enabled=NO; _next.enabled=m.frame_count>1;
        _total.stringValue=[NSString stringWithFormat:@"/ %u",m.frame_count];
        _info.stringValue=[NSString stringWithFormat:@"%@   ·   %u × %u   ·   %u-bit",url.lastPathComponent,m.width,m.height,m.bit_depth];
        [_win makeFirstResponder:_image];
        if(importSmoke){bool ok=!_stillMode&&_reader&&m.frame_count>1&&!_stackResult&&_slider.enabled;
            printf("Import video: %u frames and analysis path: %s\n",m.frame_count,ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);}
        [self analyze:nil];
}
-(void)installStill:(NSURL*)url image:(std::shared_ptr<planetary::stack::Result>)pixels {
    if(![self commitImport09:url])return;
    if(_cancel)*_cancel=true;
    _cancel.reset();_reader.reset();_rank.reset();_damage.reset();_badInfo.stringValue=@"";_rankByIndex.clear();_raw.clear();_busy=false;
    _projectURL=nil;_projectSource=nil;_projectVideoState=nil;_url=url;_useExact=false;_after=true;_stillMode=YES;
    [_curve setRank:nullptr];_curve.toolTip=nil;[self syncSelection];[self resetAuto];[self resetStack];
    _referenceLook.reset();_referenceIndex=0;[_referencePopup selectItemAtIndex:0];_referenceAmount.integerValue=100;
    _contrast.integerValue=_fine.integerValue=_medium.integerValue=_temp.integerValue=_tint.integerValue=_sat.integerValue=_vib.integerValue=0;
    _radius.integerValue=_fineNoise.integerValue=_mediumNoise.integerValue=_coarseNoise.integerValue=_finalAmount.integerValue=_finalMasking.integerValue=_ortonAmount.integerValue=0;_ortonRadius.integerValue=6;_claheAmount.doubleValue=0;_claheScale.doubleValue=12.5;_claheLimit.doubleValue=2;_claheBalance.doubleValue=0;
    _deconvMix.integerValue=100;_black.doubleValue=0;_mixer={};_curves=planetary::finish::ToneCurve::defaults();
    for(int k=0;k<3;k++){_bandRadius[k].integerValue=100;_bandCenter[k].integerValue=0;}
    _bayerPopup.hidden=YES;_slider.enabled=_number.enabled=_back.enabled=_next.enabled=NO;
    _slider.integerValue=_number.integerValue=1;_total.stringValue=@"";
    _alignment.enabled=_scalePopup.enabled=_stackButton.enabled=_saveStack.enabled=_toggleStack.enabled=_targetMode.enabled=NO;
    _qualityInfo.stringValue=@"Still image. No frame analysis required.";_keptLabel.stringValue=@"—";
    _stackInfo.stringValue=@"Processing only · no stacking";
    _info.stringValue=[NSString stringWithFormat:@"%@   ·   %d × %d",url.lastPathComponent,pixels->w,pixels->h];
    _nativeStackReference=diskForStill(*pixels);_image.zoom=0;
    [self selectStackVariant:pixels];_saveFinished.enabled=YES;
    if(objc_getAssociatedObject(url,&safe09::tag))_mcpIO=[NSString stringWithFormat:@"OPENED request %lu",(unsigned long)_openRequest];
    [self syncZoom];[_win makeFirstResponder:_image];
    if(portablePresetSmoke){
        [self presetStoreURL];portablePresetSmoke=false;
        using namespace planetary;
        [self openPresets:nil];[self openSelectiveColor:nil];
        _selections.clear();
        finish::SelectiveColor automatic;automatic.sampled=true;automatic.sample={45000,22000,17000};
        automatic.range=32;automatic.sat=.35f;automatic.inverted=true;
        automatic.brush=std::make_shared<finish::ColorBrush>(pixels->w,pixels->h);
        automatic.brush->alpha[0]=0;
        finish::SelectiveColor manual;manual.manual=true;manual.light=.6f;
        manual.brush=std::make_shared<finish::ColorBrush>(pixels->w,pixels->h,0);
        manual.brush->alpha[size_t(pixels->h/2)*pixels->w+pixels->w/2]=200;
        _selections={automatic,manual};_selectedColor=1;
        _detailMask={pixels->w*.5,pixels->h*.5,pixels->w*.3,pixels->h*.25,0.2};
        _temp.integerValue=22;_fine.integerValue=31;[self contrastMove:nil];
        auto full=[self snapshotPreset];auto rendered=_pipeline->render([self finishSettings]);
        auto filtered=[self snapshotPortablePreset];
        auto portable=[](NSDictionary *state){
            NSArray *selections=state[@"selections"];
            return !state[@"detailMask"]&&selections.count==1&&![selections[0][@"manual"] boolValue]&&!selections[0][@"brush"]&&
                [selections[0][@"sampled"] boolValue]&&[selections[0][@"invert"] boolValue]&&std::abs([selections[0][@"sat"] floatValue]-.35f)<.01f;
        };
        bool ok=portable(filtered)&&[full[@"selections"] count]==2&&full[@"selections"][0][@"brush"]&&full[@"selections"][1][@"brush"]&&full[@"detailMask"];
        ok=ok&&[self saveNewProcessingPreset:@"Portable Masks Test"];
        auto rows=[NSArray arrayWithContentsOfURL:[self presetStoreURL]];NSDictionary *added=rows.lastObject;
        ok=ok&&portable(added[@"state"])&&[added[@"state"][@"sliders"][@"temp"] intValue]==22;
        _temp.integerValue=33;[self contrastMove:nil];
        ok=ok&&[self replacePresetRow:_presetRows.lastObject];
        rows=[NSArray arrayWithContentsOfURL:[self presetStoreURL]];NSDictionary *updated=rows.lastObject;
        ok=ok&&portable(updated[@"state"])&&[updated[@"state"][@"sliders"][@"temp"] intValue]==33;
        auto portableRowIndex=_presetRows.count-1;
        auto legacy=@{@"name":@"Legacy masked",@"state":full,@"thumbnail":updated[@"thumbnail"]};
        [_presetRows addObject:legacy];[self refreshPresetList:_presetRows.count-1];
        // Real UI applies a legacy preset only through the portable filter.
        _presetScope.selectedSegment=0;_presetStrength.doubleValue=100;[self applyPreset:nil];
        ok=ok&&_selections.size()==1&&!_selections[0].manual&&!_selections[0].brush&&!_detailMask.active()&&
            [legacy[@"state"] isEqual:full]&&_temp.integerValue==22&&_fine.integerValue==31;
        // Project state bypasses the portable filter and preserves every original mask.
        ok=ok&&[self applyPresetState:full]&&_pipeline->render([self finishSettings]).pixels==rendered.pixels;
        auto project=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Planetary-Portable-Project-%@.psproj",NSUUID.UUID.UUIDString]]];
        ok=ok&&[self writeProject:project];
        [self resetAllProcessing:nil];ok=ok&&[self readProject:project]&&[[self snapshotPreset] isEqual:full]&&_pipeline->render([self finishSettings]).pixels==rendered.pixels;
        // Color Only also imports no color masks, but never changes the current detail ellipse.
        _presetScope.selectedSegment=1;[_presetPicker selectItemAtIndex:portableRowIndex];[self applyPreset:nil];
        ok=ok&&_selections.size()==1&&!_selections[0].brush&&!_selections[0].manual&&_detailMask.active()&&_temp.integerValue==33&&_fine.integerValue==31;
        // Applying to a different-size image: same rule, no old source coordinates.
        auto other=std::make_shared<stack::Result>(stack::cropped(*pixels,{.2,.2,.8,.8,true}));
        [self installStill:url image:other];
        [_presetPicker selectItemAtIndex:portableRowIndex];_presetScope.selectedSegment=0;[self applyPreset:nil];
        ok=ok&&_stackResult->w!=pixels->w&&_selections.size()==1&&!_selections[0].brush&&!_detailMask.active()&&_temp.integerValue==33;
        [_presetPicker selectItemAtIndex:_presetRows.count-1];[self applyPreset:nil];
        ok=ok&&_selections.size()==1&&!_selections[0].manual&&!_selections[0].brush&&!_detailMask.active()&&_temp.integerValue==22&&[legacy[@"state"] isEqual:full];
        printf("Portable preset Add/Update, automatic rules, old mask ignored, Color Only & All Processing, different-size source, project and intact legacy: %s\n",ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(brushWheelSmoke){
        brushWheelSmoke=false;
        [self openSelectiveColor:nil];
        _colorSelectionType.selectedSegment=1;[self changeColorSelectionType:_colorSelectionType];
        _colorBrushOpacity.integerValue=50;[self changeColorBrush:_colorBrushOpacity];
        const NSPoint anchor=NSMakePoint(NSMidX(_image.bounds),NSMidY(_image.bounds));
        auto turn=[&](double delta,bool shift){
            [_image dispatchWheelSteps:delta modifiers:shift?NSEventModifierFlagShift:0 at:anchor];
        };
        bool ok=_image.brushColor&&_image.brushOpacityWheel;
        const double zoom=_image.zoom;turn(1,true);
        ok=ok&&_colorBrushOpacity.integerValue==55&&[_colorBrushOpacityValue.stringValue isEqualToString:@"55%"]&&_image.zoom==zoom;
        turn(-1,true);ok=ok&&_colorBrushOpacity.integerValue==50&&_image.zoom==zoom;
        for(int i=0;i<4;i++)turn(.05,true);ok=ok&&_colorBrushOpacity.integerValue==51;
        _colorBrushOpacity.integerValue=98;[self changeColorBrush:_colorBrushOpacity];turn(1,true);ok=ok&&_colorBrushOpacity.integerValue==100;
        _colorBrushOpacity.integerValue=2;[self changeColorBrush:_colorBrushOpacity];turn(-1,true);ok=ok&&_colorBrushOpacity.integerValue==0;
        turn(1,false);ok=ok&&_image.zoom!=zoom&&_colorBrushOpacity.integerValue==0;
        _image.zoom=0;
        _colorBrushOpacity.integerValue=50;[self changeColorBrush:_colorBrushOpacity];
        _colorBrushSize.integerValue=44;[self changeColorBrush:_colorBrushSize];
        _colorBrushSoftness.integerValue=45;[self changeColorBrush:_colorBrushSoftness];
        const auto image=[_image imageRect];const auto mid=NSMakePoint(NSMidX(image),NSMidY(image));
        auto mouse=[&](NSEventType type,double dx,double dy,bool shift){
            auto point=[_image convertPoint:NSMakePoint(mid.x+dx,mid.y+dy) toView:nil];
            return [NSEvent mouseEventWithType:type location:point modifierFlags:shift?NSEventModifierFlagShift:0
               timestamp:0 windowNumber:_win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
        };
        [_image mouseMoved:mouse(NSEventTypeMouseMoved,0,0,false)];
        const double initialDiameter=NSWidth([_image brushCursorRect]);
        ok=ok&&![_image brushPreviewFilled]&&initialDiameter>0;
        [_image mouseMoved:mouse(NSEventTypeMouseMoved,0,0,true)];
        ok=ok&&[_image brushPreviewFilled]&&std::abs([_image brushPreviewAlphaAt:0]-.275)<.001
            &&[_image brushPreviewAlphaAt:.8]>0&&[_image brushPreviewAlphaAt:.8]<.275&&[_image brushPreviewAlphaAt:1]==0;
        [_image rightMouseDown:mouse(NSEventTypeRightMouseDown,0,0,true)];
        [_image rightMouseDragged:mouse(NSEventTypeRightMouseDragged,25,20,true)];
        [_image rightMouseUp:mouse(NSEventTypeRightMouseUp,25,20,true)];
        ok=ok&&_colorBrushSize.integerValue==69&&_colorBrushSoftness.integerValue==65&&_colorBrushOpacity.integerValue==50
            &&_image.zoom==0&&NSWidth([_image brushCursorRect])>initialDiameter&&[_image brushPreviewFilled]
            &&[_colorBrushSizeValue.stringValue isEqualToString:@"69 px"]&&[_colorBrushSoftnessValue.stringValue isEqualToString:@"65%"]
            &&[_image previewMatches:*pixels]&&!_selections[0].brush;
        // A genuine scroll event with the modifier, not simply the callback.
        auto cg=CGEventCreateScrollWheelEvent(nullptr,kCGScrollEventUnitLine,1,1);
        CGEventSetFlags(cg,kCGEventFlagMaskShift);
        auto wheel=[NSEvent eventWithCGEvent:cg];CFRelease(cg);
        [_image scrollWheel:wheel];ok=ok&&_colorBrushOpacity.integerValue==55&&_image.zoom==0;
        [_image displayIfNeeded];
        auto released=[NSEvent keyEventWithType:NSEventTypeFlagsChanged location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:_win.windowNumber context:nil characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:56];
        [_image flagsChanged:released];
        ok=ok&&![_image brushPreviewFilled]&&[_image previewMatches:*pixels]&&!_selections[0].brush;
        _colorBrushMode.selectedSegment=0;[self changeColorBrush:_colorBrushMode];
        const double newZoom=_image.zoom;turn(1,true);ok=ok&&_image.zoom!=newZoom&&_colorBrushOpacity.integerValue==55;
        printf("Brush gestures: Shift wheel, trackpad fine steps, clamps, right drag size/softness (actual events), modifier-release preview, no paint/export change, normal zoom: %s\n",ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(manualBrushSmoke){
        manualBrushSmoke=false;
        using namespace planetary;
        [self toggleCrop:nil];[_image setCropSelection:{.375,.375,.625,.625,true}];[self applyCrop:nil];
        const auto crop=_crop;auto raw=stack::cropped(*pixels,crop);
        [self openSelectiveColor:nil];
        [self pickSelectiveColor:nil];[self sampleSelectiveX:.4 y:.5];
        _selectiveSliders[0].integerValue=4;[self changeSelectiveColor:_selectiveSliders[0]];
        _selectiveSliders[6].integerValue=55;[self changeSelectiveColor:_selectiveSliders[6]];
        auto automatic=_pipeline->render([self finishSettings]);
        auto same=[&](const stack::Result& a,const stack::Result& b,double x,double y){
            const auto idx=3*(size_t(y*a.h)*a.w+size_t(x*a.w));
            return std::equal(a.pixels.begin()+idx,a.pixels.begin()+idx+3,b.pixels.begin()+idx);
        };
        bool ok=!_selections[0].manual&&_selections[0].sampled&&!same(automatic,raw,.4,.5)&&same(automatic,raw,.6,.5);
        auto oldRecipe=[self snapshotPreset];
        _colorSelectionType.selectedSegment=1;[self changeColorSelectionType:_colorSelectionType];
        ok=ok&&_selections[0].manual&&!_selections[0].brush&&_image.brushColor&&[_image previewMatches:raw];
        [self pickSelectiveColor:nil];[self sampleSelectiveX:.4 y:.5];
        ok=ok&&_selections[0].manual&&_selections[0].sampled&&[_image previewMatches:raw];
        _colorBrushMode.selectedSegment=1;[self changeColorBrush:_colorBrushMode];
        _colorBrushSize.integerValue=88;_colorBrushSoftness.integerValue=0;_colorBrushOpacity.integerValue=30;
        [self changeColorBrush:_colorBrushOpacity];
        auto event=[&](NSEventType type,double x,double y){
            auto r=[_image imageRect];
            auto pt=[_image convertPoint:NSMakePoint(NSMinX(r)+x*NSWidth(r),NSMaxY(r)-y*NSHeight(r)) toView:nil];
            return [NSEvent mouseEventWithType:type location:pt modifierFlags:0 timestamp:0 windowNumber:_win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
        };
        auto stroke=[&]{
            [_image mouseDown:event(NSEventTypeLeftMouseDown,.35,.5)];
            [_image mouseDragged:event(NSEventTypeLeftMouseDragged,.65,.5)];
            [_image mouseDragged:event(NSEventTypeLeftMouseDragged,.65,.5)];
            [_image mouseUp:event(NSEventTypeLeftMouseUp,.65,.5)];
        };
        const size_t center=size_t(pixels->h/2)*pixels->w+pixels->w/2;
        auto alpha=[&](){auto brush=_selections[0].brush;return brush?int(brush->alpha[center]):0;};
        stroke();auto first=_pipeline->render([self finishSettings]);const int one=alpha();
        ok=ok&&one==77&&!same(first,raw,.4,.5)&&!same(first,raw,.6,.5)&&same(first,raw,.4,.25)&&same(first,raw,.6,.25)&&[_image previewMatches:first]&&!_selectiveMask;
        stroke();auto second=_pipeline->render([self finishSettings]);const int two=alpha();
        ok=ok&&two==130&&second.pixels!=first.pixels;
        [self undoProcessing:nil];ok=ok&&alpha()==one&&[_image previewMatches:first]&&_selections[0].manual;
        [self redoProcessing:nil];ok=ok&&alpha()==two&&[_image previewMatches:second]&&_selections[0].manual;
        _colorBrushMode.selectedSegment=2;[self changeColorBrush:_colorBrushMode];stroke();
        const int erased=alpha();auto afterErase=_pipeline->render([self finishSettings]);
        ok=ok&&erased==91&&[_image previewMatches:afterErase]&&!same(afterErase,raw,.6,.5);
        _showColorMask.state=NSControlStateValueOn;[self changeSelectiveColor:_showColorMask];
        ok=ok&&_selectiveMask&&_image.brushColor&&[_image previewMatches:_pipeline->render([self finishSettings],finish::ColorView::MaskOverlay)];
        _showColorMask.state=NSControlStateValueOff;[self changeSelectiveColor:_showColorMask];
        auto tiff=[self finishedExport:*pixels reference:_stackReference settings:[self finishSettings] format:0 crop:crop];
        ok=ok&&[tiff isEqualToData:[self exportData:afterErase format:0]];
        auto recipe=[self snapshotPreset];
        [self clearColorBrush:nil];ok=ok&&[_image previewMatches:raw];
        ok=ok&&[self applyPresetState:recipe]&&_selections[0].manual&&alpha()==erased&&[_image previewMatches:afterErase];
        // An older recipe has no manual field and still uses the automatic selection.
        auto legacy=[oldRecipe mutableCopy];auto rows=[NSMutableArray array];
        for(NSDictionary *r in oldRecipe[@"selections"]){auto row=[r mutableCopy];[row removeObjectForKey:@"manual"];[rows addObject:row];}legacy[@"selections"]=rows;
        ok=ok&&[self applyPresetState:legacy]&&!_selections[0].manual&&[_image previewMatches:automatic];
        printf("Manual Brush %dx%d: auto selection preserved, empty despite sample, both colors painted, untouched exterior, opacity %d → %d → erase %d, undo/redo, overlay, TIFF and recipe/legacy: %s\n",raw.w,raw.h,one,two,erased,ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(liveBrushSmoke){
        liveBrushSmoke=false;
        using namespace planetary;
        [self toggleCrop:nil];[_image setCropSelection:{.375,.375,.625,.625,true}];[self applyCrop:nil];
        const auto crop=_crop;
        [self openSelectiveColor:nil];
        _colorLumaOnly.state=NSControlStateValueOn;[self changeSelectiveColor:_colorLumaOnly];
        _selectiveSliders[7].integerValue=65;[self changeSelectiveColor:_selectiveSliders[7]];
        auto before=_pipeline->render([self finishSettings]);
        _colorBrushMode.selectedSegment=1;[self changeColorBrush:_colorBrushMode];
        auto event=[&](NSEventType type,double x,double y){
            auto r=[_image imageRect];
            auto pt=[_image convertPoint:NSMakePoint(NSMinX(r)+x*NSWidth(r),NSMaxY(r)-y*NSHeight(r)) toView:nil];
            return [NSEvent mouseEventWithType:type location:pt modifierFlags:0 timestamp:0 windowNumber:_win.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
        };
        auto diameter=[&](){auto q=[_image brushCursorRect];return NSWidth(q);};
        auto expected=[&](){return _colorBrushSize.doubleValue*NSWidth([_image imageRect])/before.w;};
        [_image mouseMoved:event(NSEventTypeMouseMoved,.5,.5)];
        auto initial=[_image brushCursorRect];auto image=[_image imageRect];
        bool ok=!_selectiveMask&&_image.brushColor&&std::abs(diameter()-expected())<.01&&
            std::abs(NSMidX(initial)-NSMidX(image))<.01&&std::abs(NSMidY(initial)-NSMidY(image))<.01;
        _colorBrushSize.integerValue=88;[self changeColorBrush:_colorBrushSize];
        ok=ok&&std::abs(diameter()-expected())<.01&&diameter()>NSWidth(initial);
        _image.zoom=2;[_image mouseMoved:event(NSEventTypeMouseMoved,.5,.5)];
        ok=ok&&std::abs(diameter()-expected())<.01;
        _image.zoom=0;
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.49,.5)];
        auto dab=_pipeline->render([self finishSettings]);
        ok=ok&&dab.pixels!=before.pixels&&[_image previewMatches:dab]&&!_selectiveMask;
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.49,.5)];
        [self undoProcessing:nil];ok=ok&&[_image previewMatches:before];
        [self redoProcessing:nil];ok=ok&&[_image previewMatches:dab];
        _colorBrushMode.selectedSegment=1;[self changeColorBrush:_colorBrushMode];
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.49,.5)];
        [_image mouseDragged:event(NSEventTypeLeftMouseDragged,.54,.5)];
        auto painted=_pipeline->render([self finishSettings]);
        ok=ok&&painted.pixels!=dab.pixels&&[_image previewMatches:painted]&&!_selectiveMask;
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.54,.5)];
        _showColorMask.state=NSControlStateValueOn;[self changeSelectiveColor:_showColorMask];
        auto overlay=_pipeline->render([self finishSettings],finish::ColorView::MaskOverlay);
        ok=ok&&_selectiveMask&&_image.brushColor&&[_image previewMatches:overlay];
        _showColorMask.state=NSControlStateValueOff;[self changeSelectiveColor:_showColorMask];
        ok=ok&&!_selectiveMask&&_image.brushColor&&[_image previewMatches:painted];
        auto tiff=[self finishedExport:*pixels reference:_stackReference settings:[self finishSettings] format:0 crop:crop];
        ok=ok&&[tiff isEqualToData:[self exportData:painted format:0]];
        _colorBrushMode.selectedSegment=2;[self changeColorBrush:_colorBrushMode];
        _colorBrushSize.integerValue=120;_colorBrushSoftness.integerValue=2;
        [self changeColorBrush:_colorBrushSize];
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.49,.5)];
        [_image mouseDragged:event(NSEventTypeLeftMouseDragged,.54,.5)];
        ok=ok&&[_image previewMatches:before]&&!_selectiveMask;
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.54,.5)];
        _colorBrushMode.selectedSegment=1;[self changeColorBrush:_colorBrushMode];
        _colorBrushOpacity.integerValue=30;_colorBrushSize.integerValue=88;_colorBrushSoftness.integerValue=0;
        [self changeColorBrush:_colorBrushOpacity];
        const size_t center=size_t(pixels->h/2)*pixels->w+pixels->w/2;
        auto alpha=[&](){auto brush=_selections[_selectedColor].brush;return brush?int(brush->alpha[center]):255;};
        const auto histories=_undoStates.count;
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.5,.5)];
        const int one=alpha();
        for(int i=0;i<5;i++)[_image mouseDragged:event(NSEventTypeLeftMouseDragged,.5,.5)];
        ok=ok&&alpha()==one&&_undoStates.count==histories;
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.5,.5)];
        ok=ok&&_undoStates.count==histories+1&&one==179;
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.5,.5)];
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.5,.5)];const int two=alpha();
        ok=ok&&two==125;
        [self undoProcessing:nil];ok=ok&&alpha()==one;
        [self redoProcessing:nil];ok=ok&&alpha()==two;
        _colorBrushMode.selectedSegment=2;[self changeColorBrush:_colorBrushMode];
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.5,.5)];
        [_image mouseDragged:event(NSEventTypeLeftMouseDragged,.5,.5)];
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.5,.5)];const int restored=alpha();
        ok=ok&&restored==164;
        _colorBrushMode.selectedSegment=1;[self changeColorBrush:_colorBrushMode];
        _colorBrushOpacity.integerValue=0;[self changeColorBrush:_colorBrushOpacity];
        [_image mouseDown:event(NSEventTypeLeftMouseDown,.5,.5)];
        [_image mouseUp:event(NSEventTypeLeftMouseUp,.5,.5)];ok=ok&&alpha()==restored;
        _colorBrushMode.selectedSegment=0;[self changeColorBrush:_colorBrushMode];
        ok=ok&&NSIsEmptyRect([_image brushCursorRect]);
        printf("Live brush: %dx%d crop, centered cursor, diameter at fit and 2x, live dab/drag, optional overlay, Undo/Redo, export, Restore; opacity 30%% alpha %d → %d, restore %d: %s\n",before.w,before.h,one,two,restored,ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(cropProcessingSmoke){
        cropProcessingSmoke=false;
        using namespace planetary;
        auto raw=pixels->pixels;
        auto ms=[&](int value){
            const auto start=std::chrono::steady_clock::now();
            _temp.integerValue=value;[self contrastMove:nil];
            return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        };
        double fullMs=ms(20);
        [self toggleCrop:nil];
        [_image setCropSelection:{.375,.375,.625,.625,true}];
        [self applyCrop:nil];
        const auto crop=_crop;const auto region=stack::cropRegion(*pixels,crop);
        double roiMs=ms(35);
        auto settings=[self finishSettings];
        auto out=_pipeline->render(settings);
        finish::Pipeline oracle(*pixels,_stackReference);
        // Pixel-only processing has identical values to the original path throughout the ROI.
        auto expected=stack::cropped(oracle.render(settings),crop);
        auto exp=[self finishedExport:*pixels reference:_stackReference settings:settings format:0 crop:crop];
        bool ok=_pipelineRegion==region&&_croppedBasis&&out.w==region.w()&&out.h==region.h()&&out.pixels==expected.pixels
            &&[exp isEqualToData:[self exportData:out format:0]]&&_radius.enabled&&_denoiseButton.enabled;
        [self->_flipH performClick:nil];
        auto flipped=[self finishedExport:*pixels reference:_stackReference settings:settings format:0 crop:crop flipH:YES flipV:NO];
        ok=ok&&[flipped isEqualToData:[self exportData:stack::oriented(out,{},true,false) format:0]];
        [self clearCrop:nil];
        ok=ok&&!_croppedBasis&&_pipelineRegion.w()==pixels->w&&pixels->pixels==raw;
        printf("Original %dx%d %.1f ms; ROI %dx%d %.1f ms; export, orientation, full recovery, filter controls: %s\n",pixels->w,pixels->h,fullMs,out.w,out.h,roiMs,ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(abTest||abTrial){
        [self openDenoiseLab:nil]; _denoiseAmount[1].integerValue=35;[self changeDenoiseLab:_denoiseAmount[1]];
        if(abTest){
            NSString *dir=NSProcessInfo.processInfo.arguments[3];bool ok=_aiModel.selectedSegment==0;
            auto body=_denoisePanel.contentView;[body displayIfNeeded];
            auto rep=[body bitmapImageRepForCachingDisplayInRect:body.bounds];[body cacheDisplayInRect:body.bounds toBitmapImageRep:rep];
            [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[dir stringByAppendingPathComponent:@"lab.png"] atomically:YES];
            for(int n:{35,100,0})for(int i:{0,1,0}){
                _denoiseAmount[1].integerValue=n;_aiModel.selectedSegment=i;[_aiModel sendAction:_aiModel.action to:self];
                auto cfg=[self finishSettings];auto out=_pipeline->render(cfg);
                auto name=n==0?@"raw.rgb16":n==35?(i?@"fourth.rgb16":@"synthetic.rgb16"):(i?@"four-full.rgb16":@"one-full.rgb16");
                auto bytes=[NSData dataWithBytes:out.pixels.data() length:out.pixels.size()*2];
                ok=ok&&[_image previewMatches:out]&&[bytes isEqualToData:[NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:name]]];
            }
            _aiModel.selectedSegment=1;auto project=[self snapshotPreset];auto preset=[self snapshotProcessing:YES];auto legacy=[project mutableCopy];[legacy removeObjectForKey:@"aiProfile"];
            for(auto state:@[project,preset]){ok=ok&&[self applyPresetState:legacy]&&_aiModel.selectedSegment==0&&[self applyPresetState:state]&&_aiModel.selectedSegment==1;}
            printf("Profiles, preview, tiled RGB16, preset/project and legacy: %s\n",ok?"OK":"FAIL");exit(ok?0:1);
        }
        abTrial=false;
    }
    if(gaussianTrial){gaussianTrial=false;_gaussianBands=true;_gaussianSharp={.1f,.1f,.1f};[self openDetailBands:nil];_fine.integerValue=0;_medium.integerValue=0;_contrast.integerValue=0;_deconvMethod.selectedSegment=1;_aiDeconv.integerValue=0;[self bandChanged:nil];}
    if(gaussianSmoke){gaussianSmoke=false;[self smokeGaussian];return;}
    if(historySmoke){historySmoke=false;[self smokeHistory];return;}
    if(projectSmoke){projectSmoke=false;[self smokeProject];return;}
    if(presetThumbTrial){
        [self loadPresets];
        for(NSUInteger i=0;i<_presetRows.count;i++){
            NSDictionary *row=_presetRows[i];NSString *name=row[@"name"];
            if([name isEqualToString:@"Artistic 3"]||[name hasPrefix:@"Saturn"]!=presetThumbSaturn)continue;
            if(![self applyPresetState:row[@"state"]]){puts("Preset apply failed");exit(2);}
            NSData *thumb=[self presetThumbnail];if(!thumb){puts("Thumbnail failed");exit(2);}
            auto changed=[row mutableCopy];changed[@"thumbnail"]=thumb;_presetRows[i]=changed;
            printf("Rendered %s\n",name.UTF8String);
        }
        exit([self writePresets]?0:3);
    }
    if(presetTrial){presetTrial=false;[self openPresets:nil];if([url.path containsString:@"Saturno"]){for(NSUInteger i=0;i<_presetRows.count;i++)if([_presetRows[i][@"name"] isEqualToString:@"Saturn · Neutral"]){[_presetPicker selectItemAtIndex:i];[self choosePreset:_presetPicker];break;}_image.zoom=4;[self syncZoom];}else [self applyPreset:nil];}
    if(presetSmoke){
        [self openPresets:nil];[self applyPreset:nil];
        using namespace planetary::finish;
        NSDictionary *testSl=_presetRows[0][@"state"][@"sliders"];
        bool ok=_presetPreview.image!=nil&&_denoiseMode.selectedSegment==[ _presetRows[0][@"state"][@"denoise"] integerValue]&&_denoiseAmount[1].integerValue==[testSl[@"denoiseAI"] integerValue];
        auto at100=_pipeline->render([self finishSettings]);
        _presetStrength.doubleValue=50;[self presetStrengthChanged:nil];
        ok=ok&&_aiDeconv.integerValue==[testSl[@"ai"] integerValue]/2&&_referenceAmount.integerValue==50&&std::abs(_fine.doubleValue-[testSl[@"fine"] doubleValue]/2)<.01;
        auto at50=_pipeline->render([self finishSettings]);ok=ok&&at50.pixels!=at100.pixels;
        _presetStrength.doubleValue=0;[self presetStrengthChanged:nil];
        ok=ok&&_pipeline->render([self finishSettings]).pixels==pixels->pixels&&_referenceAmount.integerValue==0;
        _presetStrength.doubleValue=200;[self presetStrengthChanged:nil];
        ok=ok&&_aiDeconv.integerValue==[testSl[@"ai"] integerValue]*2&&_referenceAmount.integerValue==200&&_denoiseAmount[1].integerValue==std::min(100,2*[testSl[@"denoiseAI"] intValue]);
        auto at200=_pipeline->render([self finishSettings]);ok=ok&&at200.pixels!=at100.pixels;
        _presetStrength.doubleValue=100;[self presetStrengthChanged:nil];
        ok=ok&&_pipeline->render([self finishSettings]).pixels==at100.pixels;
        printf("Strength before gallery: %s\n",ok?"OK":"FAIL");
        // Color-only must retain every sharpening, denoise and geometric setting.
        _gaussianBands=true;_fine.integerValue=66;_medium.integerValue=42;_contrast.integerValue=23;
        _gaussianSharp={.15f,.12f,.09f};_denoiseAmount[1].integerValue=12;_aiDeconv.integerValue=0;
        NSDictionary *beforeColor=[self snapshotPreset];
        _presetScope.selectedSegment=1;_presetStrength.doubleValue=100;[self applyPreset:nil];
        NSDictionary *afterColor=[self snapshotPreset];
        bool scopeOK=true;
        for(NSString *key in @[@"fine",@"medium",@"contrast",@"ai",@"radius",@"mix",@"denoiseAI",@"denoiseNLM",@"finalAmount",@"fineNoise",@"mediumNoise",@"coarseNoise",@"limb",@"feather"])
            scopeOK=scopeOK&&[beforeColor[@"sliders"][key] isEqual:afterColor[@"sliders"][key]];
        for(NSString *key in @[@"gaussianBands",@"gaussianSharp",@"denoise",@"deconv",@"bandCenter",@"bandRadius",@"flipH",@"flipV"])
            scopeOK=scopeOK&&[beforeColor[key] isEqual:afterColor[key]];
        scopeOK=scopeOK&&[afterColor[@"sliders"][@"referenceAmount"] intValue]==100;
        _presetStrength.doubleValue=0;[self applyPreset:nil];
        scopeOK=scopeOK&&_fine.integerValue==66&&_gaussianBands&&_referenceAmount.integerValue==0;
        _presetScope.selectedSegment=0;_presetStrength.doubleValue=100;[self applyPreset:nil];
        printf("Color Only preserved spatial detail, algorithms and denoise; zero neutralizes color only: %s\n",scopeOK?"OK":"FAIL");
        ok=ok&&scopeOK;
        // Temporary 100-item gallery smoke; never save these rows to disk.
        NSMutableArray *savedRows=[_presetRows mutableCopy];
        for(int i=0;i<100;i++){NSMutableDictionary *entry=[savedRows.firstObject mutableCopy];entry[@"name"]=[NSString stringWithFormat:@"Temporary %03d",i];[_presetRows addObject:entry];}
        [self refreshPresetList:99];
        printf("Gallery cards %lu rows %lu scroller %d grid %.1f content %.1f\n",(unsigned long)_presetCards.count,(unsigned long)_presetRows.count,_presetScroll.hasVerticalScroller,_presetGrid.frame.size.height,_presetScroll.contentSize.height);
        ok=ok&&_presetCards.count==_presetRows.count&&_presetScroll.hasVerticalScroller&&_presetGrid.frame.size.height>_presetScroll.contentSize.height;
        [self choosePresetCard:_presetCards[99]];printf("Gallery selected %ld strength %ld\n",(long)_presetPicker.indexOfSelectedItem,(long)_presetStrength.integerValue);ok=ok&&_presetPicker.indexOfSelectedItem==99&&_presetStrength.integerValue==100;
        _presetRows=savedRows;[self refreshPresetList:0];[self applyPreset:nil];
        printf("Preset strength 0/50/100/200 + 100 gallery items: raw at zero, sliders scaled, exact return to 100: %s\n",ok?"OK":"FAIL");
        // Overwrite only temporary test-store row with actual current 70% result + tweak.
        NSDictionary *oldPreset=_presetRows[0];NSUInteger oldCount=_presetRows.count;
        _presetStrength.doubleValue=70;[self presetStrengthChanged:nil];_fine.integerValue=22;
        auto newResult=_pipeline->render([self finishSettings]);
        ok=ok&&[self replacePresetRow:oldPreset]&&_presetRows.count==oldCount&&_presetStrength.integerValue==100;
        auto updated=[NSArray arrayWithContentsOfURL:[self presetStoreURL]];
        ok=ok&&[updated[0][@"name"] isEqual:oldPreset[@"name"]]&&[updated[0][@"state"][@"sliders"][@"fine"] intValue]==22;
        ok=ok&&[self applyPresetState:updated[0][@"state"]]&&_pipeline->render([self finishSettings]).pixels==newResult.pixels;
        _presetRows[0]=oldPreset;[self refreshPresetList:0];[self applyPreset:nil];
        printf("Overwrite preset: same name/count, current settings and thumbnail, 100%% reload: %s\n",ok?"OK":"FAIL");
        auto url=[NSBundle.mainBundle URLForResource:@"Jupiter" withExtension:@"cube" subdirectory:@"palettes"];
        _customLook=planetary::colorref::loadCube(url.fileSystemRepresentation);
        [self selectReferenceAt:4];_referenceAmount.integerValue=77;
        auto br=std::make_shared<ColorBrush>(pixels->w,pixels->h);br->alpha[0]=0;
        _selections[0].brush=br;_selections[0].inverted=true;
        auto original=_pipeline->render([self finishSettings]);
        NSDictionary *row=@{@"name":@"Roundtrip Test",@"state":[self snapshotPortablePreset],@"thumbnail":[self presetThumbnail]};
        [_presetRows addObject:row];ok=ok&&[self writePresets];
        auto saved=[NSArray arrayWithContentsOfURL:[self presetStoreURL]];
        [self selectReferenceAt:0];_customLook.reset();_fine.integerValue=0;
        ok=ok&&saved.count==_presetRows.count&&[self applyPresetState:[saved.lastObject objectForKey:@"state"]];
        ok=ok&&_referenceIndex==4&&_referenceAmount.integerValue==77&&!_selections[0].brush&&_selections[0].inverted;
        [_presetRows removeLastObject];ok=ok&&[self writePresets]&&[NSArray arrayWithContentsOfURL:[self presetStoreURL]].count+1==saved.count;
        printf("Processing presets: factory thumbnail, custom LUT, brush, controls, persistence, pixel-identical reload, deletion: %s\n",ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
    if(familySmoke){
      familySmoke=false;
      [self cloudPrepare];[self cloudAnalyze:nil];
      if(!_cloudData){fprintf(stderr,"Analysis failed\n");exit(2);}
      auto original=_pipeline->render([self finishSettings]);
      _cloudOn.state=1;
      auto base=[self baseline191:original preview:NO];
      bool limbOK=_familyLimb.enabled&&[self cloudRender:original preview:YES].pixels==base.pixels;
      _familyLimb.doubleValue=100;[_familyLimb sendAction:_familyLimb.action to:_familyLimb.target];
      auto full=[self cloudRender:original preview:YES];
      if(const char* prefix=getenv("LIMB_CAPTURE")){
       for(auto pair:{std::make_pair(".base",&base),std::make_pair(".max",&full)}){
        auto &pix=pair.second->pixels;
        [[NSData dataWithBytes:pix.data() length:pix.size()*2] writeToFile:[NSString stringWithFormat:@"%s%s",prefix,pair.first] atomically:YES];
       }
      }
      _familyLimb.doubleValue=50;
      auto half=[self cloudRender:original preview:NO];
      size_t count=0;int delta=0;
      for(size_t j=0;j<full.pixels.size();j++){
       int diff=int(full.pixels[j])-base.pixels[j];count+=diff!=0;delta=std::max(delta,diff);
       limbOK&=diff>=0&&abs(int(half.pixels[j])*2-full.pixels[j]-base.pixels[j])<=1;
      }
      [self cloudResetAll:nil];
      limbOK&=count>0&&_familyLimb.doubleValue==0&&[self cloudRender:original preview:YES].pixels==base.pixels;
      auto data=_cloudData;
      for(NSView *v in _cloudRows.subviews)if([v isKindOfClass:NSSlider.class]&&v.tag==0){[(NSSlider*)v setDoubleValue:32];[self cloudChange:(NSControl*)v];}
      _soft.doubleValue=62;_cloudAmount.doubleValue=77;
      limbOK&=[self baseline191:original preview:NO].pixels==[self cloudRender:original preview:YES].pixels;
      printf("Limb neutral + 0/50/100 + reset + baseline %d, changed channels %zu, max delta %d\n",limbOK,count,delta);
      if(!limbOK)exit(5);
      _familyLimb.doubleValue=67;
      auto finish=[self cloudRender:original preview:YES];
      auto exportBytes=[self finishedExport:*_stackResult reference:_stackReference settings:[self finishSettings] format:0 crop:_crop];
      NSString *stem=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
      NSURL *project=[NSURL fileURLWithPath:[stem stringByAppendingString:@".psproj"]];
      NSString *tiff=[stem stringByAppendingString:@".tiff"];
      bool ok=finish.pixels!=original.pixels&&exportBytes.length>0&&[exportBytes writeToFile:tiff atomically:YES]&&[self writeProject:project];
      [self cloudClear];
      ok=ok&&[self readProject:project]&&[_cloudData isEqualToData:data]&&_familyLimb.doubleValue==67&&_cloudHue[0]==32&&_soft.doubleValue==62&&_cloudAmount.doubleValue==77&&_cloudOn.state;
      if(ok)ok=finish.pixels==[self cloudRender:_pipeline->render([self finishSettings]) preview:YES].pixels&&[exportBytes isEqualToData:[self finishedExport:*_stackResult reference:_stackReference settings:[self finishSettings] format:0 crop:_crop]];
      printf("Analyze + Families + project + TIFF %s (%lu bytes)\n",ok?"OK":"FAIL",(unsigned long)exportBytes.length);
      [NSFileManager.defaultManager removeItemAtURL:project error:nil];[NSFileManager.defaultManager removeItemAtPath:tiff error:nil];exit(ok?0:3);
    }
    if(stillSmoke){
        [_mixerButton performClick:nil];[_selectiveButton performClick:nil];
        bool independent=_mixerPanel.visible&&_selectivePanel.visible&&_selectiveButton.enabled;
        [_selectivePanel close];independent=independent&&_mixerPanel.visible;
        [_selectiveButton performClick:nil];independent=independent&&_mixerPanel.visible&&_selectivePanel.visible;
        printf("Independent color panels, direct controls and reopen: %s\n",independent?"OK":"FAIL");
        [_selectivePanel close];[_mixerPanel close];
        if(!independent){fflush(stdout);exit(1);}
        auto neutral=[self finishSettings];
        auto raw=_pipeline->render(neutral);
        bool ok=_stillMode&&!_rank&&!_stackButton.enabled&&!_saveStack.enabled&&_saveFinished.enabled&&_curvesButton.enabled
          &&_mixerButton.enabled&&_bandsButton.enabled&&[self->_image previewBits]==16&&raw.pixels==pixels->pixels;
        _fine.integerValue=65;[self contrastMove:nil];
        auto tuned=[self finishSettings];auto finish=_pipeline->render(tuned);
        auto written=[self finishedExport:*pixels reference:_stackReference settings:tuned format:0 crop:planetary::stack::Crop{}];
        ok=ok&&finish.pixels!=raw.pixels&&[written isEqualToData:[self exportData:finish format:0]];
        printf("Open Image %dx%d: 16-bit preview, no stack, controls and TIFF: %s\n",pixels->w,pixels->h,ok?"OK":"FAIL");
        fflush(stdout);exit(ok?0:1);
    }
}
-(BOOL)loadStill:(NSURL*)url {
    _mcpLoading=YES;_mcpIO=nil;const auto request=++_openRequest;
    auto work=^BOOL{
        @autoreleasepool{
            try{
                planetary::stack::Result data{};
                NSString *ext=url.pathExtension.lowercaseString;
                if([ext isEqualToString:@"ser"]){
                    FrameReader reader(url);
                    auto m=reader.metadata();
                    if(m.frame_count!=1)throw std::runtime_error("This SER has multiple frames. Use Open Video.");
                    if(uint64_t(m.width)*m.height>32000000)throw std::runtime_error("SER frame exceeds 32 megapixels.");
                    std::vector<uint8_t> raw(m.frame_bytes);reader.read_frame(0,raw);data=decodeStillSER(m,raw);
                }else if([@[@"fit",@"fits",@"fts"] containsObject:ext])data=decodeStillFITS(safe09::Read(url).name());
                else {
                  safe09::Read input(url);
                  if(input.file.n<0)data=decodeStillImage(url);
                  else {
                    NSFileHandle *h=[[NSFileHandle alloc]initWithFileDescriptor:input.file.n closeOnDealloc:NO];
                    NSData *bytes=[h readDataToEndOfFileAndReturnError:nil];if(!bytes.length)throw std::runtime_error("No readable image data");
                    data=decodeStillImage(url,bytes);
                  }
                }
                auto pixels=std::make_shared<planetary::stack::Result>(std::move(data));
                auto done=^{if(self->_openRequest==request)[self installStill:url image:pixels];};
                if(NSThread.isMainThread)done();else dispatch_async(dispatch_get_main_queue(),done);
                return YES;
            }catch(const std::exception& e){
                NSString *error=[NSString stringWithFormat:@"Could not open image: %@",[NSString stringWithUTF8String:e.what()]?:@"Unknown error"];
                auto fail=^{if(self->_openRequest==request){self->_mcpLoading=NO;self->_mcpIO=@"Import failed";self->_info.stringValue=error;if(stillSmoke){fprintf(stderr,"%s\n",error.UTF8String);exit(1);}}};
                if(NSThread.isMainThread)fail();else dispatch_async(dispatch_get_main_queue(),fail);
                return NO;
            }
        }
    };
    if(stillSmoke||stillTrial)return work();
    _info.stringValue=@"Reading image…";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{work();});
    return YES;
}
-(BOOL)importMediaURL:(NSURL*)url {
    NSString *ext=url.pathExtension.lowercaseString;
    if([@[@"ser",@"mov",@"mp4",@"avi"] containsObject:ext])return [self load:url];
    return [self loadStill:url];
}
-(IBAction)importMedia:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=NO;p.canChooseDirectories=NO;
    p.allowedFileTypes=@[@"public.image",@"ser",@"mov",@"mp4",@"avi",@"fit",@"fits",@"fts"];
    [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){
        if(result==NSModalResponseOK)[self importMediaURL:p.URL];
    }];
}
-(IBAction)openImage:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=NO;p.canChooseDirectories=NO;
    p.allowedFileTypes=@[@"public.image",@"ser",@"fit",@"fits",@"fts"];
    [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){
        if(result==NSModalResponseOK)[self loadStill:p.URL];
    }];
}
-(BOOL)load:(NSURL*)url {return [self load:url override:std::nullopt];}
-(void)describeBayer {
    BOOL avi=_reader&&_reader->source().avi!=nullptr;
    [_bayerPopup itemAtIndex:0].title=avi?@"Auto: Mono":@"Bayer: Auto";
    _bayerPopup.toolTip=avi?@"Auto keeps grayscale. Choose the camera pattern at the top left to debayer before preview, ranking and stacking. Changing it clears the stack.":@"Override the SER header. Changing the pattern recalculates analysis and clears the current stack.";
}
-(IBAction)changeBayer:(id)sender {
    if(!_reader||!_reader->canSetBayer()||!_url)return;
    const auto i=_bayerPopup.indexOfSelectedItem;
    const auto mode=i==0?std::nullopt:std::optional<Color>(i==1?Color::mono:Color(i+6));
    if(mode==_reader->source().bayer)return;
    [self load:_url override:mode];
}
-(BOOL)load:(NSURL*)url override:(std::optional<Color>)mode {
    NSString *ext=url.pathExtension.lowercaseString;
    if(![@[@"ser",@"mov",@"mp4",@"avi"] containsObject:ext]){
        _info.stringValue=@"Choose a SER, MOV, MP4 or AVI video.";
        return NO;
    }
    _mcpLoading=YES;_mcpIO=nil;const auto request=++_openRequest;
    auto prepare=^BOOL{
        try {
            auto candidate=std::make_shared<FrameReader>(url,MediaSource{nullptr,nullptr,mode});
        auto m=candidate->metadata();auto kind=static_cast<unsigned>(m.color);
        if(!(kind==0 || (kind>=8&&kind<=11) || kind==100 || kind==101))
            throw std::runtime_error("This mosaic format is not supported in preview.");
        if(uint64_t(m.width)*m.height>32000000u)
            throw std::runtime_error("Frame too large for this prototype.");
        std::vector<uint8_t> raw(size_t(m.frame_bytes));unsigned firstOK=0;for(;;){try{candidate->read_frame(firstOK,raw);break;}catch(const std::runtime_error&){if(++firstOK>=m.frame_count)throw;}}
        if(m.frame_count==1&&[ext isEqualToString:@"ser"]&&!mode&&!bayerOverrideSmoke){
            auto pixels=std::make_shared<planetary::stack::Result>(decodeStillSER(m,raw));
            auto install=^{if(self->_openRequest==request)[self installStill:url image:pixels];};
            if(NSThread.isMainThread)install();else dispatch_async(dispatch_get_main_queue(),install);
            return YES;
        }
        NSImage *first=preview(m,raw);

            auto pixels=std::make_shared<std::vector<uint8_t>>(std::move(raw));
            auto install=^{if(self->_openRequest==request){[self installVideo:url reader:candidate image:first pixels:pixels];if(firstOK)[self showIndex:firstOK];}};
            if(NSThread.isMainThread)install(); else dispatch_async(dispatch_get_main_queue(),install);
            return YES;
        }catch(const std::exception& e){
            NSString *error=[NSString stringWithFormat:@"Could not open video: %s",e.what()];
            if(initial)fprintf(stderr,"%s\n",e.what());
            auto fail=^{if(self->_openRequest==request){self->_mcpLoading=NO;self->_mcpIO=@"Import failed";self->_info.stringValue=error;if(self->_reader){[self describeBayer];auto b=self->_reader->source().bayer;[self->_bayerPopup selectItemAtIndex:!b?0:*b==Color::mono?1:NSInteger(*b)-6];}}};
            if(NSThread.isMainThread)fail(); else dispatch_async(dispatch_get_main_queue(),fail);
            return NO;
        }
    };
    if(initial||[ext isEqualToString:@"ser"])return prepare();
    _info.stringValue=@"Reading video frames…";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{@autoreleasepool{prepare();}});
    return YES;
}
-(IBAction)openFile:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=NO;p.canChooseDirectories=NO;
    p.allowedFileTypes=@[@"ser",@"mov",@"mp4",@"avi"];
    p.directoryURL=[NSURL fileURLWithPath:[NSHomeDirectory() stringByAppendingPathComponent:@"Downloads"]];
    [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){
        if(result==NSModalResponseOK)[self load:p.URL];
    }];
}
-(IBAction)slide:(id)sender { [self showIndex:_slider.integerValue-1];[_win makeFirstResponder:_image]; }
-(IBAction)jump:(id)sender { [self showIndex:std::max<NSInteger>(1,_number.integerValue)-1];[_win makeFirstResponder:_image]; }
-(IBAction)stepButton:(NSButton*)sender { [self showIndex:_index+sender.tag];[_win makeFirstResponder:_image]; }
#include "Installer.inc"
#include "Workbench.inc"
#include "SER.inc"
#include "Color07.inc"
#include "Files09.inc"
#include "DBBridge.inc"
#include "Details06.inc"
#include "RGB08.inc"
#include "MCP.inc"
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {return YES;}
@end
int main(int argc, char **argv){
    @autoreleasepool {
        if(argc==3&&(!strcmp(argv[1],"--preset-thumbs-jupiter")||!strcmp(argv[1],"--preset-thumbs-saturn"))){initial=@(argv[2]);presetThumbTrial=true;presetThumbSaturn=!strcmp(argv[1],"--preset-thumbs-saturn");stillTrial=true;background=true;}
        if(argc==3&&(!strcmp(argv[1],"--try-gaussian")||!strcmp(argv[1],"--smoke-gaussian"))){initial=@(argv[2]);gaussianSmoke=!strcmp(argv[1],"--smoke-gaussian");gaussianTrial=!gaussianSmoke;stillTrial=true;background=gaussianSmoke;}
        if(argc==3&&!strcmp(argv[1],"--smoke-video-project")){projectVideoSmoke=1;initial=@(argv[2]);background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-lunar-surface")){initial=@(argv[2]);lunarSurfaceSmoke=background=true;}
        if(argc==3&&!strcmp(argv[1],"--try-lunar-surface")){initial=@(argv[2]);lunarSurfaceTrial=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-portable-preset")){portablePresetSmoke=true;initial=@(argv[2]);stillTrial=true;background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-brush-wheel")){brushWheelSmoke=true;initial=@(argv[2]);stillTrial=true;background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-manual-brush")){manualBrushSmoke=true;initial=@(argv[2]);stillTrial=true;background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-live-brush")){liveBrushSmoke=true;initial=@(argv[2]);stillTrial=true;background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-crop-processing")){cropProcessingSmoke=true;initial=@(argv[2]);stillTrial=true;background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-history")){historySmoke=true;initial=@(argv[2]);stillTrial=true;background=true;}
        if(argc==4&&!strcmp(argv[1],"--ab-test")){abTest=stillTrial=background=true;initial=@(argv[2]);}
        if(argc==3&&!strcmp(argv[1],"--ab-trial")){abTrial=stillTrial=true;initial=@(argv[2]);}
        if(argc==3&&!strcmp(argv[1],"--smoke-import")){initial=@(argv[2]);importSmoke=true;stillSmoke=true;background=true;}
        if(argc==3&&(!strcmp(argv[1],"--smoke-project")||!strcmp(argv[1],"--try-project"))){
            projectSmoke=!strcmp(argv[1],"--smoke-project");projectTrial=!projectSmoke;initial=@(argv[2]);stillTrial=projectSmoke;background=projectSmoke;
        }
        if(argc==3&&(!strcmp(argv[1],"--try-presets")||!strcmp(argv[1],"--smoke-presets"))){
            initial=@(argv[2]);presetSmoke=!strcmp(argv[1],"--smoke-presets");presetTrial=!presetSmoke;stillTrial=true;background=presetSmoke;
        }
        if(argc==3&&(!strcmp(argv[1],"--try-image")||!strcmp(argv[1],"--smoke-image"))){
            initial=@(argv[2]);stillSmoke=!strcmp(argv[1],"--smoke-image");stillTrial=!stillSmoke;background=stillSmoke;
        }
        if(argc==3 && !strcmp(argv[1],"--smoke"))smoke=@(argv[2]);
        if(argc==3 && (!strcmp(argv[1],"--zones")||!strcmp(argv[1],"--background-zones"))){background=!strcmp(argv[1],"--background-zones");initial=@(argv[2]);initialStack=true;initialZones=true;startZoom=true;}
        if(argc==3 && !strcmp(argv[1],"--finish")){initial=@(argv[2]);initialStack=true;initialFinish=true;}
        if(argc==3 && (!strcmp(argv[1],"--detail")||!strcmp(argv[1],"--smoke-detail"))){
            initial=@(argv[2]);initialStack=true;initialFinish=true;detailLaunch=true;
            detailSmoke=!strcmp(argv[1],"--smoke-detail");background=detailSmoke;
        }
        if(argc==3 && (!strcmp(argv[1],"--color")||!strcmp(argv[1],"--smoke-color"))){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;
            colorSmoke=!strcmp(argv[1],"--smoke-color");background=colorSmoke;
        }
        if(argc==3 && !strcmp(argv[1],"--smoke-export")){
            initial=@(argv[2]);initialStack=true;background=true;exportSmoke=true;
        }
        if(argc==3 && !strcmp(argv[1],"--smoke-wave")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;background=true;waveSmoke=true;
        }
        if(argc==3 && (!strcmp(argv[1],"--wiener")||!strcmp(argv[1],"--smoke-wiener"))){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;wienerTrial=true;
            wienerSmoke=!strcmp(argv[1],"--smoke-wiener");background=wienerSmoke;
        }
        if(argc==3 && !strcmp(argv[1],"--smoke-chain")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;chainSmoke=true;background=true;
        }
        if(argc==3 && !strcmp(argv[1],"--smoke-finished")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;finishedSmoke=true;background=true;
        }
        if(argc==3 && !strcmp(argv[1],"--smoke-fine-noise")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;noiseSmoke=true;background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-drizzle")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;drizzleSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-crop")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;cropSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-alignment")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;alignmentSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-pixfrac")){
            initial=@(argv[2]);initialStack=true;pixfracSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-bayer-override")){
            initial=@(argv[2]);bayerOverrideSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-auto-analysis")){
            initial=@(argv[2]);autoAnalysisSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-actual-pixels")){
            initial=@(argv[2]);initialStack=true;actualPixelsSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--try-color-brush")){
            initial=@(argv[2]);initialStack=true;brushTrial=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-color-brush")){
            initial=@(argv[2]);initialStack=true;brushSmoke=background=true;
        }
        if(argc==3&&(!strcmp(argv[1],"--try-saturn-drizzle")||!strcmp(argv[1],"--smoke-saturn-drizzle"))){
            initial=@(argv[2]);initialStack=true;deblurDrizzleSmoke=!strcmp(argv[1],"--smoke-saturn-drizzle");deblurDrizzleTrial=!deblurDrizzleSmoke;background=deblurDrizzleSmoke;
        }
        if(argc==3&&!strcmp(argv[1],"--try-slate")){initial=@(argv[2]);initialStack=true;referenceTrial=true;slateTrial=true;}
        if(argc==3&&(!strcmp(argv[1],"--try-reference")||!strcmp(argv[1],"--smoke-reference"))){
            initial=@(argv[2]);initialStack=true;referenceSmoke=!strcmp(argv[1],"--smoke-reference");referenceTrial=!referenceSmoke;background=referenceSmoke;
        }
        if(argc==3&&!strcmp(argv[1],"--try-deblur")){
            initial=@(argv[2]);initialStack=true;denoiseTrial=true;deblurTrial=true;
        }
        if(argc==3&&!strcmp(argv[1],"--try-denoise")){
            initial=@(argv[2]);initialStack=true;denoiseTrial=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-denoise-lab")){
            initial=@(argv[2]);initialStack=true;denoiseSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--try-selective-color")){
            initial=@(argv[2]);initialStack=true;selectiveTrial=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-selective-color")){
            initial=@(argv[2]);initialStack=true;selectiveSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-detail-bands")){
            initial=@(argv[2]);initialStack=true;detailBandsSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-slider-reset")){
            initial=@(argv[2]);initialStack=true;sliderResetSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--try-clahe")){initial=@(argv[2]);initialStack=true;claheTrial=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-clahe")){initial=@(argv[2]);initialStack=true;claheSmoke=background=true;}
        if(argc==3&&!strcmp(argv[1],"--try-orton")){initial=@(argv[2]);initialStack=true;initialFinish=true;ortonTrial=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-orton")){initial=@(argv[2]);initialStack=true;ortonSmoke=background=true;}
        if(argc==3&&!strcmp(argv[1],"--smoke-final-sharpen")){
            initial=@(argv[2]);initialStack=true;finalSharpenSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-color-curves")){
            initial=@(argv[2]);initialStack=true;colorCurvesSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-curves")){
            initial=@(argv[2]);initialStack=true;curvesSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-color-mixer")){
            initial=@(argv[2]);initialStack=true;colorMixerSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-deconv-mix")){
            initial=@(argv[2]);initialStack=true;deconvMixSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-mask")){
            initial=@(argv[2]);initialStack=true;colorLaunch=true;maskSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-orientation")){
            initial=@(argv[2]);initialStack=true;orientationSmoke=background=true;
        }
        if(argc==3&&!strcmp(argv[1],"--smoke-families")){initial=@(argv[2]);familySmoke=stillTrial=background=true;}
        if(smoke)background=true;
        if(argc==3 && !strcmp(argv[1],"--preview"))initial=@(argv[2]);
        NSApplication *app=[NSApplication sharedApplication];[app setActivationPolicy:(projectVideoSmoke||familySmoke)?NSApplicationActivationPolicyProhibited:NSApplicationActivationPolicyRegular];
        Browser *d=[Browser new];app.delegate=d;[app run];return 0;
    }
}
