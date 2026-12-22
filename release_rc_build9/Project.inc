-(void)projectNotice:(NSString*)title text:(NSString*)text {
    NSAlert *a=[NSAlert new];a.messageText=title;a.informativeText=text?:@"";
    [a beginSheetModalForWindow:_win completionHandler:nil];
}
-(BOOL)writeProject:(NSURL*)url {
    if(!_stackResult)return NO;
    auto r=_stackResult;const auto d=_stackReference;
    NSData *raw=[NSData dataWithBytes:r->pixels.data() length:r->pixels.size()*sizeof(uint16_t)];
    NSMutableDictionary *project=[@{@"format":@"Planetary Studio Project",@"version":@2,
       @"width":@(r->w),@"height":@(r->h),@"rawRGB16":raw,@"frames":@(r->count),
       @"scale":@(r->scale),@"pixfrac":@(r->pixfrac),@"local":@(r->local),
       @"accepted":@(r->accepted),@"maxShift":@(r->maxShift),
       @"disk":@[@(d.cx),@(d.cy),@(d.rx),@(d.ry)],
       @"source":_projectSource?:_url.path?:@"",@"processing":[self snapshotPreset],
       @"after":@(_after),@"zoom":@(_image.zoom)} mutableCopy];
    if(_reader&&!_stillMode){
        const auto m=_reader->metadata();auto native=_reader->source();
        NSMutableArray *frames=[NSMutableArray arrayWithCapacity:_rank?_rank->size():0];
        if(_rank)for(const auto& f:*_rank)[frames addObject:@[@(f.index),@(f.score),@(f.cx),@(f.cy),@(f.rx),@(f.ry)]];
        _projectVideoState=@{@"frameCount":@(m.frame_count),@"width":@(m.width),@"height":@(m.height),
            @"bayer":@(native.bayer?int(*native.bayer):-1),@"rank":frames,@"kept":@(_kept),@"keepPercent":@(_keep.doubleValue),
            @"exact":@(_useExact),@"selectedFrame":@(_index),@"alignment":@(_alignment.indexOfSelectedItem),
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
    panel.nameFieldStringValue=_projectURL.lastPathComponent?:[[_url.lastPathComponent stringByDeletingPathExtension] stringByAppendingPathExtension:@"psproj"]?:@"Planetary.psproj";
    [panel beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){if(result==NSModalResponseOK)[self writeProject:panel.URL];}];
}
-(IBAction)saveProject:(id)sender {
    if(_projectURL)[self writeProject:_projectURL];else [self saveProjectAs:nil];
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
        _slider.maxValue=m.frame_count;_slider.integerValue=index+1;_slider.enabled=YES;_number.enabled=YES;_number.integerValue=index+1;
        _back.enabled=index>0;_next.enabled=index+1<m.frame_count;_total.stringValue=[NSString stringWithFormat:@"/ %u",m.frame_count];
        _bayerPopup.hidden=!reader->canSetBayer();_bayerPopup.enabled=reader->canSetBayer();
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
    if(![self applyPresetState:p[@"processing"]])return NO;
    _after=p[@"after"]?[p[@"after"] boolValue]:YES;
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
    [self clearProcessingHistory];[self recordProcessingHistory];
    return YES;
}
-(IBAction)openProject:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=NO;p.canChooseDirectories=NO;p.allowedFileTypes=@[@"psproj"];
    [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse response){if(response==NSModalResponseOK)[self readProject:p.URL];}];
}
-(void)smokeProject {
    [self openPresets:nil];[self applyPreset:nil];
    _presetStrength.doubleValue=70;[self presetStrengthChanged:nil];
    _fine.integerValue=23;[self contrastMove:nil];
    auto lutURL=[NSBundle.mainBundle URLForResource:@"Jupiter" withExtension:@"cube" subdirectory:@"palettes"];
    _customLook=planetary::colorref::loadCube(lutURL.fileSystemRepresentation);
    [self selectReferenceAt:4];_referenceAmount.integerValue=70;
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
    bool ok=[self writeProject:url];
    _fine.integerValue=0;[self contrastMove:nil];
    ok=ok&&[self readProject:url]&&_stackResult->pixels==raw&&_fine.integerValue==23&&_referenceAmount.integerValue==70&&_referenceIndex==4&&_customLook&&_customLook->size==33&&_stackResult->scale==2&&std::abs(_stackResult->pixfrac-.72f)<.001f;
    ok=ok&&_selections[0].brush&&_selections[0].brush->alpha[0]==0&&_selections[0].inverted;
    ok=ok&&_pipeline->render([self finishSettings]).pixels==render.pixels&&_stackReference.cx==ref.cx&&_stackReference.rx==ref.rx;
    ok=ok&&[[self snapshotPreset] isEqual:state];
    printf("Project roundtrip: original 16-bit stack, controls, LUT intensity, brush, reference and exact render: %s\n",ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
}

-(void)smokeVideoProject:(std::shared_ptr<planetary::stack::Result>)r {
    if(projectVideoSmoke==1){
        _projectTestRaw=r;_fine.integerValue=21;[self contrastMove:nil];
        auto expected=_pipeline->render([self finishSettings]);
        auto url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"Planetary-Video-Project-Smoke.psproj"]];
        auto source=_url.path;size_t n=_rank->size();
        bool ok=[self writeProject:url]&&[self readProject:url]&&!_stillMode&&_reader&&_rank&&_rank->size()==n&&_kept==120&&_scalePopup.indexOfSelectedItem==2&&_stackButton.enabled&&[_url.path isEqual:source];
        ok=ok&&_stackResult->pixels==r->pixels&&_fine.integerValue==21&&_pipeline->render([self finishSettings]).pixels==expected.pixels;
        printf("Video project: original SER, ranking, 120 frames, drizzle 2x, stack, controls and preview: %s\n",ok?"OK":"FAIL");fflush(stdout);
        if(!ok)exit(1);projectVideoSmoke=2;[self computeStack:nil];
    }else{
        bool ok=r->pixels==_projectTestRaw->pixels&&r->scale==2.f&&_fine.integerValue==21;
        printf("Restack from reopened source: exact original pixels: %s\n",ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
    }
}
