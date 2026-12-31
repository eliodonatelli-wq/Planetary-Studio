#pragma once
#include "Wavelet.hpp"
#include "GaussianBands.hpp"
#include "Wiener.hpp"
#include "Color.hpp"
#include "ColorMixer.hpp"
#include "ToneCurve.hpp"
#include "FinalSharpen.hpp"
#include "Orton.hpp"
#include "Clahe.hpp"
#include "SelectiveColor.hpp"
#include "Deblur.hpp"
#include "ColorReference.hpp"
#include "Crop.hpp"
namespace planetary::finish {
struct DetailMask {
    bool operator==(const DetailMask&)const=default;
    // Centre and semi-axes in source stack pixels; rotation is in image coordinates.
    double x=0,y=0,rx=0,ry=0,angle=0;
    bool active()const{return rx>0&&ry>0;}
};
struct Settings {
    bool operator==(const Settings&)const=default;
    int radiusTenths=0;
    float contrast=0,fine=0,medium=0,temperature=0,tint=0,saturation=0,vibrance=0;
    float limbProtection=0.f,fineNoise=0.f;
    DetailMask mask{}; float feather=.16f; float blackPoint=0.f; int deconvolutionMixPercent=100;
    ColorMixer mixer{};
    std::array<ToneCurve,6> curves=ToneCurve::defaults();
    float finishAmount=0.f,finishMasking=0.f;
    std::array<float,3> bandRadius{1.f,1.f,1.f},bandCenter{};
    float mediumNoise=0.f,coarseNoise=0.f;
    std::vector<SelectiveColor> selections{};
    size_t selectedColor=0;
    int syntheticModel=0;
    DenoiseMode denoiseMode=DenoiseMode::Off;
    int denoiseAmount=0;
    int aiDeconvolution=0; bool lunarDeblur=false;
    std::shared_ptr<const colorref::Look> colorReference;
    int colorReferencePercent=0;
    bool gaussianBands=false;
    std::array<float,3> gaussianSharp{.1f,.1f,.1f};
    float ortonAmount=0.f,ortonRadius=6.f;
    float claheAmount=0.f,claheScale=12.5f,claheLimit=2.f;
    float claheBalance=.5f; // 0=luminance, 1=chrominance
    bool claheActive()const{return claheAmount>0;}
    bool selectiveActive() const{
        return std::any_of(selections.begin(),selections.end(),[](const auto& c){return c.active();});
    }
};
enum class ColorView { Normal, Sample, Mask, MaskOverlay };
class Pipeline {
    // This pipeline owns one immutable source/ROI. The key excludes only
    // operations applied after the full-resolution RGB16 snapshot.
    struct BeforeSharpen {
        Settings key;
        stack::Result image;
        std::vector<std::vector<uint8_t>> masks;
        explicit BeforeSharpen(Settings k,const stack::Result& pixels)
            :key(std::move(k)),image(pixels){
            for(const auto& layer:key.selections)
                if(layer.brush)masks.push_back(layer.brush->alpha);
        }
        bool matches(const Settings& k)const{
            if(!(key==k))return false;
            // Brush strokes can change coverage without changing the pointer.
            size_t i=0;
            for(const auto& layer:k.selections)
                if(layer.brush && masks[i++]!=layer.brush->alpha)return false;
            return true;
        }
    };
    std::optional<BeforeSharpen> beforeSharpen;
    const stack::Result& raw;
    quality::Frame disk;
    // Mask and brush coordinates remain tied to the immutable source stack.
    int offsetX=0,offsetY=0,sourceW=0,sourceH=0;
    float brushWeight(const SelectiveColor::Render& layer,size_t j)const{
        if(!layer.s.brush)return layer.s.manual?0.f:1.f;
        const size_t sourceIndex=(j/raw.w+offsetY)*sourceW+j%raw.w+offsetX;
        return layer.s.brush->at(sourceIndex,sourceW,sourceH);
    }
    std::shared_ptr<const colorref::Look> cachedReference;
    int cachedReferencePercent=0;
    float cachedReferenceTemperature=0, cachedReferenceTint=0;
    std::optional<stack::Result> referenceImage;
    std::unique_ptr<Pipeline> referencePipeline;

