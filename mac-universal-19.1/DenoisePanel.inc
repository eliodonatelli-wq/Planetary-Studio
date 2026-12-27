-(void)syncDenoisePanel {
    if(!_denoisePanel)return;
    for(int k=0;k<2;k++)_denoiseReadout[k].stringValue=[NSString stringWithFormat:@"%ld%%",(long)_denoiseAmount[k].integerValue];
}
-(IBAction)changeDenoiseLab:(id)sender {
    if(!_stackResult||(!_settingPreset&&!planetary::finish::allowDenoise(_croppedBasis?*_croppedBasis:*_stackResult)))return;
    if(sender==_denoiseAmount[0])_denoiseMode.selectedSegment=1;
    if(sender==_aiModel||sender==_denoiseAmount[1])_denoiseMode.selectedSegment=2;
    [self syncDenoisePanel];[self contrastMove:nil];
}
-(IBAction)openDenoiseLab:(id)sender {
    if(!_stackResult||(!_settingPreset&&!planetary::finish::allowDenoise(_croppedBasis?*_croppedBasis:*_stackResult)))return;
    if(!_denoisePanel){
        _denoisePanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,399,246)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
        _denoisePanel.title=@"Denoise Lab";_denoisePanel.releasedWhenClosed=NO;
        _denoisePanel.floatingPanel=YES;_denoisePanel.hidesOnDeactivate=YES;_denoisePanel.becomesKeyOnlyIfNeeded=YES;
        auto body=_denoisePanel.contentView;
        auto label=[&](NSString *s,int x,int y,int w){auto v=[NSTextField labelWithString:s];v.frame=NSMakeRect(x,y,w,18);[body addSubview:v];return v;};
        _denoiseMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Off",@"Non-Local Means",@"AI"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeDenoiseLab:)];
        _denoiseMode.frame=NSMakeRect(16,203,368,30);_denoiseMode.selectedSegment=0;[body addSubview:_denoiseMode];
        
        _aiModel=[NSSegmentedControl segmentedControlWithLabels:@[@"Strong",@"Detail"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeDenoiseLab:)];
        _aiModel.toolTip=@"Strong: higher noise. Detail: cleaner inputs.";_aiModel.accessibilityLabel=@"AI Model";_aiModel.font=[NSFont systemFontOfSize:11];_aiModel.frame=NSMakeRect(12,165,376,30);_aiModel.selectedSegment=0;[body addSubview:_aiModel];
        for(int k=0;k<2;k++){
            const int y=110-53*k;
            NSString *name=k?@"AI Amount":@"Non-Local Means Amount";
            label(name,17,y+22,220);
            _denoiseReadout[k]=label(@"0%",328,y+22,54);_denoiseReadout[k].alignment=NSTextAlignmentRight;
            auto slider=makeResettableSlider(0,0,100,self,@selector(changeDenoiseLab:));
            slider.accessibilityLabel=name;slider.frame=NSMakeRect(16,y,368,22);
            [body addSubview:slider];_denoiseAmount[k]=slider;
        }
        auto note=label(@"One filter at a time, before Detail Bands.",17,17,318);
        note.textColor=NSColor.secondaryLabelColor;note.font=[NSFont systemFontOfSize:11];
        auto vis=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        if(!NSIsEmptyRect(vis))[_denoisePanel setFrameTopLeftPoint:NSMakePoint(NSMaxX(vis)-360,NSMaxY(vis)-58)];
        else [_denoisePanel center];
        styleSlatePanel(_denoisePanel);
    }
    [self syncDenoisePanel];if(!_settingPreset)[_denoisePanel makeKeyAndOrderFront:nil];
}
