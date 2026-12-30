// Bridge uses only the existing controllers, raw stack and RGB16 viewer buffer.
-(NSDictionary*)dRules {
 static NSDictionary *rules; static dispatch_once_t once;
 dispatch_once(&once,^{
    const char *spec=
#include "Schema06.inc"
    ;
    rules=[NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:spec length:strlen(spec)] options:0 error:nil];
 });
 return rules;
}
-(NSDictionary*)dValues {
 NSMutableDictionary *v=[NSMutableDictionary dictionary];
#include "Read06.inc"
 return v;
}
-(BOOL)dCommit:(NSDictionary*)v from:(NSDictionary*)a {
 NSUInteger version=_mcpRender;
#include "Write06.inc"
 if(![a[@"subject"] isEqual:v[@"subject"]]||![a[@"planet_amount"] isEqual:v[@"planet_amount"]]||![a[@"lunar_amount"] isEqual:v[@"lunar_amount"]]){
    bool lunar=[v[@"subject"] isEqual:@"lunar_surface"];
    _aiSubject.selectedSegment=_displayedSubject=lunar;
    _aiDeconv.doubleValue=32*[v[lunar?@"lunar_amount":@"planet_amount"] doubleValue];
    _otherAIAmount=32*[v[lunar?@"planet_amount":@"lunar_amount"] doubleValue];
 }
 _maskAngle.doubleValue=_detailMask.active()?_detailMask.angle*[self maskAngleSign]*180/M_PI:0;
 [self maskRotate:nil];[self syncDenoisePanel];[self syncBandsReadouts];
 [self finalSharpenChanged:nil];
 return _mcpRender!=version;
}
-(NSString*)dReply:(NSString*)action image:(NSData*)png {
 NSMutableDictionary *r=[@{@"image_id":_dID,@"revision":@(_mcpRender),@"receipt":NSUUID.UUID.UUIDString,@"action":action,
 @"rgb_align":[self rgbState08],@"width":@(_stackResult->w),@"height":@(_stackResult->h),@"still":@(_stillMode),@"frames":@(_stackResult->count),
 @"viewer":_after?@"after":@"before",@"rotation":@(_turnDegrees),@"cropped":@(_crop.active),@"mirrored":@(_flipH.state||_flipV.state),
 @"can_ai":@(_aiDeconv.enabled),@"can_wiener":@(_radius.enabled),@"can_denoise":@(_denoiseButton.enabled),
 @"effective_ai_ticks_of_3200":@([self finishSettings].aiDeconvolution),@"mask_active":@(_detailMask.active()),
 @"can_restore":@(_dPrev&&_dRev==_mcpRender),@"values":[self dValues]} mutableCopy];
 if(png){
    unsigned char digest[32];CC_SHA256(png.bytes,(CC_LONG)png.length,digest);
    NSMutableString *hex=[NSMutableString string];for(auto b:digest)[hex appendFormat:@"%02x",b];
    r[@"sha256"]=hex;r[@"png_bytes"]=@(png.length);
 }
 NSData *data=[NSJSONSerialization dataWithJSONObject:r options:0 error:nil];
 return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
}
#include "RotationBridge.inc"
-(NSString*)dRequest:(NSDictionary*)req image:(NSData* __autoreleasing*)png {
 if(_dbPath)return @"Finish the local Dodge & Burn stroke first";
 if([req isKindOfClass:NSDictionary.class]&&[@[@"folders",@"files",@"open_path"] containsObject:req[@"op"]])return [self files09:req];
 if(!_mcpTimer||!_stackResult||_stackStop||_autoStop||_busy||_mcpLoading||!_showingStack||_win.attachedSheet||_editingMask||_image.cropMode||_image.pickWhite||_image.pickColor||_selectiveMask||_image.brushColor||_turnField.currentEditor||_familyTransfer||_lastOnly||_contrastBasis!=_stackResult)return @"Show an idle image or stack and finish local edits";
 if(_dOwner.lock()!=_stackResult){
    _dOwner=_stackResult;_dID=NSUUID.UUID.UUIDString;_dPrev=nil;_cUndo=nil;_cNote=nil;
 }
 if(![req isKindOfClass:NSDictionary.class])return @"Invalid request";
 NSString *op=req[@"op"];
 if(![op isKindOfClass:NSString.class])return @"Missing action";
 if(![op isEqual:@"db_status"]&&![op isEqual:@"details"]&&![op isEqual:@"color"]&&(![_dID isEqual:req[@"image_id"]]||![@(_mcpRender) isEqual:req[@"revision"]]))return @"Stale image or revision. Read details again.";
 if([op isEqual:@"rotation"])return [self rotationRequest:req];
 if([op hasPrefix:@"db_"])return [self dbRequest:req image:png];
 if([op isEqual:@"export_path"])return [self export09:req];
 if([op isEqual:@"rgb_align"])return [self rgbCommand08:req];
 if([self cRules][op])return [self cRequest:req image:png];
 BOOL old=_settingPreset;_settingPreset=YES;
 if(!_denoisePanel)[self openDenoiseLab:nil];
 if(!_finalSharpPanel)[self openFinalSharpen:nil];
 _settingPreset=old;
 if(! _denoisePanel||!_finalSharpPanel)return @"Detail controls unavailable";
 if([op isEqual:@"details"])return [self dReply:op image:nil];
 if([op isEqual:@"image"]){
    if(![req[@"share"] isEqual:@"send_png_to_client"])return @"Explicit image sharing required";
    BOOL raw=[req[@"view"] isEqual:@"raw"];
    if(!raw&&![req[@"view"] isEqual:@"current"])return @"Unknown preview";
    if(raw){
       if(size_t(_stackResult->w)*_stackResult->h>4000000)return @"Raw preview exceeds 4 MP";
       *png=[self exportData:*_stackResult format:2];
    }else{
       planetary::stack::Result view{};
       if(![_image dCopyPixels:view])return @"No RGB16 preview or exceeds 4 MP";
       *png=[self exportData:view format:2];
    }
    if(!*png)return @"PNG failed";
    return [self dReply:req[@"view"] image:*png];
 }
 if(!_after&&_beforeAfter.enabled)return @"Show After locally before editing";
 NSDictionary *before=[self dValues], *rules=[self dRules];
 NSMutableDictionary *v=[before mutableCopy];
 BOOL restore=[op isEqual:@"restore"];
 if(restore){
    if(!_dPrev||_dRev!=_mcpRender)return @"No matching previous Details edit";
    v=[_dPrev mutableCopy];
 }else if([op isEqual:@"clear_mask"]){
    for(NSString *key in @[@"x",@"y",@"rx",@"ry",@"angle"])v[key]=@0;
 }else if([op isEqual:@"reset"]){
    NSString *group=req[@"group"];
    if(![group isKindOfClass:NSString.class]||(!rules[group]&&![group isEqual:@"all_details"]))return @"Unknown reset scope";
    for(NSString *g in rules)if([group isEqual:g]||[group isEqual:@"all_details"])
      for(NSString *key in rules[g]){
        NSArray *d=rules[g][key];v[key]=[d[0] isKindOfClass:NSString.class]?d[0]:d[3];
      }
 }else{
    NSDictionary *fields=rules[op], *edit=req[@"set"];
    if(!fields||![edit isKindOfClass:NSDictionary.class]||!edit.count)return @"Unknown or empty patch";
    for(NSString *key in edit){
       id z=edit[key];NSArray *d=fields[key];
       if(!d)return @"Unexpected field";
       if([d[0] isKindOfClass:NSString.class]){
          if(![d containsObject:z])return @"Invalid choice";
       }else{
          if(![z isKindOfClass:NSNumber.class]||CFGetTypeID((__bridge CFTypeRef)z)==CFBooleanGetTypeID())return @"Number required";
          double x=[z doubleValue],step=[d[2] doubleValue];
          if(!std::isfinite(x)||x<[d[0] doubleValue]||x>[d[1] doubleValue]||(step>0&&fabs(x/step-round(x/step))>1e-6))return [@"Range or increment: " stringByAppendingString:key];
       }
       if([key hasPrefix:@"sharp_"]&&!_gaussianBands)return @"Sharp requires Gaussian 3 bands";
       v[key]=z;
    }
    if([op isEqual:@"deconvolution"]){
       BOOL ai=[v[@"method"] isEqual:@"ai"];
       if(ai&&!_aiDeconv.enabled)return @"AI unavailable for current disk or size";
       if(!ai&&!_radius.enabled)return @"Wiener unavailable for current size";
       if(ai?(edit[@"radius_px"]||edit[@"mix"]):(edit[@"subject"]||edit[@"planet_amount"]||edit[@"lunar_amount"]))return @"Select the matching method in the patch";
    }
    if([op isEqual:@"denoise"]&&![v[@"mode"] isEqual:@"off"]&&!_denoiseButton.enabled)return @"Denoise unavailable";
    if([op isEqual:@"mask"]){
       double x=[v[@"x"] doubleValue],y=[v[@"y"] doubleValue],rx=[v[@"rx"] doubleValue],ry=[v[@"ry"] doubleValue];
       if(!_detailMask.active()&&(!edit[@"x"]||!edit[@"y"]||!edit[@"rx"]||!edit[@"ry"]))return @"New mask requires x, y, rx and ry";
       if(rx<1||ry<1||x-rx<0||y-ry<0||x+rx>_stackResult->w||y+ry>_stackResult->h)return @"Ellipse outside source bounds";
    }
 }
 if([before isEqual:v])return [self dReply:@"unchanged" image:nil];
 BOOL wasAfter=_after;
 if(![self dCommit:v from:before]){
    [self dCommit:before from:[self dValues]];
    if(!wasAfter){_after=NO;[self showStackResult];}
    return @"Render failed; check viewer";
 }
 _dPrev=restore?nil:before;_dRev=_mcpRender;
 return [self dReply:op image:nil];
}
-(void)dSocket:(int)client {
 uint32_t size=0;
 if(recv(client,&size,4,MSG_WAITALL)!=4||!ntohl(size)||ntohl(size)>8192){close(client);return;}
 NSMutableData *input=[NSMutableData dataWithLength:ntohl(size)];
 if(recv(client,input.mutableBytes,input.length,MSG_WAITALL)!=input.length){close(client);return;}
 NSDictionary *req=[NSJSONSerialization JSONObjectWithData:input options:0 error:nil];
 NSData *png=nil;NSString *reply=nil;
 try{reply=[self dRequest:req image:&png];}catch(...){reply=@"Details processing error";png=nil;}
 NSData *line=[[(reply?:@"Invalid request") stringByAppendingString:@"\n"] dataUsingEncoding:NSUTF8StringEncoding];
 dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
    timeval timeout{5,0};setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
    for(NSData *part in (png?@[line,png]:@[line])){
       size_t offset=0;while(offset<part.length){
         ssize_t n=write(client,(const char*)part.bytes+offset,part.length-offset);
         if(n<=0){close(client);return;}offset+=n;
       }
    }
    close(client);
 });
}
