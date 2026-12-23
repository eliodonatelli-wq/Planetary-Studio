using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;
using System.Linq;
using System.Threading.Tasks;

partial class Studio {
    Slider pixfrac;
    ComboBox drizzle=new ComboBox{ItemsSource=new[]{"Native 1x","Drizzle 1.5x","Drizzle 2x"},SelectedIndex=0};
    CheckBox alignment=new CheckBox{Content="Local alignment (1x)",Foreground=Brushes.White};
    Canvas quality=new Canvas{Width=256,Height=86,Background=Brushes.Black};
    void Plot(){
        quality.Children.Clear();
        if(raw==null||raw.scores==null)return;
        var path=new Polyline{Stroke=Brushes.LightSkyBlue,StrokeThickness=1.6};
        for(int i=0;i<256;i++)path.Points.Add(new Point(i,84-82*raw.scores[i]));
        double cut=255*percent.Value/100;
        quality.Children.Add(path);
        quality.Children.Add(new Line{Stroke=Brushes.Gold,X1=cut,X2=cut,Y1=0,Y2=86});
    }
    ComboBox target=new ComboBox{ItemsSource=new[]{"Planet / Disk","Lunar Surface"},SelectedIndex=0};
    ComboBox bayer=new ComboBox{ItemsSource=new[]{"Bayer: Auto","Bayer: Mono","Bayer: RGGB","Bayer: GRBG","Bayer: GBRG","Bayer: BGGR"},SelectedIndex=0};
    void QualityPanel(){
        Label("QUALITY  /  ranked best to worst");
        panel.Children.Add(target);panel.Children.Add(bayer);
        panel.Children.Add(quality);
        target.SelectionChanged+=delegate{
            bool planet=target.SelectedIndex==0;
            if(!planet){autoPick.IsChecked=false;alignment.IsChecked=false;drizzle.SelectedIndex=0;}
            autoPick.IsEnabled=alignment.IsEnabled=drizzle.IsEnabled=pixfrac.IsEnabled=planet;
        };
        panel.Children.Add(new TextBlock{Text="Set before Open or Restack",Foreground=Brushes.LightSkyBlue});
        autoPick=Toggle("Auto frame count (32+ valid)");
        percent=ControlFor("Best valid frames (%)",1,100,50);
        percent.ValueChanged+=delegate{Plot();};
        quality.MouseLeftButtonDown+=delegate(object o,System.Windows.Input.MouseButtonEventArgs e){
            percent.Value=Math.Round(e.GetPosition(quality).X*100/255);
        };
        panel.Children.Add(drizzle);
        panel.Children.Add(alignment);
        pixfrac=ControlFor("Pixfrac (%)",25,100,78);
        ButtonFor(panel,"Restack from source",async delegate{
            if(raw==null||raw.source==null)throw new Exception("Open the original capture first.");
            if(MessageBox.Show(this,"Restack replaces the current edits. Continue?","Planetary Studio",MessageBoxButton.YesNo)==MessageBoxResult.Yes)
                await Open(raw.source,(int)percent.Value);
        });
    }
    static int[] lower={0,0,0,0,-180,0,0,0,0,0,0,0,50,50,50,-75,-75,-75,1,1,1,0,0,0,0,0,0,0,0};
    static int[] upper={1,1,1,1,180,65,1,1,1,1,1,1,175,175,175,75,75,75,100,100,100,100,100,100,100,100,100,100,1};
    Slider[] control=new Slider[29];
    CheckBox flipX,flipY,classic;
    Slider black;
    CheckBox Toggle(string text){
        var box=new CheckBox{Content=text,Foreground=Brushes.White,Margin=new Thickness(0,4,0,4)};
        panel.Children.Add(box);return box;
    }
    void AdvancedPanel(){
        Label("MASK AND CROP");
        var row=new WrapPanel();panel.Children.Add(row);
        ButtonFor(row,"Draw detail mask",async delegate{await Region(true);});
        ButtonFor(row,"Draw crop",async delegate{await Region(false);});
        ButtonFor(row,"Clear mask",async delegate{var s=Read();Array.Clear(s.tools,0,4);await Render(raw,s,true);});
        ButtonFor(row,"Clear crop",async delegate{var s=Read();Array.Clear(s.tools,6,4);await Render(raw,s,true);});
        control[4]=ControlFor("Mask angle",-180,180,0);
        control[5]=ControlFor("Feather (%)",0,65,16);
        flipX=Toggle("Flip horizontal");flipY=Toggle("Flip vertical");
        Label("DETAIL AND FINISH");
        black=ControlFor("Black point (0.1%)",0,120,0);
        classic=Toggle("Classic wavelets");
        string[] options={"Fine radius","Medium radius","Coarse radius","Fine center","Medium center","Coarse center","Fine sharp (0.01)","Medium sharp (0.01)","Coarse sharp (0.01)","Fine noise","Medium noise","Coarse noise","Final sharpening","Final masking","Limb protection","Wiener mix"};
        for(int i=12;i<=27;i++)control[i]=ControlFor(options[i-12],lower[i],upper[i],(int)current.tools[i]);
    }
    void SyncTools(){
        for(int i=0;i<29;i++)if(control[i]!=null)control[i].Value=current.tools[i];
        flipX.IsChecked=current.tools[10]!=0;flipY.IsChecked=current.tools[11]!=0;
        classic.IsChecked=current.tools[28]!=0;
        for(int i=1;i<22;i++)mixer[i].Value=current.extra[i]*100;
        black.Value=current.extra[0]*10;
    }
    void ReadTools(State s){
        for(int i=0;i<29;i++)if(control[i]!=null)s.tools[i]=(float)control[i].Value;
        s.tools[10]=flipX.IsChecked==true?1:0;s.tools[11]=flipY.IsChecked==true?1:0;
        s.tools[28]=classic.IsChecked==true?1:0;
        for(int i=1;i<22;i++)s.extra[i]=(float)mixer[i].Value/100;
        s.extra[0]=(float)black.Value/10;
    }
    async Task Region(bool mask){
        if(raw==null)throw new Exception("Open an image first.");
        double scale=Math.Min((SystemParameters.WorkArea.Width*.75)/raw.w,(SystemParameters.WorkArea.Height*.7)/raw.h);
        double w=raw.w*scale,h=raw.h*scale;
        var canvas=new Canvas{Width=w,Height=h,ClipToBounds=true,Background=new ImageBrush(raw.Bitmap(raw.pixels))};
        var dialog=new Window{Title=mask?"Drag ellipse on original stack":"Drag crop on original stack",SizeToContent=SizeToContent.WidthAndHeight,
            ResizeMode=ResizeMode.NoResize,WindowStartupLocation=WindowStartupLocation.CenterOwner,Owner=this,Content=canvas};
        Shape border=mask?(Shape)new Ellipse():new Rectangle();
        border.Stroke=Brushes.Gold;border.StrokeThickness=2;
        canvas.Children.Add(border);
        var s=Read();
        Point start=new Point();
        canvas.MouseLeftButtonDown+=delegate(object sender,System.Windows.Input.MouseButtonEventArgs e){
            start=e.GetPosition(canvas);canvas.CaptureMouse();
        };
        canvas.MouseMove+=delegate(object sender,System.Windows.Input.MouseEventArgs e){
            if(!canvas.IsMouseCaptured)return;
            var p=e.GetPosition(canvas);
            double x=Math.Max(0,Math.Min(p.X,w)),y=Math.Max(0,Math.Min(p.Y,h));
            Canvas.SetLeft(border,Math.Min(start.X,x));Canvas.SetTop(border,Math.Min(start.Y,y));
            border.Width=Math.Abs(x-start.X);border.Height=Math.Abs(y-start.Y);
            if(mask)border.RenderTransform=new RotateTransform(s.tools[4],border.Width/2,border.Height/2);
        };
        canvas.MouseLeftButtonUp+=delegate{
            canvas.ReleaseMouseCapture();
            if(!(border.Width>3&&border.Height>3))return;
            float x=(float)(Canvas.GetLeft(border)/w),y=(float)(Canvas.GetTop(border)/h);
            float dx=(float)(border.Width/w),dy=(float)(border.Height/h);
            if(mask)Array.Copy(new[]{x+dx/2,y+dy/2,dx/2,dy/2},s.tools,4);
            else Array.Copy(new[]{x,y,Math.Min(1,x+dx),Math.Min(1,y+dy)},0,s.tools,6,4);
            dialog.DialogResult=true;
        };
        if(dialog.ShowDialog()==true)await Render(raw,s,true);
    }
    CheckBox autoPick;
    Slider[] mixer=new Slider[29];
    [System.Runtime.InteropServices.DllImport("Engine.dll",ExactSpelling=true,CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
    static extern IntPtr writeFits(string path,int w,int h,int count,ushort[] data);
    [System.Runtime.InteropServices.DllImport("Engine.dll")]
    static extern IntPtr referencePhoto(byte[] data,int count,[System.Runtime.InteropServices.Out]float[] colors);
    static float[] Photo(string path){
        using(var stream=System.IO.File.OpenRead(path)){
            var src=System.Windows.Media.Imaging.BitmapDecoder.Create(stream,System.Windows.Media.Imaging.BitmapCreateOptions.PreservePixelFormat,
                System.Windows.Media.Imaging.BitmapCacheOption.OnLoad).Frames[0];
            double scale=Math.Min(1,512.0/Math.Max(src.PixelWidth,src.PixelHeight));
            var small=new System.Windows.Media.Imaging.TransformedBitmap(src,new ScaleTransform(scale,scale));
            var bitmap=new System.Windows.Media.Imaging.FormatConvertedBitmap(small,PixelFormats.Bgra32,null,0);
            byte[] data=new byte[bitmap.PixelWidth*bitmap.PixelHeight*4];
            bitmap.CopyPixels(data,bitmap.PixelWidth*4,0);
            float[] colors=new float[15];Check(referencePhoto(data,data.Length/4,colors));
            return colors;
        }
    }
    void MoreColor(){
        var row=new WrapPanel();panel.Children.Add(row);
        foreach(string name in new[]{"Jupiter.cube","Saturn.txt","Mars.txt"}){
            string file=name;
            ButtonFor(row,System.IO.Path.GetFileNameWithoutExtension(file),async delegate{
                var s=Read();s.lut=file;s.values[11]=100;await Render(raw,s,true);
            });
        }
        ButtonFor(panel,"Reference from planet photo",async delegate{
            string file=Pick("Planet on dark sky|*.png;*.tif;*.tiff;*.jpg;*.jpeg;*.bmp",false);
            if(file==null)return;
            var s=Read();Array.Copy(Photo(file),0,s.extra,30,15);
            s.lut="Embedded";s.values[11]=100;await Render(raw,s,true);
        });
        Label("COLOR MIXER");
        int i=1;
        foreach(string band in new[]{"Red","Orange","Yellow","Green","Cyan","Blue","Magenta"})
            foreach(string axis in new[]{"hue","saturation","brightness"})mixer[i++]=ControlFor(band+" "+axis,-100,100,0);
    }
}
