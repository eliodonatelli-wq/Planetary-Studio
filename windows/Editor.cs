using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Threading.Tasks;

partial class Studio {
    sealed class LayerEditor : Window {
        readonly Frame frame;
        public State state;
        Layer Current {get{return state.layers[state.active];}}
        Stack<State> history=new Stack<State>();
        StackPanel side=new StackPanel{Width=275,Margin=new Thickness(10)};
        ComboBox list=new ComboBox(),kind=new ComboBox{ItemsSource=new[]{"Automatic Color","Manual Brush"}};
        public ComboBox view=new ComboBox{ItemsSource=new[]{"Result","Sample","Mask","Mask overlay"},SelectedIndex=3};
        ComboBox tool=new ComboBox();
        CheckBox enabled,invert,luma;
        Slider size,soft,opacity;
        Slider[] controls=new Slider[17];
        Grid stage=new Grid{Background=Brushes.Black};
        Image image=new Image{Stretch=Stretch.Uniform};
        Canvas overlay=new Canvas{IsHitTestVisible=false,ClipToBounds=true};
        Ellipse cursor=new Ellipse{Stroke=Brushes.Red,StrokeThickness=1.5,Visibility=Visibility.Hidden};
        TextBlock message=new TextBlock{TextWrapping=TextWrapping.Wrap,Foreground=Brushes.LightBlue};
        bool loading,dirty,working,closed,adjusting;
        Stroke stroke;
        Point last,adjust;
        int w,h;
        ushort[] sample;
        public LayerEditor(Frame f,State s){
            frame=f;state=s;state.Upgrade();
            if(s.layers.Count==0)s.layers.Add(new Layer());
            Title="Selective Color";Background=new SolidColorBrush(Color.FromRgb(24,31,43));Foreground=Brushes.White;
            Width=Math.Min(1180,SystemParameters.WorkArea.Width);Height=Math.Min(920,SystemParameters.WorkArea.Height);
            WindowStartupLocation=WindowStartupLocation.CenterOwner;
            var dock=new DockPanel();Content=dock;
            var actions=new WrapPanel{Margin=new Thickness(6)};
            DockPanel.SetDock(actions,Dock.Top);dock.Children.Add(actions);
            var scroller=new ScrollViewer{Content=side,VerticalScrollBarVisibility=ScrollBarVisibility.Auto};
            DockPanel.SetDock(scroller,Dock.Right);dock.Children.Add(scroller);
            dock.Children.Add(stage);stage.Children.Add(image);stage.Children.Add(overlay);overlay.Children.Add(cursor);
            Btn(actions,"Add",delegate{
                if(state.layers.Count>=32)return;
                Remember();state.layers.Add(new Layer());state.active=state.layers.Count-1;Refresh();
            });
            Btn(actions,"Delete",delegate{
                Remember();state.layers.RemoveAt(state.active);
                if(state.layers.Count==0)state.layers.Add(new Layer());
                state.active=Math.Min(state.active,state.layers.Count-1);Refresh();
            });
            Btn(actions,"Clear brush",delegate{Remember();Current.alpha=null;Refresh();});
            Btn(actions,"Undo",delegate{if(history.Count>0){state=history.Pop();Refresh();}});
            Btn(actions,"Apply",delegate{DialogResult=true;});Btn(actions,"Cancel",delegate{DialogResult=false;});
            Label("SELECTION");side.Children.Add(list);side.Children.Add(kind);
            enabled=Box("Enabled",1);invert=Box("Invert",2);luma=Box("By luminance",3);
            Label("VIEW  /  TOOL");side.Children.Add(view);side.Children.Add(tool);
            size=Range("Size (px)",4,180,44);soft=Range("Softness (%)",0,100,45);opacity=Range("Opacity (%)",0,100,100);
            side.Children.Add(message);
            Label("CORRECTION");
            string[] titles={"Hue range","Feather","Min luminance","Max luminance","Hue shift","Saturation","Brightness","Temperature","Tint"};
            foreach(int i in new[]{12,13,14,15,16,8,9,10,11}){
                int k=i;
                controls[i]=Range(titles[i-8],i==8?4:i==12?-60:i>12?-100:0,i==8?180:i==12?60:100,0);
                controls[i].ValueChanged+=delegate{if(!loading){Current.v[k]=(float)controls[k].Value/(k>=13?100:1);Schedule();}};
            }
            list.SelectionChanged+=delegate{if(!loading&&list.SelectedIndex>=0){state.active=list.SelectedIndex;Refresh();}};
            kind.SelectionChanged+=delegate{
                if(loading)return;
                Remember();Current.v[0]=kind.SelectedIndex;Current.v[2]=0;Current.alpha=null;Refresh();
            };
            view.SelectionChanged+=delegate{if(!loading)Schedule();};
            tool.SelectionChanged+=delegate{
                if(!loading&&tool.SelectedIndex==0&&!Current.Manual){view.SelectedIndex=1;Schedule();}
                CursorAt(Mouse.GetPosition(stage));
            };
            stage.MouseDown+=Down;stage.MouseMove+=Move;
            stage.MouseUp+=delegate{Finish();};stage.LostMouseCapture+=delegate{Finish();};
            stage.MouseLeave+=delegate{cursor.Visibility=Visibility.Hidden;};
            stage.MouseWheel+=delegate(object o,MouseWheelEventArgs e){
                if(Shift){AdjustOpacity(e.Delta);e.Handled=true;CursorAt(e.GetPosition(stage));}
            };
            PreviewKeyDown+=delegate{CursorAt(Mouse.GetPosition(stage));};
            PreviewKeyUp+=delegate{CursorAt(Mouse.GetPosition(stage));};
            Deactivated+=delegate{Finish();cursor.Visibility=Visibility.Hidden;};
            Closed+=delegate{closed=true;Finish();};Refresh();
        }
        void Btn(Panel bar,string name,Action run){
            var b=new Button{Content=name,Padding=new Thickness(12,6,12,6),Margin=new Thickness(3)};
            b.Click+=delegate{run();};bar.Children.Add(b);
        }
        TextBlock Label(string text){
            var t=new TextBlock{Text=text,Margin=new Thickness(0,6,0,3),Foreground=Brushes.LightSkyBlue};
            side.Children.Add(t);return t;
        }
        Slider Range(string label,int lo,int hi,int start){
            var t=Label(label+"   "+start);
            var s=new Slider{Minimum=lo,Maximum=hi,Value=start,IsSnapToTickEnabled=true,TickFrequency=1};
            s.ValueChanged+=delegate{t.Text=label+"   "+(int)s.Value;};side.Children.Add(s);return s;
        }
        CheckBox Box(string text,int index){
            var c=new CheckBox{Content=text,Foreground=Brushes.White,Margin=new Thickness(0,4,0,0)};
            c.Click+=delegate{if(!loading){Remember();Current.v[index]=c.IsChecked==true?1:0;Schedule();}};
            side.Children.Add(c);return c;
        }
        void Remember(){
            if(history.Count>=16)history=new Stack<State>(history.Take(15).Reverse());
            history.Push(state.Clone());
        }
        void Refresh(){
            loading=true;
            var l=Current;
            list.ItemsSource=state.layers.Select((a,i)=>(i+1)+"   "+(a.Manual?"Manual":"Automatic")).ToArray();
            list.SelectedIndex=state.active;kind.SelectedIndex=l.Manual?1:0;
            enabled.IsChecked=l.v[1]!=0;invert.IsChecked=l.v[2]!=0;luma.IsChecked=l.v[3]!=0;
            invert.IsEnabled=luma.IsEnabled=!l.Manual;
            for(int i=8;i<=16;i++){
                controls[i].IsEnabled=!l.Manual||i>=12;
                controls[i].Value=l.v[i]*(i>=13?100:1);
            }
            tool.ItemsSource=l.Manual?new[]{"Paint","Erase"}:new[]{"Sample color","Subtract","Restore"};
            tool.SelectedIndex=0;
            if(!l.Manual&&!l.v[3].Equals(1f)&&l.v[4]==0)view.SelectedIndex=1;
            loading=false;Schedule();
        }
        public bool Busy {get{return working;}}
        public string Error;
        async void Schedule(){
            dirty=true;if(working||closed)return;working=true;
            try{
                while(dirty&&!closed){
                    dirty=false;
                    var copy=state.Clone();int mode=view.SelectedIndex;
                    foreach(var l in copy.layers)if(l.alpha!=null)l.alpha=(byte[])l.alpha.Clone();
                    var dims=new int[2];
                    var pixels=await Task.Run(()=>Calculate(frame,copy,dims,mode));
                    if(closed)return;
                    w=dims[0];h=dims[1];
                    sample=mode==1?pixels:null;
                    image.Source=BitmapSource.Create(w,h,96,96,PixelFormats.Rgb48,null,pixels,w*6);
                    message.Text="Shift + wheel: opacity\nShift + right drag: size / softness";
                }
            }catch(Exception e){Error=message.Text=e.Message;}
            finally{working=false;}
        }
        bool Shift {get{return (Keyboard.Modifiers&ModifierKeys.Shift)!=0;}}
        double Scale {get{return Math.Min(stage.ActualWidth/w,stage.ActualHeight/h);}}
        Point Pixel(Point p){
            return new Point((p.X-stage.ActualWidth/2)/Scale+w*.5,(p.Y-stage.ActualHeight/2)/Scale+h*.5);
        }
        Point Source(Point p){
            var a=state.tools;
            double left=0,top=0;
            if(a[8]>a[6]&&a[9]>a[7]){
                left=Math.Min(frame.w-1,Math.Floor((double)a[6]*frame.w+.5));
                top=Math.Min(frame.h-1,Math.Floor((double)a[7]*frame.h+.5));
            }
            return new Point((left+(a[10]!=0?w-p.X:p.X))/frame.w,(top+(a[11]!=0?h-p.Y:p.Y))/frame.h);
        }
        void CursorAt(Point p){
            if(!Shift||w==0||!stage.IsMouseOver){cursor.Visibility=Visibility.Hidden;return;}
            double d=size.Value*Scale;
            cursor.Width=cursor.Height=d;Canvas.SetLeft(cursor,p.X-d/2);Canvas.SetTop(cursor,p.Y-d/2);
            cursor.Fill=new SolidColorBrush(Color.FromArgb((byte)(opacity.Value*1.2),255,0,0));
            cursor.Visibility=Visibility.Visible;
        }
        void AdjustOpacity(int delta){opacity.Value+=delta/120.0*5;}
        void Adjust(Point p){
            size.Value+=Math.Round(p.X-adjust.X);soft.Value+=Math.Round(adjust.Y-p.Y);adjust=p;
        }
        void Down(object sender,MouseButtonEventArgs e){
            if(w==0||stroke!=null||adjusting)return;
            var p=e.GetPosition(stage);var xy=Pixel(p);
            if(e.ChangedButton==MouseButton.Right&&Shift){adjusting=true;adjust=p;stage.CaptureMouse();return;}
            if(e.ChangedButton!=MouseButton.Left||xy.X<0||xy.X>=w||xy.Y<0||xy.Y>=h)return;
            if(!Current.Manual&&tool.SelectedIndex==0){
                if(sample==null){view.SelectedIndex=1;Schedule();return;}
                Remember();int j=3*((int)xy.Y*w+(int)xy.X);
                for(int c=0;c<3;c++)Current.v[5+c]=sample[j+c];
                Current.v[4]=1;Current.v[3]=0;Refresh();view.SelectedIndex=3;return;
            }
            if(!Current.Manual&&Current.v[3]==0&&Current.v[4]==0){message.Text="Sample a color or enable By luminance.";return;}
            if(opacity.Value==0)return;
            Remember();last=Source(xy);
            try{stroke=new Stroke(frame,Current);stage.CaptureMouse();Paint(last);}
            catch(Exception ex){Finish();message.Text=ex.Message;}
        }
        void Paint(Point p){
            stroke.Line(last,p,size.Value,soft.Value,opacity.Value,Current.Manual?tool.SelectedIndex==0:tool.SelectedIndex==2);
            last=p;Schedule();
        }
        void Move(object sender,MouseEventArgs e){
            var p=e.GetPosition(stage);
            if(adjusting&&Shift)Adjust(p);
            CursorAt(p);
            if(stroke!=null)Paint(Source(Pixel(p)));
        }
        public async Task Screens(){
            AdjustOpacity(-120);adjust=new Point(0,0);Adjust(new Point(10,-5));
            Assert13(size.Value==54&&soft.Value==50&&opacity.Value==95,"Brush gestures");
            for(int i=0;i<2;i++){
                state.active=i;Refresh();view.SelectedIndex=3;
                for(int tries=0;working&&tries<300;tries++)await Task.Delay(50);
                Assert13(!working&&Error==null&&image.Source!=null,"Live mask preview "+i);
                await Capture(this,i==0?"automatic":"manual");
            }
        }
        void Finish(){
            if(stroke!=null){stroke.Dispose();stroke=null;}
            adjusting=false;if(stage.IsMouseCaptured)stage.ReleaseMouseCapture();
        }
    }
}
