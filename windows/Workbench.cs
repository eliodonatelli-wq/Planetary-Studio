using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using System.Windows.Markup;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.Linq;
using System.IO;
partial class Studio {
    bool syncing,testing,pending;
    int generation;
    DispatcherTimer live=new DispatcherTimer{Interval=TimeSpan.FromMilliseconds(95)};
    Stack<State> redo=new Stack<State>();
    Grid viewport=new Grid{ClipToBounds=true,Background=Brushes.Black};
    ComboBox reference=new ComboBox{ItemsSource=new[]{"Off","Jupiter · Cassini","Saturn · Cassini","Mars · Hubble","Custom","Load LUT or Image…"}};
    ComboBox method=new ComboBox{ItemsSource=new[]{"Wiener","AI"},SelectedIndex=0};
    ComboBox align=new ComboBox{ItemsSource=new[]{"Global","Local"},SelectedIndex=0};
    FrameworkElement aiRow,radiusRow,mixRow;
    string projectPath;
    Button finalFinish,detail,resetCrop,clearMask,applyMask,before;
    static Brush Ink(string color){return (Brush)new BrushConverter().ConvertFromString(color);}
    static Brush slate=Ink("#1B2026"),mint=Ink("#74E58B"),white=Ink("#F6F7FA");
    static TextBlock Txt(string name,double size=12,Brush color=null){
        return new TextBlock{Text=name,FontSize=size,FontWeight=FontWeights.SemiBold,Foreground=color??white,VerticalAlignment=VerticalAlignment.Center,TextTrimming=TextTrimming.CharacterEllipsis};
    }
    static T Take<T>(T e) where T:FrameworkElement {
        var p=e.Parent as Panel;if(p!=null)p.Children.Remove(e);e.Margin=new Thickness(0);return e;
    }
    static Grid Row(double h,string widths,params FrameworkElement[] items){
        var g=new Grid{Height=h};int i=0;
        foreach(string width in widths.Split(' ')){
            g.ColumnDefinitions.Add(new ColumnDefinition{Width=width=="*"?new GridLength(1,GridUnitType.Star):new GridLength(int.Parse(width))});
            var e=Take(items[i]);Grid.SetColumn(e,i++);e.Margin=new Thickness(2,0,2,0);g.Children.Add(e);
        }
        return g;
    }
    static StackPanel Col(params FrameworkElement[] items){var p=new StackPanel();foreach(var e in items)p.Children.Add(e);return p;}
    static FrameworkElement Head(string text){return Row(21,"*",Txt(text,11,mint));}
    static Border Card(FrameworkElement content){return new Border{Child=content,Background=slate,BorderBrush=Ink("#2C3844"),BorderThickness=new Thickness(1),CornerRadius=new CornerRadius(10),Padding=new Thickness(8,5,8,5)};}
    static StackPanel Box(string title,FrameworkElement extra=null){
        var t=Txt(title,16);t.FontWeight=FontWeights.Bold;
        return Col(extra==null?Row(30,"*",t):Row(30,"* 94",t,extra),new Border{Background=Ink("#33383F"),Height=1});
    }
    static Button Btn(string label,Action click,string bg="#2C3136"){
        var b=new Button{Content=label,Background=Ink(bg)};b.Click+=delegate{click();};return b;
    }
    Button Do(string name,Func<Task> action,string bg="#2C3136"){return Btn(name,()=>Execute(action),bg);}
    async void Execute(Func<Task> action){
        if(busy)return;busy=true;
        try{
            IsEnabled=false;
            if(pending&&raw!=null)await Apply();
            await action();
        }catch(Exception ex){Sync();MessageBox.Show(this,ex.Message,"Planetary Studio");}
        finally{IsEnabled=true;busy=false;}
    }
    bool busy;
    void Changed(){
        if(syncing||testing||raw==null)return;
        ++generation;pending=true;live.Stop();live.Start();
    }
    void Reflect(){
        bool save=syncing;syncing=true;pending=false;
        if(raw!=null){
            status.Text=raw.note;
            frameMode=seq!=null&&raw==seq.first;
            filename.Text=seq==null?raw.note:System.IO.Path.GetFileName(seq.original)+"   ·   "+seq.first.w+" × "+seq.first.h+"   ·   "+seq.depth+"-bit";
        }
        resetCrop.IsEnabled=current.tools[8]>current.tools[6];
        clearMask.IsEnabled=current.tools[2]>0;applyMask.IsEnabled=ellipse&&rect!=null;
        finalFinish.Content=current.tools[24]>0||current.tools[33]>0?"Final Finish •":"Final Finish…";
        detail.Content=current.tools[29]>0||current.values.Take(3).Any(v=>v>0)||current.tools.Skip(21).Take(3).Any(v=>v>0)?"Detail Bands •":"Detail Bands…";
        before.Content="Show Before";if(editor!=null)editor.Surface.Visibility=Visibility.Visible;
        stackButton.IsEnabled=seq!=null;saveStack.IsEnabled=raw!=null&&!frameMode;
        frameIndex.IsEnabled=percent.IsEnabled=seq!=null;showFrame.IsEnabled=false;
        if(seq!=null)Info();else{frameBox.Text=keepBox.Text=total.Text=fractionText.Text=rankText.Text="";}
        int i=Array.IndexOf(new[]{"Jupiter.cube","Saturn.txt","Mars.txt"},current.lut);
        reference.SelectedIndex=current.values[11]==0?0:i<0?4:i+1;
        if(current.values[3]>0)method.SelectedIndex=1;else if(current.values[4]>0)method.SelectedIndex=0;
        Reframe();
        if(editor!=null)editor.UpdateFrom(raw,current);
        if(denoise!=null)denoise.SelectedIndex=current.values[5]>0?2:current.values[6]>0?1:0;
        syncing=save;
    }
    static Grid Line(string label,Slider s,Func<double,string> format=null,int width=92){
        var value=Txt("");value.TextAlignment=TextAlignment.Right;
        Action show=delegate{value.Text=format==null?s.Value+"%":format(s.Value);};
        s.ValueChanged+=delegate{show();};show();
        return Row(25,width+" * 44",Txt(label,12.5),s,value);
    }
    static UniformGrid Seg(ComboBox choice){
        var p=new UniformGrid{Rows=1};int n=0;
        foreach(var item in choice.Items){
            int index=n++;var b=Btn(item.ToString(),()=>choice.SelectedIndex=index);p.Children.Add(b);
            Action update=()=>b.Background=Ink(choice.SelectedIndex==index?"#484D52":"#2C3136");
            choice.SelectionChanged+=delegate{update();};update();
        }
        return p;
    }
    static void Theme(){
        Application.Current.Resources.MergedDictionaries.Add((ResourceDictionary)XamlReader.Parse(@"
<ResourceDictionary xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
<Style TargetType='CheckBox'><Setter Property='VerticalContentAlignment' Value='Center'/><Setter Property='Template'><Setter.Value><ControlTemplate TargetType='CheckBox'>
<StackPanel Orientation='Horizontal' VerticalAlignment='Center'><Border Background='#343A40' CornerRadius='5' Width='16' Height='16'><TextBlock Name='Mark' Text='✓' FontWeight='Bold' TextAlignment='Center' Foreground='White' Visibility='Hidden'/></Border><ContentPresenter Margin='5,0,0,0' VerticalAlignment='Center'/></StackPanel>
<ControlTemplate.Triggers><Trigger Property='IsChecked' Value='True'><Setter TargetName='Mark' Property='Visibility' Value='Visible'/></Trigger><Trigger Property='IsEnabled' Value='False'><Setter Property='Opacity' Value='.45'/></Trigger></ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter></Style>
<Style TargetType='Button'>
 <Setter Property='BorderThickness' Value='0'/><Setter Property='Foreground' Value='#F4F5F6'/><Setter Property='FontSize' Value='12.5'/><Setter Property='FontWeight' Value='SemiBold'/><Setter Property='Height' Value='24'/>
 <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'><Border Name='B' Background='{TemplateBinding Background}' BorderThickness='{TemplateBinding BorderThickness}' BorderBrush='{TemplateBinding BorderBrush}' CornerRadius='6'><ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/></Border>
 <ControlTemplate.Triggers><Trigger Property='IsMouseOver' Value='True'><Setter TargetName='B' Property='Background' Value='#364047'/></Trigger><Trigger Property='IsPressed' Value='True'><Setter TargetName='B' Property='Background' Value='#286846'/></Trigger><Trigger Property='IsEnabled' Value='False'><Setter Property='Opacity' Value='.38'/></Trigger></ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter>
</Style>
<Style TargetType='ComboBox'><Setter Property='Height' Value='24'/><Setter Property='FontWeight' Value='SemiBold'/><Setter Property='Foreground' Value='White'/>
<Setter Property='Template'><Setter.Value><ControlTemplate TargetType='ComboBox'><Grid>
<ToggleButton IsChecked='{Binding IsDropDownOpen, RelativeSource={RelativeSource TemplatedParent}, Mode=TwoWay}'><ToggleButton.Template><ControlTemplate TargetType='ToggleButton'><Border CornerRadius='6' Background='#2C3136'><TextBlock Text='⌄' Margin='0,0,8,2' HorizontalAlignment='Right' Foreground='White'/></Border></ControlTemplate></ToggleButton.Template></ToggleButton>
<TextBlock Text='{TemplateBinding Text}' Margin='7,0,22,0' TextTrimming='CharacterEllipsis' VerticalAlignment='Center' IsHitTestVisible='False'/>
<Popup Name='PART_Popup' IsOpen='{TemplateBinding IsDropDownOpen}' Placement='Bottom' AllowsTransparency='True'><Border Background='#272E36' Padding='6'><ItemsPresenter/></Border></Popup>
</Grid></ControlTemplate></Setter.Value></Setter></Style>
<Style TargetType='ComboBoxItem'><Setter Property='Foreground' Value='White'/><Setter Property='Padding' Value='7,4'/></Style>
<Style TargetType='Slider'><Setter Property='Height' Value='20'/><Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Slider'>
<Grid><Border Height='6' CornerRadius='3' Background='#31363C'/><Track Name='PART_Track'>
<Track.DecreaseRepeatButton><RepeatButton Command='Slider.DecreaseLarge'><RepeatButton.Template><ControlTemplate><Border Height='6' CornerRadius='3' Background='#50555A'/></ControlTemplate></RepeatButton.Template></RepeatButton></Track.DecreaseRepeatButton>
<Track.Thumb><Thumb Width='20'><Thumb.Template><ControlTemplate><Border Height='16' CornerRadius='8' Background='#DFDFDF'/></ControlTemplate></Thumb.Template></Thumb></Track.Thumb>
<Track.IncreaseRepeatButton><RepeatButton Command='Slider.IncreaseLarge'><RepeatButton.Template><ControlTemplate><Border Background='Transparent'/></ControlTemplate></RepeatButton.Template></RepeatButton></Track.IncreaseRepeatButton>
</Track></Grid></ControlTemplate></Setter.Value></Setter></Style>
</ResourceDictionary>"));
    }
    Task ImportDialog(){
        var file=Pick("SER, video or image|*.ser;*.avi;*.mp4;*.mov;*.wmv;*.m4v;*.tif;*.tiff;*.png;*.jpg;*.jpeg;*.bmp;*.fit;*.fits;*.fts",false);
        return file==null?Task.FromResult(0):Import(file);
    }
    Task Output(bool stack){
        var p=Pick("TIFF 16-bit|*.tif|PNG 16-bit|*.png|FITS 16-bit|*.fits|JPEG|*.jpg",true);
        if(p!=null){
            if(stack){
                string ext=System.IO.Path.GetExtension(p).ToLowerInvariant();
                if(ext==".fits"){Check(writeFits(p,raw.w,raw.h,raw.count,raw.pixels));return Task.FromResult(0);}
                BitmapEncoder t=ext==".png"?(BitmapEncoder)new PngBitmapEncoder():ext==".jpg"?(BitmapEncoder)new JpegBitmapEncoder{QualityLevel=95}:new TiffBitmapEncoder{Compression=TiffCompressOption.None};
                t.Frames.Add(BitmapFrame.Create(raw.Bitmap(raw.pixels)));using(var f=File.Create(p))t.Save(f);
            }else Export(p);
        }
        return Task.FromResult(0);
    }
    Task SaveProject(bool ask){
        string p=ask||projectPath==null?Pick("Planetary Studio|*.psproj",true):projectPath;
        if(p!=null){Save(p,true);projectPath=p;}
        return Task.FromResult(0);
    }
    async Task History(bool back){
        var from=back?undo:redo;
        if(from.Count==0)return;
        var old=current;await Render(raw,from.Peek(),false);from.Pop();(back?redo:undo).Push(old);
    }
    MenuItem MenuAction(MenuItem root,string name,Func<Task> action,string shortcut=""){
        var item=new MenuItem{Header=name,InputGestureText=shortcut,Foreground=Brushes.Black};
        item.Click+=delegate{Execute(action);};root.Items.Add(item);
        if(shortcut!=""){
            var c=new RoutedCommand();CommandBindings.Add(new CommandBinding(c,delegate{Execute(action);}));
            InputBindings.Add(new KeyBinding(c,(KeyGesture)new KeyGestureConverter().ConvertFromInvariantString(shortcut)));
        }
        return item;
    }
    double zoom,panX,panY;
    Point anchor;
    double Fit(){
        var image=preview.Source as BitmapSource;
        if(image==null)return 1;
        var source=PresentationSource.FromVisual(this);
        double dpi=source==null?1:source.CompositionTarget.TransformToDevice.M11;
        return dpi*Math.Min(viewport.ActualWidth/image.PixelWidth,viewport.ActualHeight/image.PixelHeight);
    }
    void Zoom(double z){
        zoom=z;panX=panY=0;Reframe();
    }
    void Reframe(){
        var source=preview.Source as BitmapSource;
        double scale=zoom==0||Fit()==0?1:zoom/Fit();
        if(source!=null){
            double w=viewport.ActualWidth,h=viewport.ActualHeight;
            double r=scale*Math.Min(w/source.PixelWidth,h/source.PixelHeight);
            double x=Math.Max(0,(r*source.PixelWidth-w)/2),y=Math.Max(0,(r*source.PixelHeight-h)/2);
            panX=Math.Max(-x,Math.Min(x,panX));panY=Math.Max(-y,Math.Min(y,panY));
        }
        viewport.RenderTransform=new MatrixTransform(scale,0,0,scale,panX,panY);
    }
    void Wheel(double steps,Point at){
        if(preview.Source==null)return;
        double fit=Fit(),old=zoom==0?fit:zoom;
        zoom=Math.Max(Math.Min(.0625,fit*.2),Math.Min(Math.Max(8,fit),old*Math.Pow(1.3,Math.Max(-4,Math.Min(steps,4)))));
        panX+=(at.X-viewport.ActualWidth/2)*(old-zoom)/fit;
        panY+=(at.Y-viewport.ActualHeight/2)*(old-zoom)/fit;
        Reframe();
    }
    FrameworkElement Toolbar(){
        viewport.SizeChanged+=delegate{Reframe();};
        viewport.MouseWheel+=delegate(object o,MouseWheelEventArgs e){Wheel(e.Delta/120.0,e.GetPosition(viewport));e.Handled=true;};
        viewport.MouseDown+=delegate(object o,MouseButtonEventArgs e){
            if(region!=null||zoom==0||e.Handled||Mouse.Captured!=null)return;
            anchor=e.GetPosition(this);viewport.CaptureMouse();
        };
        viewport.MouseMove+=delegate(object o,MouseEventArgs e){if(viewport.IsMouseCaptured){
            var p=e.GetPosition(this);panX+=p.X-anchor.X;panY+=p.Y-anchor.Y;anchor=p;Reframe();
        }};
        viewport.MouseUp+=delegate{if(viewport.IsMouseCaptured)viewport.ReleaseMouseCapture();};
        return Row(28,"* 106 48 38 60 40 40",Menus(),connect=Btn("MCP OFF",Toggle,"#96252B"),Btn("Fit",()=>Zoom(0)),Btn("−",()=>Wheel(-1,new Point(viewport.ActualWidth/2,viewport.ActualHeight/2))),Btn("100%",()=>Zoom(1)),Btn("2×",()=>Zoom(2)),Btn("4×",()=>Zoom(4)));
    }
    Menu Menus(){
        var menu=new Menu{Background=slate,Foreground=white};
        var file=new MenuItem{Header="_File"};var edit=new MenuItem{Header="_Edit"};var view=new MenuItem{Header="_View"};
        menu.Items.Add(file);menu.Items.Add(edit);menu.Items.Add(view);AddMCP(menu);
        MenuAction(file,"Open Project…",async delegate{string p=Pick("Planetary Studio|*.psproj;*.pswin",false);if(p!=null){await Load(p,true);if(p.EndsWith(".pswin",StringComparison.OrdinalIgnoreCase)){Forget();Reflect();projectPath=null;}else projectPath=p;}},"Ctrl+O");
        MenuAction(file,"Import…",ImportDialog,"Ctrl+Shift+O");
        MenuAction(file,"Save Project…",()=>SaveProject(false),"Ctrl+S");
        MenuAction(file,"Save Project As…",()=>SaveProject(true),"Ctrl+Alt+S");
        MenuAction(file,"Save Stack…",()=>Output(true));MenuAction(file,"Export Image…",()=>Output(false),"Ctrl+Shift+S");
        MenuAction(file,"Close Window",delegate{Close();return Task.FromResult(0);},"Ctrl+W");
        MenuAction(edit,"Undo",()=>History(true),"Ctrl+Z");MenuAction(edit,"Redo",()=>History(false),"Ctrl+Shift+Z");
        MenuAction(edit,"Reset All Processing",()=>Render(raw,new State(),true));
        foreach(var c in new[]{ApplicationCommands.Cut,ApplicationCommands.Copy,ApplicationCommands.Paste,ApplicationCommands.SelectAll})edit.Items.Add(new MenuItem{Command=c,Foreground=Brushes.Black});
        foreach(int z in new[]{0,2,4}){int k=z;MenuAction(view,z==0?"Fit Image":"Zoom "+z+"×",delegate{Zoom(k);return Task.FromResult(0);},"Ctrl+D"+z);}
        MenuAction(view,"Processing Presets…",()=>ShowPanel("Processing Presets"));
        MenuAction(view,"Final Finish…",()=>ShowPanel("Final Finish"));return menu;
    }
    void BuildWorkbench(){
        QualityPanel();Theme();Background=Brushes.Black;FontFamily=new FontFamily("Segoe UI");MinWidth=860;MinHeight=610;
        preview.Margin=new Thickness(0);viewport.Children.Add(preview);viewport.RenderTransformOrigin=new Point(.5,.5);
        var root=new DockPanel();Content=root;var menu=Toolbar();DockPanel.SetDock(menu,Dock.Top);root.Children.Add(menu);
        var lower=new StackPanel{Width=1200,Height=404};
        var fit=new Viewbox{Child=lower,Stretch=Stretch.Uniform,StretchDirection=StretchDirection.DownOnly};
        DockPanel.SetDock(fit,Dock.Bottom);root.Children.Add(fit);
        root.SizeChanged+=delegate{fit.Height=Math.Min(404,Math.Min(root.ActualHeight*.53,root.ActualWidth*404/1200));};
        root.Children.Add(new Border{Child=viewport,ClipToBounds=true});
        before=Btn("Show Before",delegate{});
        before.Click+=delegate{if(raw!=null){bool after=preview.Source==rendered;preview.Source=after?raw.Bitmap(raw.pixels):rendered;if(editor!=null)editor.Surface.Visibility=after?Visibility.Hidden:Visibility.Visible;before.Content=after?"Show After":"Show Before";}};
        showFrame=Btn("Show Frame",delegate{if(frameMode){if(editor!=null)editor.Surface.Visibility=Visibility.Visible;preview.Source=rendered;frameMode=false;Info();}else ShowIndex();});
        flipX.Content="Flip H";flipY.Content="Flip V";flipX.VerticalAlignment=flipY.VerticalAlignment=VerticalAlignment.Center;
        cropButton=Btn("Crop…",()=>BeginRegion(false));
        resetCrop=Do("Reset Crop",()=>ClearRegion(false));
        applyCrop=Do("Apply Crop",FinishRegion);applyCrop.Visibility=Visibility.Collapsed;
        var strip=Card(Row(26,"94 99 72 76 90 65 65 86 83 * 160",showFrame,before,cropButton,Btn("Rotate…",()=>Float("Rotate")),resetCrop,flipX,flipY,Btn("Presets…",()=>Float("Processing Presets")),Do("Reset All",()=>Render(raw,new State(),true)),applyCrop,Do("Export Image…",()=>Output(false),"#284E62")));
        strip.Margin=new Thickness(16,4,16,9);lower.Children.Add(strip);
        var cards=new UniformGrid{Columns=4,Rows=1,Height=342,Margin=new Thickness(10,0,10,0)};lower.Children.Add(cards);
        var a=Box("Input & Stack",bayer);var q=Box("Quality & Selection");var d=Box("Detail");var c=Box("Color");
        foreach(var p in new[]{a,q,d,c}){var card=Card(p);card.Margin=new Thickness(6,0,6,0);cards.Children.Add(card);}
        a.Children.Add(Row(30,"*",Do("Import…",ImportDialog)));
        a.Children.Add(Row(26,"*",filename));a.Children.Add(Row(23,"*",frameIndex));
        a.Children.Add(Row(30,"40 40 65 *",Btn("←",()=>frameIndex.Value--),Btn("→",()=>frameIndex.Value++),frameBox,total));
        a.Children.Add(Row(25,"*",Seg(startMode)));a.Children.Add(Row(20,"* 106",Txt("ALIGNMENT",11,mint),Txt("STACK SCALE",11,mint)));
        drizzle.ItemsSource=new[]{"1× (Native)","1.5× Drizzle","2× Drizzle"};drizzle.SelectedIndex=0;
        a.Children.Add(Row(27,"* 106",align,drizzle));var px=Line("Pixfrac",pixfrac,v=>(v/100).ToString("0.00"));px.Visibility=Visibility.Hidden;a.Children.Add(px);
        a.Children.Add(Row(47,"*",status));status.FontSize=11;status.TextTrimming=TextTrimming.CharacterEllipsis;
        stackButton=Do("Calculate Stack",CalculateStack,"#276A49");saveStack=Do("Save Stack…",()=>Output(true));
        a.Children.Add(Row(32,"118 *",stackButton,saveStack));
        frameIndex.ValueChanged+=delegate{if(seq!=null&&!syncing)try{ShowIndex();}catch(Exception ex){status.Text=ex.Message;}};
        Numbers(frameBox,n=>frameIndex.Value=n);Numbers(keepBox,n=>percent.Value=100.0*n/seq.first.valid);
        align.SelectionChanged+=delegate{alignment.IsChecked=align.SelectedIndex>0;if(align.SelectedIndex>0)drizzle.SelectedIndex=0;};
        drizzle.SelectionChanged+=delegate{if(drizzle.SelectedIndex>0)align.SelectedIndex=0;px.Visibility=drizzle.SelectedIndex>0?Visibility.Visible:Visibility.Hidden;};
        q.Children.Add(Row(40,"*",rankText));quality.Height=54;quality.Background=Ink("#1F1F1F");q.Children.Add(Row(57,"*",quality));
        var soft=Txt("Softest",11);soft.TextAlignment=TextAlignment.Right;
        q.Children.Add(Row(20,"* *",Txt("Sharpest",11),soft));q.Children.Add(Head("Keep the best frames"));
        q.Children.Add(Row(29,"* 60",percent,keepBox));q.Children.Add(Row(22,"*",fractionText));
        var auto=Do("Auto",async delegate{if(seq!=null){int n=await Task.Run(()=>seq.Rank(true));percent.Value=100.0*n/seq.first.valid;Info();}});
        q.Children.Add(Row(34,"96 *",auto,Btn("RGB Align…",()=>Float("RGB Align"))));q.Children.Add(Row(49,"*",skipped=Txt("Auto selects how many frames to keep.",11)));
        q.Children.Add(Row(32,"*",Seg(target)));
        percent.ValueChanged+=delegate{Info();};
        target.SelectionChanged+=delegate{auto.IsEnabled=align.IsEnabled=target.SelectedIndex==0;if(!align.IsEnabled){align.SelectedIndex=0;drizzle.SelectedIndex=0;startMode.SelectedIndex=0;}startMode.IsEnabled=align.IsEnabled;Reanalyze();};
        bayer.SelectionChanged+=delegate{Reanalyze();};
        d.Children.Add(Row(24,"* 100",Txt("DECONVOLUTION",11,mint),Seg(method)));
        radiusRow=Line("Blur Radius",sliders[4],v=>v==0?"Off":(v/10).ToString("0.0"));
        mixRow=Line("Mix",control[27],null,36);aiRow=Line("AI Amount",sliders[3],v=>(v/32).ToString("0.0")+"%");aiRow.Visibility=Visibility.Collapsed;
        d.Children.Add(radiusRow);d.Children.Add(mixRow);var subjects=Row(24,"*",Seg(subject));subjects.Visibility=Visibility.Collapsed;d.Children.Add(subjects);d.Children.Add(aiRow);
        method.SelectionChanged+=delegate{bool ai=method.SelectedIndex==1;subjects.Visibility=aiRow.Visibility=ai?Visibility.Visible:Visibility.Collapsed;mixRow.Visibility=radiusRow.Visibility=ai?Visibility.Collapsed:Visibility.Visible;if(!syncing)sliders[ai?4:3].Value=0;};
        d.Children.Add(Head("CONTRAST AND WAVELETS"));detail=Btn("Detail Bands…",()=>Float("Detail Bands"));d.Children.Add(Row(28,"* 150",new Border(),detail));
        applyMask=Do("Apply",FinishRegion);clearMask=Do("Clear",()=>ClearRegion(true));d.Children.Add(Head("DETAIL MASK · OPTIONAL"));d.Children.Add(Row(26,"96 60 58",Btn("Mask…",()=>BeginRegion(true)),applyMask,clearMask));
        d.Children.Add(Line("Rotation",control[4],v=>v+"°"));d.Children.Add(Line("Mask Feather",control[5]));d.Children.Add(Line("Limb Protection",control[26],null,104));
        d.Children.Add(Row(26,"*",Btn("Denoise Lab…",()=>Float("Denoise Lab"))));d.Children.Add(Row(26,"*",finalFinish=Btn("Final Finish…",()=>Float("Final Finish"))));
        c.Children.Add(Row(24,"* 103",Head("COLOR REFERENCE"),Btn("Families…",()=>Float("Color Families"))));c.Children.Add(Row(25,"*",reference));c.Children.Add(Line("",sliders[11],null,0));
        c.Children.Add(Head("WHITE BALANCE"));Func<double,string> signed=v=>v.ToString("+0;-0;+0");
        c.Children.Add(Line("Temperature",sliders[7],signed));c.Children.Add(Line("Tint",sliders[8],signed));c.Children.Add(new Border{Height=9});
        c.Children.Add(Head("COLOR INTENSITY"));c.Children.Add(Line("Saturation",sliders[9],signed));c.Children.Add(Line("Vibrance",sliders[10]));c.Children.Add(new Border{Height=6});
        c.Children.Add(Head("TONAL RANGE"));c.Children.Add(Line("Black Point",black,v=>v==0?"Off":(v/10).ToString("0.00")+"%"));
        c.Children.Add(Row(28,"57 105 59",Btn("Mixer",()=>Float("Color Mixer")),Btn("Selective Color",()=>OpenSelective()),Btn("Curves",()=>Float("Curves"))));
        reference.SelectionChanged+=delegate{if(!syncing)Execute(ChangeReference);};
        BuildPalettes();Panels19();Closed+=delegate{StopServer();};
        foreach(var s in sliders.Concat(control).Concat(mixer).Concat(new[]{black}).Where(x=>x!=null)){
            var knob=s;double initial=s.Value;s.IsMoveToPointEnabled=true;
            s.PreviewMouseDoubleClick+=delegate(object sender,MouseButtonEventArgs e){knob.Value=initial;e.Handled=true;};
            s.ValueChanged+=delegate{Changed();};
        }
        foreach(var box in new[]{flipX,flipY,classic})box.Click+=delegate{Changed();};
        graph.MouseUp+=delegate{Changed();};graph.MouseMove+=delegate{if(graph.IsMouseCaptured)Changed();};
        live.Tick+=async delegate{live.Stop();try{await Apply();}catch(Exception ex){Sync();status.Text=ex.Message;}};
        PreviewKeyDown+=delegate{if(editor!=null)editor.Pointer();};PreviewKeyUp+=delegate{if(editor!=null)editor.Pointer();};
        Closed+=delegate{live.Stop();Forget();};
    }
    void Reanalyze(){
        if(seq==null||testing||syncing)return;
        Execute(async delegate{
            try{await Import(seq.original);}
            catch{syncing=true;target.SelectedIndex=seq.surface;bayer.SelectedIndex=seq.pattern;syncing=false;throw;}
        });
    }
    async Task ChangeReference(){
        int n=reference.SelectedIndex;var s=Read();
        if(n==0)s.values[11]=0;
        else {
            if(n<4)s.lut=new[]{"Jupiter.cube","Saturn.txt","Mars.txt"}[n-1];
            else{
                string p=Pick("3D LUT or planet photo|*.cube;*.png;*.jpg;*.jpeg;*.tif;*.tiff;*.bmp",false);
                if(p==null){Reflect();return;}
                if(p.EndsWith(".cube",StringComparison.OrdinalIgnoreCase))s.lut=p;
                else{Array.Copy(Photo(p),0,s.extra,30,15);s.lut="Embedded";}
            }
            s.values[11]=100;
        }
        await Render(raw,s,true);
    }
}
