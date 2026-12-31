-(NSString*)folderFile09 {
 return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Preferences/it.elio.planetarystudio.Batch01.folders.plist"];
}
-(NSDictionary*)savedFolders09 {
 return [NSDictionary dictionaryWithContentsOfFile:[self folderFile09]]?:@{};
}
-(NSDictionary*)folderIdentity09:(NSFileHandle*)handle {
 if(!handle)return nil;
 struct stat st{},atPath{};
 NSString *name=safe09::path(handle.fileDescriptor);
 if(!name||fstat(handle.fileDescriptor,&st)||lstat(name.fileSystemRepresentation,&atPath)||
    st.st_dev!=atPath.st_dev||st.st_ino!=atPath.st_ino)return nil;
 NSString *uuid=nil;
 if(![[NSURL fileURLWithPath:name] getResourceValue:&uuid forKey:NSURLVolumeUUIDStringKey error:nil]||!uuid.length)return nil;
 return @{@"path":name,@"volume":uuid,@"inode":@(st.st_ino),@"birth":@(st.st_birthtimespec.tv_sec),@"ns":@(st.st_birthtimespec.tv_nsec)};
}
-(BOOL)forgetFolders09 {
 NSString *file=[self folderFile09];
 NSError *error=nil;
 if(![NSFileManager.defaultManager removeItemAtPath:file error:&error]&&error.code!=NSFileNoSuchFileError){
   _info.stringValue=@"Could not remove saved folder permission. Check Preferences.";return NO;
 }
 _remember09.state=NSControlStateValueOff;return YES;
}
-(void)rememberFolders09:(id)sender {
 if(_remember09.state==NSControlStateValueOn){[self forgetFolders09];return;}
 NSMutableDictionary *saved=[NSMutableDictionary dictionary];
 if(_input09)saved[@"input"]=[self folderIdentity09:_input09];
 if(_output09)saved[@"export"]=[self folderIdentity09:_output09];
 if((_input09&&!saved[@"input"])||(_output09&&!saved[@"export"])||![saved writeToFile:[self folderFile09] atomically:YES]){
   _info.stringValue=@"Cannot remember these folders. Check access and volume identity.";return;
 }
 _remember09.state=NSControlStateValueOn;
}
-(void)restoreFolders09 {
 NSDictionary *saved=[NSDictionary dictionaryWithContentsOfFile:[self folderFile09]];
 if(!saved)return;
 _remember09.state=NSControlStateValueOff;
 for(NSString *key in @[@"input",@"export"]){
   NSDictionary *entry=saved[key];if(![entry isKindOfClass:NSDictionary.class])continue;
   NSString *name=entry[@"path"];if(![name isKindOfClass:NSString.class]||!name.isAbsolutePath)continue;
   BOOL out=[key isEqual:@"export"];
   if([self grant09:[NSURL fileURLWithPath:name] output:out]){
     if([entry isEqual:[self folderIdentity09:out?_output09:_input09]])continue;
     if(out)_output09=nil;else _input09=nil;
   }
   (out?_outMenu09:_inMenu09).title=[NSString stringWithFormat:@"%@ · unavailable · %@…",out?@"Export":@"Input",name];
 }
 _remember09.state=NSControlStateValueOn;
}
-(void)clearFolders09:(id)sender {
 [self releaseFolders09];[self forgetFolders09];
}
-(BOOL)commitImport09:(NSURL*)url {
 NSArray *cap=objc_getAssociatedObject(url,&safe09::tag);
 BOOL remote=cap&&[_pending09[@"request"] isEqual:@(_openRequest)];
 if(remote&&(!_mcpTimer||cap[0]!=_input09||![_pending09[@"revision"] isEqual:@(_mcpRender)]||_dbPath||_editingMask||_image.cropMode||_win.attachedSheet)){
   _mcpLoading=NO;_mcpIO=@"Import failed · session changed";_info.stringValue=_mcpIO;return NO;
 }
 _next09=remote?_pending09[@"next"]:nil;_pending09=nil;_finished09=nil;
 if(remote){
   _after=true;_gaussianBands=true;_gaussianSharp={.1f,.1f,.1f};
   _maskFeather.integerValue=16;_maskAngle.integerValue=_limb.integerValue=0;
   _referenceLook.reset();_referenceIndex=0;[_referencePopup selectItemAtIndex:0];_referenceAmount.integerValue=100;
   _contrast.integerValue=_fine.integerValue=_medium.integerValue=_temp.integerValue=_tint.integerValue=_sat.integerValue=_vib.integerValue=0;
   _radius.integerValue=_fineNoise.integerValue=_mediumNoise.integerValue=_coarseNoise.integerValue=_finalAmount.integerValue=_finalMasking.integerValue=_ortonAmount.integerValue=0;
   _ortonRadius.integerValue=6;_claheAmount.doubleValue=0;_claheScale.doubleValue=12.5;_claheLimit.doubleValue=2;_claheBalance.doubleValue=0;
   _deconvMix.integerValue=100;_black.doubleValue=0;_mixer={};_curves=planetary::finish::ToneCurve::defaults();
   for(int k=0;k<3;k++){_bandRadius[k].integerValue=100;_bandCenter[k].integerValue=0;}
 }
 return YES;
}
-(void)releaseFolders09 {
 _next09=nil;
 _input09=nil;_output09=nil;
 _inMenu09.title=@"Allow Input Folder…";_outMenu09.title=@"Allow Export Folder…";
}
-(BOOL)grant09:(NSURL*)url output:(BOOL)out {
 using namespace safe09;
 NSURL *resolved=url.URLByResolvingSymlinksInPath;
 if(!resolved.isFileURL||[resolved.path isEqual:@"/"])return NO;
 FD d(open(resolved.fileSystemRepresentation,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
 NSString *name=path(d.n);if(!name)return NO;
 NSFileHandle *other=out?_input09:_output09;
 if(other){
  NSString *a=[name stringByAppendingString:@"/"],*b=[path(other.fileDescriptor) stringByAppendingString:@"/"];
  if(!b||[a hasPrefix:b]||[b hasPrefix:a])return NO;
 }
 NSFileHandle *h=[[NSFileHandle alloc]initWithFileDescriptor:d.take() closeOnDealloc:YES];
 if(_remember09.state==NSControlStateValueOn){
   NSDictionary *entry=[self folderIdentity09:h];if(!entry)return NO;
   NSMutableDictionary *saved=[[self savedFolders09] mutableCopy];
   saved[out?@"export":@"input"]=entry;
   if(![saved writeToFile:[self folderFile09] atomically:YES])return NO;
 }
 _next09=nil;
 if(out)_output09=h;else _input09=h;
 (out?_outMenu09:_inMenu09).title=[NSString stringWithFormat:@"%@ · %@…",out?@"Export":@"Input",name];
 return YES;
}
-(void)folder09:(NSMenuItem*)sender {
 BOOL out=sender==_outMenu09;
 NSOpenPanel *p=[NSOpenPanel openPanel];p.canChooseDirectories=YES;p.canChooseFiles=NO;p.allowsMultipleSelection=NO;p.canCreateDirectories=out;
 p.message=out?@"Allow MCP to create new images here and in subfolders. Choose a separate folder outside Input.":@"Allow MCP to list and read supported images and videos here and in subfolders. Choose a folder outside Export.";
 p.prompt=out?@"Allow Export":@"Allow Read";
 [p beginSheetModalForWindow:_win completionHandler:^(NSModalResponse r){
   if(r==NSModalResponseOK&&![self grant09:p.URL output:out])self->_info.stringValue=@"Choose accessible, separate Input and Export folders.";
 }];
}
-(NSString*)files09:(NSDictionary*)q {
 using namespace safe09;
 NSString *op=q[@"op"],*rel=q[@"path"];
 NSString *denied=@"Missing, unsafe or unauthorized path. Choose a separate folder locally in MCP Folders.";
 if(!_mcpTimer||_win.attachedSheet)return @"MCP OFF or local dialog active";
 if([op isEqual:@"folders"])return safe09::json(@{@"input":_input09?path(_input09.fileDescriptor)?:@"":@"",@"export":_output09?path(_output09.fileDescriptor)?:@"":@""});
 if([op isEqual:@"files"]){
   NSString *match=q[@"name"]?:@"",*ext=q[@"extension"]?:@"";
   if(![match isKindOfClass:NSString.class]||![ext isKindOfClass:NSString.class])return denied;
   FD dir(directory(_input09,rel?:@""));if(dir.n<0)return denied;
   DIR *dp=fdopendir(dir.n);if(!dp)return denied;dir.take();
   NSMutableArray *names=[NSMutableArray array],*folders=[NSMutableArray array];
   struct stat base{};fstat(dirfd(dp),&base);
   while(auto e=readdir(dp)){
     NSString *s=[NSString stringWithUTF8String:e->d_name];if(!valid(s))continue;
     struct stat st{};if(fstatat(dirfd(dp),e->d_name,&st,AT_SYMLINK_NOFOLLOW)||base.st_dev!=st.st_dev)continue;
     if(S_ISDIR(st.st_mode)){[folders addObject:s];continue;}
     if(!S_ISREG(st.st_mode)||st.st_nlink!=1||!supported(s))continue;
     if(match.length&&![s localizedCaseInsensitiveContainsString:match])continue;
     if(ext.length&&[ext caseInsensitiveCompare:s.pathExtension]!=NSOrderedSame)continue;
     [names addObject:s];
   }
   closedir(dp);
   [names sortUsingSelector:@selector(compare:)];[folders sortUsingSelector:@selector(compare:)];
   id offset=q[@"offset"]?:@0;if(![offset isKindOfClass:NSNumber.class]||[offset doubleValue]<0||[offset doubleValue]!=[offset integerValue])return denied;
   NSUInteger first=[offset unsignedIntegerValue];
   auto page=[&](NSArray*a){return first<a.count?[a subarrayWithRange:NSMakeRange(first,MIN(100,a.count-first))]:@[];};
   return safe09::json(@{@"files":page(names),@"folders":page(folders),@"next":first+100<MAX(names.count,folders.count)?@(first+100):NSNull.null});
 }
 if(_busy||_mcpLoading||_stackStop||_autoStop||_editingMask||_image.cropMode||_image.brushColor||_image.pickWhite||_image.pickColor||_selectiveMask||_turnField.currentEditor||_familyTransfer)return @"Finish import, calculation or local edit first";
 if([op isEqual:@"open_path"]){
   struct stat st{};FD file(source(_input09,rel,st));if(file.n<0)return denied;
   id mode=q[@"replace"];
   BOOL finished=[mode isEqual:@"after_finished"],discard=[mode isEqual:@"discard_current"];
   if(finished||discard){
     if(!_stackResult||_dOwner.lock()!=_stackResult||![_dID isEqual:q[@"image_id"]]||
        ![q[@"revision"] isKindOfClass:NSNumber.class]||CFGetTypeID((__bridge CFTypeRef)q[@"revision"])==CFBooleanGetTypeID()||
        ![@(_mcpRender) isEqual:q[@"revision"]])return @"Stale image or revision. Read details again.";
     if(finished&&(![_finished09[@"image_id"] isEqual:_dID]||![_finished09[@"revision"] isEqual:@(_mcpRender)]||
        ![_finished09[@"receipt"] isEqual:q[@"receipt"]]))return @"Verified finished export required for this image and revision.";
   }else{
     if(_projectURL||_projectSource||(_stackResult&&[self mcpEdited]))return @"Preserve current project or edits. Use after_finished or explicitly authorize discard_current.";
     if((_reader||_stackResult)&&![mode isEqual:@"replace_unedited"])return @"Session occupied. Confirm replace_unedited or use local Import.";
   }
   NSArray *remaining=q[@"next_paths"];
   if(remaining){
     if(![remaining isKindOfClass:NSArray.class])return denied;
     for(NSString *p in remaining){struct stat info{};FD check(source(_input09,p,info));if(check.n<0)return denied;}
   }
   if(_next09.count&&!discard){
     if(!finished||remaining||![rel isEqual:_next09.firstObject])return @"Use the next approved path and finished receipt.";
     remaining=[_next09 subarrayWithRange:NSMakeRange(1,_next09.count-1)];
   }
   NSString *actual=path(file.n);if(!actual||![actual.pathExtension.lowercaseString isEqual:rel.pathExtension.lowercaseString])return denied;
   NSURL *url=[NSURL fileURLWithPath:actual];
   objc_setAssociatedObject(url,&safe09::tag,@[_input09,rel,identity(st)],OBJC_ASSOCIATION_RETAIN_NONATOMIC);
   _pending09=@{@"request":@(_openRequest+1),@"revision":@(_mcpRender),@"next":remaining?:@[]};
   if(![self importMediaURL:url])return @"Import failed";
   return safe09::json(@{@"accepted":rel,@"request":@(_openRequest),@"progress":[self mcpState],@"next":@"Poll status. Match OPENED request number. READY, NO_RANK or IMAGE ends import. Import failed preserves the prior session."});
 }
 return @"Unknown request";
}
-(NSString*)export09:(NSDictionary*)q {
 using namespace safe09;
 NSString *rel=q[@"path"];if(!_output09||![rel isKindOfClass:NSString.class]||rel.length>2048)return @"Choose Export locally in MCP Folders and use a relative path";
 for(NSString *s in [rel componentsSeparatedByString:@"/"])if(!valid(s))return @"Invalid export path";
 BOOL raw=[q[@"kind"] isEqual:@"raw_stack"];
 if(!raw&&![q[@"kind"] isEqual:@"finished"])return @"Specify finished or raw_stack";
 if(raw&&_stillMode)return @"Raw stack requires a video stack";
 if(!raw&&!_after&&_beforeAfter.enabled)return @"Show After first";
 NSNumber *fmt=@{@"png":@2,@"jpg":@3,@"jpeg":@3,@"tif":@0,@"tiff":@0}[rel.pathExtension.lowercaseString];if(!fmt)return @"Use PNG, TIFF or JPEG";
 FD dir(directory(_output09,rel.stringByDeletingLastPathComponent));if(dir.n<0)return @"Export folder missing or unauthorized";
 NSData *data=raw?[self exportData:*_stackResult format:fmt.integerValue]:[self finishedExport:*_stackResult reference:_stackReference settings:[self finishSettings] format:fmt.integerValue crop:_crop flipH:_flipH.state flipV:_flipV.state];
 if(!data.length)return @"Encoding failed";
 auto src=CGImageSourceCreateWithData((__bridge CFDataRef)data,nullptr);if(!src)return @"Invalid encoded image";
 NSDictionary *meta=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(src,0,nullptr));CFRelease(src);
 NSNumber *w=meta[(id)kCGImagePropertyPixelWidth],*h=meta[(id)kCGImagePropertyPixelHeight];if(!w.intValue||!h.intValue)return @"Invalid image size";
 NSString *tmp=[@".mcp09-" stringByAppendingString:NSUUID.UUID.UUIDString];
 FD out(openat(dir.n,tmp.fileSystemRepresentation,O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));if(out.n<0)return @"Cannot create output in approved folder";
 size_t i=0;while(i<data.length){ssize_t n=write(out.n,(const char*)data.bytes+i,data.length-i);if(n<=0)break;i+=n;}
 struct stat st{};bool ok=i==data.length&&!fsync(out.n)&&!fstat(out.n,&st)&&st.st_size==data.length;
 char buf[32768];for(size_t off=0;ok&&off<i;off+=sizeof buf){size_t len=std::min(sizeof buf,i-off);ok=pread(out.n,buf,len,off)==len&&!memcmp(buf,(const char*)data.bytes+off,len);}
 int e=ok?renameatx_np(dir.n,tmp.fileSystemRepresentation,dir.n,rel.lastPathComponent.fileSystemRepresentation,RENAME_EXCL):-1;
 if(e){int code=errno;unlinkat(dir.n,tmp.fileSystemRepresentation,0);return ok&&code==EEXIST?@"Destination exists. Choose a new name.":@"Write or verification failed. No replacement allowed.";}
 NSString *receipt=NSUUID.UUID.UUIDString;
 if(!raw)_finished09=@{@"image_id":_dID,@"revision":@(_mcpRender),@"receipt":receipt};
 return safe09::json(@{@"saved":rel,@"kind":q[@"kind"],@"width":w,@"height":h,@"bytes":@(i),@"image_id":_dID,@"revision":@(_mcpRender),@"receipt":receipt});
}
