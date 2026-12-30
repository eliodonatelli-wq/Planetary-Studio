#include "Last.hpp"
@interface FinishGraph:NSView {
    last::Hist bins;
    last::Params level;
    int handle;
}
@property(copy) void (^edit)(int,double);
-(void)update:(const last::Hist&)h settings:(const last::Params&)t;
@end
@implementation FinishGraph
-(void)update:(const last::Hist&)h settings:(const last::Params&)t {bins=h;level=t;self.needsDisplay=YES;}
-(double)position:(int)i {
    return i==2?level[0]+(level[1]-level[0])*pow(.5,level[2]):level[i];
}
-(void)drawRect:(NSRect)dirty {
    [[NSColor colorWithWhite:.065 alpha:1] setFill];NSRectFill(self.bounds);
    double w=self.bounds.size.width-16,h=self.bounds.size.height-19;
    double peak=log1p(*std::max_element(bins.begin(),bins.end()));
    [slateHeading() setFill];
    if(peak>0)for(int i=0;i<256;i++)NSRectFill(NSMakeRect(8+w*i/256,16,w/256+.1,h*log1p(bins[i])/peak));
    for(int k=0;k<3;k++){
        double x=8+w*[self position:k]/100;
        NSColor *c=[NSColor colorWithWhite:k==0?.16:(k==1?1:.55) alpha:1];
        [NSColor.whiteColor setStroke];auto p=[NSBezierPath bezierPath];
        [p moveToPoint:NSMakePoint(x,16)];[p lineToPoint:NSMakePoint(x-6,3)];[p lineToPoint:NSMakePoint(x+6,3)];[p closePath];[c setFill];[p fill];[p stroke];
    }
}
-(void)moveToX:(double)x {
    double v=std::clamp((x-8)*100/(self.bounds.size.width-16),0.,100.);
    if(handle==2)v=log(std::clamp((v-level[0])/(level[1]-level[0]),.0625,.840896415))/log(.5);
    if(self.edit)self.edit(handle,v);
}
-(void)mouseDown:(NSEvent*)e {
    double x=[self convertPoint:e.locationInWindow fromView:nil].x,d=1e9;
    for(int k=0;k<3;k++){double diff=fabs(8+[self position:k]*(self.bounds.size.width-16)/100-x);if(diff<d){d=diff;handle=k;}}
    if(e.clickCount==2)self.edit(handle,last::neutral[handle]);else [self moveToX:x];
}
-(void)mouseDragged:(NSEvent*)e {[self moveToX:[self convertPoint:e.locationInWindow fromView:nil].x];}
@end
