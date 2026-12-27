@interface ToneCurveView : NSView
@property(copy) void (^edited)(const planetary::finish::ToneCurve&);
-(NSRect)plot;
-(void)showCurves:(const std::array<planetary::finish::ToneCurve,6>&)curves channel:(int)c;
-(unsigned)referenceChannels;
@end
@implementation ToneCurveView {
    planetary::finish::ToneCurve _tone;
    std::array<planetary::finish::ToneCurve,6> _references;
    int _channel,_selected;
}
-(NSRect)plot{return NSInsetRect(self.bounds,10,10);}
-(void)showCurves:(const std::array<planetary::finish::ToneCurve,6>&)curves channel:(int)c {
    _references=curves;_tone=curves[c];_channel=c;_selected=-1;[self setNeedsDisplay:YES];
}
-(unsigned)referenceChannels {
    // All four tone channels share input/output axes. Chroma and saturation do not.
    unsigned mask=0;
    if(_channel<4)
        for(int i=0;i<4;i++)if(i!=_channel&&_references[i].active())mask|=1u<<i;
    return mask;
}
-(NSPoint)position:(planetary::finish::TonePoint)p {
    const auto r=[self plot];
    return NSMakePoint(NSMinX(r)+p.x*NSWidth(r),NSMinY(r)+p.y*NSHeight(r));
}
-(void)drawRect:(NSRect)dirty {
    const auto rect=[self plot];
    [[NSColor controlBackgroundColor] setFill];NSRectFill(rect);
    [[NSColor gridColor] setStroke];NSFrameRect(rect);
    for(int i=1;i<4;i++){
        const CGFloat a=i/4.;
        [NSBezierPath strokeLineFromPoint:[self position:{float(a),0}] toPoint:[self position:{float(a),1}]];
        [NSBezierPath strokeLineFromPoint:[self position:{0,float(a)}] toPoint:[self position:{1,float(a)}]];
    }
    [NSBezierPath strokeLineFromPoint:[self position:{0,_tone.relative?.5f:0.f}]
                            toPoint:[self position:{1,_tone.relative?.5f:1.f}]];
    NSArray<NSColor *> *colors=@[NSColor.labelColor,NSColor.systemRedColor,
        NSColor.systemGreenColor,NSColor.systemBlueColor,NSColor.systemPurpleColor,NSColor.systemOrangeColor];
    auto stroke=[&](const planetary::finish::ToneCurve& curve,NSColor *color,CGFloat width){
        std::array<float,planetary::finish::ToneCurve::steps+1> lut;
        curve.makeTable(lut);
        NSBezierPath *path=[NSBezierPath bezierPath];path.lineWidth=width;
        [path moveToPoint:[self position:{0,lut[0]}]];
        for(int i=1;i<=128;i++)[path lineToPoint:[self position:{i/128.f,lut[i*32]}]];
        [color setStroke];[path stroke];
    };
    const auto mask=[self referenceChannels];
    for(int i=0;i<4;i++)
        if(mask&(1u<<i))stroke(_references[i],[colors[i] colorWithAlphaComponent:.52],1.0);
    NSColor *color=colors[_channel];
    stroke(_tone,color,2.0);
    for(size_t i=0;i<_tone.points.size();++i){
        auto p=[self position:_tone.points[i]];
        NSBezierPath *dot=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x-4,p.y-4,8,8)];
        [(i==size_t(_selected)?NSColor.labelColor:color) setFill];[dot fill];
    }
}
-(int)pointNear:(NSPoint)p {
    CGFloat closest=9;int index=-1;
    for(size_t i=0;i<_tone.points.size();++i){
        auto q=[self position:_tone.points[i]];
        const CGFloat d=std::hypot(q.x-p.x,q.y-p.y);
        if(d<closest){index=int(i);closest=d;}
    }
    return index;
}
-(void)commit {
    [self setNeedsDisplay:YES];if(self.edited)self.edited(_tone);
}
-(void)mouseDown:(NSEvent*)e {
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    _selected=[self pointNear:p];
    if(_selected>=0){[self setNeedsDisplay:YES];return;}
    auto rect=[self plot];
    if(!NSPointInRect(p,rect)||_tone.points.size()>=16)return;
    const float x=(p.x-NSMinX(rect))/NSWidth(rect),y=(p.y-NSMinY(rect))/NSHeight(rect);
    auto it=std::lower_bound(_tone.points.begin(),_tone.points.end(),x,[](auto a,float f){return a.x<f;});
    if(it==_tone.points.begin()||it==_tone.points.end()||x-std::prev(it)->x<.007f||it->x-x<.007f)return;
    _selected=int(it-_tone.points.begin());
    _tone.points.insert(it,{x,std::clamp(y,_tone.relative?0.f:std::prev(it)->y,_tone.relative?1.f:it->y)});
    [self commit];
}
-(void)mouseDragged:(NSEvent*)e {
    if(_selected<0)return;
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    const auto r=[self plot];
    const int i=_selected,last=int(_tone.points.size())-1;
    auto& q=_tone.points[i];
    q.x=std::clamp(float((p.x-NSMinX(r))/NSWidth(r)),i>0?_tone.points[i-1].x+.007f:0.f,i<last?_tone.points[i+1].x-.007f:1.f);
    q.y=std::clamp(float((p.y-NSMinY(r))/NSHeight(r)),i>0&&!_tone.relative?_tone.points[i-1].y:0.f,i<last&&!_tone.relative?_tone.points[i+1].y:1.f);
    [self commit];
}
-(void)rightMouseDown:(NSEvent*)e {
    const int i=[self pointNear:[self convertPoint:e.locationInWindow fromView:nil]];
    if(i<=0||i>=int(_tone.points.size())-1)return;
    _tone.points.erase(_tone.points.begin()+i);_selected=-1;[self commit];
}
@end
