-(void)finishColorStroke {
    if(!_liveBrushGesture)return;
    _liveBrushGesture.reset();
    _historyGesture=NO;[self recordProcessingHistory];_historyGesture=NO;
}
-(void)stopColorBrush {
    [self finishColorStroke];
    _image.brushColor=nil;_image.brushEnded=nil;_image.brushOpacityWheel=nil;_image.brushAdjustment=nil;_brushOpacityScrollRemainder=0;_brushAdjustSizeRemainder=_brushAdjustSoftnessRemainder=0;_colorBrushMode.selectedSegment=0;
    [_win invalidateCursorRectsForView:_image];
}
-(void)paintColorMaskFrom:(NSPoint)a to:(NSPoint)b begins:(BOOL)begins {
    if(!_stackResult||_image.cropMode||_colorBrushMode.selectedSegment<=0)return;
    if(begins)[self finishColorStroke];
    const double opacity=_colorBrushOpacity.doubleValue*.01;
    auto& layer=_selections[_selectedColor];if(!layer.ready()||opacity<=0)return;
    const auto& r=*_stackResult;
    int x0=0,y0=0,x1=r.w,y1=r.h;
    if(_crop.active){
        x0=std::clamp(int(std::lround(_crop.l*r.w)),0,r.w-1);
        y0=std::clamp(int(std::lround(_crop.t*r.h)),0,r.h-1);
        x1=std::clamp(int(std::lround(_crop.r*r.w)),x0+1,r.w);
        y1=std::clamp(int(std::lround(_crop.b*r.h)),y0+1,r.h);
    }
    if(_turnDegrees){
        turn::Map m(x1-x0,y1-y0,_turnDegrees);
        a=m.source(a.x,a.y);b=m.source(b.x,b.y);
        auto outside=[](NSPoint p){return p.x<0||p.y<0||p.x>1||p.y>1;};
        if(outside(b))return;
        if(outside(a))a=b;
    }
    auto source=[&](NSPoint p){
        if(_flipH.state==NSControlStateValueOn)p.x=1-p.x;
        if(_flipV.state==NSControlStateValueOn)p.y=1-p.y;
        return NSMakePoint((x0+p.x*(x1-x0))/r.w,(y0+p.y*(y1-y0))/r.h);
    };
    a=source(a);b=source(b);
    const bool add=layer.manual?_colorBrushMode.selectedSegment==1:_colorBrushMode.selectedSegment==2;
    if(layer.manual&&!add&&!layer.brush)return; // Erasing an empty manual mask has no effect.
    if(!layer.brush)layer.brush=std::make_shared<planetary::finish::ColorBrush>(r.w,r.h,layer.manual?0:255);
    else if(layer.brush.use_count()>1)layer.brush=std::make_shared<planetary::finish::ColorBrush>(*layer.brush);
    if(!_liveBrushGesture)_liveBrushGesture=std::make_unique<planetary::finish::ColorBrush::Gesture>(*layer.brush);
    const double radius=.5*_colorBrushSize.doubleValue*layer.brush->w/r.w;
    layer.brush->stroke(*_liveBrushGesture,a.x,a.y,b.x,b.y,radius,_colorBrushSoftness.doubleValue*.01,opacity,add);
    // Keep the live rendering and the final Undo entry separate; no full-history copy per mouse event.
    const BOOL wasMuted=_historyMute;_historyMute=YES;
    [self contrastMove:nil];_historyMute=wasMuted;
}
-(IBAction)changeColorSelectionType:(id)sender {
    if(!_stackResult)return;
    const bool manual=_colorSelectionType.selectedSegment==1;
    auto& layer=_selections[_selectedColor];
    if(layer.manual==manual)return;
    [self cancelColorPreview];
    layer.manual=manual;layer.inverted=false;layer.brush.reset();
    [self loadSelectionControls];
    // Switching to manual starts empty; Paint is immediately available.
    if(manual){_colorBrushMode.selectedSegment=1;[self changeColorBrush:_colorBrushMode];}
    else [self contrastMove:nil];
}
-(void)scrollBrushOpacity:(double)delta {
    _brushOpacityScrollRemainder+=std::clamp(delta,-4.,4.)*5.0;
    const int steps=int(std::trunc(_brushOpacityScrollRemainder));
    if(!steps)return;
    _brushOpacityScrollRemainder-=steps;
    const int next=std::clamp(int(_colorBrushOpacity.integerValue)+steps,0,100);
    _colorBrushOpacity.integerValue=next;
    if(next==0||next==100)_brushOpacityScrollRemainder=0;
    [self refreshSelectiveColor];
}
-(void)adjustBrushSize:(double)dx softness:(double)dy {
    _brushAdjustSizeRemainder+=dx;
    _brushAdjustSoftnessRemainder+=dy;
    const int sizeSteps=int(std::trunc(_brushAdjustSizeRemainder));
    const int softSteps=int(std::trunc(_brushAdjustSoftnessRemainder));
    _brushAdjustSizeRemainder-=sizeSteps;_brushAdjustSoftnessRemainder-=softSteps;
    const int size=std::clamp(int(_colorBrushSize.integerValue)+sizeSteps,int(_colorBrushSize.minValue),int(_colorBrushSize.maxValue));
    const int soft=std::clamp(int(_colorBrushSoftness.integerValue)+softSteps,0,100);
    _colorBrushSize.integerValue=size;_colorBrushSoftness.integerValue=soft;
    if(size==_colorBrushSize.minValue||size==_colorBrushSize.maxValue)_brushAdjustSizeRemainder=0;
    if(soft==0||soft==100)_brushAdjustSoftnessRemainder=0;
    [self refreshSelectiveColor];
}
-(IBAction)changeColorBrush:(id)sender {
    if(sender!=_colorBrushMode){
        if(sender==_colorBrushOpacity)_brushOpacityScrollRemainder=0;
        if(sender==_colorBrushSize)_brushAdjustSizeRemainder=0;
        if(sender==_colorBrushSoftness)_brushAdjustSoftnessRemainder=0;
        [self refreshSelectiveColor];return;
    }
    if(!_stackResult||_image.cropMode||!_selections[_selectedColor].ready()||_colorBrushMode.selectedSegment<=0){
        [self stopColorBrush];return;
    }
    _image.pickColor=nil;_samplePixels.reset();
    __weak auto weakSelf=self;
    _image.brushColor=^(NSPoint a,NSPoint b,BOOL begins){[weakSelf paintColorMaskFrom:a to:b begins:begins];};
    _image.brushEnded=^{[weakSelf finishColorStroke];};
    _brushOpacityScrollRemainder=0;
    _image.brushOpacityWheel=^(double delta){[weakSelf scrollBrushOpacity:delta];};
    _brushAdjustSizeRemainder=_brushAdjustSoftnessRemainder=0;
    _image.brushAdjustment=^(double dx,double dy){[weakSelf adjustBrushSize:dx softness:dy];};
    [_win invalidateCursorRectsForView:_image];
    [self contrastMove:nil];
}
-(IBAction)clearColorBrush:(id)sender {
    if(!_stackResult)return;
    _selections[_selectedColor].brush.reset();[self contrastMove:nil];
}
-(void)refreshSelectiveColor {
    if(!_selectivePanel)return;
    const auto& s=_selections[_selectedColor];
    while(_selectionPicker.numberOfItems>(NSInteger)_selections.size())[_selectionPicker removeItemAtIndex:_selectionPicker.numberOfItems-1];
    while(_selectionPicker.numberOfItems<(NSInteger)_selections.size())[_selectionPicker addItemWithTitle:[NSString stringWithFormat:@"Selection %ld",long(_selectionPicker.numberOfItems+1)]];
    for(size_t i=0;i<_selections.size();++i){
        const auto& layer=_selections[i];
        NSString* tag=layer.manual?@"Manual brush":layer.byLuma?@"Luminance":layer.sampled?[NSString stringWithFormat:@"Hue %.0f°",planetary::finish::SelectiveColor::hsv(layer.sample).h]:@"Unsampled";
        [_selectionPicker itemAtIndex:i].title=[NSString stringWithFormat:@"%zu. %@%@",i+1,tag,layer.enabled?@"":@" · Off"];
    }
    [_selectionPicker selectItemAtIndex:_selectedColor];
    _selectionRemove.enabled=_selections.size()>1;
    _selectionEnabled.state=s.enabled?NSControlStateValueOn:NSControlStateValueOff;
    _selectiveSwatch.textColor=s.sampled?[NSColor colorWithSRGBRed:s.sample[0]/65535. green:s.sample[1]/65535. blue:s.sample[2]/65535. alpha:1.]:NSColor.tertiaryLabelColor;
    _selectiveHint.stringValue=_image.pickColor?@"Click a color in the stack preview. Click Cancel to stop.":
        s.manual?@"Paint any area to apply the adjustments below.":s.byLuma?@"Selects by brightness, regardless of hue.":s.sampled?
        [NSString stringWithFormat:@"Sampled hue: %.0f°%@",planetary::finish::SelectiveColor::hsv(s.sample).h,_selectiveMask?@" · red is selected":@""]:
        @"Pick a color, or choose Luminance Only for neutral areas.";
    _pickColorButton.title=_image.pickColor?@"Cancel Pick":@"Pick Color";
    _showColorMask.enabled=s.ready()&&!_image.pickColor;
    _colorSelectionType.selectedSegment=s.manual?1:0;
    _colorSelectionType.enabled=!_image.cropMode&&!_image.pickColor;
    _invertColorMask.enabled=!s.manual&&s.ready()&&!_image.pickColor;
    _invertColorMask.state=s.inverted?NSControlStateValueOn:NSControlStateValueOff;
    _colorLumaOnly.state=(!s.manual&&s.byLuma)?NSControlStateValueOn:NSControlStateValueOff;
    _colorLumaOnly.enabled=!s.manual;
    for(int k=0;k<4;k++)_selectiveSliders[k].enabled=!s.manual&&(k!=0||!s.byLuma);
    [_colorBrushMode setLabel:s.manual?@"Paint":@"Subtract" forSegment:1];
    [_colorBrushMode setLabel:s.manual?@"Erase":@"Restore" forSegment:2];
    _showColorMask.state=_selectiveMask?NSControlStateValueOn:NSControlStateValueOff;
    _colorBrushMode.enabled=s.ready()&&!_image.pickColor&&!_image.cropMode;
    _colorBrushSize.enabled=_colorBrushSoftness.enabled=_colorBrushOpacity.enabled=_colorBrushMode.enabled;
    _clearColorBrush.enabled=s.brush!=nullptr;
    _image.brushDiameter=_colorBrushSize.doubleValue;
    _image.brushSoftness=_colorBrushSoftness.doubleValue*.01;
    _image.brushOpacity=_colorBrushOpacity.doubleValue*.01;
    _colorBrushSizeValue.stringValue=[NSString stringWithFormat:@"%ld px",(long)_colorBrushSize.integerValue];
    _colorBrushSoftnessValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_colorBrushSoftness.integerValue];
    _colorBrushOpacityValue.stringValue=[NSString stringWithFormat:@"%ld%%",(long)_colorBrushOpacity.integerValue];
    if(_image.brushColor)_selectiveHint.stringValue=s.manual?
        (_colorBrushMode.selectedSegment==1?@"Paint: apply corrections where you paint":@"Erase: remove corrections where you paint"):
        (_colorBrushMode.selectedSegment==1?@"Subtract: paint to exclude · live preview":@"Restore: paint to restore the original selection");
    for(int i=0;i<9;++i)_selectiveReadouts[i].stringValue=i==0?
        [NSString stringWithFormat:@"%ld°",long(_selectiveSliders[i].integerValue)]:
        [NSString stringWithFormat:@"%ld%@",long(_selectiveSliders[i].integerValue),((i>=1&&i<=3)?@"%":(i==4?@"°":@""))];
}
-(void)cancelColorPreview {
    if(_image.pickWhite)[self stopWhite];
    [self stopColorBrush];
    _image.pickColor=nil;
    _samplePixels.reset();
    _selectiveMask=NO;
    [self refreshSelectiveColor];
}
-(void)selectivePanelClosed:(NSNotification*)note {
    const BOOL previewOnly=_image.pickColor!=nil||_selectiveMask;
    [self cancelColorPreview];
    if(previewOnly&&_showingStack)[self showStackResult];
}
-(void)sampleSelectiveX:(double)x y:(double)y {
    if(!_samplePixels)return;
    const auto& r=*_samplePixels;
    if(_turnDegrees){
        auto p=turn::Map(r.w,r.h,_turnDegrees).source(x,y);x=p.x;y=p.y;
        if(x<0||y<0||x>=1||y>=1)return;
    }
    const int cx=std::clamp(int(x*r.w),0,r.w-1),cy=std::clamp(int(y*r.h),0,r.h-1);
    std::array<unsigned,3> sum{};unsigned n=0;
    for(int yy=std::max(0,cy-2);yy<=std::min(r.h-1,cy+2);++yy)
        for(int xx=std::max(0,cx-2);xx<=std::min(r.w-1,cx+2);++xx){
            const auto offset=(size_t(yy)*r.w+xx)*3;
            for(int c=0;c<3;c++)sum[c]+=r.pixels[offset+c];
            ++n;
        }
    for(int c=0;c<3;c++)_selections[_selectedColor].sample[c]=uint16_t((sum[c]+n/2)/n);
    _selections[_selectedColor].sampled=true;
    const auto sample=planetary::finish::SelectiveColor::hsv(_selections[_selectedColor].sample);
    _selections[_selectedColor].byLuma=sample.s<.04f;
    _image.pickColor=nil;_samplePixels.reset();
    [self contrastMove:nil];
}
-(IBAction)pickSelectiveColor:(id)sender {
    [self stopWhite];
    if(!_stackResult||_image.cropMode)return;
    [self stopColorBrush];
    if(_image.pickColor){_image.pickColor=nil;_samplePixels.reset();}
    else{
        __weak auto weakSelf=self;
        _image.pickColor=^(double x,double y){[weakSelf sampleSelectiveX:x y:y];};
        [_win makeFirstResponder:_image];
    }
    [self contrastMove:nil];
}
-(IBAction)invertSelectiveMask:(id)sender {
    if(!_stackResult||_selections[_selectedColor].manual||!_selections[_selectedColor].ready()||_image.pickColor)return;
    _selections[_selectedColor].inverted=_invertColorMask.state==NSControlStateValueOn;
    [self contrastMove:nil];
}
-(IBAction)changeSelectiveColor:(id)sender {
    if(!_stackResult)return;
    if(sender==_colorLumaOnly)_selections[_selectedColor].byLuma=_colorLumaOnly.state==NSControlStateValueOn;
    if(sender==_showColorMask){
        _selectiveMask=_showColorMask.state==NSControlStateValueOn;

    }
    if(_selectiveSliders[2].integerValue>=_selectiveSliders[3].integerValue){
        if(sender==_selectiveSliders[2])_selectiveSliders[2].integerValue=_selectiveSliders[3].integerValue-1;
        else _selectiveSliders[3].integerValue=_selectiveSliders[2].integerValue+1;
    }
    auto& s=_selections[_selectedColor];
    s.range=_selectiveSliders[0].integerValue;s.feather=_selectiveSliders[1].integerValue;
    s.lo=_selectiveSliders[2].integerValue;s.hi=_selectiveSliders[3].integerValue;
    s.hue=_selectiveSliders[4].integerValue;s.sat=_selectiveSliders[5].integerValue/100.f;
    s.light=_selectiveSliders[6].integerValue/100.f;s.temp=_selectiveSliders[7].integerValue/100.f;
    s.tint=_selectiveSliders[8].integerValue/100.f;
    if(sender!=_showColorMask&&sender!=_colorLumaOnly&&[sender isKindOfClass:NSSlider.class]&&[(NSSlider*)sender tag]>=4)
        {_selectiveMask=NO;}
    if(!_selections[_selectedColor].ready())[self stopColorBrush];
    [self contrastMove:nil];
}
-(void)loadSelectionControls {
    const auto& s=_selections[_selectedColor];
    const float values[]={s.range,s.feather,s.lo,s.hi,s.hue,100*s.sat,100*s.light,100*s.temp,100*s.tint};
    for(int i=0;i<9;++i)_selectiveSliders[i].integerValue=std::lround(values[i]);
    [self refreshSelectiveColor];
}
-(IBAction)chooseSelectiveLayer:(NSPopUpButton*)sender {
    if(!_stackResult||sender.indexOfSelectedItem<0||size_t(sender.indexOfSelectedItem)>=_selections.size())return;
    const auto index=size_t(sender.indexOfSelectedItem);
    const BOOL show=_selectiveMask;
    [self cancelColorPreview];_selectedColor=index;
    _selectiveMask=show&&_selections[index].ready();
    [self loadSelectionControls];[self contrastMove:nil];
}
-(IBAction)addSelectiveLayer:(id)sender {
    if(!_stackResult)return;
    [self cancelColorPreview];_selections.emplace_back();_selectedColor=_selections.size()-1;
    [self loadSelectionControls];[self contrastMove:nil];
}
-(IBAction)removeSelectiveLayer:(id)sender {
    if(!_stackResult||_selections.size()<=1)return;
    [self cancelColorPreview];_selections.erase(_selections.begin()+_selectedColor);
    _selectedColor=std::min(_selectedColor,_selections.size()-1);
    [self loadSelectionControls];[self contrastMove:nil];
}
-(IBAction)toggleSelectiveLayer:(id)sender {
    if(!_stackResult)return;
    [self cancelColorPreview];
    // cancelColorPreview refreshes the UI; toggle the underlying value afterwards.
    _selections[_selectedColor].enabled=!_selections[_selectedColor].enabled;
    [self contrastMove:nil];
}
-(IBAction)resetSelectiveColor:(id)sender {
    [self cancelColorPreview];
    _selections[_selectedColor]={};
    [self loadSelectionControls];
    if(_stackResult)[self contrastMove:nil];
}
-(IBAction)openSelectiveColor:(id)sender {
    if(!_stackResult)return;
    if(!_selectivePanel){
        _selectivePanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,365,616)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
        _selectivePanel.title=@"Selective Color";_selectivePanel.releasedWhenClosed=NO;
        _selectivePanel.floatingPanel=YES;_selectivePanel.hidesOnDeactivate=YES;_selectivePanel.becomesKeyOnlyIfNeeded=YES;
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(selectivePanelClosed:) name:NSWindowWillCloseNotification object:_selectivePanel];
        auto body=_selectivePanel.contentView;
        auto label=[&](NSString* title,int x,int y,int w){auto v=[NSTextField labelWithString:title];v.frame=NSMakeRect(x,y,w,18);[body addSubview:v];return v;};
        _selectionPicker=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(12,577,200,26) pullsDown:NO];
        _selectionPicker.target=self;_selectionPicker.action=@selector(chooseSelectiveLayer:);
        _selectionPicker.accessibilityLabel=@"Color selection";[body addSubview:_selectionPicker];
        auto add=[NSButton buttonWithTitle:@"+ Add Selection" target:self action:@selector(addSelectiveLayer:)];
        add.frame=NSMakeRect(218,576,134,28);[body addSubview:add];
        _selectionEnabled=[NSButton checkboxWithTitle:@"Enabled" target:self action:@selector(toggleSelectiveLayer:)];
        _selectionEnabled.frame=NSMakeRect(16,548,100,24);[body addSubview:_selectionEnabled];
        _selectionRemove=[NSButton buttonWithTitle:@"Remove" target:self action:@selector(removeSelectiveLayer:)];
        _selectionRemove.frame=NSMakeRect(253,546,99,26);[body addSubview:_selectionRemove];
        _colorSelectionType=[NSSegmentedControl segmentedControlWithLabels:@[@"Automatic Color",@"Manual Brush"]
            trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeColorSelectionType:)];
        _colorSelectionType.frame=NSMakeRect(12,510,340,28);_colorSelectionType.selectedSegment=0;
        _colorSelectionType.toolTip=@"Manual Brush starts empty and follows only your brush. Switching mode clears this selection’s brush mask; Undo restores it.";
        [body addSubview:_colorSelectionType];
        _pickColorButton=[NSButton buttonWithTitle:@"Pick Color" target:self action:@selector(pickSelectiveColor:)];
        _pickColorButton.frame=NSMakeRect(12,480,104,27);[body addSubview:_pickColorButton];
        _selectiveSwatch=label(@"●",121,485,20);_selectiveSwatch.font=[NSFont systemFontOfSize:15];
        _showColorMask=[NSButton checkboxWithTitle:@"Show Mask" target:self action:@selector(changeSelectiveColor:)];
        _showColorMask.toolTip=@"Show a red veil on selected areas. Unselected areas stay unchanged.";
        _showColorMask.frame=NSMakeRect(140,481,102,26);[body addSubview:_showColorMask];
        _invertColorMask=[NSButton checkboxWithTitle:@"Invert Mask" target:self action:@selector(invertSelectiveMask:)];
        _invertColorMask.frame=NSMakeRect(244,481,110,26);
        _invertColorMask.toolTip=@"Reverse this color selection before brush edits, both in the preview and in the finished image.";
        [body addSubview:_invertColorMask];
        _selectiveHint=label(@"",16,459,334);_selectiveHint.font=[NSFont systemFontOfSize:11];_selectiveHint.textColor=NSColor.secondaryLabelColor;
        _colorLumaOnly=[NSButton checkboxWithTitle:@"Luminance Only" target:self action:@selector(changeSelectiveColor:)];
        _colorLumaOnly.frame=NSMakeRect(16,433,330,24);[body addSubview:_colorLumaOnly];
        _colorBrushMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Brush Off",@"Subtract",@"Restore"]
            trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeColorBrush:)];
        _colorBrushMode.frame=NSMakeRect(13,395,240,26);_colorBrushMode.selectedSegment=0;[body addSubview:_colorBrushMode];
        _clearColorBrush=[NSButton buttonWithTitle:@"Clear Brush" target:self action:@selector(clearColorBrush:)];
        _clearColorBrush.frame=NSMakeRect(257,395,94,26);[body addSubview:_clearColorBrush];
        for(int i=0;i<3;++i){
            const int y=366-i*25;
            NSString *name=i==2?@"Opacity":i==1?@"Softness":@"Brush Size";
            label(name,16,y,110);
            auto slider=makeResettableSlider(i==2?100:i==1?45:44,i?0:4,i?100:180,self,@selector(changeColorBrush:));
            slider.accessibilityLabel=name;slider.frame=NSMakeRect(127,y-2,168,22);[body addSubview:slider];
            auto v=label(@"",298,y,49);v.alignment=NSTextAlignmentRight;
            if(i==2){_colorBrushOpacity=slider;_colorBrushOpacityValue=v;slider.toolTip=@"Strength per stroke. Extra passes accumulate; Shift + wheel adjusts Opacity.";}
            else if(i==1){_colorBrushSoftness=slider;_colorBrushSoftnessValue=v;slider.toolTip=@"Shift + right drag vertically changes Softness.";}
            else{_colorBrushSize=slider;_colorBrushSizeValue=v;slider.toolTip=@"Shift + right drag horizontally changes Brush Size.";}
        }
        const char* names[]={"Hue Range","Feather","Min Luminance","Max Luminance","Hue Shift","Saturation","Brightness","Temperature","Tint"};
        const int defaults[]={24,50,0,100,0,0,0,0,0},mins[]={4,0,0,1,-60,-100,-100,-100,-100},maxs[]={180,100,99,100,60,100,100,100,100};
        for(int i=0;i<9;++i){
            const int y=281-i*26-(i>=4?19:0);
            auto title=@(names[i]);label(title,16,y,110);
            auto slider=makeResettableSlider(defaults[i],mins[i],maxs[i],self,@selector(changeSelectiveColor:));
            slider.frame=NSMakeRect(127,y-2,168,22);slider.tag=i;slider.accessibilityLabel=title;
            _selectiveSliders[i]=slider;[body addSubview:slider];
            auto v=label(@"",298,y,49);v.alignment=NSTextAlignmentRight;
            v.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
            _selectiveReadouts[i]=v;
        }
        auto divider=[[NSBox alloc] initWithFrame:NSMakeRect(16,185,333,1)];divider.boxType=NSBoxSeparator;[body addSubview:divider];
        auto reset=[NSButton buttonWithTitle:@"Reset Selection" target:self action:@selector(resetSelectiveColor:)];
        reset.frame=NSMakeRect(216,13,135,28);[body addSubview:reset];
        const auto visible=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        if(!NSIsEmptyRect(visible))[_selectivePanel setFrameTopLeftPoint:NSMakePoint(NSMinX(visible)+10,NSMaxY(visible)-65)];
        else [_selectivePanel center];
        styleSlatePanel(_selectivePanel);
    }
    [self loadSelectionControls];
    if(!_settingPreset)[_selectivePanel makeKeyAndOrderFront:nil];
}
