using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Media;
using System.Windows.Controls;
using System.Windows.Media.Imaging;
using Microsoft.Win32;

partial class Studio : Window {
    [DllImport("Engine.dll", ExactSpelling=true, CharSet=CharSet.Unicode)]
    static extern IntPtr analyze(string path,int percent,[In,Out]int[] info,[Out]ushort[] pixels,float scale,float fraction,int local,[Out]float[] scores,int surface,int bayer,[Out]int[] order=null,[In,Out]double[] cache=null,int valid=0,int total=0);
    [DllImport("Engine.dll", ExactSpelling=true, CharSet=CharSet.Unicode)]
    static extern IntPtr video(string path,string temp);
    [DllImport("Engine.dll", ExactSpelling=true)]
    static extern IntPtr process(int w,int h,ushort[] input,int[] settings,string lut,[Out]ushort[] output,float[] parameters,[Out]int[] dims,float[] layers,int count,byte[] masks,int length,int active,int view,[In,Out]double[] disk,double[] opts=null);
    [DllImport("Engine.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern IntPtr readFits(string path,[In,Out]int[] dims,[Out]ushort[] pixels);
    static void Check(IntPtr error){
        if(error!=IntPtr.Zero) throw new Exception(Marshal.PtrToStringAnsi(error));
    }
    class Frame {
        public Dictionary<string,object> metadata;
        public double[] disk=new double[4];
        public int w,h,count=1,valid;
        public ushort[] pixels;
        public string note,source;
        public float[] scores;
        public Frame(int x,int y){
            if(x<2 || y<2 || (long)x*y>32000000) throw new Exception("Supported image size 2 × 2 to 32 MP");
            w=x;h=y;pixels=new ushort[checked(x*y*3)];note=x+" × "+y;
        }
        public BitmapSource Bitmap(ushort[] data){
            return BitmapSource.Create(w,h,96,96,PixelFormats.Rgb48,null,data,w*6);
        }
        public static Frame Open(string path,int percent,float scale=1,float fraction=.78f,int local=0,int surface=0,int pattern=0){
            string ext=Path.GetExtension(path).ToLowerInvariant();
            if(new[]{".avi",".mp4",".mov",".wmv",".m4v"}.Contains(ext)){
                string temp=Path.GetTempFileName();
                try{Check(video(path,temp));var r=Stack(temp,percent,scale,fraction,local,surface);r.source=path;return r;}
                finally{File.Delete(temp);}
            }
            if(ext==".fits"||ext==".fit"||ext==".fts"){
                var dims=new int[2];Check(readFits(path,dims,null));var fits=new Frame(dims[0],dims[1]);
                Check(readFits(path,dims,fits.pixels));return fits;
            }
            if(ext==".ser")return Stack(path,percent,scale,fraction,local,surface,pattern);
            using(var file=File.OpenRead(path)){
                var bmp=BitmapDecoder.Create(file,BitmapCreateOptions.PreservePixelFormat,BitmapCacheOption.OnDemand).Frames[0];
                var frame=new Frame(bmp.PixelWidth,bmp.PixelHeight);
                new FormatConvertedBitmap(bmp,PixelFormats.Rgb48,null,0).CopyPixels(frame.pixels,frame.w*6,0);
                return frame;
            }
        }
        public static Frame Stack(string path,int percent,float scale=1,float fraction=.78f,int local=0,int surface=0,int pattern=0,Sequence ranked=null){
            int[] info=new int[7];
            Check(analyze(path,percent,info,null,scale,fraction,local,null,surface,pattern));
            var frame=new Frame(info[0],info[1]);
            frame.scores=new float[256];frame.source=path;
            Check(analyze(path,percent,info,frame.pixels,scale,fraction,local,frame.scores,surface,pattern,null,ranked==null?null:ranked.cache,ranked==null?0:ranked.first.valid,ranked==null?0:ranked.order.Length));
            frame.count=info[2];frame.valid=info[3];
            if(surface!=0)frame.note+="  Lunar Surface";
            if(info[5]==1)frame.note+="  "+(info[6]==0?"Mono":info[6]>=8&&info[6]<=11?new[]{"RGGB","GRBG","GBRG","BGGR"}[info[6]-8]:"Other");
            frame.note+="    Stacked "+info[2]+" / "+info[3]+" valid of "+info[4];
            return frame;
        }
    }
    partial class State {
        public int[] values=new int[12];
        public string lut="Jupiter.cube";
        public float[][] curves=Defaults();
        public float[] extra=new float[45];
        public float[] tools={0,0,0,0,0,16,0,0,0,0,0,0,100,100,100,0,0,0,10,10,10,0,0,0,0,0,0,100,0,0,12.5f,2,0,0,6};
        public float[] Pack(){
            var data=new float[243+tools.Length];
            tools.CopyTo(data,243);
            extra.CopyTo(data,0);
            for(int c=0;c<6;c++){
                data[45+c*33]=curves[c].Length;
                curves[c].CopyTo(data,46+c*33);
            }
            return data;
        }
        public State Clone(){return new State{opt=(double[])opt.Clone(),db=(double[])db.Clone(),paths=new List<double[]>(paths),family=family,regionKey=regionKey,layers=layers.Select(l=>l.Clone()).ToList(),active=active,tools=(float[])tools.Clone(),curves=Copy(curves),extra=(float[])extra.Clone(),values=(int[])values.Clone(),lut=lut};}
    }
    Frame raw;
    State current=new State();
    Stack<State> undo=new Stack<State>();
    ushort[] result;
    BitmapSource rendered;
    Image preview=new Image{Stretch=Stretch.Uniform,Margin=new Thickness(16)};
    TextBlock status=new TextBlock{Margin=new Thickness(14),Text="Open a capture or image to begin"};
    Slider[] sliders=new Slider[12];
    CheckBox colorOnly=new CheckBox{Content="Color Only (off = All Processing)",Foreground=Brushes.White};
    Slider strength,percent;
    int[] max={200,200,200,3200,140,100,100,100,100,100,100,200};
    int Min(int i){return i>=7 && i<=9?-100:0;}
    static Slider Knob(double lo,double hi,double value){
        return new Slider{Minimum=lo,Maximum=hi,Value=value,IsSnapToTickEnabled=true,TickFrequency=1};
    }
    string Pick(string filter,bool save){
        FileDialog d=save?(FileDialog)new SaveFileDialog():new OpenFileDialog();
        d.Filter=filter;
        return d.ShowDialog(this)==true?d.FileName:null;
    }
    Studio(){
        Title="Planetary Studio   /   Windows x64 19.6.1 · Test";
        Width=Math.Min(1280,SystemParameters.WorkArea.Width);Height=Math.Min(900,SystemParameters.WorkArea.Height);
        Background=new SolidColorBrush(Color.FromRgb(14,18,26));Foreground=Brushes.White;
        percent=Knob(1,100,50);pixfrac=Knob(25,100,78);strength=Knob(0,200,100);black=Knob(0,120,0);
        autoPick=new CheckBox();flipX=new CheckBox{Foreground=Brushes.White};flipY=new CheckBox{Foreground=Brushes.White};classic=new CheckBox();
        for(int i=1;i<=21;i++)mixer[i]=Knob(-100,100,0);
        for(int i=4;i<control.Length;i++)if(i<=5||(i>=12&&i!=28))control[i]=Knob(lower[i],upper[i],current.tools[i]);
        control[30].TickFrequency=control[31].TickFrequency=.1;
        for(int i=0;i<12;i++){
            sliders[i]=Knob(Min(i),max[i],0);
            int k=i;
            sliders[i].ValueChanged+=delegate{
                if(sliders[k].Value>0 && k>=3 && k<=6)sliders[k<=4?7-k:11-k].Value=0;
            };
        }
        looks=Options(titles);
        BuildWorkbench();
        Sync();
    }
    State Recipe(State source){
        var s=source.Portable();
        float scale=(float)strength.Value/100;
        for(int i=0;i<12;i++){
            if(i<7&&colorOnly.IsChecked==true)s.values[i]=current.values[i];
            else s.values[i]=Math.Max(Min(i),Math.Min(max[i],(int)(s.values[i]*scale)));
        }
        if(colorOnly.IsChecked==true)s.tools=(float[])current.tools.Clone();
        else foreach(int i in new[]{21,22,23,24,26,27,29})s.tools[i]=Math.Min(100,(int)(s.tools[i]*scale));
        s.family=current.family;s.paths=current.paths.ToList();s.regionKey=current.regionKey;s.db=(double[])current.db.Clone();
        Array.Copy(current.opt,20,s.opt,20,18);Array.Copy(current.opt,2,s.opt,2,4);s.opt[7]=current.opt[7];
        if(colorOnly.IsChecked==true)Array.Copy(current.opt,s.opt,15);
        else s.opt[6]=Math.Min(3200,s.opt[6]*scale);
        for(int j=colorOnly.IsChecked==true?15:8;j<=17;j++){double v=Defaults19()[j];s.opt[j]=v+(s.opt[j]-v)*Math.Min(scale,1);}
        s.tools[33]=current.tools[33];s.tools[34]=current.tools[34];
        foreach(var l in s.layers)for(int j=12;j<=16;j++){
            float limit=j==12?180:1;l.v[j]=Math.Max(-limit,Math.Min(limit,l.v[j]*scale));
        }
        s.extra[0]*=scale;
        for(int i=1;i<=24;i++)s.extra[i]=Math.Max(-1,Math.Min(1,s.extra[i]*scale));
        for(int c=0;c<6;c++){
            var a=s.curves[c];
            if(scale==0)s.curves[c]=Identity(c);
            else if(scale!=1)for(int j=0;j<a.Length;j+=2){
                float neutral=c==5?.5f:a[j];
                a[j+1]=Math.Max(0,Math.Min(1,neutral+(a[j+1]-neutral)*scale));
            }
        }
        return s;
    }
    async Task Look(int index){await Render(raw,Recipe(factory[index]),true);}
    static void Cube(string path,State s){
        const int n=17;
        var grid=new ushort[n*n*n*3];var dst=new ushort[grid.Length];
        for(int i=0;i<grid.Length/3;i++){
            int t=i;
            for(int c=0;c<3;c++,t/=n)grid[3*i+c]=(ushort)((t%n)*65535/(n-1));
        }
        var v=new int[12];Array.Copy(s.values,7,v,7,4);
        Check(process(n,n*n,grid,v,"",dst,null,null,null,0,null,0,0,0,null));
        using(var file=new StreamWriter(path)){
            file.WriteLine("LUT_3D_SIZE 17");
            for(int i=0;i<dst.Length;i+=3)
                file.WriteLine(string.Format(System.Globalization.CultureInfo.InvariantCulture,"{0:F8} {1:F8} {2:F8}",dst[i]/65535.0,dst[i+1]/65535.0,dst[i+2]/65535.0));
        }
    }
    State Read(){
        var s=current.Clone();if(editor!=null)editor.Merge(s);s.curves=Copy(graph.curves);ReadTools(s);Read19(s);
        for(int i=0;i<12;i++)s.values[i]=(int)sliders[i].Value;
        return s;
    }
    void Sync(){
        syncing=true;
        for(int i=0;i<12;i++)sliders[i].Value=current.values[i];
        graph.curves=Copy(current.curves);graph.InvalidateVisual();
        SyncTools();Sync19();
        Plot();
        Reflect();syncing=false;
    }
    async Task Apply(){await Render(raw,Read(),true);}
    async Task Open(string path,int best){
        status.Text="Reading and ranking frames...";
        float scale=1+.5f*drizzle.SelectedIndex,fraction=(float)pixfrac.Value/100;
        int local=alignment.IsChecked==true?1:0;
        if(autoPick.IsChecked==true)best=0;
        int lunar=target.SelectedIndex,pattern=bayer.SelectedIndex;
        var f=await Task.Run(()=>Frame.Open(path,best,scale,fraction,local,lunar,pattern));
        if(best==0&&f.scores!=null)percent.Value=Math.Max(1,Math.Round(100.0*f.count/f.valid));
        f.note=Path.GetFileName(path)+"    "+f.note;
        await Render(f,new State(),false);
    }
    async Task Render(Frame f,State s,bool remember){
        if(f==null)throw new Exception("Open an image first.");
        int stamp=++generation;live.Stop();status.Text="Processing...";
        int[] dims=new int[2];
        var output=await Task.Run(()=>Calculate(f,s,dims,0));
        if(stamp!=generation)return;
        Array.Resize(ref output,dims[0]*dims[1]*3);
        rendered=BitmapSource.Create(dims[0],dims[1],96,96,PixelFormats.Rgb48,null,output,dims[0]*6);
        preview.Source=rendered;
        if(f!=raw){undo.Clear();projectPath=null;CancelRegion();}
        if(f!=raw||remember)redo.Clear();
        if(f==raw&&remember)undo.Push(current);
        if(f!=raw)imageID=Id();revision++;raw=f;current=s;result=output;Sync();BrushView();
    }
    void Export(string path){
        if(raw==null)throw new Exception("Open an image first.");
        BitmapEncoder encoder;
        switch(Path.GetExtension(path).ToLowerInvariant()){
            case ".fits":Check(writeFits(path,rendered.PixelWidth,rendered.PixelHeight,raw.count,result));return;
            case ".png":encoder=new PngBitmapEncoder();break;
            case ".jpg":encoder=new JpegBitmapEncoder{QualityLevel=95};break;
            default:encoder=new TiffBitmapEncoder{Compression=TiffCompressOption.None};break;
        }
        encoder.Frames.Add(BitmapFrame.Create(rendered));
        using(var file=File.Create(path))encoder.Save(file);
    }
    void Save(string path,bool project){
        if(raw==null)throw new Exception("Open an image first.");
        if(project&&path.EndsWith(".psproj",StringComparison.OrdinalIgnoreCase)){SaveCommon(path);return;}
        using(var b=new BinaryWriter(File.Create(path))){
            State snapshot=project?current:current.Portable();
            b.Write(project?"PSWIN7":"PPWIN6");b.Write(Json(new object[]{snapshot.opt,snapshot.db,snapshot.paths,snapshot.regionKey,snapshot.family}));
            snapshot.WriteLayers(b);
            if(project)b.Write(raw.count);
            foreach(float f in snapshot.Pack().Take(project?278:276))b.Write(f);
            foreach(int v in current.values)b.Write(v);
            b.Write(current.lut);
            if(project){
                b.Write(raw.w);b.Write(raw.h);
                byte[] bytes=new byte[raw.pixels.Length*2];
                Buffer.BlockCopy(raw.pixels,0,bytes,0,bytes.Length);b.Write(bytes);
            }
        }
    }
    async Task Load(string path,bool project){
        if(project&&path.EndsWith(".psproj",StringComparison.OrdinalIgnoreCase)){await OpenCommon(path);return;}
        Frame frame=raw;var s=new State();
        using(var b=new BinaryReader(File.OpenRead(path))){
            string prefix=project?"PSWIN":"PPWIN";
            if(b.BaseStream.Length>320000000)throw new Exception("Invalid length.");
            string format=b.ReadString();
            bool modern=format==(project?"PSWIN7":"PPWIN6");
            if(modern){var ext=Serializer().Deserialize<object[]>(b.ReadString());s.Restore19(ext,project);}
            bool effects=modern||format==(project?"PSWIN6":"PPWIN5");
            if(effects||format==(project?"PSWIN5":"PPWIN4")){
                s.ReadLayers(b,project);
                format=project?"PSWIN4":"PPWIN3";
            }
            int count=1;
            if(project&&format=="PSWIN4"){
                count=b.ReadInt32();if(count<1)throw new Exception("Invalid count");format="PSWIN3";
            }
            if(format==prefix+"2"||format==prefix+"3"){
                var data=new float[format==prefix+"3"?(effects?(project?278:276):272):243];
                for(int i=0;i<data.Length;i++){
                    data[i]=b.ReadSingle();
                    if(!(Math.Abs(data[i])<=180))throw new Exception("Invalid numeric setting");
                }
                Array.Copy(data,s.extra,45);
                if(data.Length>=272){
                    Array.Copy(data,243,s.tools,0,data.Length-243);
                    for(int i=0;i<s.tools.Length;i++)if(s.tools[i]<lower[i]||s.tools[i]>upper[i])throw new Exception("Invalid tool value");
                }
                for(int c=0;c<6;c++){
                    int n=(int)data[45+c*33];
                    if(n<4||n>32||n%2!=0)throw new Exception("Invalid curve");
                    s.curves[c]=data.Skip(46+c*33).Take(n).ToArray();
                }
            }else if(format!=prefix+"1")throw new Exception("Invalid format.");
            for(int i=0;i<12;i++){
                int v=b.ReadInt32();
                if(v<Min(i)||v>max[i])throw new Exception("Invalid setting.");
                s.values[i]=v;
            }
            if(s.values[3]*s.values[4]!=0||s.values[5]*s.values[6]!=0)throw new Exception("Conflicting modes.");
            s.lut=b.ReadString();
            if(!new[]{"Jupiter.cube","Mars.txt","Saturn.txt","Embedded"}.Contains(s.lut) && (!System.Text.RegularExpressions.Regex.IsMatch(s.lut,@"^[a-zA-Z]:\\.+\.cube$",System.Text.RegularExpressions.RegexOptions.IgnoreCase)))
                throw new Exception("Expected a local .cube LUT.");
            if(project){
                frame=new Frame(b.ReadInt32(),b.ReadInt32());frame.count=count;
                int n=frame.pixels.Length*2;
                if(b.BaseStream.Length-b.BaseStream.Position!=n)throw new Exception("Invalid stack.");
                Buffer.BlockCopy(b.ReadBytes(n),0,frame.pixels,0,n);
            }
        }
        await Render(frame,project?s:Recipe(s),!project);
    }
    async Task Smoke(){
        using(var b=new BinaryWriter(File.Create("test.ser"))){
            b.Write(System.Text.Encoding.ASCII.GetBytes("LUCAM-RECORDER"));
            foreach(int v in new[]{0,0,0,96,96,8,6})b.Write(v);
            b.Write(new byte[136]);
            for(int i=0;i<6;i++)for(int y=0;y<96;y++)for(int x=0;x<96;x++){
                int dx=x-48-i%2,dy=y-48;
                b.Write((byte)(dx*dx+dy*dy<900?115+(x*y+i)%32:0));
            }
        }
        await Open("video.avi",50);
        if(raw.count!=3||raw.valid!=6||raw.w!=96||raw.h!=96)
            throw new Exception("AVI import failed");
        if(raw.pixels[3*(96*18+48)]<=raw.pixels[3*(96*78+48)])
            throw new Exception("Video vertical orientation");
        File.AppendAllText("smoke.log","Media Foundation uncompressed AVI: "+raw.note+Environment.NewLine);
        var six=File.ReadAllBytes("test.ser");
        six[38]=36;
        using(var file=File.Create("auto.ser")){
            file.Write(six,0,178);
            for(int k=0;k<6;k++)file.Write(six,178,six.Length-178);
        }
        autoPick.IsChecked=true;await Open("auto.ser",50);autoPick.IsChecked=false;
        if(raw.count<32||raw.count>36)throw new Exception("Auto selection");
        foreach(int index in new[]{1,2,0}){
            drizzle.SelectedIndex=index;await Open("test.ser",50);
            if(raw.w!=96+48*index||raw.h!=raw.w||raw.scores==null||raw.pixels.Max()==0)
                throw new Exception("Drizzle or quality failed");
        }
        alignment.IsChecked=true;await Open("test.ser",50);alignment.IsChecked=false;
        await Open("test.ser",50);
        if(!raw.note.Contains("Stacked 3 / 6") || !IsVisible || preview.Source==null)throw new Exception(raw.note);
        File.AppendAllText("smoke.log",raw.note+Environment.NewLine);
        sliders[0].Value=60;sliders[1].Value=32;sliders[2].Value=20;sliders[11].Value=70;
        for(int c=0;c<6;c++){
            graph.Channel=c;
            if(graph.Insert(.45f,.62f)!=2)throw new Exception("Insert");
            graph.MoveNode(2,.47f,.6f);
        }
        await Apply();
        var expected=result;
        graph.Channel=0;
        UpdateLayout();
        var capture=new RenderTargetBitmap((int)ActualWidth,(int)ActualHeight,96,96,PixelFormats.Pbgra32);
        capture.Render(this);
        var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(capture));
        using(var file=File.Create("window.png"))png.Save(file);
        if(expected.SequenceEqual(raw.pixels))throw new Exception("Unchanged");
        Save("test.pswin",true);Save("test.ppwin",false);
        await Render(raw,new State(),true);
        await Load("test.ppwin",false);
        if(!result.SequenceEqual(expected))throw new Exception("Preset mismatch");
        await Load("test.pswin",true);
        if(!result.SequenceEqual(expected))throw new Exception("Project mismatch");
        Export("test.tif");
        var image=Frame.Open("test.tif",100);
        if(image.w!=96||image.h!=96||!image.pixels.SequenceEqual(expected))throw new Exception("TIFF mismatch");
        graph.Reset(true);await Apply();
        if(result.SequenceEqual(expected))throw new Exception("Curves inactive");
        await Render(raw,undo.Pop(),false);
        if(!result.SequenceEqual(expected))throw new Exception("Undo curves");
        colorOnly.IsChecked=true;strength.Value=50;
        await Look(0);
        if(current.values[0]!=60||Math.Abs(current.curves[0][3]-.24)>.00001)throw new Exception("Color Only curves");
        strength.Value=100;colorOnly.IsChecked=false;
        // Aggregate reference on this fixture from the 19.6.1 weights and LUT with Apple Accelerate.
        long[] mac={341535441,328915260,305644505,329723692,317219217,321753880,318579742,290944074,274018907,280630785};
        for(int i=0;i<factory.Length;i++){
            await Look(i);
            Save("recipe.ppwin",false);
            var pixels=result;
            await Render(raw,new State(),true);await Load("recipe.ppwin",false);
            if(!result.SequenceEqual(pixels))throw new Exception(titles[i]+" reload");
            long delta=pixels.Sum(x=>(long)x)-mac[i];
            File.AppendAllText("smoke.log",titles[i]+" RGB sum delta vs Accelerate "+delta+Environment.NewLine);
            if(Math.Abs(delta)>mac[i]/1000)throw new Exception("Aggregate mismatch");
        }
        var custom=new State();custom.values[7]=30;
        Cube("custom.cube",custom);
        custom.lut=Path.GetFullPath("custom.cube");custom.values[7]=0;custom.values[11]=100;
        await Render(raw,custom,true);
        if(raw.pixels.SequenceEqual(result))throw new Exception("Custom LUT mismatch");
        var cubePixels=result;Save("embedded.psproj",true);await Load("embedded.psproj",true);
        Assert13(cubePixels.SequenceEqual(result),"3D LUT embedded in shared project");
        colorOnly.IsChecked=false;
        await Look(9);
        if(!raw.pixels.SequenceEqual(result))throw new Exception("Neutral mismatch");
        var region=new State();region.values[0]=100;
        Array.Copy(new float[]{.5f,.5f,.21f,.26f,30,16,.25f,.25f,.75f,.75f,1,1},region.tools,12);
        await Render(raw,region,true);
        if(rendered.PixelWidth!=48||rendered.PixelHeight!=48)throw new Exception("Crop");
        Export("crop.tif");Save("mask.pswin",true);
        var saved=result;
        await Load("mask.pswin",true);
        if(!result.SequenceEqual(saved)||!Frame.Open("crop.tif",100).pixels.SequenceEqual(saved))throw new Exception("Geometry mismatch");
        Export("test.png");Export("test.fits");Export("test.jpg");
        if(!Frame.Open("test.png",100).pixels.SequenceEqual(saved)||Frame.Open("test.jpg",100).w!=48||
            new FileInfo("test.fits").Length%2880!=0||File.ReadAllBytes("test.fits")[0]!=83)throw new Exception("Other exports");
        Assert13(Frame.Open("test.fits",100).pixels.SequenceEqual(result),"16 bit FITS RGB export and reimport");
        var photo=Photo("test.png");
        if(photo.Length!=15)throw new Exception("Photo palette");
        await Smoke13();
        File.AppendAllText("smoke.log","PNG FITS JPEG photo, drizzle, quality, local stack, geometry, six curves, undo, Color Only, factory reload, custom cube, neutral, WPF, Gaussian, LUT, preset, project and RGB48 TIFF OK");
    }
    [STAThread] public static int Main(string[] args){
        bool test=args.Contains("--test");
        try{
            System.Windows.Media.RenderOptions.ProcessRenderMode=System.Windows.Interop.RenderMode.SoftwareOnly;
            var app=new Application();
            var win=new Studio();win.testing=test;
            if(test)win.ContentRendered+=async delegate{
                try{
                    Exception failure=null;
                    try{await win.Smoke();}
                    catch(Exception problem){failure=problem;File.AppendAllText("smoke.log",problem.ToString());}
                    if(failure==null||File.Exists("auto.ser"))await win.Verify19();
                    if(failure!=null)throw failure;
                    app.Shutdown(0);}
                catch(Exception e){File.AppendAllText("smoke.log",e.ToString());app.Shutdown(1);}
            };
            return app.Run(win);
        }catch(Exception e){
            if(test)File.WriteAllText("smoke.log",e.ToString());else MessageBox.Show(e.Message);
            return 1;
        }
    }
}
