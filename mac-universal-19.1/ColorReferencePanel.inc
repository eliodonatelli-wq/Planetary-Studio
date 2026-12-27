-(std::shared_ptr<const planetary::colorref::Look>)readColorReference:(NSURL*)url {
    using namespace planetary::colorref;
    if([url.pathExtension.lowercaseString isEqualToString:@"cube"])return loadCube(url.fileSystemRepresentation);
    auto src=CGImageSourceCreateWithURL((__bridge CFURLRef)url,nullptr);
    if(!src)throw std::runtime_error("Cannot open reference image.");
    NSDictionary *options=@{(__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@512,(__bridge NSString*)kCGImageSourceCreateThumbnailWithTransform:@YES};
    auto im=CGImageSourceCreateThumbnailAtIndex(src,0,(__bridge CFDictionaryRef)options);CFRelease(src);
    if(!im)throw std::runtime_error("Cannot decode reference image.");
    auto w=CGImageGetWidth(im),h=CGImageGetHeight(im);
    std::vector<uint8_t> rgb(w*h*4);
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(rgb.data(),w,h,8,w*4,cs,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    if(!ctx){CGImageRelease(im);throw std::runtime_error("Cannot sample reference colors.");}
    CGContextDrawImage(ctx,CGRectMake(0,0,w,h),im);CGContextRelease(ctx);CGImageRelease(im);
    // Sample the illuminated subject, ignoring black sky and transparent pixels.
    std::vector<RGB> p;float peak=0;
    for(size_t k=0;k<rgb.size();k+=4)if(rgb[k+3]>245)peak=std::max(peak,luma({rgb[k]/255.f,rgb[k+1]/255.f,rgb[k+2]/255.f}));
    for(size_t y=0;y<h;y++)for(size_t x=0;x<w;x++){
        size_t k=(y*w+x)*4;if(rgb[k+3]<245)continue;
        RGB v{rgb[k]/255.f,rgb[k+1]/255.f,rgb[k+2]/255.f};
        if(luma(v)>std::max(.055f,peak*.16f))p.push_back(v);
    }
    return reference(std::move(p));
}
-(void)selectReferenceAt:(NSInteger)index {
    using namespace planetary::colorref;
    if(index==0)_referenceLook.reset();
    else if(index==4)_referenceLook=_customLook;
    else {
        NSString *name=@[@"Jupiter",@"Saturn",@"Mars"][index-1];
        NSString *ext=index==1?@"cube":@"txt";
        auto url=[NSBundle.mainBundle URLForResource:name withExtension:ext subdirectory:@"palettes"];
        if(!url)throw std::runtime_error("Missing built-in reference.");
        if(index==1)_referenceLook=loadCube(url.fileSystemRepresentation);
        else {
            auto look=std::make_shared<Look>();std::ifstream f(url.fileSystemRepresentation);f.imbue(std::locale::classic());
            for(auto& c:look->palette)for(auto& x:c)if(!(f>>x)||!std::isfinite(x))throw std::runtime_error("Invalid built-in reference.");
            _referenceLook=look;
        }
    }
    _referenceIndex=index;[_referencePopup selectItemAtIndex:index];
    [self contrastMove:nil];
}
-(void)reportReferenceError:(const char*)reason {
    NSAlert *alert=[NSAlert new];alert.messageText=@"Could not load color reference";alert.informativeText=[NSString stringWithUTF8String:reason]?:@"Invalid file.";
    [alert beginSheetModalForWindow:_win completionHandler:nil];
}
-(IBAction)changeReference:(id)sender {
    const auto index=_referencePopup.indexOfSelectedItem;
    if(index==5){
        [_referencePopup selectItemAtIndex:_referenceIndex];
        auto panel=[NSOpenPanel openPanel];panel.allowedFileTypes=@[@"cube",@"jpg",@"jpeg",@"png",@"tif",@"tiff",@"heic",@"webp"];
        panel.message=@"Choose a 3D .cube LUT or a planet photo on a dark background.";
        [panel beginSheetModalForWindow:_win completionHandler:^(NSModalResponse result){
            if(result!=NSModalResponseOK)return;
            try {
                auto look=[self readColorReference:panel.URL];
                self->_customLook=std::move(look);
                [self->_referencePopup itemAtIndex:4].title=[NSString stringWithFormat:@"Custom: %@",panel.URL.lastPathComponent];
                [self->_referencePopup itemAtIndex:4].enabled=YES;
                [self selectReferenceAt:4];
            }catch(const std::exception& e){[self reportReferenceError:e.what()];}
        }];
    }else if(index>=0){
        try{[self selectReferenceAt:index];}
        catch(const std::exception& e){[_referencePopup selectItemAtIndex:_referenceIndex];[self reportReferenceError:e.what()];}
    }
}
