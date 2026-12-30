// The same absolute clockwise angle and hundredth-degree rounding as Rotate.
-(NSString*)rotationRequest:(NSDictionary*)req {
    NSString *action=req[@"action"];
    if(![action isKindOfClass:NSString.class]||
       ![@[@"status",@"set",@"reset",@"previous"] containsObject:action])
        return @"Specify status, set, reset or previous";
    BOOL setting=[action isEqual:@"set"],previous=[action isEqual:@"previous"];
    if(!db11::number(req[@"revision"],0,9007199254740991.)||
       req.count!=(setting?5:4)|| (setting&&!db11::number(req[@"angle_degrees"],-180,180)))
        return @"Only set accepts angle_degrees. Supply a finite number from -180 to 180.";
    double old=_turnDegrees;
    if(![action isEqual:@"status"]){
        if(previous&&!_previousTurn)return @"No previous MCP rotation";
        double angle=previous?*_previousTurn:setting?[req[@"angle_degrees"] doubleValue]:0.;
        auto version=_mcpRender;
        [self setTurnAngle:angle];
        if(_mcpRender==version){
            [self setTurnAngle:old];return @"Rotation failed. Read details again.";
        }
        if(previous)_previousTurn.reset();
        else if(old!=_turnDegrees)_previousTurn=old;
    }
    const auto crop=planetary::stack::cropRegion(*_stackResult,_crop);
    const turn::Map canvas(crop.w(),crop.h(),_turnDegrees);
    BOOL paused=[self dbSuspended];
    NSMutableDictionary* reply=[@{@"action":action,@"image_id":_dID,@"revision":@(_mcpRender),
      @"receipt":NSUUID.UUID.UUIDString,@"angle_degrees":@(_turnDegrees),@"prior_degrees":@(old),
      @"can_restore":@(_previousTurn.has_value()),@"width":@(canvas.W),@"height":@(canvas.H),
      @"strokes":@(_dbPaths.count),@"suspended":@(paused)} mutableCopy];
    if(_previousTurn)reply[@"previous_degrees"]=@(*_previousTurn);
    if(_dbPaths.count)reply[@"stroke_angle_degrees"]=_dbGeo[4];
    if(paused){
        reply[@"warning"]=@"Dodge & Burn strokes retained but suspended. Restore their angle, crop and flips before export. Orient the image before Dodge & Burn.";
    }
    return safe09::json(reply);
}
