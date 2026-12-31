using System;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Linq;
partial class Studio {
    [DllImport("Engine.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern IntPtr previewFrame(string path,int bayer,int index,int w,int h,[Out]ushort[] output);
    class Sequence:IDisposable {
        public string original,path;
        public int[] order;
        public double[] cache;
        public long stamp;
        public void Verify(){if(File.GetLastWriteTimeUtc(path).Ticks!=stamp)throw new IOException("Capture changed. Import it again.");}
        public int pattern,surface,depth;
        public Frame first;
        public void Dispose(){if(original!=path&&path!=null)File.Delete(path);}
        public Frame At(int n){
            var f=new Frame(first.w,first.h);
            Check(previewFrame(path,pattern,n,f.w,f.h,f.pixels));return f;
        }
        public int Rank(bool automatic){
            int[] m={first.w,first.h,0,0,order.Length,0,0};
            Verify();
            Check(analyze(path,automatic?0:50,m,first.pixels,1,.78f,0,first.scores,surface,pattern,order,cache,first.valid,order.Length));
            first.valid=m[3];return m[2];
        }
        public static Sequence ReadFile(string file,int b,int mode){
            var seq=new Sequence{original=file,path=file,pattern=b,surface=mode};
            try{
                if(!file.EndsWith(".ser",StringComparison.OrdinalIgnoreCase)){
                    seq.path=System.IO.Path.GetTempFileName();Check(video(file,seq.path));if(!file.EndsWith(".avi",StringComparison.OrdinalIgnoreCase))seq.pattern=0;
                }
                int[] m=new int[7],meta=new int[2];
                Check(analyze(seq.path,50,m,null,1,.78f,0,null,mode,seq.pattern,meta));
                seq.depth=meta[1];seq.order=new int[meta[0]];seq.stamp=File.GetLastWriteTimeUtc(seq.path).Ticks;seq.cache=new double[checked(6*meta[0])];
                seq.first=new Frame(m[0],m[1]){scores=new float[256],source=file};
                seq.Rank(false);Check(previewFrame(seq.path,seq.pattern,0,m[0],m[1],seq.first.pixels));
                return seq;
            }catch{seq.Dispose();throw;}
        }
    }
    Sequence seq;
    Slider frameIndex=new Slider{Minimum=1,Maximum=1,Value=1,IsSnapToTickEnabled=true};
    TextBlock filename=Txt(""),rankText=Txt(""),total=Txt(""),fractionText=Txt("");
    TextBox frameBox=Number(),keepBox=Number();
    Button showFrame,stackButton,saveStack;
    bool frameMode;
    static TextBox Number(){return new TextBox{Width=54,Height=23,Background=Ink("#202020"),BorderBrush=Ink("#414141"),Foreground=Brushes.White,TextAlignment=TextAlignment.Right,Padding=new Thickness(3)};}
    void Forget(){if(seq!=null)seq.Dispose();seq=null;frameMode=false;}
    async Task Import(string path){
        int pattern=bayer.SelectedIndex,mode=target.SelectedIndex;
        status.Text="Reading and ranking frames…";
        if(!new[]{".ser",".avi",".mov",".wmv",".mp4",".m4v"}.Contains(System.IO.Path.GetExtension(path).ToLowerInvariant())){
            await Open(path,50);Forget();Reflect();return;
        }
        var next=await Task.Run(()=>Sequence.ReadFile(path,pattern,mode));
        Forget();seq=next;frameMode=true;frameIndex.Maximum=seq.order.Length;frameIndex.Value=1;
        percent.IsSnapToTickEnabled=false;percent.Minimum=100.0/seq.first.valid;percent.Value=50;
        await Render(seq.first,new State(),false);ShowIndex();
    }
    int Kept(){return seq==null?0:Math.Max(1,(int)Math.Round(seq.first.valid*percent.Value/100));}
    void ShowIndex(){
        if(seq==null)return;
        int i=(int)frameIndex.Value-1;
        var f=seq.At(i);if(editor!=null)editor.Surface.Visibility=Visibility.Hidden;frameMode=true;preview.Source=f.Bitmap(f.pixels);Info();
    }
    void Info(){
        if(seq==null)return;
        int n=(int)frameIndex.Value,r=seq.order[n-1],k=Kept();
        frameBox.Text=n.ToString();total.Text="/ "+seq.order.Length;
        keepBox.Text=k.ToString();fractionText.Text=(100.0*k/seq.first.valid).ToString("0.#")+"% · of "+seq.first.valid;
        skipped.Text="Skipped · "+seq.order.Count(x=>x==-1)+" decode · "+seq.order.Count(x=>x==-2)+" stripes";rankText.Text=(r<=0?"Invalid":"Rank "+r+" of "+seq.first.valid)+"  ·  Frame "+n+"  ·  "+(r>0&&r<=k?"included":"excluded");
        showFrame.Content=frameMode?"Show Stack":"Show Frame";
        showFrame.IsEnabled=raw!=seq.first;Plot();
    }
    async Task CalculateStack(){
        if(seq==null)return;cancelStack(0);if(startMode.SelectedIndex>0&&seq.surface==0){align.SelectedIndex=0;drizzle.SelectedIndex=2;}
        var file=seq.path;var k=Kept();int mode=seq.surface,b=seq.pattern,local=alignment.IsChecked==true?1:0;
        float scale=1+.5f*drizzle.SelectedIndex,frac=(float)pixfrac.Value/100;
        var timer=System.Diagnostics.Stopwatch.StartNew();status.Text="Stacking…";
        seq.Verify();var f=await Task.Run(()=>Frame.Stack(file,-k,scale,frac,local,mode,b,seq));
        f.source=seq.original;f.note=(local==1?"Local":"Global")+" stack · "+timer.Elapsed.TotalSeconds.ToString("0.00")+" s";
        var style=new State();style.opt[0]=mode;StartMode(style,startMode.SelectedIndex);await Render(f,style,false);
    }
    void Numbers(TextBox box,Action<int> change){
        Action commit=delegate{int n;if(int.TryParse(box.Text,out n)&&seq!=null)change(n);Info();};
        box.LostFocus+=delegate{commit();};box.KeyDown+=delegate(object o,System.Windows.Input.KeyEventArgs e){if(e.Key==System.Windows.Input.Key.Enter)commit();};
    }
}
