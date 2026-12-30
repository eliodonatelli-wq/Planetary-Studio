-(void)syncTurn {
    _turnSlider.doubleValue=_turnDegrees;_turnField.doubleValue=_turnDegrees;
    _turnButton.toolTip=[NSString stringWithFormat:@"Rotate output clockwise · %.2f°",_turnDegrees];
}
-(IBAction)turnChanged:(NSControl*)sender {
    if(!_showingStack||_image.cropMode){[self syncTurn];return;}
    double a=sender==_turnSlider||sender==_turnField?sender.doubleValue:(sender.tag?_turnDegrees+sender.tag:0.);
    [self setTurnAngle:a];
}
-(void)setTurnAngle:(double)a {
    _turnDegrees=turn::normalize(round(a*100)/100);
    [self syncTurn];_lastOnly=YES;[self showStackResult];_lastOnly=NO;
}
-(IBAction)openTurn:(id)sender {
    if(!_showingStack||_image.cropMode)return;
    if(!_turnPanel){
        _turnPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,350,128) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
        _turnPanel.title=@"Rotate · clockwise degrees";_turnPanel.releasedWhenClosed=NO;
        _turnPanel.floatingPanel=YES;_turnPanel.hidesOnDeactivate=YES;
        auto body=_turnPanel.contentView;
        _turnSlider=makeResettableSlider(0,-180,180,self,@selector(turnChanged:));
        _turnSlider.frame=NSMakeRect(12,87,242,24);_turnSlider.continuous=NO;
        [body addSubview:_turnSlider];
        _turnField=[[NSTextField alloc]initWithFrame:NSMakeRect(263,88,74,23)];
        auto fmt=[NSNumberFormatter new];fmt.numberStyle=NSNumberFormatterDecimalStyle;fmt.maximumFractionDigits=2;fmt.usesGroupingSeparator=NO;
        _turnField.formatter=fmt;_turnField.target=self;_turnField.action=@selector(turnChanged:);
        [body addSubview:_turnField];
        for(int i=0;i<3;i++){
            auto b=[NSButton buttonWithTitle:@[@"−90°",@"+90°",@"Reset"][i] target:self action:@selector(turnChanged:)];
            b.frame=NSMakeRect(10+111*i,46,106,29);b.tag=i==0?-90:i==1?90:0;[body addSubview:b];
        }
        auto l=[NSTextField labelWithString:@"Crop and flips first · full canvas preserved"];
        l.frame=NSMakeRect(16,12,325,21);[body addSubview:l];styleSlatePanel(_turnPanel);
        [_turnPanel center];
    }
    [self syncTurn];if(!_settingPreset)[_turnPanel makeKeyAndOrderFront:nil];
}
