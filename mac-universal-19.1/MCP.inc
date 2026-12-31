-(NSString*)mcpRequest:(char)op value:(uint32_t)n {
    if(!_mcpTimer)return @"OFF";

    if(_dbPath)return @"Finish local stroke first";
    if(op=='P')return [@"PONG " stringByAppendingString:NSUUID.UUID.UUIDString];
    if(_projectURL&&_projectSource&&[_url.pathExtension.lowercaseString isEqual:@"psproj"])return @"Import an image or video first";
    if(op=='J'||op=='j'){
      if(!_damage||_busy||!_reader)return @"Wait for a completed video ranking";
      if(op=='J')return [NSString stringWithFormat:@"OK pre-ranking skipped %u · decode %u · stripes %u",_damage->decode+_damage->stripes,_damage->decode,_damage->stripes];
      if(!n||n>_damage->flags.size())return @"Invalid frame";
      return [NSString stringWithFormat:@"OK frame %u · %@",n,@[@"passed precheck (not necessarily ranked)",@"decode failure",@"abrupt stripe"][_damage->flags[n-1]]];
    }
    if(op=='T')return [self mcpState];
    if(_win.attachedSheet||_mcpLoading)return @"Wait for local dialog or import";
    if(_image.cropMode||_image.brushColor||_image.pickWhite||_image.pickColor||_selectiveMask||_turnField.currentEditor||_editingMask)return @"Finish local edits first";
    if(op&&strchr("IVcFNLQHbtWmaspqSKAC",op))return [self mcpSER:op value:n];
    unsigned code=(unsigned char)op;
    bool sharp=op=='G'||op=='B'||(code>=128&&code<=228);
    if(sharp||op=='R'||op=='Z'||op=='U'){
        if(!_stackResult||_stackStop||_autoStop||!_showingStack||_busy||_image.cropMode||_image.brushColor||_image.pickWhite||_image.pickColor||_selectiveMask||_turnField.currentEditor)
            return @"Show a loaded image or stack and finish any active edits first";
        if(sharp){
            if(!_finalSharpPanel){BOOL old=_settingPreset;_settingPreset=YES;[self openFinalSharpen:nil];_settingPreset=old;}
            if(!_finalAmount)return @"Sharpening unavailable";
            double before=_finalAmount.doubleValue;
            if(op!='G'){
                if(op=='B'&&!_previousSharp)return @"No previous MCP sharpening";
                double target=op=='B'?*_previousSharp:double(code-128);
                if(target<_finalAmount.minValue||target>_finalAmount.maxValue)return @"Invalid amount";
                auto version=_mcpRender;
                _finalAmount.doubleValue=target;
                [_finalAmount sendAction:_finalAmount.action to:_finalAmount.target];
                if(_mcpRender==version||_finalAmount.doubleValue!=target){
                    _finalAmount.doubleValue=before;[self finalSharpenChanged:nil];return @"Preview failed";
                }
                if(op=='B')_previousSharp.reset();
                else if(target!=before)_previousSharp=before;
            }
            NSString *reply=[NSString stringWithFormat:@"SHARP %ld%% · %@ · %@",(long)_finalAmount.integerValue,_after?@"After":@"Before",[NSUUID.UUID.UUIDString substringToIndex:8]];
            _stackInfo.stringValue=reply;return reply;
        }
        if(op=='U'&&!_previousTurn)return @"No previous MCP rotation";
        double old=_turnDegrees, target=op=='R'?90.:op=='Z'?0.:*_previousTurn;
        auto version=_mcpRender;
        [self setTurnAngle:target];
        if(_turnDegrees!=target||_mcpRender==version){
            [self setTurnAngle:old];return @"Rotation failed";
        }
        if(op=='U')_previousTurn.reset();
        else if(old!=target)_previousTurn=old;
        NSString *reply=[NSString stringWithFormat:@"ROTATE %.2f° → %.2f° · %@",old,target,[NSUUID.UUID.UUIDString substringToIndex:8]];
        if([self dbSuspended])reply=[reply stringByAppendingString:@" · Dodge & Burn suspended. Restore geometry. Orient before painting."];
        _stackInfo.stringValue=reply;return reply;
    }
    if(op!='M')return @"INVALID";
    if(_stackResult||_reader||_busy||_openRequest)return @"BUSY: use an empty Planetary Studio 19.6.1 session";
    return @"Test input unavailable. Use picker or open_path.";
}
-(void)mcpPoll:(NSTimer*)timer {
    if(timer!=_mcpTimer)return;
    int client=accept(_mcpSocket,nullptr,nullptr);if(client<0)return;
    uid_t uid;gid_t gid;
    if(getpeereid(client,&uid,&gid)||uid!=getuid()){close(client);return;}
    fcntl(client,F_SETFL,0);
    timeval tv{0,100000};int yes=1;
    setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));setsockopt(client,SOL_SOCKET,SO_NOSIGPIPE,&yes,sizeof(yes));
    char op=0;
    if(read(client,&op,1)==1){
        if(op=='D'){[self dSocket:client];return;}
        uint32_t n=0;
        if((op&&strchr("jFQbtWmaspqSKC",op))&&recv(client,&n,4,MSG_WAITALL)!=4){close(client);return;}
        NSString *message=[self mcpRequest:op value:ntohl(n)];
        NSLog(@"MCP11 %u %@",(unsigned char)op,message);
        const char *s=message.UTF8String;write(client,s,strlen(s));
    }
    close(client);
}
-(void)mcpOff {
    [self releaseFolders09];
    _finished09=nil;
    _dOwner.reset();_cUndo=nil;_cNote=nil;_dPrev=nil;_dID=nil;
    if(_mcpTimer){[_mcpTimer invalidate];_mcpTimer=nil;close(_mcpSocket);unlink(_mcpPath.fileSystemRepresentation);}
    _mcpButton.label=@"🔴 MCP OFF";
}
-(void)applicationWillTerminate:(NSNotification*)n {[self mcpOff];}
-(IBAction)mcpToggle:(id)sender {
    if(_mcpTimer){[self mcpOff];return;}
    NSString *dir=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Caches/PlanetaryMCP1961"];
    _mcpButton.label=@"🔴 MCP OFF ⚠";
    mkdir(dir.fileSystemRepresentation,0700);
    struct stat st{};
    if(lstat(dir.fileSystemRepresentation,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&077))return;
    _mcpPath=[dir stringByAppendingPathComponent:@"control.sock"];
    sockaddr_un addr{};addr.sun_family=AF_UNIX;addr.sun_len=sizeof(addr);
    if(strlcpy(addr.sun_path,_mcpPath.fileSystemRepresentation,sizeof(addr.sun_path))>=sizeof(addr.sun_path))return;
    int fd=socket(AF_UNIX,SOCK_STREAM,0);if(fd<0)return;
    if(!lstat(addr.sun_path,&st)&&S_ISSOCK(st.st_mode)&&st.st_uid==getuid()){
        int probe=socket(AF_UNIX,SOCK_STREAM,0);
        if(probe>=0){if(connect(probe,(sockaddr*)&addr,sizeof(addr))<0&&errno==ECONNREFUSED)unlink(addr.sun_path);close(probe);}
    }
    if(bind(fd,(sockaddr*)&addr,sizeof(addr))||listen(fd,4)||fcntl(fd,F_SETFL,O_NONBLOCK)){close(fd);return;}
    if(!_input09&&!_output09)[self restoreFolders09];
    _mcpSocket=fd;
    _mcpTimer=[NSTimer scheduledTimerWithTimeInterval:.12 target:self selector:@selector(mcpPoll:) userInfo:nil repeats:YES];
    _mcpButton.label=@"🟢 MCP ON";
}