    int syntheticActive=0;
    std::unique_ptr<Wiener> wiener;
    std::optional<stack::Result> deconvolved, blended;
    int cachedRadius=-1,cachedMaps=-1,cachedMapMix=-1,cachedBlendMix=-1;
    std::array<float,3> cachedBandRadius{},cachedBandCenter{};
    struct {std::optional<stack::Result> ai,nlm,mix;DenoiseMode mode=DenoiseMode::Off;int amount=0;} denoise;
    const stack::Result& prepared(DenoiseMode mode,int amount){
        amount=std::clamp(amount,0,100);
        if(amount==0||mode==DenoiseMode::Off||!allowDenoise(raw)){mode=DenoiseMode::Off;amount=0;}
        if(mode!=denoise.mode||amount!=denoise.amount){
            if(mode!=DenoiseMode::Off){
                const bool ai=mode==DenoiseMode::Neural;
                auto& full=ai?denoise.ai:denoise.nlm;
                if(!full)full=ai?neuralDenoise(raw,syntheticActive):classicalDenoise(raw);
                if(amount<100){
                    if(!denoise.mix)denoise.mix=raw;
                    for(size_t i=0;i<raw.pixels.size();++i)
                        denoise.mix->pixels[i]=uint16_t((uint32_t(raw.pixels[i])*(100-amount)+uint32_t(full->pixels[i])*amount+50)/100);
                }
            }
            denoise.mode=mode;denoise.amount=amount;
            wiener.reset();deconvolved.reset();blended.reset();cachedMaps=-1;
        }
        if(mode==DenoiseMode::Off)return raw;
        if(amount<100)return *denoise.mix;
        return mode==DenoiseMode::Neural?*denoise.ai:*denoise.nlm;
    }
    struct {
        std::optional<stack::Result> full,mix,ai,nlm,out;
        int strength=-1,amount=-1;
        DenoiseMode mode=DenoiseMode::Off;
        bool lunar=false;
    } deblur;
    const stack::Result& aiInput(int strength,DenoiseMode mode,int amount,bool lunar){
        if(deblur.lunar!=lunar){deblur={};deblur.lunar=lunar;cachedMaps=-1;}
        if(!deblur.full)deblur.full=neuralDeblur(raw,disk,lunar);
        if(strength!=deblur.strength){
            deblur.ai.reset();deblur.nlm.reset();deblur.out.reset();deblur.strength=strength;
            if(strength!=100){
                if(!deblur.mix)deblur.mix=raw;
                for(size_t i=0;i<raw.pixels.size();++i)
                    deblur.mix->pixels[i]=uint16_t(std::clamp(
                        (int(raw.pixels[i])*100+(int(deblur.full->pixels[i])-int(raw.pixels[i]))*strength+50)/100,0,65535));
            }
            cachedMaps=-1;
        }
        const auto& base=strength==100?*deblur.full:*deblur.mix;
        amount=std::clamp(amount,0,100);
        if(!allowDenoise(base)||amount==0||mode==DenoiseMode::Off){mode=DenoiseMode::Off;amount=0;}
        if(mode!=deblur.mode||amount!=deblur.amount){deblur.out.reset();cachedMaps=-1;}
        deblur.mode=mode;deblur.amount=amount;
        if(mode==DenoiseMode::Off)return base;
        auto& full=mode==DenoiseMode::Neural?deblur.ai:deblur.nlm;
        if(!full)full=mode==DenoiseMode::Neural?neuralDenoise(base,syntheticActive):classicalDenoise(base);
        if(amount==100)return *full;
        if(!deblur.out){
            deblur.out=base;
            for(size_t i=0;i<raw.pixels.size();++i)
                deblur.out->pixels[i]=uint16_t((uint32_t(base.pixels[i])*(100-amount)+uint32_t(full->pixels[i])*amount+50)/100);
        }
        return *deblur.out;
    }
    Contrast contrastMap;
    Wavelet waveletMap;
    GaussianBands gaussianMap;bool cachedGaussian=false;
public:
    Pipeline(const stack::Result& r,quality::Frame disk_,int x=0,int y=0,int fullW=0,int fullH=0)
        :raw(r),disk(disk_),offsetX(x),offsetY(y),sourceW(fullW?fullW:r.w),sourceH(fullH?fullH:r.h){
        disk.cx-=offsetX;disk.cy-=offsetY;
    }
    const stack::Result& input(int radius,int mix=100,DenoiseMode mode=DenoiseMode::Off,int amount=0){
        const auto& base=prepared(mode,amount);
        mix=std::clamp(mix,0,100);
        if(radius<=0||mix==0)return base;
        if(!deconvolved||cachedRadius!=radius){
            if(!wiener)wiener=std::make_unique<Wiener>(base,disk);
            auto gains=wiener->gains(radius/10.f,true);
            deconvolved=base;Contrast zero;
            for(size_t j=0;j<gains.size();j++)for(int c=0;c<3;c++)
                deconvolved->pixels[3*j+c]=zero.at(base,j,c,0,gains[j]);
            cachedRadius=radius;cachedMaps=-1;cachedBlendMix=-1;
        }
        if(mix==100)return *deconvolved;
        if(!blended||cachedBlendMix!=mix){
            if(!blended)blended=base;
            for(size_t j=0;j<base.pixels.size();++j)
                blended->pixels[j]=uint16_t((uint32_t(base.pixels[j])*(100-mix)+uint32_t(deconvolved->pixels[j])*mix+50)/100);
            cachedBlendMix=mix;
        }
        return *blended;
    }
    stack::Result render(Settings t,ColorView mode=ColorView::Normal){
        const int colorPercent=std::clamp(t.colorReferencePercent,0,200);
        if(t.colorReference&&colorPercent>0){
            if(!referencePipeline||cachedReference!=t.colorReference||cachedReferencePercent!=colorPercent||cachedReferenceTemperature!=t.temperature||cachedReferenceTint!=t.tint){
                auto balanced=raw;
                if(t.temperature!=0||t.tint!=0){
                    const Balance wb(t.temperature,t.tint);
                    for(size_t j=0;j<balanced.pixels.size();j+=3){
                        std::array<uint16_t,3> pixel{balanced.pixels[j],balanced.pixels[j+1],balanced.pixels[j+2]};
                        wb.apply(pixel);
                        for(int c=0;c<3;c++)balanced.pixels[j+c]=pixel[c];
                    }
                }
                auto next=colorref::apply(balanced,disk,*t.colorReference,colorPercent);
                referencePipeline.reset();
                referenceImage=std::move(next);
                auto sourceDisk=disk;sourceDisk.cx+=offsetX;sourceDisk.cy+=offsetY;
                referencePipeline=std::make_unique<Pipeline>(*referenceImage,sourceDisk,offsetX,offsetY,sourceW,sourceH);
                cachedReference=t.colorReference;cachedReferencePercent=colorPercent;cachedReferenceTemperature=t.temperature;cachedReferenceTint=t.tint;
            }
            t.colorReference.reset();t.colorReferencePercent=0;t.temperature=0;t.tint=0;
            return referencePipeline->render(std::move(t),mode);
        }
        const BlackPoint black(t.blackPoint);
        if(t.syntheticModel!=syntheticActive){
            syntheticActive=t.syntheticModel;
            denoise.ai.reset();denoise.mix.reset();denoise.amount=-1;
            deblur.ai.reset();deblur.out.reset();deblur.amount=-1;
            beforeSharpen.reset();cachedMaps=-1;
            wiener.reset();deconvolved.reset();blended.reset();cachedRadius=cachedBlendMix=-1;
        }
        const bool finishing=t.finishAmount>0&&mode==ColorView::Normal;
        stack::Result out;
        std::optional<Settings> key;
        if(finishing){
            key=t;
            key->finishAmount=key->finishMasking=0;
            key->claheAmount=key->claheBalance=key->claheScale=key->claheLimit=0;
            key->ortonAmount=key->ortonRadius=0;
        }
        if(key && beforeSharpen && beforeSharpen->matches(*key)){
            out=beforeSharpen->image;
        }else{
            beforeSharpen.reset();
            const int mix=std::clamp(t.deconvolutionMixPercent,0,100);
            const int radius=mix>0&&raw.w>=2&&raw.h>=2&&raw.w<=2048&&raw.h<=2048?std::max(0,t.radiusTenths):0;
            const int strength=allowDeblur(raw,disk)?std::clamp(t.aiDeconvolution,0,3200):0;
            const int mapRadius=strength>0?-2:radius;
            const int mapMix=strength>0?strength:radius>0?mix:0;
            const bool deconvActive=strength>0||radius>0;
            const auto& base=strength>0?aiInput(strength,t.denoiseMode,t.denoiseAmount,t.lunarDeblur):input(radius,mix,t.denoiseMode,t.denoiseAmount);
            const auto& unsharpened=strength>0||denoise.mode==DenoiseMode::Off?raw:(denoise.amount<100?*denoise.mix:(denoise.mode==DenoiseMode::Neural?*denoise.ai:*denoise.nlm));
            out=base;
            const bool sharpening=(t.contrast!=0||t.fine!=0||t.medium!=0||t.fineNoise!=0||t.mediumNoise!=0||(t.gaussianBands&&t.coarseNoise!=0));
            const bool color=(t.temperature!=0||t.tint!=0||t.saturation!=0||t.vibrance!=0);
            const bool selective=t.mixer.active();
            std::array<bool,6> curveOn{};
            std::array<std::array<float,ToneCurve::steps+1>,6> curveTable;
            bool curved=false;
            for(size_t i=0;i<t.curves.size();i++)if((curveOn[i]=t.curves[i].active())){
                t.curves[i].makeTable(curveTable[i]);curved=true;
            }
            std::vector<SelectiveColor::Render> corrections;
            const SelectiveColor noSelection{};
            const SelectiveColor::Render maskSelection(t.selectedColor<t.selections.size()?t.selections[t.selectedColor]:noSelection);
            if(mode==ColorView::Normal)for(const auto& layer:t.selections)if(layer.active())corrections.emplace_back(layer);
            const bool recolor=!corrections.empty();
            if(mode==ColorView::Normal&&!recolor&&!sharpening&&!color&&!selective&&!curved&&!finishing&&!(mode==ColorView::Normal&&(t.ortonAmount>0||t.claheActive()))&&t.blackPoint<=0&&!(t.mask.active()&&deconvActive))return out;
            if(sharpening&&(cachedMaps!=mapRadius||cachedMapMix!=mapMix||cachedBandRadius!=t.bandRadius||cachedBandCenter!=t.bandCenter||cachedGaussian!=t.gaussianBands)){
                if(t.gaussianBands){gaussianMap=GaussianBands(base,t.bandRadius,t.bandCenter);contrastMap={};waveletMap={};}
                else {contrastMap=Contrast(base,disk,true,t.bandRadius[2],t.bandCenter[2]);waveletMap=Wavelet(base,disk,false,true,{t.bandRadius[0],t.bandRadius[1]},{t.bandCenter[0],t.bandCenter[1]});gaussianMap={};}
                cachedGaussian=t.gaussianBands;
                cachedBandRadius=t.bandRadius;cachedBandCenter=t.bandCenter;
                cachedMaps=mapRadius;cachedMapMix=mapMix;
            }
            const Balance wb(t.temperature,t.tint,t.saturation,t.vibrance);
            const bool useMask=t.mask.active()&&(sharpening||deconvActive);
            const double cs=std::cos(t.mask.angle),sn=std::sin(t.mask.angle);
            const float feather=std::clamp(t.feather,0.f,.65f);
            const float protect=std::clamp(t.limbProtection,0.f,1.f)*.14f;
            for(size_t j=0;j<base.pixels.size()/3;j++){
                float weight=1;
                if(useMask){
                    double dx=j%base.w+.5+offsetX-t.mask.x,dy=j/base.w+.5+offsetY-t.mask.y;
                    float rho=std::hypot((cs*dx+sn*dy)/t.mask.rx,(-sn*dx+cs*dy)/t.mask.ry);
                    float softWidth=feather+protect;
                    weight=softWidth>0 ? Contrast::soft((1.f-rho)/softWidth) : float(rho<=1.f);
                }
                const float g=sharpening&&!t.gaussianBands?waveletMap.gain(j,t.fine,t.medium,0.f,t.fineNoise,t.mediumNoise):0;
                const float localAmount=!t.gaussianBands&&t.coarseNoise>0.f && t.contrast>0.f
                    ? t.contrast*(1.f-t.coarseNoise*(1.f-Contrast::soft(std::abs(contrastMap.gain[j])/.05f))) : t.contrast;
                std::array<uint16_t,3> p;
                if(sharpening&&t.gaussianBands)p=gaussianMap.apply(base,j,{t.fine,t.medium,t.contrast},{t.fineNoise,t.mediumNoise,t.coarseNoise},t.gaussianSharp);
                else for(int c=0;c<3;c++)p[c]=sharpening?contrastMap.at(base,j,c,localAmount,g):base.pixels[3*j+c];
                if(weight!=1.f)for(int c=0;c<3;c++)
                    p[c]=uint16_t(std::lround(std::lerp(float(unsharpened.pixels[3*j+c]),float(p[c]),weight)));
                if(color)wb.apply(p);
                if(selective)t.mixer.apply(p);
                if(curveOn[0])ToneCurve::apply(p,curveTable[0]);
                for(int c=0;c<3;c++)if(curveOn[c+1])p[c]=ToneCurve::channel(p[c],curveTable[c+1]);
                if(curveOn[4]||curveOn[5])ToneCurve::applyColor(p,curveOn[4]?&curveTable[4]:nullptr,curveOn[5]?&curveTable[5]:nullptr);
                if(mode==ColorView::Mask||mode==ColorView::MaskOverlay){
                    const auto m=uint16_t(std::lround(65535.f*maskSelection.weight(p)*brushWeight(maskSelection,j)));
                    if(mode==ColorView::Mask)p={m,m,m};
                    else {
                        // Red veil on selected pixels only; no dark overlay elsewhere.
                        const float alpha=.22f*m/65535.f;
                        constexpr std::array<float,3> red{65535.f,4500.f,5500.f};
                        for(int c=0;c<3;c++)p[c]=uint16_t(std::lround(std::lerp(float(p[c]),red[c],alpha)));
                    }
                }else if(mode==ColorView::Normal){
                    if(recolor){
                        // Evaluate all masks on the same input; a hue edit cannot retarget another mask.
                        const auto inputColor=p;
                        for(const auto& layer:corrections)layer.apply(p,layer.weight(inputColor)*brushWeight(layer,j));
                    }
                    if(!finishing)black.apply(p);
                }
                for(int c=0;c<3;c++)out.pixels[3*j+c]=p[c];
            }
            if(key)beforeSharpen.emplace(std::move(*key),out);
        }
        if(finishing){
            finalSharpen(out,t.finishAmount,t.finishMasking);
            if(t.blackPoint>0)for(size_t j=0;j<out.pixels.size();j+=3){
                std::array<uint16_t,3> p={out.pixels[j],out.pixels[j+1],out.pixels[j+2]};
                black.apply(p);std::copy(p.begin(),p.end(),out.pixels.begin()+j);
            }
        }
        if(mode==ColorView::Normal){const float chroma=std::clamp(t.claheBalance,0.f,1.f);clahe(out,t.claheAmount*(1.f-chroma),t.claheScale,t.claheLimit);claheChroma(out,t.claheAmount*chroma,t.claheScale,t.claheLimit);ortonEffect(out,t.ortonAmount,t.ortonRadius);}
        return out;
    }
};
}
