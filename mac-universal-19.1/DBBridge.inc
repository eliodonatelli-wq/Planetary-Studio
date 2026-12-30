-(NSString*)dbRequest:(NSDictionary*)req image:(NSData* __autoreleasing*)png {
    if(!_dbConfig)[self dbClear];
    NSString *op=req[@"op"];
    BOOL status=[op isEqual:@"db_status"],preview=[op isEqual:@"db_preview"];
    if(!status){
        if(!db11::number(req[@"revision"],0,9007199254740991.))return @"Invalid revision";
        if(!_after)return @"Show After locally before editing";
        if([self dbSuspended]&&![op isEqual:@"db_reset"])return @"Strokes suspended. Restore geometry or reset.";
        if(preview){
            if(![req[@"share"] isEqual:@"send_png_to_client"])return @"Explicit sharing required";
            if(!req[@"view"]||![@[@"before",@"result",@"mask"] containsObject:req[@"view"]])return @"Unknown view";
            db11::Image out{};
            if(![_image dCopyPixels:out])return @"RGB16 preview limited to 4 MP";
            if(_dbView==2||(_dbView==1&&_dbPaths.count&&[_dbConfig[@"mix"] doubleValue])){
                if(!_dbEngine||_dbEngine->w!=out.w||_dbEngine->h!=out.h)return @"Refresh preview first";
                out.pixels=_dbEngine->base;
            }
            [self dbApply:out view:[req[@"view"] isEqual:@"mask"]?2:[req[@"view"] isEqual:@"result"]?1:0];
            *png=[self exportData:out format:2];if(!*png)return @"Preview failed";
        }else{
            NSDictionary *old=_dbConfig;NSArray *paths=[_dbPaths copy],*geo=_dbGeo;
            auto rev=_mcpRender;int oldView=_dbView;
            if([op isEqual:@"db_set"]){
                NSMutableDictionary* c=[_dbConfig mutableCopy];
                for(NSString* key in req){
                    if([@[@"op",@"revision",@"image_id"] containsObject:key])continue;
                    if(!c[key])return @"Unknown control";
                    c[key]=req[key];
                }
                if(!db11::valid(c))return @"Invalid control or inverted range";
                _dbConfig=[c copy];
            }else if([op isEqual:@"db_stroke"]||[op isEqual:@"db_erase"]){
                if(!db11::points(req[@"points"])||[req[@"points"] count]>128||_dbPaths.count>=10000)return @"Invalid path or stroke limit";
                if([op isEqual:@"db_erase"]){auto c=[_dbConfig mutableCopy];c[@"tool"]=@"erase";_dbConfig=[c copy];}
                [self dbAppend:req[@"points"]];
            }else if([op isEqual:@"db_undo"]){
                if(!_dbPaths.count)return @"No stroke to undo";
                [_dbPaths removeLastObject];_dbCount=NSUIntegerMax;
            }else if([op isEqual:@"db_reset"]){
                if([req[@"scope"] isEqual:@"mix"]){auto c=[_dbConfig mutableCopy];c[@"mix"]=@60;_dbConfig=[c copy];}
                else if([req[@"scope"] isEqual:@"all"])[self dbClear];
                else return @"Specify mix or all";
            }else return @"Unknown operation";
            _dbView=1;[self dbRefresh];
            if(rev==_mcpRender){
                _dbConfig=old;_dbPaths=[paths mutableCopy];_dbGeo=geo;_dbView=oldView;
                _dbEngine.reset();_dbCount=0;[self dbRefresh];return @"Preview failed. Edit reverted.";
            }
        }
    }
    NSMutableDictionary* state=[@{@"image_id":_dID,@"revision":@(_mcpRender),@"controls":_dbConfig,@"strokes":@(_dbPaths.count),
        @"suspended":@([self dbSuspended]),@"action":op,@"receipt":NSUUID.UUID.UUIDString,
        @"viewer":!_after?@"raw":@[@"before",@"result",@"mask"][_dbView]} mutableCopy];
    auto region=planetary::stack::cropRegion(*_stackResult,_crop);
    auto map=turn::Map(region.w(),region.h(),_turnDegrees);
    state[@"width"]=@(map.W);state[@"height"]=@(map.H);
    if(preview){
        unsigned char digest[32];CC_SHA256((*png).bytes,(CC_LONG)(*png).length,digest);
        NSMutableString *hex=[NSMutableString string];for(auto b:digest)[hex appendFormat:@"%02x",b];
        state[@"sha256"]=hex;state[@"png_bytes"]=@((*png).length);state[@"view"]=req[@"view"];
    }
    return safe09::json(state);
}
