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
        var path=new Polyline{Stroke=Ink("#03D4DF"),StrokeThickness=1.6};
        for(int i=0;i<256;i++)path.Points.Add(new Point(i,45-34*raw.scores[i]));
        double cut=255*percent.Value/100;
        var fill=new Polygon{Fill=Ink("#03D4DF")};fill.Points.Add(new Point(0,46));
        foreach(var pt in path.Points)if(pt.X<=cut)fill.Points.Add(pt);
        fill.Points.Add(new Point(cut,46));quality.Children.Add(fill);quality.Children.Add(path);
        if(seq!=null){
            int rank=seq.order[(int)frameIndex.Value-1];
            if(rank>0){double x=255.0*(rank-1)/Math.Max(1,seq.first.valid-1);
                quality.Children.Add(new Line{X1=x,X2=x,Y1=path.Points[(int)x].Y,Y2=46,Stroke=Brushes.White});}
        }
        quality.Children.Add(new Line{Stroke=Brushes.Gold,X1=cut,X2=cut,Y1=0,Y2=46});
    }
    ComboBox target=new ComboBox{ItemsSource=new[]{"Planet / Disk","Lunar Surface"},SelectedIndex=0};
    ComboBox bayer=new ComboBox{ItemsSource=new[]{"Bayer: Auto","Bayer: Mono","Bayer: RGGB","Bayer: GRBG","Bayer: GBRG","Bayer: BGGR"},SelectedIndex=0};
    void BrowseRank(double x){
        if(seq==null)return;
        int n=1+(int)Math.Round(Math.Max(0,Math.Min(1,x/255))*(seq.first.valid-1));
        int f=Array.IndexOf(seq.order,n)+1;
        if(f>0){if(frameIndex.Value==f)ShowIndex();else frameIndex.Value=f;}
    }
    void QualityPanel(){
        control[4].ValueChanged+=delegate{if(maskShape!=null)maskShape.RenderTransform=new RotateTransform(control[4].Value,maskShape.Width/2,maskShape.Height/2);};
        target.SelectionChanged+=delegate{
            bool planet=target.SelectedIndex==0;
            if(!planet){autoPick.IsChecked=false;alignment.IsChecked=false;drizzle.SelectedIndex=0;}
            autoPick.IsEnabled=alignment.IsEnabled=drizzle.IsEnabled=pixfrac.IsEnabled=planet;
        };
        percent.ValueChanged+=delegate{Plot();};
        quality.MouseLeftButtonDown+=delegate(object o,System.Windows.Input.MouseButtonEventArgs e){BrowseRank(e.GetPosition(quality).X);};
    }
    static int[] lower={0,0,0,0,-180,0,0,0,0,0,0,0,50,50,50,-75,-75,-75,1,1,1,0,0,0,0,0,0,0,0,0,2,1,-100,0,1};
    static int[] upper={1,1,1,1,180,65,1,1,1,1,1,1,175,175,175,75,75,75,100,100,100,100,100,100,100,100,100,100,1,100,100,16,100,100,24};
    Slider[] control=new Slider[35];
    CheckBox flipX,flipY,classic;
    Slider black;
    void SyncTools(){
        for(int i=0;i<control.Length;i++)if(control[i]!=null)control[i].Value=current.tools[i];
        flipX.IsChecked=current.tools[10]!=0;flipY.IsChecked=current.tools[11]!=0;
        classic.IsChecked=current.tools[28]!=0;
        for(int i=1;i<22;i++)mixer[i].Value=Math.Round(current.extra[i]*100);
        black.Value=current.extra[0]*10;
    }
    void ReadTools(State s){
        for(int i=0;i<control.Length;i++)if(control[i]!=null)s.tools[i]=(float)control[i].Value;
        s.tools[10]=flipX.IsChecked==true?1:0;s.tools[11]=flipY.IsChecked==true?1:0;
        s.tools[28]=classic.IsChecked==true?1:0;
        for(int i=1;i<22;i++)s.extra[i]=(float)mixer[i].Value/100;
        s.extra[0]=(float)black.Value/10;
    }
    Action<Point> dragStart,dragTo;
    Action dragEnd;
    Shape maskShape;
    Grid region;
    float[] rect;
    bool ellipse;
    Button applyCrop,cropButton;
    void CancelRegion(){
        if(region!=null)viewport.Children.Remove(region);
        dragStart=dragTo=null;dragEnd=null;maskShape=null;cropButton.Content="Crop…";region=null;rect=null;applyMask.IsEnabled=false;applyCrop.Visibility=Visibility.Collapsed;
    }
    Task ClearRegion(bool mask){
        CancelRegion();var s=Read();Array.Clear(s.tools,mask?0:6,4);return Render(raw,s,true);
    }
    Task FinishRegion(){
        if(rect==null)return Task.FromResult(0);
        var s=Read();Array.Copy(rect,0,s.tools,ellipse?0:6,4);CancelRegion();return Render(raw,s,true);
    }
    void BeginRegion(bool mask){
        if(raw==null)return;
        if(region!=null){CancelRegion();return;}
        ellipse=mask;if(!mask)cropButton.Content="Cancel Crop";
        applyCrop.Visibility=mask?Visibility.Collapsed:Visibility.Visible;
        region=new Grid{Background=Brushes.Black};viewport.Children.Add(region);
        var canvas=new Canvas{Width=raw.w,Height=raw.h,ClipToBounds=true,Background=new ImageBrush(raw.Bitmap(raw.pixels))};
        region.Children.Add(new Viewbox{Child=canvas});
        double w=raw.w,h=raw.h;
        Shape border=mask?(Shape)new Ellipse():new Rectangle();
        border.Stroke=Brushes.Gold;border.StrokeThickness=2;
        canvas.Children.Add(border);
        var s=Read();
        Point start=new Point();
        double ox=0,oy=0,ow=0,oh=0;bool move=false,lockX=false,lockY=false;
        border.Fill=Brushes.Transparent;
        border.StrokeThickness=Math.Max(.75,2*w/Math.Max(1,viewport.ActualWidth));
        Action<double,double,double,double> set=(x,y,width,height)=>{
            Canvas.SetLeft(border,x);Canvas.SetTop(border,y);border.Width=width;border.Height=height;
        };
        if(!mask&&s.tools[8]>s.tools[6])set(s.tools[6]*w,s.tools[7]*h,(s.tools[8]-s.tools[6])*w,(s.tools[9]-s.tools[7])*h);
        else set(0,0,0,0);
        if(mask)maskShape=border;


        dragStart=delegate(Point pt){
            start=pt;move=false;
            ox=Canvas.GetLeft(border);oy=Canvas.GetTop(border);ow=border.Width;oh=border.Height;
            if(!mask&&ow>0&&oh>0){
                double tol=Math.Max(2,8*w/Math.Max(1,viewport.ActualWidth));
                bool left=Math.Abs(start.X-ox)<tol,right=Math.Abs(start.X-ox-ow)<tol,top=Math.Abs(start.Y-oy)<tol,bottom=Math.Abs(start.Y-oy-oh)<tol;
                if(start.X>=ox-tol&&start.X<=ox+ow+tol&&start.Y>=oy-tol&&start.Y<=oy+oh+tol){
                    move=!(left||right||top||bottom);
                    if(!move)start=new Point(left?ox+ow:ox,top?oy+oh:oy);
                    lockX=!left&&!right;lockY=!top&&!bottom;
                }else lockX=lockY=false;
            }
        };
        dragTo=delegate(Point p){
            double x=Math.Max(0,Math.Min(p.X,w)),y=Math.Max(0,Math.Min(p.Y,h));
            if(move){set(Math.Max(0,Math.Min(w-ow,ox+x-start.X)),Math.Max(0,Math.Min(h-oh,oy+y-start.Y)),ow,oh);return;}
            if(lockX)x=ox+ow;if(lockY)y=oy+oh;
            Canvas.SetLeft(border,Math.Min(start.X,x));Canvas.SetTop(border,Math.Min(start.Y,y));
            border.Width=Math.Abs(x-start.X);border.Height=Math.Abs(y-start.Y);
            if(mask)border.RenderTransform=new RotateTransform(control[4].Value,border.Width/2,border.Height/2);
        };
        dragEnd=delegate{
            if(!(border.Width>3&&border.Height>3))return;
            float x=(float)(Canvas.GetLeft(border)/w),y=(float)(Canvas.GetTop(border)/h);
            float dx=(float)(border.Width/w),dy=(float)(border.Height/h);
            if(mask)Array.Copy(new[]{x+dx/2,y+dy/2,dx/2,dy/2},s.tools,4);
            else Array.Copy(new[]{x,y,Math.Min(1,x+dx),Math.Min(1,y+dy)},0,s.tools,6,4);
            rect=s.tools.Skip(mask?0:6).Take(4).ToArray();applyMask.IsEnabled=mask;
        };
        canvas.MouseLeftButtonDown+=delegate(object sender,System.Windows.Input.MouseButtonEventArgs e){dragStart(e.GetPosition(canvas));canvas.CaptureMouse();};
        canvas.MouseMove+=delegate(object sender,System.Windows.Input.MouseEventArgs e){if(canvas.IsMouseCaptured)dragTo(e.GetPosition(canvas));};
        canvas.MouseLeftButtonUp+=delegate{canvas.ReleaseMouseCapture();dragEnd();};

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
}
