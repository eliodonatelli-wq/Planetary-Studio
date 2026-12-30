-(void)clearProcessingHistory {
    _undoStates=[NSMutableArray array];_redoStates=[NSMutableArray array];_historyGesture=NO;
}
-(NSDictionary*)historyState {
    NSDictionary *base=[self snapshotPreset];
    if(!_dbPaths.count)return base;
    auto state=[base mutableCopy];
    state[@"dbHistory"]=@{@"paths":[_dbPaths copy],@"geometry":_dbGeo,@"controls":_dbConfig};
    return state;
}
-(void)recordProcessingHistory {
    if(_dbPath||_historyMute||!_stackResult||_settingPreset)return;
    if(!_undoStates)[self clearProcessingHistory];
    NSDictionary *state=[self historyState];if(!state)return;
    const auto type=NSApp.currentEvent.type;
    const BOOL dragging=type==NSEventTypeLeftMouseDragged||type==NSEventTypeLeftMouseUp;
    if(!dragging)_historyGesture=NO;
    if([state isEqual:_undoStates.lastObject])return;
    if(_undoStates.count&&dragging&&_historyGesture&&_undoStates.count>1)_undoStates[_undoStates.count-1]=state;
    else [_undoStates addObject:state];
    _historyGesture=type==NSEventTypeLeftMouseDown||type==NSEventTypeLeftMouseDragged;
    [_redoStates removeAllObjects];
    // Limit both count and actual heavy data (brush masks and custom LUTs).
    size_t bytes=0;
    for(NSDictionary *s in _undoStates){
        for(NSDictionary *r in s[@"selections"])bytes+=[r[@"brush"][@"a"] length];
        bytes+=[s[@"custom"][@"table"] length];
    }
    while(_undoStates.count>2&&(_undoStates.count>40||bytes>64*1024*1024)){
        NSDictionary *s=_undoStates.firstObject;
        for(NSDictionary *r in s[@"selections"])bytes-=[r[@"brush"][@"a"] length];
        bytes-=[s[@"custom"][@"table"] length];[_undoStates removeObjectAtIndex:0];
    }
}
-(BOOL)applyPresetState:(NSDictionary*)state {
    BOOL was=_historyMute;_historyMute=YES;
    BOOL ok=[self applyPresetStateImpl:state];
    _historyMute=was;
    if(ok&&!was){_historyGesture=NO;[self recordProcessingHistory];}
    return ok;
}
-(BOOL)restoreHistoryState:(NSDictionary*)state {
    BOOL was=_historyMute;_historyMute=YES;_after=true;
    if(!state[@"custom"])_customLook.reset();
    NSDictionary *db=state[@"dbHistory"];
    [self dbClear];
    if(db){_dbPaths=[db[@"paths"] mutableCopy];_dbGeo=db[@"geometry"];_dbConfig=db[@"controls"];}
    BOOL ok=[self applyPresetStateImpl:state];_historyMute=was;_historyGesture=NO;
    return ok;
}
-(IBAction)undoProcessing:(id)sender {
    if(_undoStates.count<2)return;
    NSDictionary *current=_undoStates.lastObject;NSDictionary *previous=_undoStates[_undoStates.count-2];
    if([self restoreHistoryState:previous]){[_redoStates addObject:current];[_undoStates removeLastObject];}
}
-(IBAction)redoProcessing:(id)sender {
    if(!_redoStates.count)return;
    NSDictionary *next=_redoStates.lastObject;
    if([self restoreHistoryState:next]){[_undoStates addObject:next];[_redoStates removeLastObject];}
}
-(IBAction)resetAllProcessing:(id)sender { [self dbClear];[self cloudClear];
    if(!_stackResult)return;
    _after=true;
    if([self applyPresetState:@{@"gaussianBands":@(_gaussianBands)}]){
        [_presetPicker selectItem:nil];_presetStrength.doubleValue=100;_presetStrengthValue.stringValue=@"100%";
        [self choosePreset:nil];
    }
}
-(void)smokeHistory {
    [self clearProcessingHistory];[self recordProcessingHistory];
    auto raw=_pipeline->render([self finishSettings]);
    _fine.integerValue=31;[self contrastMove:nil];
    auto fine=_pipeline->render([self finishSettings]);
    _curves[0].points={{0,0},{.5f,.65f},{1,1}};[self contrastMove:nil];auto curved=_pipeline->render([self finishSettings]);
    bool ok=_undoStates.count==3;
    [self undoProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==fine.pixels;
    [self undoProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==raw.pixels;
    [self redoProcessing:nil];[self redoProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==curved.pixels;
    [self openPresets:nil];[self applyPreset:nil];
    auto preset=_pipeline->render([self finishSettings]);
    [self undoProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==curved.pixels;
    [self redoProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==preset.pixels;
    [self undoProcessing:nil];_fine.integerValue=10;[self contrastMove:nil];ok=ok&&!_redoStates.count;
    auto beforeReset=_pipeline->render([self finishSettings]);
    [self resetAllProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==raw.pixels&&_referenceIndex==0&&_fine.integerValue==0;
    [self undoProcessing:nil];ok=ok&&_pipeline->render([self finishSettings]).pixels==beforeReset.pixels;
    printf("Reset All: raw stack restored, undo restores edits: %s\n",ok?"OK":"FAIL");
    printf("Undo/Redo: sliders, curves, preset as one action, identical pixels, new edit clears redo: %s\n",ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
}

-(void)smokeGaussian {
    using namespace planetary::finish;
    auto raw=_stackResult->pixels;
    auto zero=[self finishSettings];
    zero.gaussianBands=true;
    auto original=_pipeline->render(zero);bool ok=original.pixels==raw;
    _gaussianBands=true;_fine.integerValue=100;_medium.integerValue=100;[self bandChanged:nil];
    auto gaussian=_pipeline->render([self finishSettings]);ok=ok&&gaussian.pixels!=raw;
    _gaussianSharp={.2f,.2f,.1f};_fine.integerValue=50;_medium.integerValue=50;[self bandChanged:nil];
    ok=ok&&_pipeline->render([self finishSettings]).pixels==gaussian.pixels;
    _fine.integerValue=100;_medium.integerValue=100;[self bandChanged:nil];auto stronger=_pipeline->render([self finishSettings]);ok=ok&&stronger.pixels!=gaussian.pixels;
    gaussian=std::move(stronger);
    auto settings=[self finishSettings];auto snapshot=[self snapshotPreset];
    _gaussianBands=false;[self bandChanged:nil];auto legacy=_pipeline->render([self finishSettings]);ok=ok&&legacy.pixels!=gaussian.pixels;
    [self applyPresetState:snapshot];ok=ok&&_gaussianBands&&_pipeline->render([self finishSettings]).pixels==gaussian.pixels;
    auto output=[self finishedExport:*_stackResult reference:_stackReference settings:settings format:0 crop:planetary::stack::Crop{}];
    ok=ok&&[output isEqualToData:[self exportData:gaussian format:0]];
    size_t colored=0,bad=0;
    for(size_t i=0;i<raw.size();i+=3){if(raw[i+1]<1000||gaussian.pixels[i+1]<1000)continue;colored++;double a=double(raw[i])/raw[i+1],b=double(gaussian.pixels[i])/gaussian.pixels[i+1];if(std::abs(a-b)>.005)bad++;}
    double before[3]={},after[3]={};size_t diskPixels=0;
    for(size_t i=0;i<raw.size();i+=3)if(raw[i+1]>10000){diskPixels++;for(int c=0;c<3;c++){before[c]+=raw[i+c];after[c]+=gaussian.pixels[i+c];}}
    double maxMeanShift=0;for(int c=0;c<3;c++)maxMeanShift=std::max(maxMeanShift,std::abs(before[c]-after[c])/std::max(1.,double(diskPixels))/65535.);
    ok=ok&&maxMeanShift<.02;
    printf("Gaussian bands: zero raw, distinct classic, preset, exact TIFF, mean color shift %.4f, fine chroma pixels %zu/%zu: %s\n",maxMeanShift,bad,colored,ok?"OK":"FAIL");fflush(stdout);exit(ok?0:1);
}
