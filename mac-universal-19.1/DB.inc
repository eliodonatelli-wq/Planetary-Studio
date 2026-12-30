-(NSArray*)dbGeometry {
    auto g=planetary::stack::cropRegion(*_stackResult,_crop);
    return @[@(g.x0),@(g.y0),@(g.x1),@(g.y1),@(_turnDegrees),@(_flipH.state),@(_flipV.state)];
}
-(void)dbClear {
    _dbPaths=[NSMutableArray array];_dbConfig=db11::defaults();_dbGeo=nil;_dbPath=nil;
    _dbOwner=_stackResult;_dbEngine.reset();_dbLive=nil;_dbPainted=0;_dbCount=0;_dbView=1;
}
-(BOOL)dbSuspended {
    return _dbPaths.count&&(_dbOwner.lock()!=_stackResult||![_dbGeo isEqual:[self dbGeometry]]);
}
-(void)dbApply:(db11::Image&)a view:(int)view {
    if(view==0||[self dbSuspended])return;
    if(view==1&&(!_dbPaths.count&&!_dbPath||![_dbConfig[@"mix"] doubleValue]))return;
    if(!_dbEngine)_dbEngine=std::make_unique<db11::Photo>();
    auto& p=*_dbEngine;
    if(p.w!=a.w||p.h!=a.h||p.base!=a.pixels||_dbCount>_dbPaths.count){
        p.init(a);_dbCount=0;_dbLive=nil;_dbPainted=0;
    }
    if(_dbLive!=_dbPath){
        if(_dbLive)std::fill(p.current.begin(),p.current.end(),0);
        _dbLive=_dbPath;_dbPainted=0;
    }
    while(_dbCount<_dbPaths.count){
        NSDictionary* record=_dbPaths[_dbCount];
        db11::paint(p,record[@"controls"],record[@"points"]);
        p.commit(db11::side(record[@"controls"]));++_dbCount;
    }
    int active=-1;
    if(view==2)p.select(db11::config(_dbConfig),db11::side(_dbConfig));
    else if(_dbPath){
        // Grow the coverage union only along the newest part of the drag.
        if(_dbPainted<_dbPath.count){
            NSUInteger first=_dbPainted?_dbPainted-1:0;
            db11::paint(p,_dbConfig,[_dbPath subarrayWithRange:NSMakeRange(first,_dbPath.count-first)]);
            _dbPainted=_dbPath.count;
        }
        active=db11::side(_dbConfig);
    }
    p.finish(a,[_dbConfig[@"mix"] doubleValue]/100,[_dbConfig[@"chroma"] doubleValue]/100,active,view==2);

}
-(void)dbSync {
    if(!_dbPanel)return;
    _dbTool.selectedSegment=db11::side(_dbConfig);
    _dbMode.selectedSegment=[@[@"free",@"mask",@"balanced"] indexOfObject:_dbConfig[@"mode"]];
    _dbCompare.selectedSegment=_dbView;
    BOOL erase=_dbTool.selectedSegment==2,masked=!erase&&_dbMode.selectedSegment!=0;
    _dbMode.enabled=!erase;
    for(int i=0;i<9;i++){
        double v=[_dbConfig[db11::fields()[i]] doubleValue];
        _dbSliders[i].doubleValue=v;
        _dbSliders[i].enabled=i==1?!erase:i==2?erase:i==3?!masked:i>=4&&i<=6?masked:YES;
        _dbValues[i].stringValue=[NSString stringWithFormat:i==0||i==6?@"%.0f px":@"%.1f%%",v];
    }
    _image.dbDiameter=2*[_dbConfig[@"radius_px"] doubleValue];
    _dbInfo.stringValue=[self dbSuspended]?@"Paused · restore crop, rotation and flips or reset":
      [NSString stringWithFormat:@"%lu strokes   ·   %@",(unsigned long)_dbPaths.count,
       _dbView==2?@"White = selected · paint in After":_dbView==0?@"Before · paint in After":@"Paint on the main image"];
}
-(void)dbRefresh {
    _after=YES;_lastOnly=YES;[self showStackResult];_lastOnly=NO;[self dbSync];
}
-(void)dbAppend:(NSArray*)points {
    if(!_dbPaths.count){_dbGeo=[self dbGeometry];_dbOwner=_stackResult;}
    [_dbPaths addObject:@{@"controls":_dbConfig,@"points":[points copy]}];
}
-(void)dbEvent:(NSPoint)pt phase:(int)phase {
    if(!_stackResult||!_showingStack||!_after||_busy||_stackStop||_autoStop||_editingMask||_selectiveMask||_familyTransfer||_image.cropMode||_image.brushColor||_image.pickWhite||_image.pickColor||_dbView!=1||[self dbSuspended]){
        _dbPath=nil;return;
    }
    if(!phase){
        if(_dbPaths.count>=10000){_dbInfo.stringValue=@"Stroke limit reached · save your project";return;}
        _dbPath=[NSMutableArray array];
    }
    if(!_dbPath)return;
    if(phase==2){[self dbAppend:_dbPath];_dbPath=nil;}
    else if(_dbPath.count<4096)[_dbPath addObject:@[@(pt.x),@(pt.y)]];
    else {_dbInfo.stringValue=@"Path limit reached · start a new stroke";return;}
    [self dbRefresh];
}
-(void)dbControl:(id)sender {
    if(_dbPath||!_stackResult||_image.cropMode||_busy||_stackStop||_autoStop||_win.attachedSheet)return;
    auto c=[_dbConfig mutableCopy];
    if(sender==_dbTool)c[@"tool"]=@[@"dodge",@"burn",@"erase"][_dbTool.selectedSegment];
    else if(sender==_dbMode)c[@"mode"]=@[@"free",@"mask",@"balanced"][_dbMode.selectedSegment];
    else if(sender==_dbCompare)_dbView=(int)_dbCompare.selectedSegment;
    else if([sender isKindOfClass:NSSlider.class]){
        int i=(int)[sender tag];double v=[sender doubleValue];
        c[db11::fields()[i]]=@(i==0||i==6?round(v):round(v*10)/10);
        if([c[@"min_luma"] doubleValue]>[c[@"max_luma"] doubleValue]){
            if(i==4)c[@"max_luma"]=c[@"min_luma"];else c[@"min_luma"]=c[@"max_luma"];
        }
    }else if([sender tag]==1&&_dbPaths.count){[_dbPaths removeLastObject];_dbCount=NSUIntegerMax;_dbView=1;}
    else if([sender tag]==2){[self dbClear];c=[_dbConfig mutableCopy];}
    else if([sender tag]==3)c[@"mix"]=@60;
    _dbConfig=[c copy];[self dbRefresh];
}
-(void)dbClose:(NSNotification*)n {
    _dbPath=nil;_image.dbPoint=nil;_dbView=1;
    [_win invalidateCursorRectsForView:_image];if(_stackResult&&_showingStack)[self showStackResult];
}
-(void)openDB:(id)sender {
    if(!_stackResult||!_showingStack||_image.cropMode||_busy||_editingMask||_autoStop||_stackStop||_win.attachedSheet)return;
    [self cancelColorPreview];[self stopWhite];
    if(!_dbConfig)[self dbClear];
    if(!_dbPanel){
        _dbPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,352,524)
          styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow backing:NSBackingStoreBuffered defer:NO];
        _dbPanel.title=@"Final Touch · Dodge & Burn";_dbPanel.releasedWhenClosed=NO;_dbPanel.floatingPanel=YES;
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(dbClose:) name:NSWindowWillCloseNotification object:_dbPanel];
        NSView *body=_dbPanel.contentView;
        auto segments=[&](NSArray* titles,int y){
            auto s=[NSSegmentedControl segmentedControlWithLabels:titles trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(dbControl:)];
            s.frame=NSMakeRect(12,y,328,28);[body addSubview:s];return s;
        };
        _dbTool=segments(@[@"Dodge +",@"Burn −",@"Eraser"],484);
        _dbMode=segments(@[@"Free",@"Luma mask",@"Balanced"],448);
        auto label=[&](NSString* title,int x,int y,int w){
            auto t=[NSTextField labelWithString:title];t.frame=NSMakeRect(x,y,w,19);t.font=[NSFont systemFontOfSize:12];[body addSubview:t];return t;
        };
        NSArray* names=@[@"Radius",@"Opacity",@"Erase strength",@"Softness",@"Min luminance",@"Max luminance",@"Mask blur",@"Burn chroma",@"Mix"];
        for(int i=0;i<9;i++){
            int y=410-i*37;label(names[i],14,y,106);
            auto key=db11::fields()[i];
            auto s=makeResettableSlider([db11::defaults()[key] doubleValue],db11::low[i],db11::high[i],self,@selector(dbControl:));
            s.frame=NSMakeRect(121,y,153,21);s.tag=i;s.continuous=YES;s.accessibilityLabel=names[i];[body addSubview:s];_dbSliders[i]=s;
            _dbValues[i]=label(@"",276,y,62);_dbValues[i].alignment=NSTextAlignmentRight;
        }
        _dbCompare=segments(@[@"Before",@"After",@"Mask"],74);
        for(int i=0;i<3;i++){
            auto b=[NSButton buttonWithTitle:@[@"Undo stroke",@"Clear all",@"Reset Mix"][i] target:self action:@selector(dbControl:)];
            b.frame=NSMakeRect(9+111*i,39,112,29);b.tag=i+1;[body addSubview:b];
        }
        _dbInfo=label(@"",12,12,330);styleSlatePanel(_dbPanel);
        auto r=(_win.screen?:NSScreen.mainScreen).visibleFrame;
        [_dbPanel setFrameTopLeftPoint:NSMakePoint(NSMaxX(r)-365,NSMaxY(r)-50)];
    }
    __weak Browser* owner=self;
    _image.dbPoint=^(NSPoint p,int phase){[owner dbEvent:p phase:phase];};
    [_win invalidateCursorRectsForView:_image];[self dbRefresh];[_dbPanel makeKeyAndOrderFront:nil];
}
