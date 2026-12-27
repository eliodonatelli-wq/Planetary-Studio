// Foundation-only helpers; projects/Undo still use their full snapshot state.
static NSDictionary *withoutOrtonPresetSliders(NSDictionary *source){
    auto sliders=[(source?:@{}) mutableCopy];
    [sliders removeObjectForKey:@"ortonAmount"];
    [sliders removeObjectForKey:@"ortonRadius"];
    return sliders;
}
static NSDictionary *withCurrentOrton(NSDictionary *state,double intensity,double radius){
    auto preserved=[state mutableCopy];
    auto sliders=[withoutOrtonPresetSliders(state[@"sliders"]) mutableCopy];
    sliders[@"ortonAmount"]=@(intensity);sliders[@"ortonRadius"]=@(radius);
    preserved[@"sliders"]=sliders;
    return preserved;
}
