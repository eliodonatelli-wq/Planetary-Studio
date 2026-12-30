-(void)projectNotice:(NSString*)title text:(NSString*)text {
    NSAlert *a=[NSAlert new];a.messageText=title;a.informativeText=text?:@"";
    [a beginSheetModalForWindow:_win completionHandler:nil];
}
-(BOOL)writeProject:(NSURL*)url {
    if(!_stackResult)return NO;
    if(_dbLegacyURL&&[url.URLByResolvingSymlinksInPath.path isEqual:_dbLegacyURL.URLByResolvingSymlinksInPath.path]){
        _stackInfo.stringValue=@"Choose a new name to preserve the earlier project.";return NO;
    }
    auto r=_stackResult;const auto d=_stackReference;
    NSData *raw=[NSData dataWithBytes:r->pixels.data() length:r->pixels.size()*sizeof(uint16_t)];
    NSMutableDictionary *project=[@{@"format":@"Planetary Studio Project",@"version":@2,
       @"width":@(r->w),@"height":@(r->h),@"rawRGB16":raw,@"frames":@(r->count),
       @"scale":@(r->scale),@"pixfrac":@(r->pixfrac),@"local":@(r->local),
       @"accepted":@(r->accepted),@"maxShift":@(r->maxShift),
       @"disk":@[@(d.cx),@(d.cy),@(d.rx),@(d.ry)],
       @"source":_projectSource?:_url.path?:@"",@"processing":[self snapshotPreset],
       @"after":@(_after),@"zoom":@(_image.zoom)} mutableCopy];
    project[@"mcp11Candidate"]=@YES;
    if(_dbPaths.count){
        if([self dbSuspended]){_stackInfo.stringValue=@"Restore geometry or clear suspended Dodge & Burn before saving.";return NO;}
        project[@"dodgeBurn01"]=@{@"controls":_dbConfig,@"strokes":_dbPaths,@"geometry":_dbGeo};
    }
    if(_rgbAligned)project[@"rgb08"]=[self rgbState08];
    if(_cloudData){
        NSMutableArray *values=[NSMutableArray array];
        int n=*(const unsigned char*)_cloudData.bytes;
        for(int k=0;k<n;k++){[values addObject:@(_cloudHue[k])];[values addObject:@(_cloudSat[k])];}
        project[@"colorFamilies"]=@{@"limb":@(_familyLimb.doubleValue),@"limbMap":_familyLimbMap?:[NSData data],@"masks":_cloudData,@"values":values,@"amount":@(_cloudAmount.doubleValue),@"soft":@(_soft.doubleValue),@"apply":@(_cloudOn.state),@"region":@[@(_cloudRegion.x0),@(_cloudRegion.y0),@(_cloudRegion.x1),@(_cloudRegion.y1)]};
    }
    if(_reader&&!_stillMode){
        const auto m=_reader->metadata();auto native=_reader->source();
        NSMutableArray *frames=[NSMutableArray arrayWithCapacity:_rank?_rank->size():0];
        if(_rank)for(const auto& f:*_rank)[frames addObject:@[@(f.index),@(f.score),@(f.cx),@(f.cy),@(f.rx),@(f.ry)]];
        _projectVideoState=@{@"frameCount":@(m.frame_count),@"width":@(m.width),@"height":@(m.height),
            @"bayer":@(native.bayer?int(*native.bayer):-1),@"rank":frames,@"kept":@(_kept),@"keepPercent":@(_keep.doubleValue),
            @"exact":@(_useExact),@"selectedFrame":@(_index),@"alignment":@(_alignment.indexOfSelectedItem),@"surface":@(_surfaceMode),
            @"scaleIndex":@(_scalePopup.indexOfSelectedItem),@"pixfrac":@(_pixfrac.doubleValue),@"quality":_qualitySummary?:@""};
    }
    if(_projectVideoState)project[@"video"]=_projectVideoState;
    NSError *error=nil;
    NSData *encoded=[NSPropertyListSerialization dataWithPropertyList:project format:NSPropertyListBinaryFormat_v1_0 options:0 error:&error];
    if(!encoded||![encoded writeToURL:url options:NSDataWritingAtomic error:&error]){
        [self projectNotice:@"Could not save project" text:error.localizedDescription];return NO;
    }
    _projectURL=url;_projectSource=project[@"source"];
    _stackInfo.stringValue=[NSString stringWithFormat:@"Project saved: %@",url.lastPathComponent];
    return YES;
}
-(IBAction)saveProjectAs:(id)sender {
    if(!_stackResult)return;
    NSSavePanel *panel=[NSSavePanel savePanel];panel.allowedFileTypes=@[@"psproj"];
    panel.nameFieldStringValue=(_dbLegacyURL&&[_projectURL isEqual:_dbLegacyURL])?[_projectURL.lastPathComponent.stringByDeletingPathExtension stringByAppendingString:@"-MCP11.psproj"]:_projectURL.lastPathComponent?:[[_url.lastPathComponent stringByDeletingPathExtension] stringByAppendingPathExtension:@"psproj"]?:@"Planetary.psproj";
    [panel beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){if(result==NSModalResponseOK)[self writeProject:panel.URL];}];
}
-(IBAction)saveProject:(id)sender {
    if(_projectURL&&![_projectURL isEqual:_dbLegacyURL])[self writeProject:_projectURL];else [self saveProjectAs:nil];
}
// Restore the actual source and frame analysis rather than treating a video project as a still.
-(BOOL)restoreProjectVideo:(NSDictionary*)saved source:(NSString*)path {
    NSURL *url=[NSURL fileURLWithPath:path];
    if(![NSFileManager.defaultManager fileExistsAtPath:path])return NO;
    try{
        const int bayer=saved?[saved[@"bayer"] intValue]:-1;
        std::optional<Color> override=(bayer==0||(bayer>=8&&bayer<=11))?std::optional<Color>(Color(bayer)):std::nullopt;
        auto reader=std::make_shared<FrameReader>(url,MediaSource{nullptr,nullptr,override});
        auto m=reader->metadata();
        if(m.frame_count<=1)return NO;
        if(saved&&([saved[@"frameCount"] unsignedIntValue]!=m.frame_count||[saved[@"width"] unsignedIntValue]!=m.width||[saved[@"height"] unsignedIntValue]!=m.height))return NO;
        NSInteger index=saved?std::clamp([saved[@"selectedFrame"] integerValue],NSInteger(0),NSInteger(m.frame_count-1)):0;
        std::vector<uint8_t> frame(m.frame_bytes);reader->read_frame(uint32_t(index),frame);
        auto rank=std::make_shared<Rank>();NSArray *rows=saved[@"rank"];
        bool valid=[rows isKindOfClass:NSArray.class]&&rows.count>0&&rows.count<=m.frame_count;
        std::vector<int> byIndex(m.frame_count,-1);
        if(valid)for(id entry in rows){
            if(![entry isKindOfClass:NSArray.class]||[entry count]!=6){valid=false;break;}
            NSArray *q=entry;unsigned idx=[q[0] unsignedIntValue];
            planetary::quality::Frame f{idx,planetary::quality::Flag::valid,[q[1] doubleValue],[q[2] doubleValue],[q[3] doubleValue],[q[4] doubleValue],[q[5] doubleValue]};
            if(idx>=m.frame_count||byIndex[idx]!=-1||!std::isfinite(f.score)||!std::isfinite(f.cx)||!std::isfinite(f.cy)||!std::isfinite(f.rx)||!std::isfinite(f.ry)||f.rx<=0||f.ry<=0){valid=false;break;}
            byIndex[idx]=int(rank->size());rank->push_back(f);
        }
        _reader=reader;_url=url;_raw=std::move(frame);_index=index;_stillMode=NO;
        _surfaceMode=[saved[@"surface"] boolValue];_targetMode.selectedSegment=_surfaceMode?1:0;_targetMode.enabled=YES;
        _slider.maxValue=m.frame_count;_slider.integerValue=index+1;_slider.enabled=YES;_number.enabled=YES;_number.integerValue=index+1;
        _back.enabled=index>0;_next.enabled=index+1<m.frame_count;_total.stringValue=[NSString stringWithFormat:@"/ %u",m.frame_count];
        [self describeBayer];_bayerPopup.hidden=!reader->canSetBayer();_bayerPopup.enabled=reader->canSetBayer();
        [_bayerPopup selectItemAtIndex:!override?0:*override==Color::mono?1:NSInteger(*override)-6];
        NSInteger alignment=saved?std::clamp([saved[@"alignment"] integerValue],NSInteger(0),NSInteger(1)):(_stackResult->local?1:0);
        NSInteger scale=saved?std::clamp([saved[@"scaleIndex"] integerValue],NSInteger(0),NSInteger(2)):(_stackResult->scale==2?2:_stackResult->scale==1.5?1:0);
        [_alignment selectItemAtIndex:alignment];[_scalePopup selectItemAtIndex:scale];_alignment.enabled=YES;
        _pixfrac.doubleValue=saved?std::clamp([saved[@"pixfrac"] doubleValue],25.,100.):(_stackResult->pixfrac>0?_stackResult->pixfrac*100:78);
        [self alignmentChanged:nil];_useExact=saved?[saved[@"exact"] boolValue]:true;
        _desiredCount=saved?std::max<NSUInteger>(1,[saved[@"kept"] unsignedLongLongValue]):_stackResult->count;
        _keep.doubleValue=saved?std::clamp([saved[@"keepPercent"] doubleValue],1.,100.):20;
        if(_stackResult->local)_localResult=_stackResult;else _globalResult=_stackResult;
        _toggleStack.enabled=YES;_saveStack.enabled=YES;
        if(valid){
            _rank=rank;_rankByIndex=std::move(byIndex);[_curve setRank:_rank];
            _qualitySummary=[saved[@"quality"] isKindOfClass:NSString.class]?saved[@"quality"]:[NSString stringWithFormat:@"%zu valid frames",rank->size()];
            _curve.toolTip=_qualitySummary;[self syncSelection];[self resetAuto];
            _qualityInfo.stringValue=_qualitySummary;_stackInfo.stringValue=@"Original video and frame ranking restored · ready to restack";
        }else{
            _rank.reset();_rankByIndex.clear();[_curve setRank:nullptr];[self analyze:nil];
            _stackInfo.stringValue=@"Original video reopened · rebuilding frame analysis";
        }
        _info.stringValue=[NSString stringWithFormat:@"%@ · %u x %u · %u-bit",url.lastPathComponent,m.width,m.height,m.bit_depth];
        return YES;
    }catch(const std::exception&){return NO;}
}
-(BOOL)readProject:(NSURL*)url {
    NSError *error=nil;NSNumber *size=nil;
    if(![url getResourceValue:&size forKey:NSURLFileSizeKey error:&error]||size.unsignedLongLongValue>320000000){
        [self projectNotice:@"Could not open project" text:@"Project missing or exceeds the supported size limit."];return NO;
    }
    NSData *encoded=[NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:&error];
    if(!encoded){[self projectNotice:@"Could not open project" text:error.localizedDescription];return NO;}
    id obj=[NSPropertyListSerialization propertyListWithData:encoded options:NSPropertyListImmutable format:nil error:&error];
    if(![obj isKindOfClass:NSDictionary.class]){[self projectNotice:@"Invalid project" text:@"Not a Planetary Studio project."];return NO;}
    NSDictionary *p=obj;
    NSDictionary *db=p[@"dodgeBurn01"];
    if(db){
        if(![db isKindOfClass:NSDictionary.class]||!db11::valid(db[@"controls"])||![db[@"geometry"] isKindOfClass:NSArray.class]||
           ![db[@"strokes"] isKindOfClass:NSArray.class]||[db[@"strokes"] count]>10000)return NO;
        for(NSDictionary* item in db[@"strokes"])
            if(![item isKindOfClass:NSDictionary.class]||!db11::valid(item[@"controls"])||!db11::points(item[@"points"]))return NO;
    }
    if(![p[@"format"] isEqual:@"Planetary Studio Project"]||![@[@1,@2] containsObject:p[@"version"]]){[self projectNotice:@"Invalid project" text:@"Unsupported project version."];return NO;}
    int w=[p[@"width"] intValue],h=[p[@"height"] intValue];NSData *raw=p[@"rawRGB16"];
    NSArray *disk=p[@"disk"];
    double scale=[p[@"scale"] doubleValue],pixfrac=[p[@"pixfrac"] doubleValue];
    if(w<1||h<1||uint64_t(w)*uint64_t(h)>32000000||![raw isKindOfClass:NSData.class]||raw.length!=size_t(w)*h*6||
       ![disk isKindOfClass:NSArray.class]||disk.count!=4||!(scale==1.||scale==1.5||scale==2.)||
       ![p[@"processing"] isKindOfClass:NSDictionary.class]){
        [self projectNotice:@"Invalid project" text:@"Missing or malformed stack and processing settings."];return NO;
    }
    planetary::quality::Frame ref{};
    ref.cx=[disk[0] doubleValue];ref.cy=[disk[1] doubleValue];ref.rx=[disk[2] doubleValue];ref.ry=[disk[3] doubleValue];
    if(!std::isfinite(ref.cx)||!std::isfinite(ref.cy)||!std::isfinite(ref.rx)||!std::isfinite(ref.ry)||ref.rx<0||ref.ry<0){
        [self projectNotice:@"Invalid project" text:@"Invalid planet reference."];return NO;
    }
    auto r=std::make_shared<planetary::stack::Result>();
    r->w=w;r->h=h;r->count=[p[@"frames"] unsignedLongLongValue];r->local=[p[@"local"] boolValue];r->accepted=[p[@"accepted"] unsignedIntValue];r->maxShift=[p[@"maxShift"] doubleValue];
    // installStill expects a native result; restore the saved scale and reference afterwards.
    r->scale=1;r->pixfrac=float(pixfrac);r->pixels.resize(size_t(w)*h*3);std::memcpy(r->pixels.data(),raw.bytes,raw.length);
    ++_openRequest;[self installStill:url image:r];r->scale=float(scale);
    _nativeStackReference=ref;_nativeStackReference.cx=(ref.cx+.5)/scale-.5;_nativeStackReference.cy=(ref.cy+.5)/scale-.5;_nativeStackReference.rx=ref.rx/scale;_nativeStackReference.ry=ref.ry/scale;
    _contrastBasis.reset();_pipeline.reset();[self selectStackVariant:r];
    _referenceLook.reset();_customLook.reset();
    if([p[@"video"] isKindOfClass:NSDictionary.class]&&[p[@"video"][@"surface"] isEqual:@YES])_aiSubject.selectedSegment=1;
    if(![self applyPresetState:p[@"processing"]])return NO;
    if(db){
        _dbOwner=_stackResult;_dbGeo=db[@"geometry"];_dbConfig=db[@"controls"];
        _dbPaths=[db[@"strokes"] mutableCopy];_dbView=1;
    }
    _after=p[@"after"]?[p[@"after"] boolValue]:YES;
    _dbLegacyURL=[p[@"mcp11Candidate"] isEqual:@YES]?nil:url;
    _projectURL=url;_projectSource=[p[@"source"] isKindOfClass:NSString.class]?p[@"source"]:@"";
    _image.zoom=std::clamp([p[@"zoom"] doubleValue],0.,16.);
    [self showStackResult];[self syncZoom];_saveStack.enabled=YES;
    _info.stringValue=[NSString stringWithFormat:@"%@ · %d × %d",url.lastPathComponent,w,h];
    _stackInfo.stringValue=@"Project restored · original stack and editable settings";
    _projectVideoState=[p[@"video"] isKindOfClass:NSDictionary.class]?p[@"video"]:nil;
    NSString *ext=_projectSource.pathExtension.lowercaseString;
    if(_projectVideoState||[@[@"ser",@"mov",@"mp4",@"avi"] containsObject:ext]){
        if([self restoreProjectVideo:_projectVideoState source:_projectSource]){[self showStackResult];[self syncZoom];}
        else _stackInfo.stringValue=@"Original video unavailable · restored embedded stack for editing";
    }
    if([p[@"rgb08"] isKindOfClass:NSDictionary.class]&&!rgb08::mono(*_stackResult)){
        rgb08::Shift s{};int i=0;for(NSString *key in @[@"red_x",@"red_y",@"blue_x",@"blue_y"]){
          id n=p[@"rgb08"][key];if(![n isKindOfClass:NSNumber.class]||!std::isfinite([n doubleValue])||fabs([n doubleValue])>12)return NO;s[i++]=[n doubleValue];
        }
        BOOL after=_after;if(![self applyRGB08:s reason:@"Project"])return NO;if(!after){_after=NO;[self showStackResult];}
    }
    if(p[@"colorFamilies"]){
        NSDictionary *f=p[@"colorFamilies"];
        if(![f isKindOfClass:NSDictionary.class])return NO;
        NSData *m=f[@"masks"];NSArray *v=f[@"values"];
        auto g=_pipelineRegion;
        if(![m isKindOfClass:NSData.class]||!m.length||![v isKindOfClass:NSArray.class]||![f[@"region"] isEqual:@[@(g.x0),@(g.y0),@(g.x1),@(g.y1)]])return NO;
        int n=*(const unsigned char*)m.bytes;
        if(n<1||n>7||v.count!=2*n||m.length!=1+n*(3+size_t(g.w())*g.h()))return NO;
        auto valid=[](id a,double lo,double hi){return [a isKindOfClass:NSNumber.class]&&[a doubleValue]>=lo&&[a doubleValue]<=hi;};
        if(!valid(f[@"amount"],0,100)||!valid(f[@"soft"],0,100)||!valid(f[@"apply"],0,1))return NO;
        NSData *gain=f[@"limbMap"];
        if(gain&&(![gain isKindOfClass:NSData.class]||(gain.length&&gain.length!=size_t(g.w())*g.h()*2)))return NO;
        if(f[@"limb"]&&!valid(f[@"limb"],0,100))return NO;
        double hval[7]={},sat[7]={};
        for(int k=0;k<n;k++){
            if(!valid(v[2*k],-180,180)||!valid(v[2*k+1],-100,200))return NO;
            hval[k]=[v[2*k] doubleValue];sat[k]=[v[2*k+1] doubleValue];
        }
        [self cloudPrepare];
        const auto& basis=_croppedBasis?*_croppedBasis:*_stackResult;
        NSData *base=[NSData dataWithBytes:basis.pixels.data() length:basis.pixels.size()*2];
        [self cloudInstall:m base:base image:basis hue:hval sat:sat enabled:[f[@"apply"] boolValue] amount:[f[@"amount"] doubleValue] soft:[f[@"soft"] doubleValue] limbMap:(gain.length?gain:nil) limb:(gain.length?[f[@"limb"] doubleValue]:0)];
    }
    [self clearProcessingHistory];[self recordProcessingHistory];
    return YES;
}
-(IBAction)openProject:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=NO;p.canChooseDirectories=NO;p.allowedFileTypes=@[@"psproj"];
    [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse response){if(response==NSModalResponseOK)[self readProject:p.URL];}];
}
-(void)smokeProject {
    [self openPresets:nil];[self applyPreset:nil];
    _deconvMethod.selectedSegment=1;
    _aiSubject.selectedSegment=0;[self changeAISubject:nil];_aiDeconv.integerValue=960;[self contrastMove:nil];
    _aiSubject.selectedSegment=1;[self changeAISubject:nil];_aiDeconv.integerValue=320;[self contrastMove:nil];
    bool profiles=true;
    for(int profile:{0,1,0,1}){
        _aiSubject.selectedSegment=profile;[self changeAISubject:nil];
        auto parameters=[self finishSettings];
        profiles=profiles&&_aiDeconv.integerValue==(profile?320:960)&&parameters.aiDeconvolution==(profile?35:960);
        parameters.aiDeconvolution=profile?35:960;parameters.lunarDeblur=profile;
        planetary::finish::Pipeline fresh(*_stackResult,_stackReference);
        auto expected=fresh.render(parameters);
        auto encoded=[self finishedExport:*_stackResult reference:_stackReference settings:[self finishSettings] format:0 crop:_crop];
        profiles=profiles&&_pipeline->render([self finishSettings]).pixels==expected.pixels&&[encoded isEqualToData:[self exportData:expected format:0]];
    }
    auto savedSubject=[self portablePresetState:[self snapshotPreset]];
    [self resetAllProcessing:nil];profiles=profiles&&_aiDeconv.integerValue==0&&_otherAIAmount==0;
    auto legacy=@{@"sliders":@{@"ai":@275},@"deconv":@1,@"deconvLunar":@YES};
    profiles=profiles&&[self applyPresetState:legacy]&&[self finishSettings].aiDeconvolution==275;
    profiles=profiles&&[self applyPresetState:savedSubject]&&[self finishSettings].lunarDeblur&&_aiDeconv.integerValue==320&&_otherAIAmount==960;
    [_presetPicker selectItemAtIndex:0];profiles=profiles&&_presetPicker.indexOfSelectedItem==0;
    _presetScope.selectedSegment=1;[self applyPreset:nil];
    profiles=profiles&&[self finishSettings].lunarDeblur&&_aiDeconv.integerValue==320&&_otherAIAmount==960;
    _presetScope.selectedSegment=0;
    _presetStrength.doubleValue=70;[self presetStrengthChanged:nil];
    _fine.integerValue=23;[self contrastMove:nil];
    auto lutURL=[NSBundle.mainBundle URLForResource:@"Jupiter" withExtension:@"cube" subdirectory:@"palettes"];
    _customLook=planetary::colorref::loadCube(lutURL.fileSystemRepresentation);
    [self selectReferenceAt:4];_referenceAmount.integerValue=70;
    _aiSubject.selectedSegment=1;[self changeAISubject:nil];_aiDeconv.integerValue=320;_otherAIAmount=960;_deconvMethod.selectedSegment=1;[self contrastMove:nil];
    // Simulate a genuine 2x stack while preserving the original coordinates.
    _stackResult->scale=2;_stackResult->pixfrac=.72f;
    _nativeStackReference=_stackReference;_nativeStackReference.cx=(_stackReference.cx+.5)/2-.5;_nativeStackReference.cy=(_stackReference.cy+.5)/2-.5;_nativeStackReference.rx/=2;_nativeStackReference.ry/=2;
    _contrastBasis.reset();[self selectStackVariant:_stackResult];
    using namespace planetary::finish;
    auto br=std::make_shared<ColorBrush>(_stackResult->w,_stackResult->h);br->alpha[0]=0;
    _selections[0].brush=br;_selections[0].inverted=true;
    auto raw=_stackResult->pixels;
    auto render=_pipeline->render([self finishSettings]);
    auto state=[self snapshotPreset];
    auto ref=_stackReference;
    auto url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Planetary-Project-Smoke.psproj"]];
    bool ok=[self writeProject:url]&&profiles;_aiSubject.selectedSegment=0;
    _fine.integerValue=0;[self contrastMove:nil];
    ok=ok&&[self readProject:url]&&_stackResult->pixels==raw&&_fine.integerValue==23&&_referenceAmount.integerValue==70&&_referenceIndex==4&&_customLook&&_customLook->size==65&&_stackResult->scale==2&&std::abs(_stackResult->pixfrac-.72f)<.001f;
    ok=ok&&_selections[0].brush&&_selections[0].brush->alpha[0]==0&&_selections[0].inverted;
    ok=ok&&_pipeline->render([self finishSettings]).pixels==render.pixels&&_stackReference.cx==ref.cx&&_stackReference.rx==ref.rx;
    ok=ok&&[[self snapshotPreset] isEqual:state];
    printf("Project roundtrip: original 16-bit stack, controls, LUT intensity, brush, reference and exact render: %s\n",ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
}

-(void)smokeVideoProject:(std::shared_ptr<planetary::stack::Result>)r {
    if(projectVideoSmoke==1){
        _projectTestRaw=r;_fine.integerValue=21;[self contrastMove:nil];
        auto expected=_pipeline->render([self finishSettings]);
        [self cloudPrepare];[self cloudAnalyze:nil];if(!_cloudData)exit(2);
        _cloudHue[0]=27;_cloudSat[0]=68;_cloudAmount.doubleValue=74;_soft.doubleValue=47;_cloudOn.state=1;
        _familyTestMasks=_cloudData;
        _familyTestRGB=[self cloudRender:expected preview:YES].pixels;
        if(_familyTestRGB==expected.pixels)exit(3);
        auto url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"psproj"]]];
        auto source=_url.path;size_t n=_rank->size();
        bool ok=[self writeProject:url]&&[self readProject:url]&&!_stillMode&&_reader&&_rank&&_rank->size()==n&&_kept==120&&_scalePopup.indexOfSelectedItem==2&&_stackButton.enabled&&[_url.path isEqual:source];
        ok=ok&&_stackResult->pixels==r->pixels&&_fine.integerValue==21&&_pipeline->render([self finishSettings]).pixels==expected.pixels;
        if(ok)[NSFileManager.defaultManager removeItemAtURL:url error:nil];
        ok=ok&&[_cloudData isEqualToData:_familyTestMasks]&&_familyTestRGB==[self cloudRender:expected preview:YES].pixels;
        printf("Video project: original SER, ranking, 120 frames, drizzle 2x, stack, controls and preview: %s\n",ok?"OK":"FAIL");fflush(stdout);
        if(!ok)exit(1);projectVideoSmoke=2;[self computeStack:nil];
    }else{
        bool ok=r->pixels==_projectTestRaw->pixels&&r->scale==2.f&&_fine.integerValue==21;
        ok=ok&&_cloudOn.state&&_cloudHue[0]==27&&_cloudSat[0]==68&&_cloudAmount.doubleValue==74&&_soft.doubleValue==47;
        if(projectVideoSmoke==2){
           ok=ok&&[_cloudData isEqualToData:_familyTestMasks]&&_familyTestRGB==[self cloudRender:_pipeline->render([self finishSettings]) preview:YES].pixels;
           printf("Identical restack masks, controls + finished pixels: %s\n",ok?"OK":"FAIL");fflush(stdout);
           if(!ok)exit(1);
           projectVideoSmoke=3;_exact.integerValue=110;[self changeExact:_exact];[self computeStack:nil];return;
        }
        ok=r->pixels!=_projectTestRaw->pixels&&_cloudData&&![_cloudData isEqualToData:_familyTestMasks]&&_cloudOn.state&&_cloudAmount.doubleValue==74&&_soft.doubleValue==47;
        bool matched=false;for(int k=0;k<*(const unsigned char*)_cloudData.bytes;k++)matched|=_cloudHue[k]==27&&_cloudSat[k]==68;
        ok=ok&&matched;
        printf("Changed restack fresh masks and matched settings:  %s\n",ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
    }
}
