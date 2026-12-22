using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Input;
using System.Runtime.InteropServices;
using System.Linq;

partial class Studio {
    static float[] Identity(int c){
        return c==5?new float[]{0,.5f,1,.5f}:new float[]{0,0,1,1};
    }
    static float[][] Defaults(){return Enumerable.Range(0,6).Select(Identity).ToArray();}
    static float[][] Copy(float[][] curves){return curves.Select(a=>(float[])a.Clone()).ToArray();}
    [DllImport("Engine.dll")] static extern IntPtr table(int channel,float[] points,int length,[Out]float[] samples);
    sealed class Graph : FrameworkElement {
        public float[][] curves=Defaults();
        int channel,drag=-1;
        const double pad=10;
        public Graph(){Height=250;Focusable=true;}
        public int Channel {get{return channel;}set{channel=value;drag=-1;InvalidateVisual();}}
        public void Reset(bool all){
            if(all)curves=Defaults();else curves[channel]=Identity(channel);
            drag=-1;InvalidateVisual();
        }
        Point Map(double x,double y){return new Point(pad+x*(ActualWidth-2*pad),pad+(1-y)*(ActualHeight-2*pad));}
        protected override void OnRender(DrawingContext dc){
            dc.DrawRectangle(Brushes.Black,null,new Rect(RenderSize));
            var grid=new Pen(Brushes.DarkSlateGray,1);
            for(int i=0;i<=4;i++){
                double q=i*.25;
                dc.DrawLine(grid,Map(0,q),Map(1,q));dc.DrawLine(grid,Map(q,0),Map(q,1));
            }
            dc.DrawLine(new Pen(Brushes.Gray,1),Map(0,channel==5?.5:0),Map(1,channel==5?.5:1));
            var points=curves[channel];
            var samples=new float[4097];
            Check(table(channel,points,points.Length,samples));
            var brush=new[]{Brushes.White,Brushes.Salmon,Brushes.LightGreen,Brushes.DeepSkyBlue,Brushes.Gold,Brushes.Orchid}[channel];
            var pen=new Pen(brush,1.8);
            for(int i=16;i<=4096;i+=16)
                dc.DrawLine(pen,Map((i-16)/4096.0,samples[i-16]),Map(i/4096.0,samples[i]));
            for(int i=0;i<points.Length;i+=2)
                dc.DrawEllipse(Brushes.Black,pen,Map(points[i],points[i+1]),4,4);
        }
        int Hit(Point p){
            var a=curves[channel];
            for(int i=0;i<a.Length;i+=2)if((Map(a[i],a[i+1])-p).Length<=8)return i;
            return -1;
        }
        static float Clamp(float v,float lo,float hi){return Math.Min(hi,Math.Max(lo,v));}
        public void MoveNode(int i,float x,float y){
            var a=curves[channel];bool last=i==a.Length-2;
            a[i]=Clamp(x,i==0?0:a[i-2]+.007f,last?1:a[i+2]-.007f);
            a[i+1]=Clamp(y,i==0||channel==5?0:a[i-1],last||channel==5?1:a[i+3]);
            InvalidateVisual();
        }
        public int Insert(float x,float y){
            var a=curves[channel];
            if(a.Length>=32)return -1;
            for(int i=2;i<a.Length;i+=2){
                if(x<a[i-2]+.007f||x>a[i]-.007f)continue;
                curves[channel]=a.Take(i).Concat(new float[2]).Concat(a.Skip(i)).ToArray();
                MoveNode(i,x,y);return i;
            }
            return -1;
        }
        float X(Point p){return (float)((p.X-pad)/(ActualWidth-2*pad));}
        float Y(Point p){return (float)(1-(p.Y-pad)/(ActualHeight-2*pad));}
        protected override void OnMouseDown(MouseButtonEventArgs e){
            var p=e.GetPosition(this);int i=Hit(p);
            if(e.ChangedButton==MouseButton.Right){
                var a=curves[channel];
                if(i>0&&i<a.Length-2){curves[channel]=a.Take(i).Concat(a.Skip(i+2)).ToArray();InvalidateVisual();}
            }else if(e.ChangedButton==MouseButton.Left){
                drag=i<0?Insert(X(p),Y(p)):i;
                if(drag>=0)CaptureMouse();
            }
        }
        protected override void OnMouseMove(MouseEventArgs e){
            if(drag>=0&&IsMouseCaptured){var p=e.GetPosition(this);MoveNode(drag,X(p),Y(p));}
        }
        protected override void OnMouseUp(MouseButtonEventArgs e){drag=-1;ReleaseMouseCapture();}
    }
    Graph graph=new Graph();
    void CurvePanel(){
        Label("CURVES");
        var channels=new ComboBox{ItemsSource=new[]{"Luminance","Red","Green","Blue","Chroma","Saturation"},SelectedIndex=0};
        channels.SelectionChanged+=delegate{graph.Channel=channels.SelectedIndex;};
        panel.Children.Add(channels);panel.Children.Add(graph);
        var reset=new WrapPanel();panel.Children.Add(reset);
        ButtonFor(reset,"Reset channel",delegate{graph.Reset(false);return System.Threading.Tasks.Task.FromResult(0);});
        ButtonFor(reset,"Reset curves",delegate{graph.Reset(true);return System.Threading.Tasks.Task.FromResult(0);});
    }
}
