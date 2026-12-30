-(NSArray*)lastState {
    auto a=[NSMutableArray array];for(double v:_last)[a addObject:@(v)];return a;
}
-(void)readLast:(id)a strength:(double)f {
    _last=last::neutral;
    if([a isKindOfClass:NSArray.class]&&[a count]==10){
        for(int i=0;i<10;i++){
            if(![a[i] isKindOfClass:NSNumber.class])continue;
            double v=[a[i] doubleValue];
            if(std::isfinite(v))_last[i]=std::clamp(std::lerp(last::neutral[i],v,f),last::low[i],last::high[i]);
        }
        if(_last[1]-_last[0]<1){_last[0]=0;_last[1]=100;}
    }
}
-(void)syncLast {
    if(!_lastPanel)return;
    for(int i=0;i<10;i++){
        _lastSlider[i].doubleValue=_last[i];
        _lastValue[i].stringValue=[NSString stringWithFormat:i==3?@"%+.2f EV":i==2?@"%.2f":i<2?@"%.1f%%":@"%+.1f",_last[i]];
    }
    [_lastGraph update:_lastBins settings:_last];
}
-(void)lastRefresh {
    [self syncLast];if(!_stackResult||_image.cropMode)return;
    if(_image.pickColor||_selectiveMask)[self cancelColorPreview];
    _after=YES;_lastOnly=YES;[self showStackResult];_lastOnly=NO;
}
-(void)changeLast:(int)i value:(double)v {
    double unit=(i==2||i==3)?100.:10.;
    v=std::clamp(round(v*unit)/unit,last::low[i],last::high[i]);
    if(i==0)v=std::min(v,_last[1]-1);
    if(i==1)v=std::max(v,_last[0]+1);
    _last[i]=v;[self lastRefresh];
}
-(IBAction)lastSlide:(NSSlider*)s {[self changeLast:int(s.tag) value:s.doubleValue];}
-(void)stopWhite {
    _image.pickWhite=nil;_whiteButton.title=@"Pick White Balance";_lastNote.stringValue=@"";
}
-(IBAction)lastReset:(id)sender {
    [self stopWhite];_last=last::neutral;[self lastRefresh];
}
-(IBAction)lastAuto:(id)sender {
    if(!_lastBase||_image.cropMode)return;
    [self stopWhite];
    if(last::automatic(last::histogram(*_lastBase),_last))[self lastRefresh];
    else _lastNote.stringValue=@"Too little usable signal for Auto Levels.";
}
-(void)sampleWhiteX:(double)x y:(double)y {
    [self stopWhite];if(!_lastBase||!_showingStack||_image.cropMode||!_after)return;
    auto &b=*_lastBase;
    if(_turnDegrees){
        auto p=turn::Map(b.w,b.h,_turnDegrees).source(x,y);x=p.x;y=p.y;
        if(x<0||y<0||x>=1||y>=1){_lastNote.stringValue=@"Pick inside the image.";return;}
    }
    int u=std::clamp(int(x*b.w),0,b.w-1),v=std::clamp(int(y*b.h),0,b.h-1);
    if(_flipH.state)u=b.w-1-u;if(_flipV.state)v=b.h-1-v;
    // Solve for absolute WB positions on the post-Families input. Exclude clipped output.
    auto current=b;last::apply(current,_last);
    for(int j=std::max(v-3,0);j<=std::min(v+3,b.h-1);j++)
      for(int i=std::max(u-3,0);i<=std::min(u+3,b.w-1);i++){
        auto p=current.pixels.data()+3*(j*b.w+i);
        if(std::min({p[0],p[1],p[2]})<2600||std::max({p[0],p[1],p[2]})>64224)p[0]=0;
        else std::copy_n(b.pixels.data()+3*(j*b.w+i),3,p);
      }
    if(!last::white(current,u,v,_last)){_lastNote.stringValue=@"Choose a brighter, unclipped neutral area.";return;}
    [self lastRefresh];_lastNote.stringValue=@"WB sampled · refine Temperature and Tint.";
}
-(IBAction)pickWhite:(id)sender {
    if(_image.pickWhite){[self stopWhite];return;}
    if(!_stackResult||_image.cropMode)return;
    [self cancelColorPreview];[self lastRefresh];
    __weak Browser *weakSelf=self;
    _image.pickWhite=^(double x,double y){[weakSelf sampleWhiteX:x y:y];};
    _whiteButton.title=@"Cancel Pick";_lastNote.stringValue=@"Click a neutral area in the finished image.";
}
-(void)lastClosed:(NSNotification*)note {[self stopWhite];}
-(IBAction)openLast:(id)sender {
    if(!_stackResult||_image.cropMode)return;
    if(!_lastPanel){
        _lastPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,390,570) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
        _lastPanel.title=@"Final Finish · Levels, Tone & Color";_lastPanel.releasedWhenClosed=NO;
        _lastPanel.floatingPanel=YES;_lastPanel.hidesOnDeactivate=YES;
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(lastClosed:) name:NSWindowWillCloseNotification object:_lastPanel];
        auto body=_lastPanel.contentView;
        auto label=[&](NSString*s,int x,int y,int w){auto l=[NSTextField labelWithString:s];l.frame=NSMakeRect(x,y,w,19);l.font=[NSFont systemFontOfSize:12];[body addSubview:l];return l;};
        auto button=[&](NSString*s,int x,int y,int w,SEL sel){auto b=[NSButton buttonWithTitle:s target:self action:sel];b.frame=NSMakeRect(x,y,w,28);[body addSubview:b];return b;};
        label(@"LEVELS · Output histogram",14,540,220).textColor=slateHeading();
        button(@"Auto Levels",253,534,124,@selector(lastAuto:)).toolTip=@"Adjust gamma conservatively, ignoring black sky. Keeps both endpoints.";
        _lastGraph=[[FinishGraph alloc] initWithFrame:NSMakeRect(14,438,362,93)];
        __weak Browser *weakSelf=self;_lastGraph.edit=^(int i,double v){[weakSelf changeLast:i value:v];};
        [body addSubview:_lastGraph];
        label(@"TONE",14,322,130).textColor=slateHeading();
        label(@"COLOR",14,166,130).textColor=slateHeading();
        NSArray *names=@[@"Black",@"White",@"Gamma",@"Exposure",@"Contrast",@"Highlights",@"Shadows",@"Saturation",@"Temperature",@"Tint"];
        int rows[]={408,348,378,292,262,232,202,136,106,76};
        for(int i=0;i<10;i++){
            int y=rows[i];label(names[i],14,y,94);
            auto s=makeResettableSlider(last::neutral[i],last::low[i],last::high[i],self,@selector(lastSlide:));
            s.frame=NSMakeRect(108,y,190,21);s.accessibilityLabel=names[i];s.tag=i;s.continuous=YES;
            _lastSlider[i]=s;[body addSubview:s];_lastValue[i]=label(@"",300,y,77);_lastValue[i].alignment=NSTextAlignmentRight;
        }
        _whiteButton=button(@"Pick White Balance",12,38,180,@selector(pickWhite:));
        button(@"Reset Levels, Tone & Color",192,38,188,@selector(lastReset:));
        _lastNote=label(@"",16,10,360);
        styleSlatePanel(_lastPanel);
        auto frame=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        [_lastPanel setFrameTopLeftPoint:NSMakePoint(std::max(NSMinX(frame),NSMaxX(frame)-705),NSMaxY(frame)-44)];
    }
    [self cancelColorPreview];[self lastRefresh];
    if(!_settingPreset)[_lastPanel makeKeyAndOrderFront:nil];
}
-(NSArray*)lastColorsFrom:(NSDictionary*)state {
    auto merged=[[self lastState] mutableCopy];NSArray *a=state[@"lastFinish"];
    for(int k=7;k<10;k++)merged[k]=([a isKindOfClass:NSArray.class]&&a.count==10)?a[k]:@0;
    return merged;
}
