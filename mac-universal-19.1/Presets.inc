-(NSURL*)presetStoreURL {
    if(projectVideoSmoke||familySmoke||presetSmoke||portablePresetSmoke||_presetTestURL){
        if(!_presetTestURL)_presetTestURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Planetary-Preset-Test-%@.plist",NSUUID.UUID.UUIDString]]];
        return _presetTestURL;
    }
    NSFileManager *fm=NSFileManager.defaultManager;
    NSURL *base=[[fm URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask] firstObject];
    return [[base URLByAppendingPathComponent:@"Planetary Studio" isDirectory:YES] URLByAppendingPathComponent:@"Processing Presets.plist"];
}
-(NSArray<NSDictionary*>*)presetFactory {
    NSURL *path=[NSBundle.mainBundle URLForResource:@"Processing Presets" withExtension:@"plist"];
    return path?[NSArray arrayWithContentsOfURL:path]?:@[]:@[];
}
-(void)loadPresets {
    if(_presetRows)return;
    NSURL *url=[self presetStoreURL];
    auto rows=[NSArray arrayWithContentsOfURL:url];
    _presetRows=[(rows?:[self presetFactory]) mutableCopy];
}
-(void)presetNotice:(NSString*)msg {
    NSAlert *a=[NSAlert new];a.messageText=msg;
    [a beginSheetModalForWindow:_presetPanel completionHandler:nil];
}
-(BOOL)writePresets {
    NSURL *url=[self presetStoreURL];NSError *error=nil;
    NSData *d=[NSPropertyListSerialization dataWithPropertyList:_presetRows format:NSPropertyListBinaryFormat_v1_0 options:0 error:&error];
    if(d&&[NSFileManager.defaultManager createDirectoryAtURL:url.URLByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:&error]
       &&[d writeToURL:url options:NSDataWritingAtomic error:&error])return YES;
    [self presetNotice:error.localizedDescription?:@"Could not save processing presets."];return NO;
}
-(NSDictionary*)snapshotProcessing:(BOOL)portable {
    auto t=[self finishSettings];
    auto state=[NSMutableDictionary dictionary];
    state[@"lastFinish"]=[self lastState];
    state[@"sliders"]=@{@"radius":@(_radius.doubleValue),@"mix":@(_deconvMix.doubleValue),@"ai":@(_aiSubject.selectedSegment==1?double(std::lround(dose::lunar(_aiDeconv.doubleValue))):_aiDeconv.doubleValue),
        @"planetPosition":@(_aiSubject.selectedSegment==0?_aiDeconv.doubleValue:_otherAIAmount),
        @"lunarPosition":@(_aiSubject.selectedSegment==1?_aiDeconv.doubleValue:_otherAIAmount),
       @"contrast":@(_contrast.doubleValue),@"fine":@(_fine.doubleValue),@"medium":@(_medium.doubleValue),
       @"fineNoise":@(_fineNoise.doubleValue),@"mediumNoise":@(_mediumNoise.doubleValue),@"coarseNoise":@(_coarseNoise.doubleValue),
       @"temp":@(_temp.doubleValue),@"tint":@(_tint.doubleValue),@"sat":@(_sat.doubleValue),@"vib":@(_vib.doubleValue),
       @"black":@(_black.doubleValue),@"limb":@(_limb.doubleValue),@"feather":@(_maskFeather.doubleValue),
       @"claheAmount":@(_claheAmount.doubleValue),@"claheScale":@(_claheScale.doubleValue),@"claheLimit":@(_claheLimit.doubleValue),@"claheBalance":@(_claheBalance.doubleValue),@"finalAmount":@(_finalAmount.doubleValue),@"finalMasking":@(_finalMasking.doubleValue),
       @"referenceAmount":@(_referenceAmount.doubleValue),@"denoiseNLM":@(_denoiseAmount[0].doubleValue),@"denoiseAI":@(_denoiseAmount[1].doubleValue)};
    // Decorative final finish is personal to the current image, not a processing preset.
    if(portable)state[@"sliders"]=withoutOrtonPresetSliders(state[@"sliders"]);
    else{auto sliders=[state[@"sliders"] mutableCopy];sliders[@"ortonAmount"]=@(_ortonAmount.doubleValue);sliders[@"ortonRadius"]=@(_ortonRadius?_ortonRadius.doubleValue:6);state[@"sliders"]=sliders;}
    state[@"deconvLunar"]=@(_aiSubject.selectedSegment==1); state[@"deconv"]=@(_deconvMethod.selectedSegment); state[@"aiProfile"]=@(_aiModel.selectedSegment==1); state[@"denoise"]=@(_denoiseMode.selectedSegment);
    state[@"gaussianBands"]=@(_gaussianBands);state[@"gaussianSharp"]=@[@(_gaussianSharp[0]),@(_gaussianSharp[1]),@(_gaussianSharp[2])];state[@"reference"]=@(_referenceIndex);state[@"bandRadius"]=@[@(_bandRadius[0].doubleValue),@(_bandRadius[1].doubleValue),@(_bandRadius[2].doubleValue)];
    state[@"bandCenter"]=@[@(_bandCenter[0].doubleValue),@(_bandCenter[1].doubleValue),@(_bandCenter[2].doubleValue)];
    auto curves=[NSMutableArray array];
    for(const auto& c:t.curves){auto points=[NSMutableArray array];for(auto k:c.points)[points addObject:@[@(k.x),@(k.y)]];[curves addObject:points];}
    state[@"curves"]=curves;
    auto mixer=[NSMutableArray array];
    for(auto q:t.mixer.values)[mixer addObject:@[@(q[0]),@(q[1]),@(q[2])]];
    state[@"mixer"]=mixer;
    auto selections=[NSMutableArray array];
    NSUInteger selected=0;
    for(size_t index=0;index<t.selections.size();++index){
        const auto& q=t.selections[index];
        if(portable&&q.manual)continue;
        if(index==t.selectedColor)selected=selections.count;
        auto row=[@{@"sampled":@(q.sampled),@"luma":@(q.byLuma),@"enabled":@(q.enabled),@"invert":@(q.inverted),@"manual":@(q.manual),
           @"sample":@[@(q.sample[0]),@(q.sample[1]),@(q.sample[2])],@"range":@(q.range),@"feather":@(q.feather),
           @"lo":@(q.lo),@"hi":@(q.hi),@"hue":@(q.hue),@"sat":@(q.sat),@"light":@(q.light),@"temp":@(q.temp),@"tint":@(q.tint)} mutableCopy];
        if(!portable&&q.brush)row[@"brush"]=@{@"w":@(q.brush->w),@"h":@(q.brush->h),@"a":[NSData dataWithBytes:q.brush->alpha.data() length:q.brush->alpha.size()]};
        [selections addObject:row];
    }
    state[@"selections"]=selections;state[@"selected"]=@(portable?selected:t.selectedColor);
    const auto& m=t.mask;
    if(!portable&&m.active())state[@"detailMask"]=@[@(m.x/_stackResult->w),@(m.y/_stackResult->h),@(m.rx/_stackResult->w),@(m.ry/_stackResult->h),@(m.angle)];
    state[@"rotationDegrees"]=@(_turnDegrees);state[@"flipH"]=@(_flipH.state==NSControlStateValueOn);state[@"flipV"]=@(_flipV.state==NSControlStateValueOn);
    if(_crop.active)state[@"crop"]=@[@(_crop.l),@(_crop.t),@(_crop.r),@(_crop.b)];
    if(_customLook){
        const auto& l=*_customLook;
        state[@"custom"]=@{@"size":@(l.size),@"lo":@[@(l.low[0]),@(l.low[1]),@(l.low[2])],
         @"hi":@[@(l.high[0]),@(l.high[1]),@(l.high[2])],
         @"table":[NSData dataWithBytes:l.table.data() length:l.table.size()*sizeof(planetary::colorref::RGB)],
         @"palette":[NSData dataWithBytes:l.palette.data() length:sizeof(l.palette)],
         @"name":[_referencePopup itemAtIndex:4].title?:@"Custom"};
    }
    return state;
}
-(NSDictionary*)snapshotPreset {return [self snapshotProcessing:NO];} // full project and Undo state
-(NSDictionary*)snapshotPortablePreset {return [self snapshotProcessing:YES];}
// Legacy preset recipes may include masks. Filter only when applying a processing preset;
// never mutate the saved legacy row or strip project / Undo restoration data.
-(NSDictionary*)portablePresetState:(NSDictionary*)source {
    auto state=[source mutableCopy];
    [state removeObjectForKey:@"detailMask"];
    state[@"sliders"]=withoutOrtonPresetSliders(state[@"sliders"]);
    NSMutableArray *rows=[NSMutableArray array];
    NSUInteger selected=0,index=0;const NSUInteger oldSelected=[source[@"selected"] unsignedIntegerValue];
    for(NSDictionary *q in (NSArray*)source[@"selections"]){
        if(![q[@"manual"] boolValue]){
            auto row=[q mutableCopy];[row removeObjectForKey:@"brush"];
            if(index==oldSelected)selected=rows.count;
            [rows addObject:row];
        }
        ++index;
    }
    state[@"selections"]=rows;state[@"selected"]=@(selected);
    return state;
}
-(BOOL)applyPresetStateImpl:(NSDictionary*)state {
    if(!_stackResult||![state isKindOfClass:NSDictionary.class])return NO;
    using namespace planetary::finish;
    try{
      _settingPreset=YES;
      if(!_denoisePanel)[self openDenoiseLab:nil];
      if(!_finalSharpPanel)[self openFinalSharpen:nil];
      _settingPreset=NO;
      [self readLast:state[@"lastFinish"] strength:1];[self syncLast];
      _gaussianBands=state[@"gaussianBands"]?[state[@"gaussianBands"] boolValue]:false;
      NSArray *sharp=state[@"gaussianSharp"];for(int k=0;k<3;k++)_gaussianSharp[k]=sharp.count==3?std::clamp([sharp[k] floatValue],.01f,1.f):.1f;
      NSDictionary *sl=state[@"sliders"]?:@{};
      auto pull=[&](NSSlider *s,NSString *name,double def){
          NSNumber *v=sl[name];auto n=v?v.doubleValue:def;
          s.doubleValue=std::clamp(std::isfinite(n)?n:def,s.minValue,s.maxValue);
      };
      [self cancelColorPreview];[self closeMaskEditor];
      pull(_radius,@"radius",0);pull(_deconvMix,@"mix",100);pull(_aiDeconv,@"ai",0);
      pull(_contrast,@"contrast",0);pull(_fine,@"fine",0);pull(_medium,@"medium",0);
      pull(_fineNoise,@"fineNoise",0);pull(_mediumNoise,@"mediumNoise",0);pull(_coarseNoise,@"coarseNoise",0);
      pull(_temp,@"temp",0);pull(_tint,@"tint",0);pull(_sat,@"sat",0);pull(_vib,@"vib",0);pull(_black,@"black",0);
      pull(_limb,@"limb",0);pull(_maskFeather,@"feather",16);pull(_claheAmount,@"claheAmount",0);pull(_claheScale,@"claheScale",12.5);pull(_claheLimit,@"claheLimit",2);if(sl[@"claheBalance"])pull(_claheBalance,@"claheBalance",0);
      else if(sl[@"claheAmount"]){bool luma=!sl[@"claheLuma"]||[sl[@"claheLuma"] boolValue],chroma=[sl[@"claheChroma"] boolValue];_claheBalance.doubleValue=luma&&chroma?0:luma?-100:chroma?100:0;if(!luma&&!chroma)_claheAmount.doubleValue=0;}
      else _claheBalance.doubleValue=0;pull(_finalAmount,@"finalAmount",0);pull(_finalMasking,@"finalMasking",0);pull(_ortonAmount,@"ortonAmount",0);pull(_ortonRadius,@"ortonRadius",6);
      pull(_referenceAmount,@"referenceAmount",100);pull(_denoiseAmount[0],@"denoiseNLM",0);pull(_denoiseAmount[1],@"denoiseAI",0);
      if([state[@"deconvLunar"] isKindOfClass:NSNumber.class])_aiSubject.selectedSegment=[state[@"deconvLunar"] boolValue]?1:0;
      _displayedSubject=_aiSubject.selectedSegment;
      if([sl[@"planetPosition"] isKindOfClass:NSNumber.class]&&[sl[@"lunarPosition"] isKindOfClass:NSNumber.class]){
          double planet=dose::limit([sl[@"planetPosition"] doubleValue]);
          double moon=dose::limit([sl[@"lunarPosition"] doubleValue]);
          _aiDeconv.doubleValue=_displayedSubject?moon:planet;
          _otherAIAmount=_displayedSubject?planet:moon;
      }else{
          // Pre-19 records stored one linear, effective amount. Reset clears both.
          if(_displayedSubject)_aiDeconv.doubleValue=dose::position(_aiDeconv.integerValue);
          _otherAIAmount=0;
      }
      _deconvMethod.selectedSegment=std::clamp([state[@"deconv"] integerValue],NSInteger(0),NSInteger(1));
      _aiModel.selectedSegment=[state[@"aiProfile"] isEqual:@YES]?1:0;
      _denoiseMode.selectedSegment=std::clamp([state[@"denoise"] integerValue],NSInteger(0),NSInteger(2));
      NSArray *radius=state[@"bandRadius"],*center=state[@"bandCenter"];
      for(int c=0;c<3;c++){
          _bandRadius[c].doubleValue=radius.count==3?std::clamp([radius[c] doubleValue],50.,175.):100.;
          _bandCenter[c].doubleValue=center.count==3?std::clamp([center[c] doubleValue],-75.,75.):0.;
      }
      _curves=ToneCurve::defaults();NSArray *curves=state[@"curves"];
      if(curves.count==6)for(int c=0;c<6;c++){
          NSArray *a=curves[c];std::vector<TonePoint> points;float last=-1.f;
          for(NSArray *q in a)if(q.count==2){
              float x=[q[0] floatValue],y=[q[1] floatValue];
              if(std::isfinite(x)&&x>last&&x<=1.f&&std::isfinite(y)){points.push_back({x,std::clamp(y,0.f,1.f)});last=x;}
          }
          if(points.size()>=2)_curves[c].points=std::move(points);
      }
      _mixer={};NSArray *mix=state[@"mixer"];
      if(mix.count==7)for(int i=0;i<7;i++){NSArray *q=mix[i];if(q.count==3)for(int c=0;c<3;c++)_mixer.values[i][c]=std::clamp([q[c] floatValue],-1.f,1.f);}
      _selections.clear();
      for(NSDictionary *q in (NSArray*)state[@"selections"]){
          SelectiveColor c;c.sampled=[q[@"sampled"] boolValue];c.byLuma=[q[@"luma"] boolValue];c.enabled=q[@"enabled"]?[q[@"enabled"] boolValue]:true;c.manual=[q[@"manual"] boolValue];c.inverted=!c.manual&&[q[@"invert"] boolValue];
          NSArray *p=q[@"sample"];if(p.count==3)for(int k=0;k<3;k++)c.sample[k]=uint16_t(std::clamp([p[k] intValue],0,65535));
          c.range=[q[@"range"] floatValue];c.feather=[q[@"feather"] floatValue];c.lo=[q[@"lo"] floatValue];c.hi=[q[@"hi"] floatValue];
          c.hue=[q[@"hue"] floatValue];c.sat=[q[@"sat"] floatValue];c.light=[q[@"light"] floatValue];c.temp=[q[@"temp"] floatValue];c.tint=[q[@"tint"] floatValue];
          if(NSDictionary *brush=q[@"brush"]){
              const int w=[brush[@"w"] intValue],h=[brush[@"h"] intValue];NSData *d=brush[@"a"];
              if(w>0&&h>0&&size_t(w)*h<=32000000&&d.length==size_t(w)*h){
                  c.brush=std::make_shared<ColorBrush>(w,h);std::memcpy(c.brush->alpha.data(),d.bytes,d.length);
              }
          }
          _selections.push_back(std::move(c));
      }
      if(_selections.empty())_selections.emplace_back();
      _selectedColor=std::min([state[@"selected"] unsignedLongLongValue],(unsigned long long)(_selections.size()-1));
      _detailMask={};NSArray *m=state[@"detailMask"];
      if(m.count==5)_detailMask={[m[0] doubleValue]*_stackResult->w,[m[1] doubleValue]*_stackResult->h,
          [m[2] doubleValue]*_stackResult->w,[m[3] doubleValue]*_stackResult->h,[m[4] doubleValue]};
      if(NSDictionary *c=state[@"custom"]){
          using namespace planetary::colorref;
          auto l=std::make_shared<Look>();l->size=[c[@"size"] intValue];
          NSData *p=c[@"palette"],*table=c[@"table"];
          if((l->size==0||(l->size>=2&&l->size<=65))&&p.length==sizeof(l->palette)&&table.length==size_t(l->size)*l->size*l->size*sizeof(RGB)){
              std::memcpy(l->palette.data(),p.bytes,p.length);
              l->table.resize(table.length/sizeof(RGB));if(table.length)std::memcpy(l->table.data(),table.bytes,table.length);
              NSArray *lo=c[@"lo"],*hi=c[@"hi"];
              if(lo.count==3&&hi.count==3)for(int k=0;k<3;k++){l->low[k]=[lo[k] floatValue];l->high[k]=[hi[k] floatValue];if(!(l->high[k]>l->low[k]))throw std::runtime_error("Invalid custom LUT range.");}
              _customLook=std::move(l);[_referencePopup itemAtIndex:4].enabled=YES;[_referencePopup itemAtIndex:4].title=c[@"name"]?:@"Custom";
          }
      }
      _turnDegrees=turn::normalize([state[@"rotationDegrees"] isKindOfClass:NSNumber.class]?[state[@"rotationDegrees"] doubleValue]:0);
      [self syncTurn];
      _flipH.state=[state[@"flipH"] boolValue]?NSControlStateValueOn:NSControlStateValueOff;
      _flipV.state=[state[@"flipV"] boolValue]?NSControlStateValueOn:NSControlStateValueOff;
      _crop={}; NSArray *crop=state[@"crop"];
      if(crop.count==4){
         double l=[crop[0] doubleValue],t=[crop[1] doubleValue],r=[crop[2] doubleValue],b=[crop[3] doubleValue];
         if(l>=0&&t>=0&&r<=1&&b<=1&&l<r&&t<b)_crop={l,t,r,b,true};
      }
      const auto index=std::clamp([state[@"reference"] integerValue],NSInteger(0),NSInteger(4));
      [self selectReferenceAt:index==4&&!_customLook?0:index];
      [self loadSelectionControls];[self refreshColorMixer];[self changeCurveMode:nil];[self syncDenoisePanel];[self syncBandsReadouts];[self finalSharpenChanged:nil];
      return YES;
    }catch(const std::exception& e){[self presetNotice:[NSString stringWithUTF8String:e.what()]];return NO;}
}
-(NSData*)presetThumbnail {
    if(!_stackResult)return nil;
    auto t=[self finishSettings];
    t.ortonAmount=0; // thumbnail represents the reusable recipe, not decorative finish
    NSData *png=nil; _dbThumbnail=YES;
    @try {png=[self finishedExport:*_stackResult reference:_stackReference settings:t format:2 crop:_crop flipH:_flipH.state==NSControlStateValueOn flipV:_flipV.state==NSControlStateValueOn];
    } @finally {_dbThumbnail=NO;}
    auto src=CGImageSourceCreateWithData((__bridge CFDataRef)png,nullptr);
    if(!src)return nil;
    NSDictionary *opt=@{(__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@320};
    auto im=CGImageSourceCreateThumbnailAtIndex(src,0,(__bridge CFDictionaryRef)opt);CFRelease(src);
    if(!im)return nil;
    auto bmp=[[NSBitmapImageRep alloc] initWithCGImage:im];CGImageRelease(im);
    return [bmp representationUsingType:NSBitmapImageFileTypeJPEG properties:@{NSImageCompressionFactor:@.88}];
}
-(void)highlightPresetCards {
    const auto selected=_presetPicker.indexOfSelectedItem;
    for(NSButton *card in _presetCards){card.state=card.tag==selected?NSControlStateValueOn:NSControlStateValueOff;
        card.layer.borderColor=(card.tag==selected?[NSColor colorWithRed:.35 green:.78 blue:.46 alpha:1]:[NSColor colorWithWhite:.25 alpha:1]).CGColor;}
}
-(IBAction)choosePresetCard:(NSButton*)sender {
    if(sender.tag<0||size_t(sender.tag)>=_presetRows.count)return;
    [_presetPicker selectItemAtIndex:sender.tag];
    [self choosePreset:_presetPicker];
}
-(void)rebuildPresetGallery {
    if(!_presetScroll)return;
    auto contentSize=_presetScroll.contentSize;
    const CGFloat width=contentSize.width,height=std::max(contentSize.height,CGFloat((_presetRows.count+1)/2)*119+8);
    _presetGrid=[[NSView alloc] initWithFrame:NSMakeRect(0,0,width,height)];
    _presetCards=[NSMutableArray array];
    const CGFloat cell=(width-12)/2;
    for(NSUInteger i=0;i<_presetRows.count;i++){
        NSDictionary *row=_presetRows[i];NSImage *im=[[NSImage alloc] initWithData:row[@"thumbnail"]];
        if(im){auto size=im.size;CGFloat scale=std::min(138./std::max(1.,size.width),83./std::max(1.,size.height));im.size=NSMakeSize(size.width*scale,size.height*scale);}
        auto card=[NSButton buttonWithTitle:row[@"name"]?:@"Untitled" image:im?:[NSImage imageNamed:NSImageNameCaution] target:self action:@selector(choosePresetCard:)];
        card.tag=i;card.bordered=NO;card.imagePosition=NSImageAbove;card.imageScaling=NSImageScaleProportionallyDown;
        card.font=[NSFont systemFontOfSize:11];card.toolTip=row[@"name"];card.lineBreakMode=NSLineBreakByTruncatingTail;
        card.frame=NSMakeRect(4+(i%2)*(cell+4),height-4-(i/2+1)*119,cell,114);
        card.wantsLayer=YES;card.layer.cornerRadius=6;card.layer.borderWidth=1;card.layer.backgroundColor=[NSColor colorWithWhite:.12 alpha:1].CGColor;
        [_presetCards addObject:card];[_presetGrid addSubview:card];
    }
    _presetScroll.documentView=_presetGrid;
    [_presetScroll.contentView scrollToPoint:NSMakePoint(0,std::max(0.,height-contentSize.height))];
    [_presetScroll reflectScrolledClipView:_presetScroll.contentView];
    [self highlightPresetCards];
    NSInteger index=_presetPicker.indexOfSelectedItem;if(index>=0&&size_t(index)<_presetCards.count)[_presetGrid scrollRectToVisible:_presetCards[index].frame];
}
-(void)refreshPresetList:(NSInteger)selected {
    [_presetPicker removeAllItems];
    for(NSDictionary *row in _presetRows)[_presetPicker addItemWithTitle:row[@"name"]?:@"Untitled"];
    if(_presetRows.count)[_presetPicker selectItemAtIndex:std::clamp(selected,NSInteger(0),NSInteger(_presetRows.count-1))];
    [self rebuildPresetGallery];[self choosePreset:nil];
}
// Scale from the saved recipe, never from the last slider position.
-(NSDictionary*)presetState:(NSDictionary*)source strength:(double)strength {
    const double factor=std::clamp(strength,0.,200.)/100.;
    if(factor==1.)return source;
    auto state=[source mutableCopy];
    NSArray *lv=source[@"lastFinish"];
    if([lv isKindOfClass:NSArray.class]&&lv.count==10){
        auto scaled=[NSMutableArray array];
        for(int k=0;k<10;k++)[scaled addObject:@(std::lerp(last::neutral[k],[lv[k] doubleValue],factor))];
        state[@"lastFinish"]=scaled;
    }
    auto sl=[(NSDictionary*)(source[@"sliders"]?:@{}) mutableCopy];
    for(NSString *key in @[@"radius",@"ai",@"contrast",@"fine",@"medium",@"fineNoise",@"mediumNoise",@"coarseNoise",@"temp",@"tint",@"sat",@"vib",@"black",@"limb",@"finalAmount",@"claheAmount",@"denoiseAI",@"denoiseNLM"])
        sl[key]=@([sl[key] doubleValue]*factor);
    if(sl[@"planetPosition"]&&sl[@"lunarPosition"]){
        sl[@"planetPosition"]=@(dose::limit([sl[@"planetPosition"] doubleValue]*factor));
        sl[@"lunarPosition"]=@(dose::position(dose::lunar([sl[@"lunarPosition"] doubleValue])*factor));
    }
    sl[@"mix"]=@([(sl[@"mix"]?:@100) doubleValue]*factor);
    sl[@"referenceAmount"]=@([(sl[@"referenceAmount"]?:@100) doubleValue]*factor);
    state[@"sliders"]=sl;
    // Curves are deviations from their neutral diagonal (or .5 for saturation).
    if(NSArray *curves=source[@"curves"]) {
        auto adjusted=[NSMutableArray array];
        for(NSUInteger c=0;c<curves.count;c++){
            auto pts=[NSMutableArray array];
            if(factor==0.){[pts addObject:@[@0,c==5?@.5:@0]];[pts addObject:@[@1,c==5?@.5:@1]];}
            else for(NSArray *pt in curves[c])if(pt.count==2){
                double x=[pt[0] doubleValue],y=[pt[1] doubleValue],base=c==5?.5:x;
                [pts addObject:@[@(x),@(std::clamp(base+(y-base)*factor,0.,1.))]];
            }
            [adjusted addObject:pts];
        }
        state[@"curves"]=adjusted;
    }
    if(NSArray *mix=source[@"mixer"]){
        auto rows=[NSMutableArray array];
        for(NSArray *r in mix){auto vals=[NSMutableArray array];for(NSNumber *v in r)[vals addObject:@(std::clamp(v.doubleValue*factor,-1.,1.))];[rows addObject:vals];}
        state[@"mixer"]=rows;
    }
    if(NSArray *selections=source[@"selections"]){
        auto rows=[NSMutableArray array];
        for(NSDictionary *r in selections){
            auto row=[r mutableCopy];
            for(NSString *key in @[@"hue",@"sat",@"light",@"temp",@"tint"]){
                double limit=[key isEqualToString:@"hue"]?180.:1.;
                row[key]=@(std::clamp([r[key] doubleValue]*factor,-limit,limit));
            }
            [rows addObject:row];
        }
        state[@"selections"]=rows;
    }
    // Preserve target masks, crop/orientation and filter geometry; scale their effect, not the area.
    return state;
}
-(IBAction)presetStrengthChanged:(id)sender {
    _presetStrengthValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_presetStrength.integerValue];
    [self applyPreset:nil];
}
-(IBAction)choosePreset:(id)sender {
    const auto idx=_presetPicker.indexOfSelectedItem;
    BOOL valid=idx>=0&&size_t(idx)<_presetRows.count;
    _presetStrength.enabled=valid&&_stackResult!=nullptr;_presetUpdate.enabled=_presetStrength.enabled;_presetDelete.enabled=valid;_presetSave.enabled=_stackResult!=nullptr;
    [self highlightPresetCards];
    _presetPreview.image=valid?[[NSImage alloc] initWithData:_presetRows[idx][@"thumbnail"]]:nil;
    _presetHint.stringValue=valid?@"Click a preset to apply it":(_presetRows.count?@"Select a preset to apply it":@"No presets yet.");
    if(sender==_presetPicker&&valid&&_stackResult){_presetStrength.doubleValue=100;[self presetStrengthChanged:nil];}
}
-(IBAction)applyPreset:(id)sender {
    auto i=_presetPicker.indexOfSelectedItem;if(i<0||size_t(i)>=_presetRows.count)return;
    NSDictionary *state=[self presetState:[self portablePresetState:_presetRows[i][@"state"]] strength:_presetStrength.doubleValue];
    const bool colorOnly=_presetScope.selectedSegment==1;
    if(colorOnly){
        // Keep current processing and geometry; take only color/tonal parameters from the recipe.
        auto merged=[[self snapshotPreset] mutableCopy];
        auto sliders=[merged[@"sliders"] mutableCopy];
        NSDictionary *from=state[@"sliders"]?:@{};
        for(NSString *key in @[@"temp",@"tint",@"sat",@"vib",@"black",@"referenceAmount"])
            sliders[key]=from[key]?:([key isEqualToString:@"referenceAmount"]?@100:@0);
        merged[@"sliders"]=sliders;
        merged[@"lastFinish"]=[self lastColorsFrom:state];
        for(NSString *key in @[@"reference",@"custom",@"curves",@"mixer",@"selections",@"selected"]){
            if(state[key])merged[key]=state[key];else [merged removeObjectForKey:key];
        }
        state=merged;
    }
    // A preset of either scope cannot change the image-specific Orton finish.
    auto preserved=withCurrentOrton(state,_ortonAmount.doubleValue,_ortonRadius?_ortonRadius.doubleValue:6);
    if([self applyPresetState:preserved])
        _presetHint.stringValue=[NSString stringWithFormat:@"%@ at %ld%% · preset unchanged.",colorOnly?@"Color only":@"All processing",(long)_presetStrength.integerValue];
}
-(BOOL)replacePresetRow:(NSDictionary*)old {
    if(!_stackResult)return NO;
    NSUInteger i=[_presetRows indexOfObjectIdenticalTo:old];if(i==NSNotFound)return NO;
    NSData *thumbnail=[self presetThumbnail];if(!thumbnail){[self presetNotice:@"Could not create the result preview."];return NO;}
    NSDictionary *updated=@{@"name":old[@"name"],@"state":[self snapshotPortablePreset],@"thumbnail":thumbnail};
    _presetRows[i]=updated;
    if(![self writePresets]){_presetRows[i]=old;return NO;}
    _presetStrength.doubleValue=100;_presetStrengthValue.stringValue=@"100%";
    [self refreshPresetList:i];_presetHint.stringValue=@"Preset updated · current result is now 100%.";
    return YES;
}
-(IBAction)updateSelectedPreset:(id)sender {
    NSInteger i=_presetPicker.indexOfSelectedItem;
    if(!_stackResult||i<0||size_t(i)>=_presetRows.count)return;
    NSDictionary *old=_presetRows[i];
    NSAlert *a=[NSAlert new];a.messageText=[NSString stringWithFormat:@"Update “%@”?",old[@"name"]];
    a.informativeText=@"Replace its saved processing settings and thumbnail with the current result?";
    [a addButtonWithTitle:@"Update"];[a addButtonWithTitle:@"Cancel"];
    [a beginSheetModalForWindow:_presetPanel completionHandler:^(NSModalResponse response){
        if(response==NSAlertFirstButtonReturn)[self replacePresetRow:old];
    }];
}
-(IBAction)deletePreset:(id)sender {
    auto i=_presetPicker.indexOfSelectedItem;if(i<0||size_t(i)>=_presetRows.count)return;
    NSDictionary *row=_presetRows[i];
    NSAlert *a=[NSAlert new];a.messageText=[NSString stringWithFormat:@"Delete “%@”?",row[@"name"]];
    [a addButtonWithTitle:@"Delete"];[a addButtonWithTitle:@"Cancel"];
    [a beginSheetModalForWindow:_presetPanel completionHandler:^(NSModalResponse response){
        if(response!=NSAlertFirstButtonReturn)return;
        auto at=[self->_presetRows indexOfObjectIdenticalTo:row];if(at==NSNotFound)return;
        [self->_presetRows removeObjectAtIndex:at];if(![self writePresets])[self->_presetRows insertObject:row atIndex:at];
        [self refreshPresetList:i];
    }];
}
-(BOOL)saveNewProcessingPreset:(NSString*)name {
    if(!_stackResult)return NO;
    NSString *s=[name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if(!s.length){[self presetNotice:@"Enter a preset name."];return NO;}
    NSUInteger existing=NSNotFound;
    for(NSUInteger i=0;i<_presetRows.count;i++)if([_presetRows[i][@"name"] caseInsensitiveCompare:s]==NSOrderedSame){existing=i;break;}
    if(existing!=NSNotFound){[self presetNotice:@"A preset with that name already exists. Choose a new name."];return NO;}
    auto state=[self snapshotPortablePreset];NSData *thumb=[self presetThumbnail];
    if(!thumb){[self presetNotice:@"Could not create the result preview."];return NO;}
    NSDictionary *row=@{@"name":s,@"state":state,@"thumbnail":thumb};
    [_presetRows addObject:row];if(![self writePresets]){[_presetRows removeLastObject];return NO;}
    _presetStrength.doubleValue=100;_presetStrengthValue.stringValue=@"100%";[self refreshPresetList:_presetRows.count-1];
    return YES;
}
-(IBAction)savePreset:(id)sender {
    if(!_stackResult)return;
    NSAlert *a=[NSAlert new];a.messageText=@"Save Processing Preset";[a addButtonWithTitle:@"Save"];[a addButtonWithTitle:@"Cancel"];
    auto name=[NSTextField textFieldWithString:@""];name.frame=NSMakeRect(0,0,255,24);name.placeholderString=@"Preset name";a.accessoryView=name;
    [a.window setInitialFirstResponder:name];
    [a beginSheetModalForWindow:_presetPanel completionHandler:^(NSModalResponse response){
        if(response!=NSAlertFirstButtonReturn)return;
        [self saveNewProcessingPreset:name.stringValue];
    }];
}
-(IBAction)presetScopeChanged:(id)sender {
    _presetHint.stringValue=_presetScope.selectedSegment==1?@"Color only · select a preset to apply.":@"All processing · select a preset to apply.";
}
-(IBAction)openPresets:(id)sender {
    [self loadPresets];
    if(!_presetPanel){
        _presetPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,364,486)
             styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
        _presetPanel.title=@"Processing Presets";_presetPanel.releasedWhenClosed=NO;_presetPanel.floatingPanel=YES;_presetPanel.hidesOnDeactivate=YES;
        auto body=_presetPanel.contentView;
        _presetPicker=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(12,416,340,26) pullsDown:NO];
        _presetPicker.hidden=YES;_presetPicker.target=self;_presetPicker.action=@selector(choosePreset:);
        _presetPreview=[[NSImageView alloc] initWithFrame:NSMakeRect(12,107,340,295)];
        _presetPreview.hidden=YES;_presetPreview.wantsLayer=YES;_presetPreview.layer.backgroundColor=NSColor.blackColor.CGColor;_presetPreview.imageScaling=NSImageScaleProportionallyUpOrDown;
        _presetHint=[NSTextField labelWithString:@""];_presetHint.frame=NSMakeRect(12,48,340,18);_presetHint.font=[NSFont systemFontOfSize:11];_presetHint.textColor=NSColor.secondaryLabelColor;
        _presetSave=[NSButton buttonWithTitle:@"Add Preset…" target:self action:@selector(savePreset:)];_presetSave.frame=NSMakeRect(12,12,109,27);
        _presetUpdate=[NSButton buttonWithTitle:@"Update…" target:self action:@selector(updateSelectedPreset:)];_presetUpdate.frame=NSMakeRect(127,12,109,27);
        _presetDelete=[NSButton buttonWithTitle:@"Delete Preset…" target:self action:@selector(deletePreset:)];_presetDelete.frame=NSMakeRect(243,12,109,27);
        _presetScroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(12,138,340,335)];
        _presetScroll.hasVerticalScroller=YES;_presetScroll.autohidesScrollers=NO;_presetScroll.drawsBackground=YES;_presetScroll.backgroundColor=[NSColor colorWithWhite:.10 alpha:1];
        auto strengthLabel=[NSTextField labelWithString:@"Strength"];strengthLabel.frame=NSMakeRect(12,77,65,21);
        _presetStrength=[NSSlider sliderWithValue:100 minValue:0 maxValue:200 target:self action:@selector(presetStrengthChanged:)];_presetStrength.frame=NSMakeRect(80,77,218,23);_presetStrength.continuous=NO;
        _presetStrength.toolTip=@"0 = neutral processing · 100 = saved recipe · 200 = intensified (within each control's range).";
        _presetStrengthValue=[NSTextField labelWithString:@"100%"];_presetStrengthValue.frame=NSMakeRect(306,77,46,21);_presetStrengthValue.alignment=NSTextAlignmentRight;
        _presetScope=[NSSegmentedControl segmentedControlWithLabels:@[@"All Processing",@"Color Only"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(presetScopeChanged:)];
        _presetScope.frame=NSMakeRect(12,107,340,24);_presetScope.selectedSegment=0;
        _presetScope.toolTip=@"Color Only preserves every detail, deconvolution, denoise, orientation and crop control.";
        for(NSView *v in @[_presetScope,_presetPicker,_presetPreview,_presetScroll,_presetHint,_presetSave,_presetUpdate,_presetDelete,strengthLabel,_presetStrength,_presetStrengthValue])[body addSubview:v];
        auto screen=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        if(!NSIsEmptyRect(screen))[_presetPanel setFrameTopLeftPoint:NSMakePoint(NSMaxX(screen)-382,NSMaxY(screen)-54)];
        styleSlatePanel(_presetPanel);[self refreshPresetList:0];
    }else [self choosePreset:nil];
    [_presetPanel makeKeyAndOrderFront:nil];
}
