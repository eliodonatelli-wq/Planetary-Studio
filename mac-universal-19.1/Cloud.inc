static const unsigned char cloudRGB[7][3]={{56,143,250},{51,214,171},{255,189,61},{242,74,43},{173,108,255},{242,110,193},{182,226,67}};
-(void)limbChanged:(id)sender {
 _familyLimbLabel.stringValue=[NSString stringWithFormat:@"%.0f%%",_familyLimb.doubleValue];
 if(sender&&_cloudBase&&_stackResult&&_showingStack){_cloudOn.state=1;_after=true;[self showStackResult];}
}
-(void)cloudClear {
 _familyLimbMap=nil;_familyLimb.enabled=NO;_familyLimb.doubleValue=0;[self limbChanged:nil];
 _cloudAmount.doubleValue=100;_cloudPercent.stringValue=@"100%";
 _cloudBlur.clear();_soft.doubleValue=20;_softLabel.stringValue=@"20%";
 _cloudBase=nil;_cloudData=nil;_cloudOn.state=0;_cloudOn.enabled=NO;
 _cloudThumb.image=nil;_cloudRows.subviews=@[];
 _cloudNote.stringValue=@"Analyze after finishing your image.";
}
-(planetary::stack::Result)cloudRender:(planetary::stack::Result)r preview:(BOOL)preview {
 if(!_cloudBase)return r;
 if(_cloudWidth!=r.w||_cloudBase.length!=r.pixels.size()*2){
  if(preview&&!_image.cropMode){[self cloudClear];_cloudNote.stringValue=@"Image changed · Analyze again";}
  return r;
 }
 const double mix=_cloudAmount.doubleValue/100.;
 if(!_cloudOn.state||mix<=0)return r;
 auto p=(const unsigned char*)_cloudData.bytes;int n=*p;p+=1+3*n;
 double U[7],V[7];bool changed=false;
 for(int k=0;k<n;k++){
  double angle=_cloudHue[k]*M_PI/180,scale=1+_cloudSat[k]/100;
  U[k]=scale*cos(angle)-1;V[k]=scale*sin(angle);changed|=angle!=0||scale!=1;
 }
 // Same scalar on the three channels, applied before the hue rotation.
 if(_familyLimb.doubleValue>0&&_familyLimbMap.length==size_t(r.w)*r.h*2){
  const auto *g=(const uint16_t*)_familyLimbMap.bytes;
  double strength=mix*_familyLimb.doubleValue*.005/65535.;
  for(size_t i=0;i<r.pixels.size();i+=3){
   if(!g[i/3])continue;
   auto z=r.pixels.data()+i;
   double peak=std::max({z[0],z[1],z[2]})/65535.;
   double head=std::clamp((1.-peak)/.50,0.,1.);
   double scale=1+strength*g[i/3]*head*head*(3-2*head);
   for(int j=0;j<3;j++)z[j]=uint16_t(std::min(65535L,lround(z[j]*scale)));
  }
 }
 if(!changed)return r;
 double softness=_soft.doubleValue*.01;
 if(softness>0&&_cloudBlur.empty())_cloudBlur=families10::smooth(p,r.w,r.h,n);
 auto linear=[](double a){a/=65535;return a<=.04045?a/12.92:pow((a+.055)/1.055,2.4);};
 auto enc=[](double a){return (uint16_t)std::clamp(lround(65535*(a<=.0031308?12.92*a:1.055*pow(a,1/2.4)-.055)),0L,65535L);};
 for(size_t i=0;i<r.pixels.size();i+=3,p+=n){
  auto z=r.pixels.data()+i;
  double u=1,v=0;
  for(int k=0;k<n;k++){
   double weight=p[k];
   if(softness>0)weight+=softness*(_cloudBlur[(i/3)*n+k]-weight);
   u+=U[k]*weight/255;v+=V[k]*weight/255;
  }
  if(u==1&&v==0)continue;
  double a=linear(z[0]),b=linear(z[1]),c=linear(z[2]),y=.2126*a+.7152*b+.0722*c;
  double x=(a-y)/1.5748,h=(c-y)/1.8556,R=1.5748*(u*x-v*h),B=1.8556*(u*h+v*x),G=-(.2126*R+.0722*B)/.7152;
  double q=std::min({1.,(1-y)/std::max({1e-12,R,G,B}),y/std::max({1e-12,-R,-G,-B})});
  double rr=y+q*R,gg=y+q*G,bb=y+q*B;
  if(mix<1){rr=a+mix*(rr-a);gg=b+mix*(gg-b);bb=c+mix*(bb-c);}
  z[0]=enc(rr);z[1]=enc(gg);z[2]=enc(bb);
 }
 return r;
}
-(void)cloudAmountChanged:(id)sender {
 _cloudPercent.stringValue=[NSString stringWithFormat:@"%.0f%%",_cloudAmount.doubleValue];
 if(_cloudBase&&_cloudOn.state&&_stackResult&&_showingStack){_after=true;[self showStackResult];}
}
-(void)softChanged:(id)sender {
 _softLabel.stringValue=[NSString stringWithFormat:@"%.0f%%",_soft.doubleValue];
 if(_cloudBase&&_cloudOn.state&&_stackResult&&_showingStack){_after=true;[self showStackResult];}
}
-(void)cloudResetAll:(id)sender {
 _familyLimb.doubleValue=0;[self limbChanged:nil];
 _soft.doubleValue=20;_softLabel.stringValue=@"20%";
 _cloudAmount.doubleValue=100;_cloudPercent.stringValue=@"100%";
 if(!_cloudBase)return;
 for(NSView *v in _cloudRows.subviews){
  if(![v isKindOfClass:NSSlider.class])continue;
  NSSlider *slider=(NSSlider*)v;
  int t=(int)slider.tag;
  slider.doubleValue=0;
  _cloudHue[t/2]=_cloudSat[t/2]=0;
  _cloudValue[t].stringValue=(t%2)?@"0%":@"0°";
 }
 if(_stackResult&&_showingStack){_after=true;[self showStackResult];}
}
-(void)cloudChange:(NSControl*)sender {
 if(!_cloudBase)return;
 if(sender!=_cloudOn){
 int t=(int)sender.tag,k=t/2;
 double value=sender.doubleValue;
 if(t%2&&value>0)value*=2;
 (t%2?_cloudSat[k]:_cloudHue[k])=value;
 _cloudValue[t].stringValue=[NSString stringWithFormat:t%2?@"%+.0f%%":@"%+.0f°",value];
 _cloudOn.state=1;
 }
 _after=true;[self showStackResult];
}
-(void)cloudAnalyze:(id)sender {
 if(!_stackResult||_image.cropMode||!_showingStack){_cloudNote.stringValue=@"Show a finished image first.";return;}
 [self cancelColorPreview];_after=true;[self showStackResult];
 NSString *path=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
 NSString *out=[path stringByAppendingString:@".out"];
 @try{
 try{
 auto r=_pipeline->render([self finishSettings]);
 NSData *base=[NSData dataWithBytes:r.pixels.data() length:r.pixels.size()*2];
 if(![base writeToFile:path atomically:YES])throw std::runtime_error("Write failed");
#if defined(__arm64__)
 NSString *arch=@"arm64";
#else
 NSString *arch=@"x86_64";
#endif
 NSString *dir=[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:arch];
 NSTask *job=[NSTask new];job.executableURL=[NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"python/bin/python3.12"]];
 job.currentDirectoryURL=[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
 job.arguments=@[@"-I",@"-S",@"-B",[dir stringByAppendingPathComponent:@"analyze.py"],path,@(r.w).stringValue,@(r.h).stringValue];
 if(![job launchAndReturnError:nil])throw std::runtime_error("Python unavailable");
 [job waitUntilExit];NSData *d=[NSData dataWithContentsOfFile:out];auto p=(const unsigned char*)d.bytes;
 if(job.terminationStatus||!d.length||!*p||*p>7||d.length!=1+*p*(3+size_t(r.w)*r.h)+size_t(r.w)*r.h*2)throw std::runtime_error("No reliable disk");
 NSUInteger bytes=size_t(r.w)*r.h*2;
 NSData *gain=[d subdataWithRange:NSMakeRange(d.length-bytes,bytes)];
 d=[d subdataWithRange:NSMakeRange(0,d.length-bytes)];p=(const unsigned char*)d.bytes;
 double hue[7]={},sat[7]={};BOOL enabled=_cloudOn.state;
 if(_cloudData){
  auto prev=(const unsigned char*)_cloudData.bytes;int a=*prev,b=*p;
  double common[7][7]={},mass[7]={},size[7]={};
  const int ow=_cloudRegion.w(),oh=_cloudRegion.h();
  if(ow<1||oh<1||_cloudData.length!=1+a*(3+size_t(ow)*oh))return;
  for(int row=0;row<r.h;row++)for(int col=0;col<r.w;col++){
   size_t i=size_t(row)*r.w+col;
   // Only compare spatial support in normalized coordinates. Never resize a saved mask into the new result.
   size_t oi=size_t((row+.5)*oh/r.h)*ow+size_t((col+.5)*ow/r.w);
   auto l=prev+1+(3+oi)*a;auto h=p+1+(3+i)*b;
   for(int x=0;x<a;x++){mass[x]+=l[x];for(int y=0;y<b;y++)common[x][y]+=std::min(l[x],h[y]);}
   for(int y=0;y<b;y++)size[y]+=h[y];
  }
  auto scoreFor=[&](int x,int y){
    double overlap=2*common[x][y]/(mass[x]+size[y]+1);
    if(!_familyTransfer)return overlap;
    auto u=prev+1+x*3;auto v=p+1+y*3;
    auto chroma=[](const unsigned char *rgb,int j){return log((rgb[j]+5.)/(rgb[1]+5.));};
    double delta=hypot(chroma(u,0)-chroma(v,0),chroma(u,2)-chroma(v,2));
    if(overlap<.45||delta>.24)return 0.;
    return .78*overlap+.22*exp(-delta*delta/.0144);
  };
  bool used[7]={};
  for(int x=0;x<a;x++)if(_cloudHue[x]||_cloudSat[x]){
   double best=.50;int match=-1;
   for(int y=0;y<b;y++){double score=scoreFor(x,y);
    if(!used[y]&&score>best){best=score;match=y;}}
   if(_familyTransfer&&match>=0){
    bool uncertain=best<.57;
    for(int y=0;y<b;y++)if(y!=match&&scoreFor(x,y)>best-.055)uncertain=true;
    for(int t=0;t<a;t++)if(t!=x&&scoreFor(t,match)>best-.055)uncertain=true;
    if(uncertain)match=-1;
   }
   if(match<0){_cloudNote.stringValue=@"Old masks kept · Reset edits to retry";return;}
   used[match]=true;hue[match]=_cloudHue[x];sat[match]=_cloudSat[x];
  }
 }
 double savedSoft=_soft.doubleValue;double savedAmount=_cloudAmount.doubleValue;
 [self cloudInstall:d base:base image:r hue:hue sat:sat enabled:enabled amount:savedAmount soft:savedSoft limbMap:gain limb:_familyLimb.doubleValue];
 }catch(...){_cloudNote.stringValue=@"Analysis failed · Check disk and input.";}
 }@finally{for(NSString *f in @[path,out])[NSFileManager.defaultManager removeItemAtPath:f error:nil];}
}
-(void)cloudInstall:(NSData*)d base:(NSData*)base image:(const planetary::stack::Result&)r hue:(double*)hue sat:(double*)sat enabled:(BOOL)enabled amount:(double)savedAmount soft:(double)savedSoft limbMap:(NSData*)gain limb:(double)amount {
 auto p=(const unsigned char*)d.bytes;
 [self cloudClear];_familyLimbMap=gain;_familyLimb.enabled=gain!=nil;_familyLimb.doubleValue=amount;[self limbChanged:nil];_soft.doubleValue=savedSoft;[self softChanged:nil];_cloudAmount.doubleValue=savedAmount;
 _cloudPercent.stringValue=[NSString stringWithFormat:@"%.0f%%",savedAmount];
 _cloudOn.state=enabled;_cloudRegion=_pipelineRegion;_cloudBase=base;_cloudData=d;_cloudWidth=r.w;
 int n=*p;
 NSBitmapImageRep *rep=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:NULL pixelsWide:r.w pixelsHigh:r.h bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:r.w*3 bitsPerPixel:24];
 auto dst=rep.bitmapData;auto masks=p+1+3*n;
 for(size_t i=0;i<size_t(r.w)*r.h;i++)
 for(int j=0;j<3;j++){int t=0;for(int k=0;k<n;k++)t+=masks[i*n+k]*cloudRGB[k][j];dst[3*i+j]=std::min(255,(t+127)/255);}
 NSImage *thumb=[[NSImage alloc]initWithSize:NSMakeSize(r.w,r.h)];[thumb addRepresentation:rep];_cloudThumb.image=thumb;
 _cloudOn.enabled=YES;_cloudNote.stringValue=[NSString stringWithFormat:@"%d families · Map / Sample",n];
 auto add=[&](NSView *v,int x,int y,int w,int h){v.frame=NSMakeRect(x,y,w,h);[_cloudRows addSubview:v];};
 for(int k=0;k<n;k++){
 int y=307-45*k;
 _cloudHue[k]=hue[k];_cloudSat[k]=sat[k];
 add([NSTextField labelWithString:@(k+1).stringValue],4,y-24,17,20);
 for(int j=0;j<2;j++){
 auto rgb=j?p+1+3*k:cloudRGB[k];
 NSView *sw=[NSView new];sw.wantsLayer=YES;sw.layer.cornerRadius=4;
 sw.layer.backgroundColor=[NSColor colorWithSRGBRed:rgb[0]/255. green:rgb[1]/255. blue:rgb[2]/255. alpha:1].CGColor;
 sw.toolTip=j?@"Image sample":@"Map label";add(sw,22+j*32,y-28,29,27);
 int t=2*k+j,x=94+179*j;
 auto slider=[[FamilySlider alloc]initWithFrame:NSZeroRect];slider.minValue=j?-100:-180;slider.maxValue=j?100:180;slider.target=self;slider.action=@selector(cloudChange:);
 slider.doubleValue=j?(sat[k]>0?sat[k]/2:sat[k]):hue[k];
  slider.tag=t;slider.continuous=YES;slider.toolTip=j?@"Saturation":@"Hue";add(slider,x,y-26,126,23);
 auto val=[NSTextField labelWithString:[NSString stringWithFormat:j?@"%+.0f%%":@"%+.0f°",(j?sat[k]:hue[k])]];val.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightMedium];val.alignment=NSTextAlignmentRight;
 _cloudValue[t]=val;add(val,x+126,y-24,46,20);
 }
 }
 [self showStackResult];
}
-(void)cloudOpen:(id)sender {
 [self cloudPrepare];[_cloudPanel makeKeyAndOrderFront:nil];
}
-(void)cloudPrepare {
 if(!_cloudPanel){
 _cloudPanel=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,472,689) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
 _cloudPanel.title=@"Color Families";_cloudPanel.floatingPanel=YES;_cloudPanel.releasedWhenClosed=NO;
 auto add=[&](NSView *v,int x,int y,int w,int h){v.frame=NSMakeRect(x,y+100,w,h);[_cloudPanel.contentView addSubview:v];};
 add([NSButton buttonWithTitle:@"Analyze" target:self action:@selector(cloudAnalyze:)],10,550,102,30);
 _cloudOn=[NSButton checkboxWithTitle:@"Apply" target:self action:@selector(cloudChange:)];
 add(_cloudOn,120,554,72,23);
 _cloudNote=[NSTextField labelWithString:@""];add(_cloudNote,196,554,270,22);
 _cloudThumb=[NSImageView new];_cloudThumb.imageScaling=NSImageScaleProportionallyUpOrDown;
 _cloudThumb.wantsLayer=YES;_cloudThumb.layer.backgroundColor=NSColor.blackColor.CGColor;
 add(_cloudThumb,14,358,444,186);
 for(int j=0;j<3;j++){
 auto label=[NSTextField labelWithString:@[@"Map / Sample",@"Hue",@"Saturation"][j]];
 label.font=[NSFont systemFontOfSize:12 weight:NSFontWeightSemibold];label.textColor=NSColor.secondaryLabelColor;
 add(label,j==0?15:j==1?109:288,333,93,19);
 }
 _cloudRows=[NSView new];add(_cloudRows,12,26,448,307);
 auto note=[NSTextField labelWithString:@"Saved in projects · Excluded from presets"];note.font=[NSFont systemFontOfSize:11];add(note,16,-96,375,18);
 add([NSTextField labelWithString:@"Limb Correction"],16,-62,117,20);
 _familyLimb=[[FamilySlider alloc]initWithFrame:NSZeroRect];_familyLimb.minValue=0;_familyLimb.maxValue=100;_familyLimb.initialValue=0;
 _familyLimb.target=self;_familyLimb.action=@selector(limbChanged:);_familyLimb.continuous=YES;
 _familyLimb.toolTip=@"Analyze to estimate the limb profile. Double-click to reset.";
 add(_familyLimb,136,-63,158,23);
 _familyLimbLabel=[NSTextField labelWithString:@"0%"];_familyLimbLabel.alignment=NSTextAlignmentRight;add(_familyLimbLabel,296,-62,51,20);
 add([NSTextField labelWithString:@"Softness"],16,-30,65,20);
 _soft=[[FamilySlider alloc]initWithFrame:NSZeroRect];_soft.minValue=0;_soft.maxValue=100;_soft.initialValue=20;
 _soft.target=self;_soft.action=@selector(softChanged:);_soft.continuous=YES;
 add(_soft,82,-31,212,23);
 _softLabel=[NSTextField labelWithString:@"20%"];_softLabel.alignment=NSTextAlignmentRight;add(_softLabel,296,-30,51,20);
 add([NSTextField labelWithString:@"Amount"],16,2,65,20);
 _cloudAmount=[[FamilySlider alloc]initWithFrame:NSZeroRect];
 _cloudAmount.minValue=0;_cloudAmount.maxValue=100;_cloudAmount.initialValue=100;
 _cloudAmount.target=self;_cloudAmount.action=@selector(cloudAmountChanged:);_cloudAmount.continuous=YES;
 add(_cloudAmount,82,1,212,23);
 _cloudPercent=[NSTextField labelWithString:@"100%"];_cloudPercent.alignment=NSTextAlignmentRight;
 add(_cloudPercent,296,2,51,20);
 add([NSButton buttonWithTitle:@"Reset All" target:self action:@selector(cloudResetAll:)],356,0,104,26);
 [self cloudClear];NSRect screen=_win.screen.visibleFrame;
 [_cloudPanel setFrameTopLeftPoint:NSMakePoint(MIN(NSMaxX(screen)-480,NSMaxX(_win.frame)+6),MIN(NSMaxY(screen),NSMaxY(_win.frame)))];
 }
}

