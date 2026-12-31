-(IBAction)menuZoom:(NSMenuItem*)sender {
    _image.zoom=sender.tag;[self syncZoom];[_win makeFirstResponder:_image];
}
-(BOOL)validateMenuItem:(NSMenuItem*)item {
    if(item.action==@selector(resetAllProcessing:))return _stackResult!=nullptr;
    if(item.action==@selector(undoProcessing:))return _undoStates.count>1;
    if(item.action==@selector(redoProcessing:))return _redoStates.count>0;
    if(item.action==@selector(saveProject:)||item.action==@selector(saveProjectAs:))return _stackResult!=nullptr;
    if(item.action==@selector(saveStack:))return _stackResult!=nullptr&&(!_stillMode||_projectURL);
    if(item.action==@selector(saveFinished:))return _stackResult!=nullptr;
    if(item.action==@selector(toggleContrast:))return _beforeAfter.enabled;
    if(item.action==@selector(openFinalSharpen:))return _stackResult!=nullptr;
    if(item.action==@selector(menuZoom:))return _image.image!=nil;
    return YES;
}
-(void)configureMenus {
    NSMenu *main=[NSMenu new];[NSApp setMainMenu:main];
    auto addMenu=[&](NSString *s){
        NSMenuItem *root=[NSMenuItem new];root.title=s;[main addItem:root];
        NSMenu *menu=[[NSMenu alloc] initWithTitle:s];[root setSubmenu:menu];return menu;
    };
    auto item=[&](NSMenu *m,NSString *s,SEL action,NSString *key,id target){
        auto v=[[NSMenuItem alloc] initWithTitle:s action:action keyEquivalent:key];v.target=target;[m addItem:v];return v;
    };
    NSMenu *app=addMenu(@"Planetary Studio");
    item(app,@"Quit Planetary Studio",@selector(terminate:),@"q",NSApp);
    NSMenu *file=addMenu(@"File");
    NSMenu *folders=addMenu(@"MCP Folders");
    _inMenu09=item(folders,@"Allow Input Folder…",@selector(folder09:),@"",self);
    _outMenu09=item(folders,@"Allow Export Folder…",@selector(folder09:),@"",self);
    _remember09=item(folders,@"Remember Input and Export Folders",@selector(rememberFolders09:),@"",self);
    [self restoreFolders09];
    item(folders,@"Revoke Both",@selector(clearFolders09:),@"",self);
    [folders addItem:NSMenuItem.separatorItem];
    NSInteger pluginIndex=0;
    for(NSString *label in @[@"Stato e versione plugin ChatGPT…",@"Installa plugin ChatGPT…",@"Aggiorna plugin ChatGPT…",@"Disinstalla plugin ChatGPT…"])
        item(folders,label,@selector(pluginAction:),@"",self).tag=pluginIndex++;
    if(![self hasChatGPT])item(folders,@"Scarica ChatGPT Desktop…",@selector(pluginDownload:),@"",self);
    item(file,@"Open Project…",@selector(openProject:),@"o",self);
    item(file,@"Import…",@selector(importMedia:),@"o",self).keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagShift;
    item(file,@"Save Project…",@selector(saveProject:),@"s",self);
    item(file,@"Save Project As…",@selector(saveProjectAs:),@"s",self).keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagOption;
    item(file,@"Save Stack…",@selector(saveStack:),@"",self);
    item(file,@"Export Image…",@selector(saveFinished:),@"s",self).keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagShift;
    [file addItem:[NSMenuItem separatorItem]];
    item(file,@"Close Window",@selector(performClose:),@"w",nil);
    NSMenu *edit=addMenu(@"Edit");
    item(edit,@"Undo",@selector(undoProcessing:),@"z",self);
    item(edit,@"Redo",@selector(redoProcessing:),@"z",self).keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagShift;
    item(edit,@"Reset All Processing",@selector(resetAllProcessing:),@"",self);
    [edit addItem:[NSMenuItem separatorItem]];
    item(edit,@"Cut",@selector(cut:),@"x",nil);item(edit,@"Copy",@selector(copy:),@"c",nil);
    item(edit,@"Paste",@selector(paste:),@"v",nil);item(edit,@"Select All",@selector(selectAll:),@"a",nil);
    NSMenu *view=addMenu(@"View");
    item(view,@"Fit Image",@selector(menuZoom:),@"0",self).tag=0;
    item(view,@"Zoom 2×",@selector(menuZoom:),@"2",self).tag=2;
    item(view,@"Zoom 4×",@selector(menuZoom:),@"4",self).tag=4;
    item(view,@"Processing Presets…",@selector(openPresets:),@"",self);
    item(view,@"Final Touch…",@selector(openFinalSharpen:),@"",self);

}
-(void)applicationDidFinishLaunching:(NSNotification*)note {
    _last=last::neutral;_gaussianBands=true;_gaussianSharp={.1f,.1f,.1f};_selections.emplace_back();

    _curves=planetary::finish::ToneCurve::defaults();
    _after=true;[self configureMenus];
    NSRect screen=(NSScreen.mainScreen?:NSScreen.screens.firstObject).visibleFrame;
    CGFloat iw=std::min<CGFloat>(1200,NSWidth(screen)-28),ih=std::min<CGFloat>(960,NSHeight(screen)-92);
    _win=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,iw,ih)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskResizable|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    _win.title=@"Planetary Studio 19.6.1";_win.contentMinSize=NSMakeSize(1008,665);
    _win.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _win.backgroundColor=[NSColor colorWithSRGBRed:.065 green:.075 blue:.095 alpha:1];
    NSToolbar *toolbar=[[NSToolbar alloc] initWithIdentifier:@"PlanetaryStudioMCPToolbar"];
    toolbar.delegate=self;toolbar.displayMode=NSToolbarDisplayModeLabelOnly;toolbar.visible=YES;_win.toolbar=toolbar;
    NSView *body=_win.contentView;
    auto button=[&](NSString *s, SEL a){return [NSButton buttonWithTitle:s target:self action:a];};
    auto label=[](NSString *s){return [NSTextField labelWithString:s];};
    auto wrap=[](NSString *s){auto field=[NSTextField wrappingLabelWithString:s];field.textColor=NSColor.secondaryLabelColor;field.font=[NSFont systemFontOfSize:11];return field;};
    auto title=[&](NSString *s){auto field=label(s);field.font=[NSFont systemFontOfSize:16 weight:NSFontWeightSemibold];return field;};
    auto sub=[&](NSString *s){auto field=label(s);field.font=[NSFont systemFontOfSize:11 weight:NSFontWeightSemibold];field.textColor=NSColor.secondaryLabelColor;return field;};
    NSColor *headingGreen=[NSColor colorWithName:nil dynamicProvider:^NSColor *(NSAppearance *appearance) {
        const BOOL dark=[[appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqualToString:NSAppearanceNameDarkAqua];
        return dark ? [NSColor colorWithSRGBRed:0.47 green:0.89 blue:0.52 alpha:1.0]
                    : [NSColor colorWithSRGBRed:0.04 green:0.40 blue:0.18 alpha:1.0];
    }];
    auto section=[&](NSString *s){auto field=sub(s);field.textColor=headingGreen;return field;};
    auto slider=[&](double v,double lo,double hi,SEL action){
        auto s=makeResettableSlider(v,lo,hi,self,action);s.continuous=YES;s.enabled=NO;return s;
    };
    auto disabled=[&](NSString *s,SEL action){auto b=button(s,action);b.enabled=NO;return b;};
    auto primary=[&](NSString *s,SEL action,BOOL isStack){
        StudioPrimaryButton *b=[StudioPrimaryButton new];b.title=s;b.target=self;b.action=action;
        b.bordered=NO;b.stackAction=isStack;b.enabled=NO;return b;
    };
    auto slate=[](NSView *v,CGFloat r){
        v.wantsLayer=YES;v.layer.cornerRadius=r;v.layer.borderWidth=1;
        v.layer.backgroundColor=[NSColor colorWithSRGBRed:.10 green:.12 blue:.15 alpha:1].CGColor;
        v.layer.borderColor=[NSColor colorWithSRGBRed:.17 green:.21 blue:.25 alpha:1].CGColor;
    };
    auto area=[](NSView *p,NSView *v,CGFloat x,CGFloat y,CGFloat w,CGFloat h,NSUInteger mask=NSViewNotSizable){
        v.frame=NSMakeRect(x,y,w,h);v.autoresizingMask=mask;[p addSubview:v];
    };
    auto setting=[&](NSView *p,NSString *name,NSSlider *s,NSTextField *v,CGFloat y){
        auto n=label(name);n.font=[NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
        v.alignment=NSTextAlignmentRight;v.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
        area(p,n,0,y,150,18);area(p,v,162,y,49,18,NSViewMinXMargin);
        area(p,s,0,y+19,211,22,NSViewWidthSizable);s.accessibilityLabel=name;
    };
    auto compactSetting=[&](NSView *p,NSString *name,NSSlider *s,NSTextField *v,CGFloat y){
        auto n=label(name);n.font=[NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
        v.alignment=NSTextAlignmentRight;v.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
        area(p,n,0,y,86,20);area(p,s,86,y,82,20,NSViewWidthSizable);area(p,v,171,y,40,20,NSViewMinXMargin);
        s.accessibilityLabel=name;
    };
    _image=[BlinkView new]; __weak Browser *weakSelf=self;
    _image.zoomChanged=^{[weakSelf syncZoom];};
    _image.step=^(NSInteger d){Browser *s=weakSelf;if(s)[s showIndex:s->_index+d];};
    _viewLabel=label(@"No image");_viewLabel.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];_viewLabel.lineBreakMode=NSLineBreakByTruncatingTail;
    _zoomValue=label(@"Zoom: Fit");_zoomValue.textColor=NSColor.secondaryLabelColor;
    _toggleStack=disabled(@"Show Stack",@selector(toggleStack:));
    _beforeAfter=disabled(@"Show Before",@selector(toggleContrast:));
    _saveFinished=primary(@"Export Image…",@selector(saveFinished:),NO);
    _turnButton=disabled(@"Rotate…",@selector(openTurn:));
    _cropButton=disabled(@"Crop…",@selector(toggleCrop:));
    _clearCrop=disabled(@"Reset Crop",@selector(clearCrop:));
    _flipH=[NSButton checkboxWithTitle:@"Flip H" target:self action:@selector(changeOrientation:)];
    _flipV=[NSButton checkboxWithTitle:@"Flip V" target:self action:@selector(changeOrientation:)];
    _flipH.toolTip=@"Mirror left and right";_flipV.toolTip=@"Mirror top and bottom";
    _flipH.enabled=_flipV.enabled=NO;
    _applyCrop=disabled(@"Apply Crop",@selector(applyCrop:));_applyCrop.hidden=YES;
    _cropButton.toolTip=@"Draw a crop rectangle on the stacked image.";
    _image.cropChanged=^{Browser *s=weakSelf;if(s){const bool active=[s->_image cropSelection].active;s->_applyCrop.enabled=!s->_editingMask&&active;s->_applyMask.enabled=s->_editingMask&&active;}};
    NSStackView *previewHead=[NSStackView stackViewWithViews:@[_viewLabel,_zoomValue]];previewHead.spacing=12;
    [_zoomValue setContentHuggingPriority:900 forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSView *actionBar=[NSView new];slate(actionBar,8);
    _resetAll=disabled(@"Reset All",@selector(resetAllProcessing:));_resetAll.toolTip=@"Reset all processing controls, preserving the original stack.";
    NSStackView *previewActions=[NSStackView stackViewWithViews:@[_toggleStack,_beforeAfter,_cropButton,_applyCrop,_clearCrop,_turnButton,_flipH,_flipV,button(@"Presets…",@selector(openPresets:)),_resetAll]];previewActions.spacing=4;
    previewActions.translatesAutoresizingMaskIntoConstraints=NO;_saveFinished.translatesAutoresizingMaskIntoConstraints=NO;
    [actionBar addSubview:previewActions];[actionBar addSubview:_saveFinished];
    [NSLayoutConstraint activateConstraints:@[
        [previewActions.leadingAnchor constraintEqualToAnchor:actionBar.leadingAnchor constant:8],
        [previewActions.centerYAnchor constraintEqualToAnchor:actionBar.centerYAnchor],
        [_saveFinished.trailingAnchor constraintEqualToAnchor:actionBar.trailingAnchor constant:-8],
        [_saveFinished.centerYAnchor constraintEqualToAnchor:actionBar.centerYAnchor],
        [_saveFinished.widthAnchor constraintEqualToConstant:164],[_saveFinished.heightAnchor constraintEqualToConstant:28],
        [previewActions.trailingAnchor constraintLessThanOrEqualToAnchor:_saveFinished.leadingAnchor constant:-8]
    ]];
    NSMutableArray *cols=[NSMutableArray new],*contents=[NSMutableArray new];
    for(int i=0;i<4;i++){
        NSView *card=[[NSView alloc] initWithFrame:NSMakeRect(0,0,234,342)];slate(card,10);
        WorkbenchPanel *inner=[[WorkbenchPanel alloc] initWithFrame:NSMakeRect(11,8,212,326)];
        inner.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;[card addSubview:inner];
        [cols addObject:card];[contents addObject:inner];
    }
    _panels=[contents copy];
    NSStackView *groups=[NSStackView stackViewWithViews:cols];groups.distribution=NSStackViewDistributionFillEqually;groups.spacing=12;
    NSView *movie=_panels[0],*quality=_panels[1],*fin=_panels[2],*color=_panels[3];
    for(NSView *p in _panels){auto rule=[NSBox new];rule.boxType=NSBoxSeparator;area(p,rule,0,28,211,1,NSViewWidthSizable);}

    NSButton *open=button(@"Import…",@selector(importMedia:));
    _info=wrap(@"Import a video or image to begin.");
    _slider=slider(1,1,2,@selector(slide:));
    _back=disabled(@"←",@selector(stepButton:));_back.tag=-1;_back.toolTip=@"Previous frame";
    _next=disabled(@"→",@selector(stepButton:));_next.tag=1;_next.toolTip=@"Next frame";
    _number=[NSTextField textFieldWithString:@""];_number.alignment=NSTextAlignmentRight;_number.target=self;_number.action=@selector(jump:);_number.enabled=NO;
    _total=label(@"/ —");
    area(movie,title(@"Input & Stack"),0,2,123,25);area(movie,open,0,31,211,27,NSViewWidthSizable);
    _bayerPopup=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_bayerPopup addItemsWithTitles:@[@"Bayer: Auto",@"Bayer: Mono",@"Bayer: RGGB",@"Bayer: GRBG",@"Bayer: GBRG",@"Bayer: BGGR"]];
    _bayerPopup.font=[NSFont systemFontOfSize:11];_bayerPopup.hidden=YES;
    _bayerPopup.target=self;_bayerPopup.action=@selector(changeBayer:);
    _bayerPopup.toolTip=@"Override the SER header. Changing the pattern recalculates analysis and clears the current stack.";
    _bayerPopup.accessibilityLabel=@"Bayer pattern";
    area(movie,_bayerPopup,124,2,87,23,NSViewMinXMargin);
    area(movie,_info,0,58,211,31,NSViewWidthSizable);
    area(movie,_slider,0,87,211,22,NSViewWidthSizable);
    area(movie,_back,0,112,36,26);area(movie,_next,40,112,36,26);
    area(movie,_number,87,113,58,23);area(movie,_total,151,116,60,19);
    auto sep=[NSBox new];sep.boxType=NSBoxSeparator;area(movie,sep,0,143,211,1,NSViewWidthSizable);
    _stackButton=primary(@"Calculate Stack",@selector(computeStack:),YES);

    _saveStack=disabled(@"Save Stack…",@selector(saveStack:));
    _stackInfo=wrap(@"Raw stack: global alignment, no finishing.");
    _stackMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Manual",@"Auto A",@"Auto B"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeStackMode:)];
    _stackMode.controlSize=NSControlSizeSmall;_stackMode.selectedSegment=0;_stackMode.enabled=NO;
    _stackMode.accessibilityLabel=@"Stack mode";
    _stackMode.toolTip=@"Auto uses Global 2× Drizzle. A starts Planet at 60%, B starts Lunar Surface at 40%. Manual leaves edits unchanged. Save Stack exports raw pixels.";
    area(movie,_stackMode,0,147,211,25,NSViewWidthSizable);
    area(movie,section(@"ALIGNMENT"),0,175,95,18);
    _alignment=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_alignment addItemsWithTitles:@[@"Global",@"Local"]];
    _alignment.target=self;_alignment.action=@selector(alignmentChanged:);
    _alignment.toolTip=@"Global centers the whole disk. Local also adjusts zones and uses native scale.";
    area(movie,_alignment,0,194,100,26,NSViewWidthSizable);
    area(movie,section(@"STACK SCALE"),111,175,100,18,NSViewMinXMargin);
    area(movie,_stackInfo,0,265,211,25,NSViewWidthSizable);
    _scalePopup=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_scalePopup addItemsWithTitles:@[@"1× (Native)",@"1.5× Drizzle",@"2× Drizzle"]];
    _scalePopup.toolTip=@"Choose the output scale, then Calculate Stack. Drizzle uses global alignment.";
    area(movie,_scalePopup,111,194,100,26,NSViewMinXMargin);
    area(movie,_stackButton,0,294,113,28);
    area(movie,_saveStack,117,294,94,28,NSViewWidthSizable);
    _scalePopup.target=self;_scalePopup.action=@selector(scaleChanged:);
    _pixfrac=slider(78,25,100,@selector(pixfracChanged:));_pixfracValue=label(@"0.78");_pixfracLabel=sub(@"PIXFRAC");
    _pixfrac.accessibilityLabel=@"Pixfrac";
    _pixfrac.toolTip=@"Smaller drops spread less but may leave uneven coverage. Recalculate to apply.";
    area(movie,_pixfracLabel,0,224,112,17);
    _pixfracValue.alignment=NSTextAlignmentRight;area(movie,_pixfracValue,163,224,48,18,NSViewMinXMargin);
    area(movie,_pixfrac,0,244,211,21,NSViewWidthSizable);
    [self scaleChanged:nil];

    _qualityInfo=wrap(@"Open a SER, MOV, MP4 or AVI video to analyze frame quality.");
    _curve=[QualityCurve new];_curve.pick=^(NSUInteger r){Browser *s=weakSelf;if(s)[s pickRank:r];};
    _keep=slider(20,1,100,@selector(changeSelection:));_keptLabel=label(@"—");
    _exact=[NSTextField textFieldWithString:@""];_exact.alignment=NSTextAlignmentRight;_exact.placeholderString=@"Count";_exact.enabled=NO;_exact.delegate=self;_exact.target=self;_exact.action=@selector(changeExact:);
    _autoButton=disabled(@"Auto",@selector(runAuto:));
    _autoInfo=wrap(@"Auto selects how many frames to keep.");
    area(quality,title(@"Quality & Selection"),0,2,211,25,NSViewWidthSizable);
    _badInfo=sub(@"");_badInfo.font=[NSFont systemFontOfSize:10];area(quality,_badInfo,0,25,211,14,NSViewWidthSizable);
    area(quality,_qualityInfo,0,39,211,33,NSViewWidthSizable);
    _rgbButton=disabled(@"RGB Align…",@selector(openRGB08:));area(quality,_rgbButton,98,221,113,26);
    area(quality,_curve,0,73,211,54,NSViewWidthSizable);
    area(quality,sub(@"Sharpest"),4,128,73,18);area(quality,sub(@"Softest"),166,128,43,18,NSViewMinXMargin);
    area(quality,section(@"Keep the best frames"),0,150,144,18);
    area(quality,_keep,0,171,151,22,NSViewWidthSizable);area(quality,_exact,159,171,52,22,NSViewMinXMargin);
    area(quality,_keptLabel,0,198,211,20,NSViewWidthSizable);
    area(quality,_autoButton,0,221,94,26);
    area(quality,_autoInfo,0,253,211,33,NSViewWidthSizable);
    _targetMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Planet / Disk",@"Lunar Surface"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeTargetMode:)];
    _targetMode.selectedSegment=0;_targetMode.enabled=NO;
    _targetMode.toolTip=@"Lunar Surface ranks and aligns surface details even across frame edges. Changing target reruns analysis and clears the current stack.";
    area(quality,_targetMode,0,294,211,26,NSViewWidthSizable);


    _radius=slider(0,0,140,@selector(contrastMove:));_radiusValue=label(@"Off");
    _deconvMix=slider(100,0,100,@selector(contrastMove:));_deconvMixValue=label(@"100%");
    _contrast=slider(0,0,100,@selector(contrastMove:));_contrastValue=label(@"0%");
    _fine=slider(0,0,100,@selector(contrastMove:));_fineValue=label(@"0%");
    _medium=slider(0,0,100,@selector(contrastMove:));_mediumValue=label(@"0%");
    _temp=slider(0,-100,100,@selector(contrastMove:));_tempValue=label(@"0");
    _tint=slider(0,-100,100,@selector(contrastMove:));_tintValue=label(@"0");
    _sat=slider(0,-100,100,@selector(contrastMove:));_satValue=label(@"0");
    _vib=slider(0,0,100,@selector(contrastMove:));_vibValue=label(@"0%");
    _radius.toolTip=@"Blur radius in pixels. Zero turns deconvolution off; maximum 14.0 px.";
    _temp.toolTip=@"Left: cooler. Right: warmer.";_tint.toolTip=@"Left: greener. Right: more magenta.";
    area(fin,title(@"Detail"),0,2,91,25);
    area(fin,section(@"DECONVOLUTION"),0,33,123,17);
    _deconvMethod=[NSSegmentedControl segmentedControlWithLabels:@[@"Wiener",@"AI"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(contrastMove:)];
    _deconvMethod.selectedSegment=0;_deconvMethod.enabled=NO;
    _deconvMethod.toolTip=@"Switch methods without changing wavelets or denoise.";
    area(fin,_deconvMethod,121,28,90,25,NSViewMinXMargin);
    compactSetting(fin,@"Blur Radius",_radius,_radiusValue,55);
    _deconvMix.toolTip=@"Blend the deconvolution result with its input. 0% bypasses it; 100% uses its full result.";
    area(fin,label(@"Mix"),0,80,34,19);area(fin,_deconvMix,33,80,133,19,NSViewWidthSizable);area(fin,_deconvMixValue,170,80,41,19,NSViewMinXMargin);
    _aiDeconv=slider(0,0,3200,@selector(contrastMove:));_aiDeconv.continuous=NO;
    _aiDeconv.toolTip=@"AI strength, 0 to 100%. Zero bypasses AI; 100% is maximum strength.";
    _aiDeconvValue=label(@"0%");
    compactSetting(fin,@"AI Amount",_aiDeconv,_aiDeconvValue,55);
    _aiDeconvLabel=fin.subviews[fin.subviews.count-3];
    _aiDeconv.hidden=_aiDeconvValue.hidden=_aiDeconvLabel.hidden=YES;
    _wienerLabel=fin.subviews[fin.subviews.count-9];
    _wienerMixLabel=fin.subviews[fin.subviews.count-6];
    _aiSubject=[NSSegmentedControl segmentedControlWithLabels:@[@"Planet",@"Lunar Surface"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeAISubject:)];
    _aiSubject.controlSize=NSControlSizeSmall;_aiSubject.selectedSegment=0;_aiSubject.hidden=YES;
    _aiSubject.toolTip=@"AI deconvolution subject. Start low, especially for Lunar Surface.";
    area(fin,_aiSubject,0,77,210,24,NSViewWidthSizable);
    area(fin,section(@"CONTRAST AND WAVELETS"),0,103,210,17);
    _bandsButton=disabled(@"Detail Bands…",@selector(openDetailBands:));
    area(fin,_bandsButton,65,122,145,27,NSViewMinXMargin);
    _fineNoise=slider(0,0,100,@selector(bandChanged:));_fineNoiseValue=label(@"0%");
    _fineNoise.toolTip=@"Reduces fine grain and limits how much Fine boosts it. Zero keeps the original response.";
    _mediumNoise=makeResettableSlider(0,0,100,self,@selector(bandChanged:));_mediumNoiseText=label(@"0%");
    _coarseNoise=makeResettableSlider(0,0,100,self,@selector(bandChanged:));_coarseNoiseText=label(@"0%");
    _claheAmount=makeResettableSlider(0,0,100,self,@selector(bandChanged:));_claheAmountText=label(@"0%");
    _claheScale=makeResettableSlider(12.5,2,100,self,@selector(bandChanged:));_claheScaleText=label(@"12.5%");
    _claheLimit=makeResettableSlider(2,1,16,self,@selector(bandChanged:));_claheLimitText=label(@"2.0×");
    _claheBalance=makeResettableSlider(0,-100,100,self,@selector(bandChanged:));_claheBalanceText=label(@"50 / 50");
    for(int k=0;k<3;++k){
        _bandRadius[k]=makeResettableSlider(100,50,175,self,@selector(bandChanged:));
        _bandCenter[k]=makeResettableSlider(0,-75,75,self,@selector(bandChanged:));
        _bandRadius[k].continuous=NO;_bandCenter[k].continuous=NO;
        _bandRadiusText[k]=label(@"1.00×");_bandCenterText[k]=label(@"0");
    }
    area(fin,section(@"DETAIL MASK · OPTIONAL"),0,157,210,17);
    _maskButton=disabled(@"Mask…",@selector(toggleMask:));
    _applyMask=disabled(@"Apply",@selector(applyMask:));
    _clearMask=disabled(@"Clear",@selector(clearMask:));
    area(fin,_maskButton,0,175,91,25);area(fin,_applyMask,94,175,55,25);area(fin,_clearMask,152,175,53,25);
    _maskAngle=slider(0,-90,90,@selector(maskRotate:));_maskAngleValue=label(@"0°");
    _maskFeather=slider(16,0,60,@selector(contrastMove:));_maskFeatherValue=label(@"16%");
    _limb=slider(0,0,100,@selector(contrastMove:));_limbValue=label(@"0%");
    _limb.toolTip=@"Adds protection inside the selected mask boundary; has no effect without a mask.";
    _maskFeather.toolTip=@"Softens the mask edge. Keep its transition in the sky, beyond the rings.";
    auto compactMask=[&](NSString *name,NSSlider *control,NSTextField *value,int top){
        area(fin,label(name),0,top,91,20);
        area(fin,control,91,top,80,20,NSViewWidthSizable);
        area(fin,value,175,top,37,20,NSViewMinXMargin);
    };
    compactMask(@"Rotation",_maskAngle,_maskAngleValue,204);
    compactMask(@"Mask Feather",_maskFeather,_maskFeatherValue,226);
    compactMask(@"Limb Protection",_limb,_limbValue,248);
    _denoiseButton=disabled(@"Denoise Lab…",@selector(openDenoiseLab:));
    area(fin,_denoiseButton,0,269,211,24,NSViewWidthSizable);
    _finalSharpButton=disabled(@"Final Touch…",@selector(openFinalSharpen:));
    _finalSharpButton.toolTip=@"Final Sharpen, Orton, Levels, Color and Dodge & Burn.";
    area(fin,_finalSharpButton,0,294,211,26,NSViewWidthSizable);
    area(color,title(@"Color"),0,2,100,25);
    area(color,[NSButton buttonWithTitle:@"Families…" target:self action:@selector(cloudOpen:)],108,2,103,25,NSViewMinXMargin);
    area(color,section(@"COLOR REFERENCE"),0,29,210,17);
    _referencePopup=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_referencePopup addItemsWithTitles:@[@"Off",@"Jupiter · Cassini",@"Saturn · Cassini",@"Mars · Hubble",@"Custom",@"Load LUT or Image…"]];
    _referencePopup.autoenablesItems=NO;[_referencePopup itemAtIndex:4].enabled=NO;
    _referencePopup.target=self;_referencePopup.action=@selector(changeReference:);
    _referencePopup.toolTip=@"Applies after Temperature and Tint, before the remaining adjustments.";
    area(color,_referencePopup,0,46,211,22,NSViewWidthSizable);
    _referenceAmount=slider(100,0,200,@selector(contrastMove:));_referenceAmount.continuous=NO;
    _referenceAmount.accessibilityLabel=@"Color Reference Mix";
    _referenceAmount.toolTip=@"0% leaves the stack unchanged; 100% uses the reference; up to 200% amplifies the color change.";
    _referenceValue=label(@"100%");
    area(color,_referenceAmount,0,69,166,19,NSViewWidthSizable);
    area(color,_referenceValue,171,69,42,18,NSViewMinXMargin);
    area(color,section(@"WHITE BALANCE"),0,94,210,17);
    compactSetting(color,@"Temperature",_temp,_tempValue,115);compactSetting(color,@"Tint",_tint,_tintValue,142);
    area(color,section(@"COLOR INTENSITY"),0,177,210,17);
    compactSetting(color,@"Saturation",_sat,_satValue,198);compactSetting(color,@"Vibrance",_vib,_vibValue,225);

    area(color,section(@"TONAL RANGE"),0,255,210,17);
    _black=slider(0,0,12,@selector(contrastMove:));_blackValue=label(@"Off");
    _black.toolTip=@"Set a neutral black sky after color adjustments. Raise gently to preserve faint detail.";
    compactSetting(color,@"Black Point",_black,_blackValue,274);
    _mixerButton=disabled(@"Mixer",@selector(openColorMixer:));
    _mixerButton.toolTip=@"Open Color Mixer";_mixerButton.accessibilityLabel=@"Color Mixer";
    area(color,_mixerButton,0,294,55,28);
    _selectiveButton=disabled(@"Selective Color",@selector(openSelectiveColor:));
    _selectiveButton.toolTip=@"Open Selective Color and brush masks";
    area(color,_selectiveButton,55,294,99,28);
    _curvesButton=disabled(@"Curves",@selector(openCurves:));
    area(color,_curvesButton,154,294,57,28);
    for(NSButton *b in @[_mixerButton,_selectiveButton,_curvesButton])b.font=[NSFont systemFontOfSize:11];
    for(NSView *v in @[previewHead,_image,actionBar,groups]){v.translatesAutoresizingMaskIntoConstraints=NO;[body addSubview:v];}
    [NSLayoutConstraint activateConstraints:@[
        [previewHead.leadingAnchor constraintEqualToAnchor:body.leadingAnchor constant:16],
        [previewHead.trailingAnchor constraintEqualToAnchor:body.trailingAnchor constant:-16],
        [previewHead.topAnchor constraintEqualToAnchor:body.topAnchor constant:10],
        [_image.leadingAnchor constraintEqualToAnchor:previewHead.leadingAnchor],
        [_image.trailingAnchor constraintEqualToAnchor:previewHead.trailingAnchor],
        [_image.topAnchor constraintEqualToAnchor:previewHead.bottomAnchor constant:7],
        [actionBar.leadingAnchor constraintEqualToAnchor:previewHead.leadingAnchor],
        [actionBar.trailingAnchor constraintEqualToAnchor:previewHead.trailingAnchor],
        [actionBar.topAnchor constraintEqualToAnchor:_image.bottomAnchor constant:7],
        [actionBar.heightAnchor constraintEqualToConstant:38],
        [groups.topAnchor constraintEqualToAnchor:actionBar.bottomAnchor constant:9],
        [groups.leadingAnchor constraintEqualToAnchor:previewHead.leadingAnchor],[groups.trailingAnchor constraintEqualToAnchor:previewHead.trailingAnchor],
        [groups.heightAnchor constraintEqualToConstant:342],[groups.bottomAnchor constraintEqualToAnchor:body.bottomAnchor constant:-10]
    ]];
    [_win center];if(familySmoke||projectVideoSmoke){}else if(background)[_win orderBack:nil];else {[_win makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];}
    if(initial&&importSmoke){if(![self importMediaURL:[NSURL fileURLWithPath:initial]])exit(1);return;}
    if(initial&&projectTrial){[self readProject:[NSURL fileURLWithPath:initial]];return;}
    if(initial&&(stillTrial||stillSmoke)){if(![self loadStill:[NSURL fileURLWithPath:initial]]&&stillSmoke)exit(1);return;}
    if(initial && ![self load:[NSURL fileURLWithPath:initial]] && (autoAnalysisSmoke||smoke))exit(1);
}
