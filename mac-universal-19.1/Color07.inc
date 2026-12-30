-(NSDictionary*)cRules {
 static NSDictionary *rules;static dispatch_once_t once;
 dispatch_once(&once,^{
 const char *spec=
#include "ColorSchema.inc"
 ;
 rules=[NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:spec length:strlen(spec)] options:0 error:nil];
 });
 return rules;
}
-(NSString*)cValidate:(NSDictionary*)q {
 NSArray *spec=[self cRules][q[@"op"]];NSDictionary *fields=spec[2];
 for(NSString *k in spec[1])if(!q[k])return [@"Missing " stringByAppendingString:k];
 auto number=[](id n){return [n isKindOfClass:NSNumber.class]&&CFGetTypeID((__bridge CFTypeRef)n)!=CFBooleanGetTypeID()&&std::isfinite([n doubleValue]);};
 int edits=0;
 for(NSString *k in q){
   if([@[@"op",@"revision",@"image_id"] containsObject:k])continue;
   id d=fields[k],z=q[k];if(!d)return @"Unknown color field";edits++;
   if([d isKindOfClass:NSArray.class]){
      if(!number(z))return @"Number required";
      double x=[z doubleValue],step=[d[2] doubleValue];
      if(x<[d[0] doubleValue]||x>[d[1] doubleValue]||(step&&fabs(round(x/step)-x/step)>1e-6))return [@"Range or increment: " stringByAppendingString:k];
   }else if([d isEqual:@"boolean"]){
      if(CFGetTypeID((__bridge CFTypeRef)z)!=CFBooleanGetTypeID())return @"Boolean required";
   }else if([k isEqual:@"points"]){
      bool curve=[d isEqual:@"curve"];if(![z isKindOfClass:NSArray.class]||[z count]<(curve?2:1)||[z count]>(curve?16:32))return @"Invalid point count";
      double u=-1,v=-1;
      for(NSArray *pair in (NSArray*)z){
         if(![pair isKindOfClass:NSArray.class]||pair.count!=2||!number(pair[0])||!number(pair[1]))return @"Expected pairs";
         double x=[pair[0] doubleValue],y=[pair[1] doubleValue];
         if(x<0||x>1||y<0||y>1)return @"Point outside image or graph";
         if(curve&&(x-u<.0069999||(![q[@"channel"] isEqual:@"saturation"]&&y<v)))return @"Curve ordering or spacing";
         u=x;v=y;
      }
   }else if(![[d componentsSeparatedByString:@" "] containsObject:z])return @"Unknown choice";
 }
 return fields.count&&!edits?@"Missing edits":nil;
}
-(NSArray*)cOptions:(NSString*)group field:(NSString*)field {
 return [[self cRules][group][2][field] componentsSeparatedByString:@" "];
}
-(NSArray*)cGlobal {return @[_temp,_tint,_sat,_vib,_black];}
-(NSArray*)cGlobalNames {return @[@"temperature",@"tint",@"saturation",@"vibrance",@"black_point"];}
-(NSArray*)cLayerNames {return @[@"hue_range",@"feather",@"min_luma",@"max_luma",@"hue_shift",@"saturation",@"brightness",@"temperature",@"tint"];}
-(NSArray*)cLastNames {return @[@"black",@"white",@"gamma",@"exposure_ev",@"contrast",@"highlights",@"shadows",@"saturation",@"temperature",@"tint"];}
-(NSString*)cReply:(NSString*)op png:(NSData*)data {
 NSMutableDictionary *global=[NSMutableDictionary dictionary],*mx=[NSMutableDictionary dictionary],*cur=[NSMutableDictionary dictionary],*lastValues=[NSMutableDictionary dictionary];
 for(int i=0;i<5;i++)global[[self cGlobalNames][i]]=@([[self cGlobal][i] doubleValue]);
 for(int i=0;i<7;i++){
    auto a=_mixer.values[i];
    mx[[self cOptions:@"mixer" field:@"band"][i]]=@{@"hue":@(round(a[0]*100)),@"saturation":@(round(a[1]*100)),@"brightness":@(round(a[2]*100))};
 }
 for(int i=0;i<6;i++){
    NSMutableArray *pts=[NSMutableArray array];
    for(auto p:_curves[i].points)[pts addObject:@[@(p.x),@(p.y)]];
    cur[[self cOptions:@"curve" field:@"channel"][i]]=pts;
 }
 for(int i=0;i<10;i++)lastValues[[self cLastNames][i]]=@(_last[i]);
 NSMutableArray *layers=[NSMutableArray array],*rows=[NSMutableArray array];
 for(auto &s:_selections){
    [layers addObject:@{@"layer":@(layers.count+1),@"kind":s.manual?@"manual":@"automatic",@"enabled":@(s.enabled),@"luminance_only":@(!s.manual&&s.byLuma),@"invert":@(s.inverted),@"brush":@(s.brush!=nullptr),@"ready":@(s.ready()),@"sample_rgb16":s.sampled?@[@(s.sample[0]),@(s.sample[1]),@(s.sample[2])]:NSNull.null,@"hue_range":@(s.range),@"feather":@(s.feather),@"min_luma":@(s.lo),@"max_luma":@(s.hi),@"hue_shift":@(s.hue),@"saturation":@(round(s.sat*100)),@"brightness":@(round(s.light*100)),@"temperature":@(round(s.temp*100)),@"tint":@(round(s.tint*100))}];
 }
 auto raw=(const unsigned char*)_cloudData.bytes;
 for(int i=0;raw&&i<*raw;i++){
    auto c=raw+1+3*i;auto label=cloudRGB[i];
    [rows addObject:@{@"family":@(i+1),@"sample_rgb":@[@(c[0]),@(c[1]),@(c[2])],@"label_rgb":@[@(label[0]),@(label[1]),@(label[2])],@"hue":@(_cloudHue[i]),@"saturation":@(_cloudSat[i])}];
 }
 NSMutableDictionary *r=[@{@"action":op,@"image_id":_dID,@"revision":@(_mcpRender),@"receipt":NSUUID.UUID.UUIDString,@"can_color_undo":@(_cUndo!=nil&&_cRev==_mcpRender),
 @"viewer":_after?@"after":@"before",@"source_width":@(_stackResult->w),@"source_height":@(_stackResult->h),@"global_color":global,@"reference":@{@"source":[self cOptions:@"reference" field:@"source"][std::clamp<NSInteger>(_referenceIndex,0,4)],@"mix":@(_referenceAmount.doubleValue),@"custom_available":@(_customLook!=nullptr),@"picker":_cNote?:@"idle"},
 @"mixer":mx,@"curves":cur,@"selection":@(_selectedColor+1),@"layers":layers,@"brush":@{@"size_px":@(_colorBrushSize.doubleValue),@"opacity":@(_colorBrushOpacity.doubleValue),@"softness":@(_colorBrushSoftness.doubleValue)},
 @"families":@{@"rows":rows,@"apply":@(_cloudOn.state==1),@"amount":@(_cloudAmount.doubleValue),@"softness":@(_soft.doubleValue),@"limb_correction":@(_familyLimb.doubleValue),@"limb_available":@(_familyLimbMap!=nil)},@"last":lastValues} mutableCopy];
 if([op isEqual:@"histogram"]){NSMutableArray *bins=[NSMutableArray array];for(auto n:_lastBins)[bins addObject:@(n)];r[@"histogram"]=bins;}
 if(data){
    unsigned char digest[32];CC_SHA256(data.bytes,(CC_LONG)data.length,digest);NSMutableString *hex=[NSMutableString string];for(auto b:digest)[hex appendFormat:@"%02x",b];
    r[@"sha256"]=hex;r[@"png_bytes"]=@(data.length);
 }
 return [[NSString alloc]initWithData:[NSJSONSerialization dataWithJSONObject:r options:0 error:nil] encoding:NSUTF8StringEncoding];
}
-(void)cSync {
 [self refreshColorMixer];[self loadSelectionControls];[self syncLast];if(_curvesPanel)[self changeCurveMode:nil];
 [self contrastMove:nil];
}
-(dispatch_block_t)cSave {
 auto layers=_selections;auto index=_selectedColor;auto mix=_mixer;auto curves=_curves;auto finish=_last;
 auto look=_referenceLook,custom=_customLook;auto idx=_referenceIndex;double pct=_referenceAmount.doubleValue;
 NSString *title=[_referencePopup itemAtIndex:4].title;
 NSArray *sliders=[[self cGlobal] valueForKey:@"doubleValue"];
 double size=_colorBrushSize.doubleValue,soft=_colorBrushSoftness.doubleValue,opacity=_colorBrushOpacity.doubleValue;
 NSData *cd=_cloudData,*cb=_cloudBase,*gain=_familyLimbMap;BOOL enabled=_cloudOn.state;
 double amount=_cloudAmount.doubleValue,blur=_soft.doubleValue,limb=_familyLimb.doubleValue;
 std::array<double,7> hue{},sat{};std::copy_n(_cloudHue,7,hue.begin());std::copy_n(_cloudSat,7,sat.begin());
 __weak Browser *weak=self;
 return ^{
   Browser *s=weak;if(!s)return;
   for(int i=0;i<5;i++)[(NSSlider*)[s cGlobal][i] setDoubleValue:[sliders[i] doubleValue]];
   s->_selections=layers;s->_selectedColor=index;s->_mixer=mix;s->_curves=curves;s->_last=finish;
   s->_referenceLook=look;s->_customLook=custom;s->_referenceIndex=idx;s->_referenceAmount.doubleValue=pct;
   [s->_referencePopup itemAtIndex:4].title=title;[s->_referencePopup itemAtIndex:4].enabled=bool(custom);[s->_referencePopup selectItemAtIndex:idx];
   s->_colorBrushSize.doubleValue=size;s->_colorBrushSoftness.doubleValue=soft;s->_colorBrushOpacity.doubleValue=opacity;
   if(cd){
      auto h=hue,t=sat;
      [s cloudInstall:cd base:cb image:(s->_croppedBasis?*s->_croppedBasis:*s->_stackResult) hue:h.data() sat:t.data() enabled:enabled amount:amount soft:blur limbMap:gain limb:limb];
   }else [s cloudClear];
   [s cSync];
 };
}
-(BOOL)cPointX:(double)x y:(double)y {
 if(x<0||y<0||x>=1||y>=1)return NO;
 if(_turnDegrees){
    auto r=_pipelineRegion;auto p=turn::Map(r.w(),r.h(),_turnDegrees).source(x,y);
    return p.x>=0&&p.x<1&&p.y>=0&&p.y<1;
 }
 return YES;
}
-(void)cLastPrepare {
 BOOL old=_settingPreset;_settingPreset=YES;
 if(!_lastPanel)[self openLast:nil];else if(!_lastBase)[self showStackResult];
 _settingPreset=old;
}
-(NSString*)cMap:(NSString*)view png:(NSData* __autoreleasing*)out {
 planetary::stack::Result r{};
 if([view isEqual:@"families"]){
    NSBitmapImageRep *rep=(NSBitmapImageRep*)_cloudThumb.image.representations.firstObject;
    if(!_cloudData||!rep||![rep isKindOfClass:NSBitmapImageRep.class]||rep.samplesPerPixel!=3||rep.bitsPerSample!=8||!rep.bitmapData)return @"Analyze families first";
    r.w=rep.pixelsWide;r.h=rep.pixelsHigh;if(size_t(r.w)*r.h>4000000)return @"Map exceeds 4 MP";
    r.pixels.resize(size_t(r.w)*r.h*3);
    for(int y=0;y<r.h;y++){auto p=rep.bitmapData+y*rep.bytesPerRow;for(int x=0;x<3*r.w;x++)r.pixels[size_t(y)*r.w*3+x]=257*p[x];}
 }else{
    if(!_selections[_selectedColor].ready())return @"Select or sample a region first";
    BOOL old=_historyMute;_historyMute=YES;_selectiveMask=YES;
    BOOL ok=NO;auto rev=_mcpRender;
    try{[self showStackResult];ok=rev!=_mcpRender&&[_image dCopyPixels:r];}
    catch(...){ok=NO;}
    _selectiveMask=NO;[self showStackResult];_historyMute=old;
    if(!ok)return @"No mask preview or over 4 MP";
 }
 *out=[self exportData:r format:2];if(!*out)return @"PNG failed";
 return [self cReply:view png:*out];
}
-(NSString*)cRequest:(NSDictionary*)q image:(NSData* __autoreleasing*)out {
 NSString *op=q[@"op"];NSString *error=[self cValidate:q];if(error)return error;
 auto is=[&](NSString *k){return [op isEqual:k];};
 BOOL old=_settingPreset;_settingPreset=YES;
 if(!_selectivePanel)[self openSelectiveColor:nil];[self cloudPrepare];_settingPreset=old;
 if(is(@"color"))return [self cReply:op png:nil];
 if(!_after&&_beforeAfter.enabled)return @"Show After locally before color edits";
 NSUInteger rev=_mcpRender;
 BOOL hadUndo=_cUndo&&_cRev==rev;
 if(is(@"histogram")||is(@"color_map")){
    NSString *reply=nil;
    if(is(@"histogram")){[self cLastPrepare];if(!_lastBase)return @"Histogram unavailable";}
    else reply=[self cMap:q[@"view"] png:out];
    if(hadUndo)_cRev=_mcpRender;
    if(_dRev==rev)_dRev=_mcpRender;
    if(reply&&!*out)return reply;
    return [self cReply:reply?q[@"view"]:op png:*out];
 }
 if(is(@"color_undo")){
    if(!hadUndo)return @"No current color edit to restore";
    _cUndo();_cUndo=nil;return [self cReply:op png:nil];
 }
 auto undo=[self cSave];
 auto i=[&](NSString *key){return [q[key] integerValue];};
 auto d=[&](NSString *key){return [q[key] doubleValue];};
 auto ix=[&](NSString *key){return [[self cOptions:op field:key] indexOfObject:q[key]];};
 auto group=q[@"group"];auto reset=[&](NSString *k){return [group isEqual:k]||[group isEqual:@"all_color"];};
 auto val=[&](NSString *key,double fallback){return q[key]?d(key):fallback;};
 NSString *action=q[@"action"];
 if(is(@"global_color")){
    for(int k=0;k<5;k++){NSString *key=[self cGlobalNames][k];if(q[key])[(NSSlider*)[self cGlobal][k] setDoubleValue:d(key)];}
    [self contrastMove:nil];
 }else if(is(@"reference")){
    if([q[@"source"] isEqual:@"picker"]){
       if(q[@"mix"])return @"Choose the reference first, then set mix";
       auto panel=[NSOpenPanel openPanel];panel.allowedFileTypes=@[@"cube",@"jpg",@"jpeg",@"png",@"tif",@"tiff",@"heic",@"webp"];
       panel.message=@"Planetary Studio 19.6.1 · Choose a local color reference";panel.allowsMultipleSelection=NO;panel.canChooseDirectories=NO;
       NSString *identity=_dID;NSTimer *timer=_mcpTimer;_cNote=@"waiting";
       [panel beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){
          self->_cNote=@"canceled";
          if(result!=NSModalResponseOK||timer!=self->_mcpTimer||identity!=self->_dID||rev!=self->_mcpRender||self->_dOwner.lock()!=self->_stackResult||!self->_showingStack||self->_stackStop||self->_mcpLoading)return;
          try{
             auto look=[self readColorReference:panel.URL];if(!look)throw std::runtime_error("invalid reference");
             self->_customLook=look;[self->_referencePopup itemAtIndex:4].title=@"Custom";[self->_referencePopup itemAtIndex:4].enabled=YES;
             [self selectReferenceAt:4];if(self->_mcpRender==rev){undo();self->_cNote=@"render failed";return;}
             self->_cRev=self->_mcpRender;self->_cUndo=undo;self->_cNote=@"loaded";
          }catch(...){self->_cNote=@"failed";}
       }];
       return [self cReply:op png:nil];
    }
    if(q[@"source"]&&ix(@"source")==4&&!_customLook)return @"Choose custom reference on Mac first";
    if(q[@"mix"])_referenceAmount.doubleValue=d(@"mix");
    if(q[@"source"]){try{[self selectReferenceAt:ix(@"source")];}catch(...){undo();return @"Reference unavailable";}}
    else [self contrastMove:nil];
 }else if(is(@"mixer")){
    if(!q[@"hue"]&&!q[@"saturation"]&&!q[@"brightness"])return @"Specify mixer adjustment";
    for(int k=0;k<3;k++){NSString *key=@[@"hue",@"saturation",@"brightness"][k];if(q[key])_mixer.values[ix(@"band")][k]=d(key)/100.;}
    [self refreshColorMixer];[self contrastMove:nil];
 }else if(is(@"curve")){
    auto k=ix(@"channel");auto c=planetary::finish::ToneCurve::defaults()[k];
    if(q[@"points"]){c.points.clear();for(NSArray *pt in q[@"points"])c.points.push_back({[pt[0] floatValue],[pt[1] floatValue]});}
    _curves[k]=std::move(c);if(_curvesPanel){_curvesMode.selectedSegment=k;[self changeCurveMode:nil];}
    [self contrastMove:nil];
 }else if(is(@"selection")){
    if(q[@"kind"]&&![action isEqual:@"add"])return @"kind only for add";
    if(q[@"layer"]&&![action isEqual:@"select"])return @"Use select before editing a layer";
    if([action isEqual:@"select"]){
       if(i(@"layer")<1||i(@"layer")>_selections.size())return @"Invalid layer";
       [_selectionPicker selectItemAtIndex:i(@"layer")-1];[self chooseSelectiveLayer:_selectionPicker];
    }else if([action isEqual:@"add"]){
       [self addSelectiveLayer:nil];
       if([q[@"kind"] isEqual:@"manual"]){_colorSelectionType.selectedSegment=1;[self changeColorSelectionType:nil];[self stopColorBrush];}
    }else if([action isEqual:@"remove"]){
       if(_selections.size()<2)return @"Cannot remove sole layer";
       [self removeSelectiveLayer:nil];
    }else if([action isEqual:@"clear_brush"])[self clearColorBrush:nil];
    else [self resetSelectiveColor:nil];
 }else if(is(@"selective")){
    auto &s=_selections[_selectedColor];bool manual=q[@"kind"]?[q[@"kind"] isEqual:@"manual"]:s.manual;
    if(manual&&(q[@"luminance_only"]||q[@"invert"]||q[@"min_luma"]||q[@"max_luma"]||q[@"hue_range"]||q[@"feather"]))return @"Automatic selection only";
    if(q[@"invert"]&&!s.sampled&&!val(@"luminance_only",s.byLuma))return @"Sample or select luminance first";
    if(q[@"hue_range"]&&val(@"luminance_only",s.byLuma))return @"Hue range disabled in luminance mode";
    if(val(@"min_luma",s.lo)>=val(@"max_luma",s.hi))return @"Invalid luminance limits";
    if(manual!=s.manual){_colorSelectionType.selectedSegment=manual;[self changeColorSelectionType:nil];[self stopColorBrush];}
    if(q[@"enabled"])s.enabled=i(@"enabled");
    if(q[@"invert"])s.inverted=i(@"invert");
    if(q[@"luminance_only"])s.byLuma=i(@"luminance_only");
    for(int k=0;k<9;k++){NSString *key=[self cLayerNames][k];if(q[key])_selectiveSliders[k].integerValue=i(key);}
    [self changeSelectiveColor:nil];
 }else if(is(@"sample_color")){
    if(_selections[_selectedColor].manual||![self cPointX:d(@"x") y:d(@"y")])return @"Choose an automatic layer and valid image point";
    [self pickSelectiveColor:nil];if(!_samplePixels){[self cancelColorPreview];undo();return @"Sample unavailable";}
    [self sampleSelectiveX:d(@"x") y:d(@"y")];
 }else if(is(@"brush")){
    auto &s=_selections[_selectedColor];if(!s.ready())return @"Selection not ready";
    bool settings=[action isEqual:@"settings"];
    NSArray *points=q[@"points"];
    if(settings?(points||(!q[@"opacity"]&&!q[@"softness"]&&!q[@"size_px"])):!points)return @"Supply points for strokes only";
    if(!settings){
       if(s.manual!=([action isEqual:@"paint"]||[action isEqual:@"erase"]))return @"Wrong stroke mode";
       if(val(@"opacity",_colorBrushOpacity.doubleValue)<=0)return @"Opacity is zero";
       if([action isEqual:@"erase"]&&!s.brush)return @"Empty manual mask";
       for(NSArray *p in points)if(![self cPointX:[p[0] doubleValue] y:[p[1] doubleValue]])return @"Outside visible image";
    }
    _colorBrushSize.doubleValue=val(@"size_px",_colorBrushSize.doubleValue);
    _colorBrushSoftness.doubleValue=val(@"softness",_colorBrushSoftness.doubleValue);
    _colorBrushOpacity.doubleValue=val(@"opacity",_colorBrushOpacity.doubleValue);
    [self refreshSelectiveColor];
    if(!settings){
       _colorBrushMode.selectedSegment=([action isEqual:@"paint"]||[action isEqual:@"subtract"])?1:2;
       NSPoint a{};BOOL start=YES;
       try{
         for(NSArray *p in points){
           NSPoint b=NSMakePoint([p[0] doubleValue],[p[1] doubleValue]);
           [self paintColorMaskFrom:start?b:a to:b begins:start];a=b;start=NO;
         }
       }catch(...){[self stopColorBrush];undo();return @"Brush failed";}
       [self stopColorBrush];
    }else [self contrastMove:nil];
 }else if(is(@"analyze_families")){
    NSData *previous=_cloudData;[self cloudAnalyze:nil];
    if(!_cloudData||previous==_cloudData){if(hadUndo)_cRev=_mcpRender;return @"Analysis failed or ambiguous. Previous masks retained. Read color again."; }
 }else if(is(@"families")||is(@"family")){
    if(!_cloudData)return @"Analyze families first";
    if(is(@"family")){
       int k=int(i(@"family"))-1;if(k>=*(const unsigned char*)_cloudData.bytes||(!q[@"hue"]&&!q[@"saturation"]))return @"Invalid family number or empty adjustment";
       for(NSView *view in _cloudRows.subviews)if([view isKindOfClass:NSSlider.class]){
          NSSlider *slider=(NSSlider*)view;NSInteger t=slider.tag;
          if(t/2!=k)continue;NSString *key=t%2?@"saturation":@"hue";
          if(q[key]){double z=d(key);slider.doubleValue=t%2&&z>0?z*.5:z;[self cloudChange:slider];}
       }
    }else{
       if(q[@"limb_correction"]&&!_familyLimbMap)return @"Limb map unavailable";
       NSInteger savedApply=_cloudOn.state;_cloudOn.state=0;
       _cloudAmount.doubleValue=val(@"amount",_cloudAmount.doubleValue);[self cloudAmountChanged:nil];
       _soft.doubleValue=val(@"softness",_soft.doubleValue);[self softChanged:nil];
       _familyLimb.doubleValue=val(@"limb_correction",_familyLimb.doubleValue);[self limbChanged:nil];
       _cloudOn.state=q[@"apply"]?i(@"apply"):savedApply;[self cloudChange:_cloudOn];
    }
 }else if(is(@"levels")||is(@"tone")||is(@"finish_color")){
    if(is(@"levels")&&val(@"white",_last[1])-val(@"black",_last[0])<1)return @"Levels require a gap of at least one percent";
    [self cLastPrepare];
    for(int k=is(@"levels")?0:is(@"tone")?3:7;k<(is(@"levels")?3:is(@"tone")?7:10);k++){
       NSString *key=[self cLastNames][k];if(q[key])_last[k]=d(key);
    }
    [self lastRefresh];
 }else if(is(@"auto_levels")||is(@"pick_white")){
    if(is(@"pick_white")&&![self cPointX:d(@"x") y:d(@"y")])return @"Outside image";
    [self cLastPrepare];if(!_lastBase)return @"Finish input unavailable";
    NSUInteger version=_mcpRender;
    if(is(@"auto_levels"))[self lastAuto:nil];else [self sampleWhiteX:d(@"x") y:d(@"y")];
    if(version==_mcpRender){if(hadUndo)_cRev=_mcpRender;return @"Insufficient signal or clipped region. Read color again."; }
 }else if(is(@"color_reset")){
    if(reset(@"global_color"))for(NSSlider *s in [self cGlobal])s.doubleValue=0;
    if(reset(@"reference")){_referenceLook.reset();_referenceIndex=0;[_referencePopup selectItemAtIndex:0];_referenceAmount.doubleValue=100;}
    if(reset(@"mixer"))_mixer={};
    if(reset(@"curves"))_curves=planetary::finish::ToneCurve::defaults();
    if(reset(@"selections")){_selections.assign(1,{});_selectedColor=0;}
    else if(reset(@"selection"))_selections[_selectedColor]={};
    if([group isEqual:@"all_color"])[self cloudClear];else if(reset(@"families"))[self cloudResetAll:nil];
    for(int k=0;k<10;k++)if(reset(@"last")||reset(k<3?@"levels":k<7?@"tone":@"finish_color"))_last[k]=last::neutral[k];
    [self cSync];
 }else return @"Unknown color command";
 if(_mcpRender==rev){undo();return @"No completed render";}
 _cUndo=undo;_cRev=_mcpRender;
 return [self cReply:op png:nil];
}
