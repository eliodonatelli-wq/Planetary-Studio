using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Input;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using D=System.Collections.Generic.Dictionary<string,object>;
partial class Studio {
 [DllImport("Engine.dll")]static extern IntPtr autoRGB(int w,int h,ushort[] data,float scale,[Out]double[] shift);
 [DllImport("Engine.dll")]static extern void cancelStack(int x);
 [DllImport("Engine.dll")]static extern IntPtr touch([In,Out]int[] dims,ushort[] data,[Out]ushort[] dst,int capacity,double[] opt,byte[] masks,int length,double[] controls,double[] strokes,int count,int mode,[In,Out]double[] stats);
 static double[] Defaults19(){var a=new double[38];a[9]=100;a[10]=1;a[21]=100;a[22]=20;return a;}
 static double[] DBDefault(){return new double[]{0,2,55,1.5,100,100,0,100,2,60,100};}
 partial class State {
  public double[] opt=Defaults19(),db=DBDefault();
  public byte[] family;
  public string regionKey="";
  public List<double[]> paths=new List<double[]>();
  public string geometry(){return string.Join("/",tools.Skip(6).Take(6).Select(x=>x.ToString("R",System.Globalization.CultureInfo.InvariantCulture)))+"/"+opt[7].ToString("R",System.Globalization.CultureInfo.InvariantCulture);}
  public void AddStroke(List<Point> pts){
   if(pts.Count==0)return;
   if(paths.Count>0&&geometry()!=regionKey)throw new Exception("Restore orientation or clear strokes");
   regionKey=geometry();paths.Add(db.Concat(new[]{(double)pts.Count}).Concat(pts.SelectMany(p=>new[]{p.X,p.Y})).ToArray());
  }
 }
 static ushort[] FinishPixels(State s,int[] dim,ushort[] data,int mode,double[] stats){
  if(mode==6)return data;
  var o=(double[])s.opt.Clone();o[18]=s.tools[10];o[19]=s.tools[11];
  if(s.paths.Count>0&&s.regionKey!=s.geometry())throw new Exception("Clear Dodge & Burn or restore the original geometry.");
  if(mode==0&&s.paths.Count==0&&o[7]==0&&o[18]==0&&o[19]==0&&o[20]==0&&o.Skip(8).Take(10).SequenceEqual(Defaults19().Skip(8).Take(10)))return data;
  double a=o[7]*Math.PI/180;
  int width=(int)Math.Ceiling(Math.Abs(Math.Cos(a))*dim[0]+Math.Abs(Math.Sin(a))*dim[1])+1;
  int height=(int)Math.Ceiling(Math.Abs(Math.Sin(a))*dim[0]+Math.Abs(Math.Cos(a))*dim[1])+1;
  if((long)width*height>70000000)throw new Exception("Reduce crop or rotation");
  var output=new ushort[checked(width*height*3)];
  var paths=s.paths.SelectMany(p=>p).ToArray();
  Check(touch(dim,data,output,output.Length,o,s.family,s.family==null?0:s.family.Length,s.db,paths,paths.Length,mode,stats));
  Array.Resize(ref output,dim[0]*dim[1]*3);return output;
 }
 static ushort[] Stage(Frame f,State s,int[] dim,int mode,double[] stats=null){
  lock(renderLock)return RenderPixels(f,s,dim,0,mode,stats);
 }
 static double[] Stats(Frame f,State s,int mode,double x=0,double y=0){
  var d=new int[2];var a=new double[256];a[0]=x;a[1]=y;Stage(f,s,d,mode,a);return a;
 }
 static void AnalyzeFamilies(Frame f,State s){
  var dim=new int[2];var data=Stage(f,s,dim,6);
  var file=Path.GetTempFileName();var dir=AppDomain.CurrentDomain.BaseDirectory;
  try{
   using(var fs=File.Create(file)){var bytes=Bytes(data);fs.Write(bytes,0,dim[0]*dim[1]*6);}
   var start=new System.Diagnostics.ProcessStartInfo(Path.Combine(dir,@"runtime\python.exe"),"-I -B \""+Path.Combine(dir,"analyze.py")+"\" \""+file+"\" "+dim[0]+" "+dim[1]){UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=dir};
   using(var p=System.Diagnostics.Process.Start(start)){p.WaitForExit();if(p.ExitCode!=0)throw new Exception("Color analysis failed");}
   var b=File.ReadAllBytes(file+".out");int n=b[0];if(n<1||n>7||b.Length!=1+3*n+dim[0]*dim[1]*(n+2))throw new Exception("Invalid family data");
   s.family=b;Array.Clear(s.opt,24,14);s.opt[20]=1;
  }finally{File.Delete(file);File.Delete(file+".out");}
 }
 ComboBox subject=Options("Planet","Lunar Surface"),profile=Options("Strong","Detail"),startMode=Options("Manual","Auto A","Auto B");
 Dictionary<int,Slider> tune=new Dictionary<int,Slider>();
 Dictionary<int,Slider> paint=new Dictionary<int,Slider>();
 ComboBox implement=Options("Dodge","Burn","Eraser"),protect=Options("Free","Luma mask","Balanced"),dbView=Options("Before","After","Mask");
 void BrushView(){
  if(raw==null||frameMode||!tools.ContainsKey("Dodge & Burn")||!tools["Dodge & Burn"].IsVisible)return;
  int mode=dbView.SelectedIndex;
  if(mode==1){preview.Source=rendered;return;}
  int[] dims=new int[2];var a=Stage(raw,current,dims,mode==0?1:2);
  preview.Source=BitmapSource.Create(dims[0],dims[1],96,96,PixelFormats.Rgb48,null,a,dims[0]*6);
 }
 StackPanel familiesPanel=new StackPanel();
 CheckBox enabledFamilies=new CheckBox{Content="Apply",Foreground=white};
 Slider rotate;
 bool pickWB;
 List<Point> painting;
 static void StartMode(State s,int mode){if(mode==0)return;s.opt[0]=mode-1;s.opt[6]=mode==1?0:1920;s.values[3]=mode==1?1920:1280;s.values[4]=0;}
 void Sync19(){
  subject.SelectedIndex=(int)current.opt[0];profile.SelectedIndex=(int)current.opt[1];
  foreach(var k in tune)k.Value.Value=current.opt[k.Key];
  foreach(var k in paint)k.Value.Value=current.db[k.Key];
  implement.SelectedIndex=(int)current.db[0];protect.SelectedIndex=(int)current.db[1];
  enabledFamilies.IsChecked=current.opt[20]!=0;
  if(lastFamily!=current.family)RebuildFamilies();
 }
 byte[] lastFamily;
 void RebuildFamilies(){
  familiesPanel.Children.Clear();lastFamily=current.family;
  foreach(int i in tune.Keys.Where(i=>i>=24).ToArray())tune.Remove(i);
  if(lastFamily==null)return;
  int n=lastFamily[0];var map=FamilyMap(current,rendered.PixelWidth,rendered.PixelHeight);
  if(map!=null)familiesPanel.Children.Add(new Image{Source=map,Height=138});
  for(int j=0;j<n;j++){
   var chip=Txt("●   "+(j+1),14,new SolidColorBrush(Color.FromRgb(lastFamily[1+j*3],lastFamily[2+j*3],lastFamily[3+j*3])));
   familiesPanel.Children.Add(Row(29,"46 * *",chip,Tune(24+j*2,"Hue",-180,180,1),Tune(25+j*2,"Sat",-100,200,1)));
  }
 }
 static BitmapSource FamilyMap(State s,int w,int h){
  byte[] f=s.family;if(f==null)return null;int n=f[0];if(1+n*3+w*h*(n+2)!=f.Length)return null;
  byte[] palette={56,143,250,51,214,171,255,189,61,242,74,43,173,108,255,242,110,193,182,226,67};
  byte[] px=new byte[w*h*3];
  for(int i=0;i<w*h;i++)for(int k=0;k<3;k++){int sum=0;for(int j=0;j<n;j++)sum+=palette[3*j+k]*f[1+n*3+n*i+j];px[3*i+k]=(byte)Math.Min(255,(sum+127)/255);}
  return BitmapSource.Create(w,h,96,96,PixelFormats.Rgb24,null,px,w*3);
 }
 FrameworkElement Tune(int k,string label,double lo,double hi,double step,bool db=false){
  var a=Knob(lo,hi,db?current.db[k]:current.opt[k]);a.TickFrequency=step;
  (db?paint:tune)[k]=a;a.ValueChanged+=delegate{Changed();};
  a.PreviewMouseDoubleClick+=delegate(object o,MouseButtonEventArgs e){a.Value=db?DBDefault()[k]:Defaults19()[k];e.Handled=true;};
  return Line(label,a,v=>v.ToString("0.##"),k>=24?31:92);
 }
 async Task Change19(Action<State> fn){var s=Read();fn(s);await Render(raw,s,true);}
 void Read19(State s){
  foreach(var k in tune)s.opt[k.Key]=k.Value.Value;
  foreach(var k in paint)s.db[k.Key]=k.Value.Value;
  s.opt[1]=profile.SelectedIndex;s.opt[20]=enabledFamilies.IsChecked==true?1:0;
  s.db[0]=implement.SelectedIndex;s.db[1]=protect.SelectedIndex;
 }
 void Panels19(){
  profile.SelectionChanged+=delegate{Changed();};implement.SelectionChanged+=delegate{Changed();};protect.SelectionChanged+=delegate{Changed();};enabledFamilies.Click+=delegate{Changed();};
  subject.SelectionChanged+=delegate{if(syncing||raw==null)return;int n=subject.SelectedIndex;if(n==current.opt[0])return;
    Execute(()=>Change19(s=>{double old=s.values[3];s.values[3]=(int)s.opt[6];s.opt[6]=old;s.opt[0]=n;}));};
  startMode.SelectionChanged+=delegate{if(syncing||startMode.SelectedIndex==0)return;align.SelectedIndex=0;drizzle.SelectedIndex=2;
    if(seq!=null&&raw!=null&&raw.w==2*seq.first.w&&!frameMode)Execute(()=>Change19(s=>StartMode(s,startMode.SelectedIndex)));};
  var angle=Tune(7,"Rotate",-180,180,.01);rotate=tune[7];
  Register("Rotate",390,Col(angle,Row(32,"* * *",Btn("−90°",()=>rotate.Value=Math.IEEERemainder(rotate.Value-90,360)),Btn("Reset",()=>rotate.Value=0),Btn("+90°",()=>rotate.Value=Math.IEEERemainder(rotate.Value+90,360)))));
  Register("RGB Align",380,Col(Txt("Stack pixels · +right / +down · G fixed"),Tune(2,"Red X",-12,12,.01),Tune(3,"Red Y",-12,12,.01),Tune(4,"Blue X",-12,12,.01),Tune(5,"Blue Y",-12,12,.01),Row(32,"* *",Do("Reset",()=>Change19(s=>Array.Clear(s.opt,2,4))),Do("Auto",()=>Change19(AutoRGB)))));
  Register("Color Families",480,Col(Row(32,"* *",Do("Analyze",()=>Change19(s=>AnalyzeFamilies(raw,s))),enabledFamilies),familiesPanel,Tune(21,"Amount",0,100,1),Tune(22,"Softness",0,100,1),Tune(23,"Limb Correction",0,100,1),Do("Reset All",()=>Change19(s=>Array.Copy(Defaults19(),21,s.opt,21,17)))));
  var panel=Col(Head("LEVELS"),Do("Auto Levels",()=>Change19(s=>Array.Copy(Stats(raw,s,4),0,s.opt,8,10))));
  string[] names={"Black","White","Gamma","Exposure","Contrast","Highlights","Shadows","Saturation","Temperature","Tint"};
  for(int i=0;i<10;i++){if(i==3||i==7)panel.Children.Add(Head(i==3?"TONE":"COLOR"));
    panel.Children.Add(Tune(8+i,names[i],new double[]{0,1,.25,-2,-100,-100,-100,-100,-100,-100}[i],new double[]{99,100,4,2,100,100,100,100,100,100}[i],i<4?.01:.1));}
  panel.Children.Add(Row(32,"* *",Btn("White Balance",()=>pickWB=true),Do("Reset",()=>Change19(s=>Array.Copy(Defaults19(),8,s.opt,8,10)))));
  Register("Levels · Tone · Color",390,panel);
  var brush=Col(Row(32,"*",Seg(implement)),Row(32,"*",Seg(protect)));
  string[] labels={"Radius","Opacity","Erase opacity","Softness","Min Luma","Max Luma","Blur","Mix","Chroma"};
  for(int i=2;i<=10;i++)brush.Children.Add(Tune(i,labels[i-2],i==2||i==4?1:i==3?.1:0,i==2?750:i==3?12:i==8?60:100,i==3?.1:1,true));
  brush.Children.Add(Row(32,"* *",Do("Undo Stroke",()=>Change19(UndoStroke)),Do("Clear",()=>Change19(s=>s.paths.Clear()))));
  dbView.SelectedIndex=1;
  brush.Children.Add(Row(32,"*",Seg(dbView)));
  brush.Children.Add(Do("Reset Mix",()=>Change19(s=>s.db[9]=60)));
  Register("Dodge & Burn",396,brush);
  dbView.SelectionChanged+=delegate{BrushView();};
  tools["Dodge & Burn"].IsVisibleChanged+=delegate{if(!tools["Dodge & Burn"].IsVisible){dbView.SelectedIndex=1;if(raw!=null&&!frameMode)preview.Source=rendered;}};

  preview.MouseLeftButtonDown+=delegate(object sender,MouseButtonEventArgs e){
   if(raw==null||frameMode)return;Point p=PhotoPoint(e);
   if(pickWB){pickWB=false;e.Handled=true;Execute(()=>Change19(s=>PickWB(s,p)));return;}
   if(!tools["Dodge & Burn"].IsVisible)return;
   if(dbView.SelectedIndex!=1)return;painting=new List<Point>{p};preview.CaptureMouse();e.Handled=true;};
  preview.MouseMove+=delegate(object sender,MouseEventArgs e){if(painting!=null&&painting.Count<4096)painting.Add(PhotoPoint(e));};
  preview.MouseLeftButtonUp+=delegate{if(painting==null)return;var pts=painting;painting=null;preview.ReleaseMouseCapture();Execute(()=>Change19(s=>s.AddStroke(pts)));};
 }
 static void UndoStroke(State s){if(s.paths.Count>0)s.paths.RemoveAt(s.paths.Count-1);}
 void AutoRGB(State s){var v=new double[4];Check(autoRGB(raw.w,raw.h,raw.pixels,seq==null?1:raw.w/(float)seq.first.w,v));v.CopyTo(s.opt,2);}
 Point PhotoPoint(MouseEventArgs e){var p=e.GetPosition(preview);return new Point(Math.Max(0,Math.Min(1,p.X/preview.ActualWidth)),Math.Max(0,Math.Min(1,p.Y/preview.ActualHeight)));}
 void PickWB(State s,Point p){var dim=new int[2];Stage(raw,s,dim,6);double a=s.opt[7]*Math.PI/180,x=(p.X-.5)*rendered.PixelWidth,y=(p.Y-.5)*rendered.PixelHeight;
  double u=x*Math.Cos(a)+y*Math.Sin(a),v=-x*Math.Sin(a)+y*Math.Cos(a);
  Array.Copy(Stats(raw,s,5,dim[0]*.5+(s.tools[10]>0?-u:u),dim[1]*.5+(s.tools[11]>0?-v:v)),0,s.opt,8,10);}
}