-(planetary::stack::Result)baseline191:(planetary::stack::Result)r preview:(BOOL)preview {
 if(!_cloudBase)return r;
 if(_cloudWidth!=r.w||_cloudBase.length!=r.pixels.size()*2){
  if(preview&&!_image.cropMode){[self cloudClear];_cloudNote.stringValue=@"Image changed · Analyze again";}
  return r;
 }
 const double mix=_cloudAmount.doubleValue/100.;
 if(!_cloudOn.state||mix<=0)return r;
 auto p=(const unsigned char*)_cloudData.bytes;int n=*p;p+=1+3*n;
 double U[7],V[7];bool changed=false;
 for(int k=0;k<n;k++){
  double angle=_cloudHue[k]*M_PI/180,scale=1+_cloudSat[k]/100;
  U[k]=scale*cos(angle)-1;V[k]=scale*sin(angle);changed|=angle!=0||scale!=1;
 }
 if(!changed)return r;
 double softness=_soft.doubleValue*.01;
 if(softness>0&&_cloudBlur.empty())_cloudBlur=families10::smooth(p,r.w,r.h,n);
 auto linear=[](double a){a/=65535;return a<=.04045?a/12.92:pow((a+.055)/1.055,2.4);};
 auto enc=[](double a){return (uint16_t)std::clamp(lround(65535*(a<=.0031308?12.92*a:1.055*pow(a,1/2.4)-.055)),0L,65535L);};
 for(size_t i=0;i<r.pixels.size();i+=3,p+=n){
  auto z=r.pixels.data()+i;
  double u=1,v=0;
  for(int k=0;k<n;k++){
   double weight=p[k];
   if(softness>0)weight+=softness*(_cloudBlur[(i/3)*n+k]-weight);
   u+=U[k]*weight/255;v+=V[k]*weight/255;
  }
  if(u==1&&v==0)continue;
  double a=linear(z[0]),b=linear(z[1]),c=linear(z[2]),y=.2126*a+.7152*b+.0722*c;
  double x=(a-y)/1.5748,h=(c-y)/1.8556,R=1.5748*(u*x-v*h),B=1.8556*(u*h+v*x),G=-(.2126*R+.0722*B)/.7152;
  double q=std::min({1.,(1-y)/std::max({1e-12,R,G,B}),y/std::max({1e-12,-R,-G,-B})});
  double rr=y+q*R,gg=y+q*G,bb=y+q*B;
  if(mix<1){rr=a+mix*(rr-a);gg=b+mix*(gg-b);bb=c+mix*(bb-c);}
  z[0]=enc(rr);z[1]=enc(gg);z[2]=enc(bb);
 }
 return r;
}
