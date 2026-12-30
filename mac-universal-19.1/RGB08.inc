-(void)syncRGB08 {
 _rgbButton.enabled=_showingStack&&bool(_stackResult);
 _rgbButton.title=_rgbAligned?@"RGB Align •":@"RGB Align…";
 _rgbNote.stringValue=_rgbReason?:@"Original";
 for(int i=0;i<4;i++){_rgbSl[i].doubleValue=_rgbOffset[i];_rgbVal[i].stringValue=[NSString stringWithFormat:@"%+.2f",_rgbOffset[i]];}
}
-(void)forgetRGB08 {
 _pipeline.reset();_lastBase.reset();_rgbAligned.reset();_rgbOffset={};_rgbReason=nil;[self syncRGB08];
}
-(BOOL)applyRGB08:(rgb08::Shift)s reason:(NSString*)reason {
 if(!_stackResult)return NO;
 if(s!=_rgbOffset){
    std::shared_ptr<rgb08::Image> next;
    try{if(s!=rgb08::Shift{})next=std::make_shared<rgb08::Image>(rgb08::apply(*_stackResult,s));}catch(...){return NO;}
    _pipeline.reset();_lastBase.reset();_rgbAligned=next;_rgbOffset=s;_after=YES;
    [self showStackResult];
 }
 _rgbReason=reason;[self syncRGB08];return YES;
}
-(NSDictionary*)rgbState08 {
 return @{@"red_x":@(_rgbOffset[0]),@"red_y":@(_rgbOffset[1]),@"blue_x":@(_rgbOffset[2]),@"blue_y":@(_rgbOffset[3]),@"state":_rgbReason?:@"Original",@"unit":@"stack px, right/down, before rotation"};
}
-(NSString*)rgbCommand08:(NSDictionary*)req {
 NSString *a=req[@"action"];
 if(![a isKindOfClass:NSString.class]||![@[@"status",@"auto",@"manual",@"reset"] containsObject:a])return @"Invalid RGB action";
 BOOL manual=[a isEqual:@"manual"];
 if(req.count!=(manual?8:4))return @"Manual requires four offsets; other actions take none";
 if(![a isEqual:@"status"]){
   rgb08::Shift s{};NSString *reason=@"Reset";
   if(manual){
     int i=0;
     for(NSString *key in @[@"red_x",@"red_y",@"blue_x",@"blue_y"]){
       id n=req[key];if(![n isKindOfClass:NSNumber.class]||CFGetTypeID((__bridge CFTypeRef)n)==CFBooleanGetTypeID()||!std::isfinite([n doubleValue])||fabs([n doubleValue])>12)return @"Expected four numeric offsets in ±12 px";
       s[i++]=round([n doubleValue]*100)/100;
     }
     reason=@"Manual";
   }
   if(![a isEqual:@"reset"]&&rgb08::mono(*_stackResult)){_rgbReason=@"Mono • bypass";[self syncRGB08];}
   else{
     if([a isEqual:@"auto"]){
       s=rgb08::estimate(*_stackResult);
       reason=s==rgb08::Shift{}?@"Auto • aligned or low confidence":@"Auto • R/B relative to G";
     }
     if(![self applyRGB08:s reason:reason])return @"RGB Align failed";
   }
 }
 return [self dReply:@"rgb_align" image:nil];
}
-(void)rgbAdjust08:(NSControl*)sender {
 if(!_stackResult||!_showingStack||_stackStop||_busy||_image.cropMode||_editingMask||_familyTransfer){[self syncRGB08];return;}
 if(sender.tag>=10){
    auto s=_rgbOffset;s[sender.tag-10]=round(sender.doubleValue*100)/100;
    if(rgb08::mono(*_stackResult)){_rgbReason=@"Mono • bypass";[self syncRGB08];return;}
    [self applyRGB08:s reason:@"Manual"];
 }else{
    if(!_dID)_dID=NSUUID.UUID.UUIDString;
    [self rgbCommand08:@{@"action":sender.tag?@"auto":@"reset",@"op":@"rgb_align",@"image_id":_dID,@"revision":@(_mcpRender)}];
 }
}
-(void)openRGB08:(id)sender {
 if(!_rgbPanel){
   _rgbPanel=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,320,226) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
   _rgbPanel.releasedWhenClosed=NO;_rgbPanel.floatingPanel=YES;_rgbPanel.title=@"RGB Align";_rgbPanel.appearance=_win.appearance;
   auto add=[&](NSView*v,int x,int y,int w,int h){v.frame=NSMakeRect(x,y,w,h);[_rgbPanel.contentView addSubview:v];};
   add([NSTextField labelWithString:@"Stack pixels · +right / +down · G fixed"],12,193,300,21);
   for(int i=0;i<4;i++){
    int y=161-i*29;add([NSTextField labelWithString:@[@"Red X",@"Red Y",@"Blue X",@"Blue Y"][i]],12,y,52,21);
    _rgbSl[i]=[NSSlider sliderWithValue:0 minValue:-12 maxValue:12 target:self action:@selector(rgbAdjust08:)];
    _rgbSl[i].tag=10+i;_rgbSl[i].continuous=YES;add(_rgbSl[i],67,y,177,23);
    _rgbVal[i]=[NSTextField labelWithString:@""];add(_rgbVal[i],250,y,66,21);
   }
   _rgbNote=[NSTextField labelWithString:@""];add(_rgbNote,12,43,298,21);
   for(int i=0;i<2;i++){auto b=[NSButton buttonWithTitle:i?@"Auto":@"Reset" target:self action:@selector(rgbAdjust08:)];b.tag=i;add(b,10+150*i,7,148,30);}
   [_rgbPanel center];
 }
 [self syncRGB08];[_rgbPanel makeKeyAndOrderFront:nil];
}
