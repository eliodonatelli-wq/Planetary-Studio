-(BOOL)mcpEdited {
 return _beforeAfter.enabled||_crop.active||_turnDegrees||_cloudBase||_flipH.state||_flipV.state||_editingMask;
}
-(NSString*)mcpState {
 if(_win.attachedSheet)return @"OK WAIT for approval on Mac";
 if(_mcpLoading)return @"OK LOADING · poll status";
 if(!_reader&&!_stackResult)return [@"OK EMPTY " stringByAppendingString:_mcpIO?:@""];
 if(_stillMode&&_stackResult)return [NSString stringWithFormat:@"OK IMAGE %dx%d · rotation %.2f · sharp %ld · %@",_stackResult->w,_stackResult->h,_turnDegrees,long(_finalAmount.integerValue),_mcpIO?:@""];
 if(!_reader)return @"No video";
 auto m=_reader->metadata();
 NSString *phase=_busy?@"ANALYZING":_stackStop?@"STACKING":_autoStop?@"AUTO_PICK":_rank&&!_rank->empty()?@"READY":@"NO_RANK";
 NSString *progress=_busy?_qualityInfo.stringValue:_stackStop?_stackInfo.stringValue:_autoStop?_autoInfo.stringValue:@"";
 NSMutableString *s=[NSMutableString stringWithFormat:@"OK %@ %@ · frame %ld/%u %ux%u %ubit %@ (effective code %u) · %@ %@ %@ %@ pixfrac %ld%% · %zu/%zu valid selected (%.3f%%) · %@ · %@ · %@",phase,progress,long(_index+1),m.frame_count,m.width,m.height,m.bit_depth,_bayerPopup.hidden?@"unavailable":_bayerPopup.title,unsigned(m.color),_surfaceMode?@"Surface":@"Planet",@[@"Manual",@"Auto A Planet60",@"Auto B Lunar40"][_stackMode.selectedSegment],_alignment.title,_scalePopup.title,long(_pixfrac.integerValue),size_t(_kept),_rank?_rank->size():size_t(0),_rank&&!_rank->empty()?100.*_kept/_rank->size():0.,_qualityInfo.stringValue,_autoInfo.stringValue,_mcpIO?:@""];
 if(_damage)[s appendFormat:@" · skipped decode %u stripes %u",_damage->decode,_damage->stripes];
 if(_stackResult)[s appendFormat:@" · existing stack %zu %dx%d %@ · view %@ · edits %@ · rotation %.2f sharp %ld",_stackResult->count,_stackResult->w,_stackResult->h,_stackResult->local?@"Local":@"Global",_showingStack?@"stack":@"frame",[self mcpEdited]?@"yes":@"no",_turnDegrees,long(_finalAmount.integerValue)];
 if(_stackResult&&_deconvMethod.selectedSegment==1)[s appendFormat:@" · AI %@ %.2f%%",_aiSubject.selectedSegment?@"Lunar":@"Planet",_aiDeconv.doubleValue/32.];
 if(!_stackStop&&_serJob){
    if(_serReceipt&&_stackResult&&_serOutput.lock()==_stackResult){if(!_busy&&!_autoStop)[s appendFormat:@" · last calculation: %@",_serReceipt];}
    else [s appendString:@" · last calculation interrupted, failed or replaced"];
 }
 return s;
}
-(NSString*)mcpSave:(uint32_t)n {
 if(n>3||!_stackResult||!_saveStack.enabled||_stillMode)return @"No raw stack or invalid format";
 auto result=_stackResult;NSTimer *session=_mcpTimer;
 NSSavePanel *p=[NSSavePanel savePanel];NSString *ext=[self fileExtensions][n];
 p.title=@"Planetary Studio 19.6.1 · Save raw stack only (new file)";
 p.allowedFileTypes=@[ext];p.nameFieldStringValue=[NSString stringWithFormat:@"Stack_%zu.%@",result->count,ext];
 _mcpIO=@"Awaiting Save";
 [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse answer){
    self->_mcpIO=@"Save canceled";
    if(answer!=NSModalResponseOK||session!=self->_mcpTimer||result!=self->_stackResult)return;
    try{
        NSData *data=[self exportData:*result format:n];
        self->_mcpIO=data.length&&[data writeToURL:p.URL options:NSDataWritingWithoutOverwriting error:nil]?@"SAVED raw stack":@"Save refused (existing file or write failure)";
    }catch(...){self->_mcpIO=@"Encoding failed";}
    self->_stackInfo.stringValue=self->_mcpIO;
 }];
 return @"OK WAIT · approve new file on Mac, then poll status for SAVED";
}
-(NSString*)mcpSER:(char)op value:(uint32_t)n {
 if(op=='T')return [self mcpState];
 if(op=='c'){
    if(_stackStop)[self computeStack:nil];
    else if(_autoStop)[self runAuto:nil];
    else return @"No stack or Auto Pick in progress";
    return @"OK Cancellation requested";
 }
 if(_stackStop||_autoStop)return @"Busy · poll status or cancel";
 if(op=='I'){
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=NO;p.canChooseDirectories=NO;
    p.allowedFileTypes=@[@"public.image",@"ser",@"mov",@"mp4",@"avi",@"fit",@"fits",@"fts"];
    p.message=@"Planetary Studio 19.6.1 · Select input locally. Opening replaces current work. Cancel to keep it.";
    NSTimer *session=_mcpTimer;
    [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse answer){
       if(answer!=NSModalResponseOK||session!=self->_mcpTimer){self->_mcpIO=@"Import canceled";return;}
       if(![self importMediaURL:p.URL])self->_mcpIO=@"Import failed";
    }];
    return @"OK WAIT · choose input on Mac then poll status";
 }
 if(op=='V')return @"Test input unavailable. Use picker or open_path.";
 if(!_reader||_stillMode)return @"Video required";
 const auto m=_reader->metadata();
 if(op=='F'||op=='N'||op=='L'||op=='Q'){
    NSInteger i=op=='N'?_index+1:op=='L'?_index-1:NSInteger(n)-1;
    if(op=='Q'){if(!_rank||!n||n>_rank->size())return @"Invalid quality rank";i=(*_rank)[n-1].index;}
    if(i<0||i>=m.frame_count||![self showIndex:i])return @"Frame unavailable";
    return [self mcpState];
 }
 if(op=='H'){
    if(!_stackResult)return @"No stack";
    if(!_showingStack)[self toggleStack:nil];
    return _showingStack?[self mcpState]:@"Preview failed";
 }
 if(op=='b'||op=='t'){
    if([self mcpEdited])return @"Would clear edits. Reset locally first.";
    if(op=='b'){
       if(!_reader->canSetBayer()||n>5)return @"Bayer unavailable";
       if(n!=_bayerPopup.indexOfSelectedItem){[_bayerPopup selectItemAtIndex:n];[self changeBayer:_bayerPopup];}
    }else{
       if(n>1||!_targetMode.enabled)return @"Target unavailable";
       _targetMode.selectedSegment=n;[self changeTargetMode:_targetMode];
    }
    return [self mcpState];
 }
 if(op=='W')return [self mcpSave:n];
 if(op=='m'){
    if(n>2||(n&&(_surfaceMode||uint64_t(m.width)*m.height>planetary::finish::deblurMaxPixels/4)))return @"Auto requires disk and <=2 MP";
    _stackMode.selectedSegment=n;[self changeStackMode:_stackMode];
 }else if(op=='a'){
    if(n>1||!_alignment.enabled)return @"Alignment locked by mode";
    [_alignment selectItemAtIndex:n];[self alignmentChanged:_alignment];
 }else if(op=='s'){
    if(n>2||!_scalePopup.enabled||(n&&uint64_t(m.width)*m.height>2500000))return @"Scale locked or >2.5 MP input";
    [_scalePopup selectItemAtIndex:n];[self scaleChanged:_scalePopup];
 }else if(op=='p'){
    if(n<25||n>100||!_pixfrac.enabled)return @"Pixfrac requires drizzle and 25–100";
    _pixfrac.integerValue=n;[self pixfracChanged:_pixfrac];
 }else{
    if(_busy||!_rank||_rank->empty())return @"Wait for valid rank";
    if(op=='q'){
       if(n>_rank->size())return @"Rank out of range";
       NSMutableString *s=[NSMutableString stringWithFormat:@"OK %zu valid · rank:frame:score",_rank->size()];
       for(size_t j=0;j<=(n?0:10);j++){size_t i=n?n-1:j*(_rank->size()-1)/10;auto f=(*_rank)[i];[s appendFormat:@" %zu:%u:%.7g",i+1,unsigned(f.index+1),f.score];}
       return s;
    }else if(op=='S'||op=='K'){
       if(!n||n>(op=='S'?100:_rank->size()))return @"Invalid selection";
       if(op=='S'){_keep.integerValue=n;[self changeSelection:_keep];}
       else{_exact.integerValue=n;[self changeExact:_exact];}
    }else if(op=='A'){
       if(!_autoButton.enabled)return @"Auto Pick needs Planet and 32 valid frames";
       [self runAuto:_autoButton];
    }else if(op=='C'){
       if(n>1||!_stackButton.enabled||!_kept)return @"Selection required";
       if(!n&&(_stackMode.selectedSegment||[self mcpEdited]||_fine.integerValue||_medium.integerValue||_contrast.integerValue||_finalAmount.integerValue||_ortonAmount.integerValue||_black.doubleValue||_sat.integerValue||_temp.integerValue||_tint.integerValue||_vib.integerValue||_radius.integerValue||_fineNoise.integerValue||_mediumNoise.integerValue||_coarseNoise.integerValue||(_referenceLook&&_referenceAmount.integerValue>0)||[self curvesActive]||_mixer.active()||[self finishSettings].claheActive()))return @"Raw only requires Manual and neutral controls. Reset edits locally.";
       _serSelected=_kept;[self computeStack:_stackButton];if(!_stackStop)return @"Stack did not start";
       _serJob=_stackStop;_serReceipt=nil;
    }else return @"Unsupported command";
 }
 return [self mcpState];
}
-(NSString*)serStats {
    const auto &r=*_stackResult;auto f=_stackReference;
    auto yAt=[&](int i){auto p=r.pixels.data()+3*i;return .2126*p[0]+.7152*p[1]+.0722*p[2];};
    std::vector<double> residual;double sum=0,energy=0;
    for(int y=3;y<r.h-3;y++)for(int x=3;x<r.w-3;x++){
        if(std::hypot((x-f.cx)/std::max(1.,f.rx),(y-f.cy)/std::max(1.,f.ry))>.65)continue;
        int k=y*r.w+x;double v=yAt(k);sum+=v;
        residual.push_back(std::abs(v-.25*(yAt(k-1)+yAt(k+1)+yAt(k-r.w)+yAt(k+r.w))));
        double d=v-.25*(yAt(k-3)+yAt(k+3)+yAt(k-3*r.w)+yAt(k+3*r.w));energy+=d*d;
    }
    if(residual.empty()||sum<=0)return @"Indicators unavailable";
    auto mid=residual.begin()+residual.size()/2;std::nth_element(residual.begin(),mid,residual.end());
    double mean=sum/residual.size();
    return [NSString stringWithFormat:@" · relative noise proxy 1px %.4f%%, detail RMS 3px %.4f%% (inner 65%%; mixed signal/noise)",100*1.4826*(*mid)/std::sqrt(1.25)/mean,100*std::sqrt(energy/residual.size())/mean];
}
