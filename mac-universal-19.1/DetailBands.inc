-(void)syncBandsReadouts {
    _claheAmountText.stringValue=[NSString stringWithFormat:@"%.0f%%",_claheAmount.doubleValue];
    _claheScaleText.stringValue=[NSString stringWithFormat:@"%.1f%%",_claheScale.doubleValue];
    _claheBalanceText.stringValue=[NSString stringWithFormat:@"%.0f / %.0f",(100.-_claheBalance.doubleValue)/2.,(100.+_claheBalance.doubleValue)/2.];
    _claheLimitText.stringValue=[NSString stringWithFormat:@"%.1f×",_claheLimit.doubleValue];
    _bandsAlgorithm.selectedSegment=_gaussianBands?0:1;
    _coarseTitle.stringValue=_gaussianBands?@"Coarse Wavelet":@"Local Contrast";
    _coarseNoise.toolTip=_gaussianBands?@"Denoise the coarse band only.":@"Suppresses weak local-contrast boosts.";

    for(int k=0;k<3;++k){
        _sharpStep[k].doubleValue=_gaussianSharp[k];_sharpStep[k].enabled=_gaussianBands;
        _sharpField[k].doubleValue=_gaussianSharp[k];_sharpField[k].enabled=_gaussianBands;
        _bandRadiusText[k].stringValue=[NSString stringWithFormat:@"%.2f×",_bandRadius[k].doubleValue/100.];
        auto center=_bandCenter[k].integerValue;
        _bandCenterText[k].stringValue=center?[NSString stringWithFormat:@"%+ld",(long)center]:@"0";
    }
    _mediumNoiseText.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_mediumNoise.integerValue];
    _coarseNoiseText.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_coarseNoise.integerValue];
}
-(IBAction)changeGaussianSharp:(NSControl*)sender {
    NSInteger k=sender.tag;if(k<0||k>=3)return;
    _gaussianSharp[k]=std::clamp(float(sender.doubleValue),.01f,1.f);[self bandChanged:nil];
}
-(IBAction)changeBandsAlgorithm:(id)sender {
    _gaussianBands=_bandsAlgorithm.selectedSegment==0;[self bandChanged:nil];
}
-(IBAction)bandChanged:(id)sender {
    [self syncBandsReadouts];[self contrastMove:sender];
}
-(IBAction)resetBands:(id)sender {
    for(NSSlider *s in @[_fine,_medium,_contrast,_fineNoise,_mediumNoise,_coarseNoise,
        _bandRadius[0],_bandRadius[1],_bandRadius[2],_bandCenter[0],_bandCenter[1],_bandCenter[2],_claheAmount,_claheScale,_claheLimit,_claheBalance]){
        auto v=(ResettableSlider *)s;v.doubleValue=v.initialValue;
    }
    _gaussianSharp={.1f,.1f,.1f};_claheBalance.doubleValue=0;[self bandChanged:nil];
}
-(IBAction)openDetailBands:(id)sender {
    if(!_stackResult)return;
    if(!_bandsPanel){
        const CGFloat width=424,height=586;
        _bandsPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,width,height)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        _bandsPanel.title=@"Detail Bands";_bandsPanel.releasedWhenClosed=NO;
        _bandsPanel.floatingPanel=YES;_bandsPanel.hidesOnDeactivate=YES;_bandsPanel.becomesKeyOnlyIfNeeded=YES;
        auto body=_bandsPanel.contentView;
        auto label=[&](NSString *s,NSRect f){
            auto v=[NSTextField labelWithString:s];v.frame=f;[body addSubview:v];return v;
        };
        auto control=[&](NSString *name,NSSlider *v,NSTextField *readout,CGFloat x,CGFloat y,NSString *band){
            label(name,NSMakeRect(x,y+21,125,18));
            readout.frame=NSMakeRect(x+128,y+21,64,18);readout.alignment=NSTextAlignmentRight;
            readout.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
            v.frame=NSMakeRect(x,y,192,22);v.accessibilityLabel=[NSString stringWithFormat:@"%@ %@",band,name];
            [body addSubview:v];[body addSubview:readout];
        };
        _bandsAlgorithm=[NSSegmentedControl segmentedControlWithLabels:@[@"Gaussian 3 bands",@"Classic"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeBandsAlgorithm:)];
        _bandsAlgorithm.frame=NSMakeRect(15,556,394,25);[body addSubview:_bandsAlgorithm];
        NSArray *names=@[@"Fine Wavelet",@"Medium Wavelet",@"Local Contrast"];
        NSArray *amount=@[_fine,_medium,_contrast],*amountText=@[_fineValue,_mediumValue,_contrastValue];
        NSArray *noise=@[_fineNoise,_mediumNoise,_coarseNoise],*noiseText=@[_fineNoiseValue,_mediumNoiseText,_coarseNoiseText];
        for(int k=0;k<3;++k){
            const CGFloat bottom=438-117*k;
            auto title=label(names[k],NSMakeRect(15,bottom+89,205,20));
            auto sharpLabel=label(@"Sharp",NSMakeRect(270,bottom+89,50,20));sharpLabel.font=[NSFont systemFontOfSize:11];
            _sharpField[k]=[NSTextField textFieldWithString:@"0.10"];_sharpField[k].frame=NSMakeRect(320,bottom+88,59,22);_sharpField[k].tag=k;
            NSNumberFormatter *fmt=[NSNumberFormatter new];fmt.numberStyle=NSNumberFormatterDecimalStyle;fmt.minimum=@.01;fmt.maximum=@1;fmt.minimumFractionDigits=2;fmt.maximumFractionDigits=2;_sharpField[k].formatter=fmt;
            _sharpField[k].target=self;_sharpField[k].action=@selector(changeGaussianSharp:);_sharpField[k].toolTip=@"Band gain multiplier; 0.20 doubles the effect of 0.10.";[body addSubview:_sharpField[k]];
            _sharpStep[k]=[[NSStepper alloc] initWithFrame:NSMakeRect(381,bottom+88,20,22)];_sharpStep[k].minValue=.01;_sharpStep[k].maxValue=1;_sharpStep[k].increment=.01;_sharpStep[k].valueWraps=NO;_sharpStep[k].tag=k;_sharpStep[k].target=self;_sharpStep[k].action=@selector(changeGaussianSharp:);[body addSubview:_sharpStep[k]];
            if(k==2)_coarseTitle=title;
            title.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];title.textColor=slateHeading();
            control(@"Amount",amount[k],amountText[k],15,bottom+43,names[k]);
            control(@"Radius",_bandRadius[k],_bandRadiusText[k],217,bottom+43,names[k]);
            control(@"Center",_bandCenter[k],_bandCenterText[k],15,bottom,names[k]);
            control(@"Denoise",noise[k],noiseText[k],217,bottom,names[k]);
            _bandRadius[k].toolTip=@"Relative filter width. 1.00× is the original setting.";
            _bandCenter[k].toolTip=@"Negative: finer details. Positive: coarser details. Zero is the original setting.";
            if(k<2){auto sep=[NSBox new];sep.boxType=NSBoxSeparator;sep.frame=NSMakeRect(15,bottom-5,394,1);[body addSubview:sep];}
        }
        auto claheTitle=label(@"CLAHE · Local Contrast",NSMakeRect(15,159,394,20));claheTitle.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];claheTitle.textColor=slateHeading();
        control(@"Intensity",_claheAmount,_claheAmountText,15,113,@"CLAHE");
        control(@"Luma ↔ Chroma",_claheBalance,_claheBalanceText,217,113,@"CLAHE Balance");
        control(@"Local scale",_claheScale,_claheScaleText,15,70,@"CLAHE");
        control(@"Contrast limit",_claheLimit,_claheLimitText,217,70,@"CLAHE");
        _claheBalance.toolTip=@"Left: luminance only. Center: 50/50. Right: chrominance only. Intensity remains the master strength.";
        _claheAmount.toolTip=@"Blend with the original; 0% bypasses CLAHE exactly.";
        _claheScale.toolTip=@"Tile size as a percentage of the image short side.";
        _claheLimit.toolTip=@"Clip threshold relative to mean histogram bin count.";
        _coarseNoise.toolTip=@"Suppresses weak local-contrast boosts without smoothing the whole image.";
        _mediumNoise.toolTip=@"Attenuates weak detail and noise in the Medium band only.";
        auto note=label(@"Double-click any slider to reset it.",NSMakeRect(15,21,270,18));
        note.font=[NSFont systemFontOfSize:11];note.textColor=NSColor.secondaryLabelColor;
        auto reset=[NSButton buttonWithTitle:@"Reset All" target:self action:@selector(resetBands:)];
        reset.frame=NSMakeRect(305,16,104,28);[body addSubview:reset];
        const NSRect f=_win.frame,visible=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        if(!NSIsEmptyRect(visible)){
          const CGFloat right=NSMaxX(visible)-NSMaxX(f),left=NSMinX(f)-NSMinX(visible);
          const CGFloat x=right>=width?NSMaxX(f):left>=width?NSMinX(f)-width:NSMaxX(visible)-width-8;
          [_bandsPanel setFrameTopLeftPoint:NSMakePoint(x,NSMaxY(visible)-42)];
        }else [_bandsPanel center];
        styleSlatePanel(_bandsPanel);
    }
    [self syncBandsReadouts];[_bandsPanel makeKeyAndOrderFront:nil];
}
