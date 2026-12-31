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
        Frame frame;
        public Grid Surface{get{return stage;}}
        public Action Notify;
        CheckBox mask=new CheckBox{Content="Show Mask",Foreground=Brushes.White};
        ComboBox brushes=Options("Brush Off","Subtract","Restore");
        bool external;
        public void Merge(State dest){
            dest.layers=state.layers.Select(l=>l.Clone()).ToList();dest.active=state.active;
            Array.Clear(dest.extra,22,8);
        }
        public void UpdateFrom(Frame f,State s){
            if(f==null||stroke!=null)return;
            external=true;int mode=tool.SelectedIndex,previous=view.SelectedIndex,index=brushes.SelectedIndex;
            bool same=f==frame&&s.active==state.active&&s.layers.Count==state.layers.Count&&s.layers.Count>0&&s.layers[s.active].Manual==Current.Manual;
            frame=f;state=s.Clone();state.Upgrade();if(state.layers.Count==0)state.layers.Add(new Layer());
            history.Clear();Refresh();
            if(same){loading=true;brushes.SelectedIndex=index;tool.SelectedIndex=mode;view.SelectedIndex=previous;loading=false;Schedule();}
            external=false;
        }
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
            Title="Selective Color";Background=slate;Foreground=white;WindowStyle=WindowStyle.ToolWindow;ShowInTaskbar=false;
            Width=370;SizeToContent=SizeToContent.Height;MaxHeight=SystemParameters.WorkArea.Height;
            stage.Children.Add(image);stage.Children.Add(overlay);overlay.Children.Add(cursor);
            var add=Studio.Btn("+ Add Selection",delegate{Remember();state.layers.Add(new Layer());state.active=state.layers.Count-1;Refresh();});
            var remove=Studio.Btn("Remove",delegate{Remember();state.layers.RemoveAt(state.active);if(state.layers.Count==0)state.layers.Add(new Layer());state.active=Math.Min(state.active,state.layers.Count-1);Refresh();});
            enabled=Box("Enabled",1);invert=Box("Invert Mask",2);luma=Box("Luminance Only",3);
            var pick=Studio.Btn("Pick Color",delegate{if(!Current.Manual){brushes.SelectedIndex=0;view.SelectedIndex=1;Schedule();}});
            mask.Click+=delegate{view.SelectedIndex=mask.IsChecked==true?3:0;};
            var clear=Studio.Btn("Clear Brush",delegate{Remember();Current.alpha=null;Refresh();});
            var brushBar=Seg(brushes);
            brushes.SelectionChanged+=delegate{if(!loading)tool.SelectedIndex=brushes.SelectedIndex-(Current.Manual?1:0);};
            size=Knob(4,180,44);soft=Knob(0,100,45);opacity=Knob(0,100,100);
            message.FontSize=11;
            side=Col(Row(29,"* 132",list,add),Row(29,"* 95",enabled,remove),Row(30,"*",Seg(kind)),Row(28,"* 100 100",pick,mask,invert),
                Row(24,"*",message),Row(26,"*",luma),Row(34,"* 94",brushBar,clear),Line("Brush Size",size,v=>v+" px"),Line("Softness",soft),Line("Opacity",opacity));
            Content=new ScrollViewer{Content=side,VerticalScrollBarVisibility=ScrollBarVisibility.Auto,Padding=new Thickness(11)};
            string[] titles={"Hue Range","Feather","Min Luminance","Max Luminance","Hue Shift","Saturation","Brightness","Temperature","Tint"};
            foreach(int i in new[]{8,9,10,11,12,13,14,15,16}){
                if(i==8||i==12)side.Children.Add(new Border{Height=1,Margin=new Thickness(0,8,0,5),Background=Ink("#393D43")});
                int k=i;
                controls[i]=Knob(i==8?4:i==12?-180:i>12?-100:0,i==8?180:i==12?180:100,0);
                side.Children.Add(Line(titles[i-8],controls[i],v=>v+(k==8||k==12?"°":k<12?"%":""),108));
                controls[i].ValueChanged+=delegate{if(!loading){Current.v[k]=(float)controls[k].Value/(k>=13?100:1);Schedule();}};
            }
            side.Children.Add(Row(36,"* 128",new Border(),Studio.Btn("Reset Selection",delegate{Remember();state.layers[state.active]=new Layer();Refresh();})));
            kind.SelectionChanged+=delegate{
                bool manual=kind.SelectedIndex==1;pick.IsEnabled=!manual;
                ((Button)brushBar.Children[1]).Content=manual?"Paint":"Subtract";
                ((Button)brushBar.Children[2]).Content=manual?"Erase":"Restore";
            };
            list.SelectionChanged+=delegate{if(!loading&&list.SelectedIndex>=0){state.active=list.SelectedIndex;Refresh();}};
            kind.SelectionChanged+=delegate{
                if(loading)return;
                Remember();Current.v[0]=kind.SelectedIndex;Current.v[2]=0;Current.alpha=null;Refresh();
            };
            view.SelectionChanged+=delegate{mask.IsChecked=view.SelectedIndex==3;if(!loading)Schedule();};
            tool.SelectionChanged+=delegate{
                if(!loading&&brushes.SelectedIndex!=0&&view.SelectedIndex==1){view.SelectedIndex=0;Schedule();}
                CursorAt(Mouse.GetPosition(stage));
            };
            stage.MouseDown+=Down;stage.MouseMove+=Move;
            stage.MouseUp+=delegate{Finish();};stage.LostMouseCapture+=delegate{Finish();};
            stage.MouseLeave+=delegate{cursor.Visibility=Visibility.Hidden;};
            stage.MouseWheel+=delegate(object o,MouseWheelEventArgs e){
                if(Shift&&brushes.SelectedIndex>0){AdjustOpacity(e.Delta);e.Handled=true;CursorAt(e.GetPosition(stage));}
            };
            PreviewKeyDown+=delegate{CursorAt(Mouse.GetPosition(stage));};
            PreviewKeyUp+=delegate{CursorAt(Mouse.GetPosition(stage));};
            Deactivated+=delegate{Finish();cursor.Visibility=Visibility.Hidden;};
            Closed+=delegate{closed=true;Finish();};Refresh();
        }
        CheckBox Box(string text,int index){
            var c=new CheckBox{Content=text,Foreground=Brushes.White,Margin=new Thickness(0,4,0,0)};
            c.Click+=delegate{if(!loading){Remember();Current.v[index]=c.IsChecked==true?1:0;if(index==3&&view.SelectedIndex==1)view.SelectedIndex=0;Schedule();}};
            return c;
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
            mask.IsChecked=view.SelectedIndex==3;brushes.SelectedIndex=0;tool.SelectedIndex=-1;
            if(l.Manual&&view.SelectedIndex==1)view.SelectedIndex=0;
            if(!l.Manual&&!l.v[3].Equals(1f)&&l.v[4]==0)view.SelectedIndex=1;
            loading=false;Schedule();
        }
        public bool Busy {get{return working;}}
        public string Error;
        async void Schedule(){
            if(!external&&!loading&&Notify!=null&&stroke==null)Notify();
            dirty=true;if(working||closed)return;working=true;
            try{
                while(dirty&&!closed){
                    dirty=false;
                    var copy=state.Clone();var input=frame;int mode=view.SelectedIndex;
                    foreach(var l in copy.layers)if(l.alpha!=null)l.alpha=(byte[])l.alpha.Clone();
                    var dims=new int[2];
                    var pixels=await Task.Run(()=>Calculate(input,copy,dims,mode));
                    if(closed)return;
                    if(input!=frame)continue;
                    w=dims[0];h=dims[1];
                    sample=mode==1?pixels:null;
                    image.Source=BitmapSource.Create(w,h,96,96,PixelFormats.Rgb48,null,pixels,w*6);
                    message.Text=Current.Manual?"Paint: apply corrections where you paint":Current.v[4]>0?"Color selected":"Click Pick Color, then click the image";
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
            double u=p.X-w*.5,v=p.Y-h*.5,ang=state.opt[7]*Math.PI/180;
            double cw=a[8]>a[6]?Math.Floor(a[8]*frame.w+.5)-left:frame.w,ch=a[9]>a[7]?Math.Floor(a[9]*frame.h+.5)-top:frame.h;
            return new Point((left+cw*.5+(a[10]!=0?-1:1)*(Math.Cos(ang)*u+Math.Sin(ang)*v))/frame.w,(top+ch*.5+(a[11]!=0?-1:1)*(-Math.Sin(ang)*u+Math.Cos(ang)*v))/frame.h);
        }
        public void Pointer(){CursorAt(Mouse.GetPosition(stage));}
        void CursorAt(Point p){
            if(brushes.SelectedIndex==0||w==0||!stage.IsMouseOver){cursor.Visibility=Visibility.Hidden;return;}
            double d=size.Value*Scale;
            cursor.Width=cursor.Height=d;Canvas.SetLeft(cursor,p.X-d/2);Canvas.SetTop(cursor,p.Y-d/2);
            cursor.Stroke=Shift?Brushes.Red:Brushes.White;
            cursor.StrokeThickness=1.2/Math.Max(.001,stage.TransformToAncestor((Visual)Owner).TransformBounds(new Rect(0,0,1,1)).Width);
            var color=Color.FromArgb((byte)(opacity.Value*1.6),255,0,0);
            var gradient=new RadialGradientBrush();
            gradient.GradientStops.Add(new GradientStop(color,0));
            gradient.GradientStops.Add(new GradientStop(color,1-soft.Value/100));
            gradient.GradientStops.Add(new GradientStop(Color.FromArgb(0,255,0,0),1));
            cursor.Fill=Shift?(Brush)gradient:Brushes.Transparent;
            cursor.Visibility=Visibility.Visible;
        }
        void AdjustOpacity(int delta){opacity.Value+=delta/120.0*5;}
        void Adjust(Point p){
            size.Value+=Math.Round(p.X-adjust.X);soft.Value+=Math.Round(adjust.Y-p.Y);adjust=p;
        }
        void Down(object sender,MouseButtonEventArgs e){
            if(w==0||stroke!=null||adjusting)return;
            var p=e.GetPosition(stage);var xy=Pixel(p);
            if(e.ChangedButton==MouseButton.Right&&Shift&&brushes.SelectedIndex>0){adjusting=true;adjust=p;stage.CaptureMouse();return;}
            if(e.ChangedButton!=MouseButton.Left||xy.X<0||xy.X>=w||xy.Y<0||xy.Y>=h)return;
            if(brushes.SelectedIndex==0&&(Current.Manual||view.SelectedIndex!=1))return;
            e.Handled=true;
            if(!Current.Manual&&view.SelectedIndex==1){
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
                state.active=i;Refresh();view.SelectedIndex=i==0?3:0;brushes.SelectedIndex=1;
                for(int tries=0;working&&tries<300;tries++)await Task.Delay(50);
                Assert13(!working&&Error==null&&image.Source!=null,"Live mask preview "+i);
                await Capture(this,i==0?"automatic":"manual");
            }
        }
        void Finish(){
            if(stroke!=null){stroke.Dispose();stroke=null;if(Notify!=null)Notify();}
            adjusting=false;if(stage.IsMouseCaptured)stage.ReleaseMouseCapture();
        }
    }
}
