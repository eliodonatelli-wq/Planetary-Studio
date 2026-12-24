using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;

partial class Studio {

    ComboBox looks;
    static void Assert13(bool ok,string what){
        if(!ok)throw new Exception(what);
        File.AppendAllText("smoke.log",what+" OK"+Environment.NewLine);
    }
    static async Task Capture(Window window,string name){
        Directory.CreateDirectory("figures");
        window.UpdateLayout();await Task.Delay(200);
        var canvas=new RenderTargetBitmap((int)window.ActualWidth,(int)window.ActualHeight,96,96,PixelFormats.Pbgra32);
        canvas.Render(window);
        var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(canvas));
        using(var file=File.Create("figures/"+name+".png"))png.Save(file);
    }
    async Task PanelShot(string name,params string[] open){await Capture(this,name);}
    async Task Simultaneous(){
        Float("Color Mixer");OpenSelective();Float("Curves");
        Assert13(editor.IsVisible&&tools["Color Mixer"].IsVisible&&tools["Curves"].IsVisible&&IsEnabled,"Nonmodal simultaneous Mixer + Selective Color + Curves");
        testing=false;
        mixer[1].Value=15;channels.SelectedIndex=1;graph.Reset(false);graph.Insert(.48f,.6f);Changed();
        for(int i=0;i<300&&pending;i++)await Task.Delay(40);
        Assert13(!pending&&Math.Abs(current.extra[1]-.15)<.001&&current.curves[1].Length==6&&editor.state.extra[1]==current.extra[1]&&editor.state.curves[1].Length==6,"Live mixer and curve propagated to selective editor");
        testing=true;
        channels.SelectedIndex=0;
        await Capture(tools["Color Mixer"],"mixer");await Capture(tools["Curves"],"curves");await Capture(editor,"selective");
        await Capture(this,"with-palettes");
        await Capture(tools["Color Mixer"],"live-mixer");
        await Capture(editor,"live-selective");
        await Capture(tools["Curves"],"live-curves");
        await History(true);
        Assert13(mixer[1].Value==0&&editor.state.extra[1]==0,"Open tools follow Undo");
        await History(false);
        Assert13(mixer[1].Value==15&&editor.state.curves[1].Length==6,"Open tools follow Redo");
        foreach(string label in new[]{"Processing Presets","Denoise Lab","Final Finish","Detail Bands"}){
            Float(label);await Capture(tools[label],label.Replace(" ","_"));
        }
        Assert13(OwnedWindows.Cast<Window>().Count(w=>w.IsVisible)==7,"Seven independent visible palette windows");
        foreach(var w in tools.Values)w.Hide();editor.Close();
    }
    async Task Smoke13(){
        await Load("windows/synthetic.psproj",true);
        Assert13(raw.count==22&&current.layers[0].alpha[255]==255&&current.tools[10]==1&&current.lut=="Embedded"&&rendered.PixelWidth==48,"Apple binary project crop, brush, palette");
        var original=result;Save("roundtrip.psproj",true);await Load("roundtrip.psproj",true);
        Assert13(original.SequenceEqual(result),"Shared project RGB round trip");
        await Load("windows/apple-rc13.psproj",true);
        Assert13(original.SequenceEqual(result),"Mac RC13 re-saved project matches Windows pixels");
        Zoom(0);
        colorOnly.IsChecked=true;strength.Value=45;await ChooseTile(0,null);
        Assert13(strength.Value==100&&current.tools[10]==1&&current.values[0]==2,"Preset card resets Strength and preserves geometry in Color Only");
        strength.Value=50;await ApplyGallery();var half=result;
        strength.Value=80;await ApplyGallery();strength.Value=50;await ApplyGallery();
        Assert13(result.SequenceEqual(half),"Strength evaluates original recipe");
        strength.Value=100;colorOnly.IsChecked=false;
        foreach(int bits in new[]{8,16,32})foreach(int channelsCount in new[]{1,3}){
            var fits=Frame.Open("test"+bits+"-"+channelsCount+".fit",100);
            Assert13(fits.w==24&&fits.h==16&&fits.pixels[0]>fits.pixels[15*24*3]&&(channelsCount==1?fits.pixels[0]==fits.pixels[2]:fits.pixels[0]<fits.pixels[2]),"FITS "+bits+" planes "+channelsCount);
        }
        Width=1216;Height=1054;
        bayer.SelectedIndex=2;await Open("test.ser",50);
        Assert13(raw.note.Contains("RGGB")&&raw.valid==6,"SER Bayer RGGB override");
        bayer.SelectedIndex=0;await Open("test.ser",50);
        Assert13(raw.note.Contains("Mono"),"SER Bayer Auto reset");
        bool rejected=false;
        try{await Open("Surface.ser",100);}catch(Exception e){rejected=e.Message.Contains("No complete disk");}
        Assert13(rejected,"Planet rejects full surface");
        target.SelectedIndex=1;await Import("Surface.ser");percent.Value=100;await CalculateStack();
        Assert13(raw.valid==12&&raw.count>=10&&raw.w==256&&raw.h==192&&!autoPick.IsEnabled&&!drizzle.IsEnabled&&raw.pixels.Min()>0,"Lunar texture rank, native global, no black borders");
        await PanelShot("lunar","QUALITY");
        Forget();target.SelectedIndex=0;percent.Value=50;
        await Open("Jupiter.jpg",50);
        using(var file=new BinaryWriter(File.Create("Jupiter.ser"))){
            file.Write(System.Text.Encoding.ASCII.GetBytes("LUCAM-RECORDER"));
            foreach(int v in new[]{0,100,0,raw.w,raw.h,8,12})file.Write(v);
            file.Write(new byte[136]);
            for(int k=0;k<12;k++){
                var rgb=new byte[raw.pixels.Length];
                for(int j=0;j<rgb.Length;j++){
                    int step=(k/3+1);
                    int x=j/3%raw.w,y=j/3/raw.w;
                    int near=((y-y%step)*raw.w+x-x%step)*3+j%3;
                    rgb[j]=(byte)((raw.pixels[j]*3+raw.pixels[near])/1028);
                }
                file.Write(rgb);
            }
        }
        await Import("Jupiter.ser");frameIndex.Value=3;percent.Value=50;
        Assert13(seq.order.Length==12&&frameBox.Text=="3"&&frameMode,"Import, rank and browse before stack");
        int keep=Kept();BrowseRank(255);Assert13(seq.order[(int)frameIndex.Value-1]==seq.first.valid&&keep==Kept(),"Rank click preserves cutoff");BrowseRank(0);
        Assert13(seq.order[(int)frameIndex.Value-1]==1,"Sharpest frame by rank");
        await PanelShot("planet","QUALITY");await CalculateStack();
        Assert13(raw.count==6&&!frameMode,"Stack selected frame count");
        Save("capture.psproj",true);
        var captureDoc=new Plist().Open("capture.psproj");
        Assert13(Items((System.Collections.Generic.Dictionary<string,object>)captureDoc["video"],"rank").Length==12,"Capture project includes complete rank");
        await Load("capture.psproj",true);
        Assert13(seq!=null&&seq.first.valid==12&&Kept()==6&&raw.count==6&&showFrame.IsEnabled,"Reconnect local capture and restore cutoff");
        strength.Value=55;colorOnly.IsChecked=true;await Look(0);
        Zoom(2);Assert13(Math.Abs(viewport.RenderTransform.Value.M11*Fit()-2)<.001,"Zoom 2x from actual pixels");
        Wheel(-1,new Point());Assert13(Math.Abs(zoom-2/1.3)<.001,"Wheel zoom");Zoom(0);
        await Capture(this,"overview");await Simultaneous();Forget();
        await Open("Jupiter.jpg",50);strength.Value=55;looks.SelectedIndex=0; colorOnly.IsChecked=true;
        sliders[0].Value=2;sliders[1].Value=2;await Apply();
        await Look(0);
        await PanelShot("color","COLOR");
        graph.Channel=0;

        var clean=new State();clean.values[0]=4;clean.values[1]=3;
        await Render(raw,clean,true);
        var full=result;
        BeginRegion(false);
        dragStart(new Point(30,20));dragTo(new Point(190,120));dragEnd();
        dragStart(new Point(190,60));dragTo(new Point(230,74));dragEnd();
        dragStart(new Point(110,65));dragTo(new Point(120,70));dragEnd();
        Assert13(Math.Abs(rect[0]*raw.w-40)<.01&&Math.Abs(rect[1]*raw.h-25)<.01&&Math.Abs(rect[2]*raw.w-240)<.01,"Crop edge resize and move");
        await FinishRegion();
        Assert13(rendered.PixelWidth==200&&rendered.PixelHeight==100,"Apply resized crop");
        BeginRegion(false);dragStart(new Point(40,25));dragTo(new Point(70,35));dragEnd();CancelRegion();
        Assert13(rendered.PixelWidth==200,"Cancel crop retains accepted rectangle");
        await ClearRegion(false);Assert13(result.SequenceEqual(full),"Reset crop restores full result");
        var cropped=clean.Clone();
        Array.Copy(new float[]{.3f,.2f,.7f,.8f},0,cropped.tools,6,4);
        await Render(raw,cropped,true);
        int cw=rendered.PixelWidth,ch=rendered.PixelHeight;
        var oldCrop=new ushort[cw*ch*3];
        for(int y=0;y<ch;y++)Array.Copy(full,3*((41+y)*320+96),oldCrop,3*y*cw,3*cw);
        Assert13(cw==128&&ch==125&&!oldCrop.SequenceEqual(result),"Crop before wavelets");
        Export("crop13.tif");
        Assert13(Frame.Open("crop13.tif",100).pixels.SequenceEqual(result),"Crop export");
        await PanelShot("crop","MASK");
        var legacy=cropped.Clone();legacy.tools[2]=legacy.tools[3]=.25f;
        using(var file=new BinaryWriter(File.Create("old.ppwin"))){
            file.Write("PPWIN3");
            foreach(float number in legacy.Pack().Take(272))file.Write(number);
            foreach(int value in legacy.values)file.Write(value);
            file.Write(legacy.lut);
        }
        colorOnly.IsChecked=false;await Load("old.ppwin",false);
        Assert13(current.tools[2]==0&&current.tools[3]==0&&rendered.PixelWidth==cw,"Legacy preset ignores detail mask and retains crop");
        colorOnly.IsChecked=true;
        await Render(raw,clean,true);
        Assert13(full.SequenceEqual(result),"Clear crop restores original basis");
        control[29].Value=35;control[30].Value=11.5;control[31].Value=3;control[32].Value=-100;
        await Apply();var luma16=result;
        control[32].Value=100;await Apply();
        Assert13(!luma16.SequenceEqual(result),"CLAHE Luma versus Chroma");
        var noOrton=result;control[33].Value=25;control[34].Value=8;await Apply();
        var finished16=result;Assert13(!noOrton.SequenceEqual(result),"Orton active");
        Save("finish16.psproj",true);Save("finish16.ppwin",false);
        await Render(raw,clean,true);await Load("finish16.psproj",true);
        Assert13(finished16.SequenceEqual(result)&&control[30].Value==11.5&&control[34].Value==8,"Finish project roundtrip");
        control[33].Value=11;control[34].Value=5;control[29].Value=0;await Apply();
        colorOnly.IsChecked=false;strength.Value=100;await Load("finish16.ppwin",false);
        Assert13(current.tools[33]==11&&current.tools[34]==5&&current.tools[29]==35,"Preset excludes Orton and includes CLAHE");
        colorOnly.IsChecked=true;await Render(raw,clean,true);
        var state=new State();
        var auto=new Layer();auto.v[3]=1;auto.v[10]=48;auto.v[15]=.18f;auto.v[13]=.22f;
        var manual=new Layer();manual.v[0]=1;manual.v[15]=-.45f;
        state.layers.Add(auto);state.layers.Add(manual);state.active=1;
        Point a=new Point(.4,.50),b=new Point(.6,.50);
        int center=103*raw.w+160;
        using(var stroke=new Stroke(raw,manual)){
            stroke.Line(a,b,36,25,50,true);stroke.Line(b,a,36,25,50,true);
            Assert13(manual.alpha[center]==128,"Opacity once per gesture");
        }
        using(var stroke=new Stroke(raw,manual))stroke.Line(a,b,36,25,50,true);
        Assert13(manual.alpha[center]==192,"Repeated strokes accumulate");
        using(var stroke=new Stroke(raw,manual))stroke.Line(a,b,36,25,50,false);
        Assert13(manual.alpha[center]==96,"Erase");
        using(var stroke=new Stroke(raw,auto))stroke.Line(a,b,16,25,100,false);
        Assert13(auto.alpha[center]==0&&auto.alpha[0]==255,"Automatic subtraction");
        var editor=new LayerEditor(raw,state.Clone()){Owner=this};
        viewport.Children.Add(editor.Surface);editor.Show();
        await editor.Screens();
        editor.Close();viewport.Children.Remove(editor.Surface);
        await Render(raw,state,true);var layered=result;
        var shifted=state.Clone();Array.Copy(new float[]{.3f,.2f,.7f,.8f,1,1},0,shifted.tools,6,6);
        await Render(raw,shifted,true);
        for(int y=0;y<ch;y++)for(int x=0;x<cw;x++)for(int k=0;k<3;k++)
            if(result[(y*cw+x)*3+k]!=layered[((41+ch-1-y)*320+96+cw-1-x)*3+k])
                throw new Exception("Selection coordinate mismatch");
        Assert13(true,"Mask stays on source across crop and flips");
        await Render(raw,state,true);
        Save("layers.psproj",true);await Load("layers.psproj",true);
        Assert13(layered.SequenceEqual(result)&&current.layers[1].alpha[center]==96,"Shared masked project");
        Save("local.pswin",true);Save("rules.ppwin",false);
        colorOnly.IsChecked=false;strength.Value=100;
        await Load("rules.ppwin",false);
        Assert13(current.layers.Count==1&&current.layers[0].alpha==null&&!current.layers[0].Manual&&!result.SequenceEqual(layered),"Preset strips local masks");
        await Load("local.pswin",true);
        Assert13(current.layers.Count==2&&current.layers[1].alpha[center]==96&&current.layers[0].alpha[center]==0&&result.SequenceEqual(layered),"Project preserves all masks and pixels");
        await Open("Saturn.jpg",50);looks.SelectedIndex=4;strength.Value=45;
        await Look(4);await PanelShot("saturn","PRESET","COLOR");
        await PanelShot("export","DETAIL AND FINISH");
        colorOnly.IsChecked=false;
        await SensorSmoke();
    }
    async Task SensorSmoke(){
        await Import("full585.fits");
        Assert13(raw.w==3840&&raw.h==2160&&preview.Source==rendered&&result[0]==7927&&result[result.Length-1]==5768,"ASI585 FITS 3840x2160 RGB48 preview and orientation");
        await Capture(this,"full585");
        BeginRegion(false);dragStart(new Point(960,540));dragTo(new Point(2880,1620));dragEnd();await FinishRegion();
        Assert13(rendered.PixelWidth==1920&&rendered.PixelHeight==1080&&result[0]==7387,"ASI585 central crop 1920x1080");
        sliders[7].Value=12;await Apply();
        Export("sensor.tif");Export("sensor.fits");
        Assert13(Frame.Open("sensor.tif",100).pixels.SequenceEqual(result)&&Frame.Open("sensor.fits",100).pixels.SequenceEqual(result),"Cropped processed RGB48 TIFF and FITS lossless reimport");
        graph.Channel=0;graph.Reset(true);
        for(int i=1;i<=14;i++)graph.Insert(i/15f,i/15f);
        Assert13(graph.curves[0].Length==32&&graph.Insert(.03f,.04f)<0,"Curve editor 16 points including endpoints");
        var many=Read();
        for(int i=0;i<40;i++)many.layers.Add(new Layer());
        var brush=many.layers[39];brush.v[0]=1;brush.alpha=new byte[raw.w*raw.h];brush.alpha[raw.w*1080+1920]=201;many.active=39;
        await Render(raw,many,true);
        Save("full585.psproj",true);await Load("full585.psproj",true);
        Assert13(current.layers.Count==40&&current.layers[39].alpha[raw.w*1080+1920]==201&&current.curves[0].Length==32&&rendered.PixelWidth==1920,"40 selections with full-frame 8294400-byte mask and crop project round trip");
        await ClearRegion(false);
        Assert13(rendered.PixelWidth==3840&&rendered.PixelHeight==2160,"Reset crop restores full ASI585");
        await Import("full585.ser");percent.Value=100;await CalculateStack();
        Assert13(raw.w==3840&&raw.h==2160&&raw.count==2&&result[3*(1080*3840+1920)]>0,"ASI585 SER full-frame two-frame native Global stack");
        bool refused=false;drizzle.SelectedIndex=2;
        try{await CalculateStack();}catch(Exception e){refused=e.Message.Contains("2.5 MP");}
        Assert13(refused&&raw.w==3840,"Drizzle input limit preserves stack");
        await Import("drizzle-limit.ser");percent.Value=100;await CalculateStack();
        Assert13(raw.w==4000&&raw.h==2500&&raw.count==2&&rendered.PixelWidth==4000,"2.5 MP input x2 Drizzle creates 10 MP RGB preview");
        drizzle.SelectedIndex=0;
        await Import("boundary.fits");
        Assert13(raw.w==8000&&raw.h==4000&&preview.Source==rendered&&result[0]==9767,"32 MP FITS boundary preview");
        foreach(var path in new[]{"oversize.fits","overflow.fits"}){
            bool blocked=false;try{await Import(path);}catch(Exception e){blocked=e.Message.Contains("32 MP");}
            Assert13(blocked&&raw.w==8000,"Reject invalid dimensions before allocation "+path);
        }
        File.AppendAllText("smoke.log","Peak working set MiB "+System.Diagnostics.Process.GetCurrentProcess().PeakWorkingSet64/1048576+" OK"+Environment.NewLine);
    }
}
