#pragma once
// The stroke and coverage stay alive from mouse-down to mouse-up.
struct Stroke {
    finish::ColorBrush mask;
    finish::ColorBrush::Gesture gesture;
    static finish::ColorBrush initial(int w,int h,const uint8_t* alpha){
        finish::ColorBrush b(w,h);
        std::copy_n(alpha,b.alpha.size(),b.alpha.begin());
        return b;
    }
    Stroke(int w,int h,const uint8_t* alpha):mask(initial(w,h,alpha)),gesture(mask){}
};
API const char* beginStroke(int w,int h,const uint8_t* alpha,Stroke** handle){
    return checked([&]{*handle=new Stroke(w,h,alpha);});
}
API void endStroke(Stroke* handle){delete handle;}
API const char* dab(Stroke* handle,double ax,double ay,double bx,double by,double size,
                    double softness,double opacity,int paint,uint8_t* alpha){
    return checked([&]{
        auto& mask=handle->mask;
        mask.stroke(handle->gesture,ax,ay,bx,by,size*.5,softness,opacity,paint!=0);
        std::copy(mask.alpha.begin(),mask.alpha.end(),alpha);
    });
}
static void selections(finish::Settings& s,int w,int h,const float* layers,int count,
                       const uint8_t* masks,int length,int active){
    if(!layers||count<1)return;
    s.selectedColor=active;
    size_t pos=0;
    for(int i=0;i<count;i++,layers+=18){
        finish::SelectiveColor c;
        c.manual=layers[0]!=0;c.enabled=layers[1]!=0;c.inverted=!c.manual&&layers[2]!=0;
        c.byLuma=layers[3]!=0;c.sampled=layers[4]!=0;
        for(int k=0;k<3;k++)c.sample[k]=uint16_t(layers[5+k]);
        c.range=layers[8];c.feather=layers[9];c.lo=layers[10];c.hi=layers[11];
        c.hue=layers[12];c.sat=layers[13];c.light=layers[14];c.temp=layers[15];c.tint=layers[16];
        if(layers[17]){
            if(!masks||pos+size_t(w)*h>size_t(length))throw std::runtime_error("Mask dimensions mismatch");
            c.brush=std::make_shared<finish::ColorBrush>(w,h);
            std::copy_n(masks+pos,size_t(w)*h,c.brush->alpha.begin());pos+=size_t(w)*h;
        }
        s.selections.push_back(std::move(c));
    }
}
