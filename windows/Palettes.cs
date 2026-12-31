using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Threading.Tasks;
partial class Studio {
    Dictionary<string,Window> tools=new Dictionary<string,Window>();
    ComboBox denoise,channels;
    LayerEditor editor;
    void Register(string title,int width,FrameworkElement body){
        var w=new Window{Title=title,WindowStyle=WindowStyle.ToolWindow,ShowInTaskbar=false,Width=width,SizeToContent=SizeToContent.Height,
            MaxHeight=SystemParameters.WorkArea.Height,Background=slate,Foreground=white,Content=new ScrollViewer{Content=body,Padding=new Thickness(12,8,12,10),VerticalScrollBarVisibility=ScrollBarVisibility.Auto}};
        w.Closing+=delegate(object sender,System.ComponentModel.CancelEventArgs e){if(IsVisible){e.Cancel=true;w.Hide();}};
        tools.Add(title,w);
    }
    Task ShowPanel(string name){Float(name);return Task.FromResult(0);}
    void Float(string name){
        var w=tools[name];if(w.Owner==null){w.Owner=this;w.Left=Left+18+28*OwnedWindows.Count;w.Top=Top+45+18*OwnedWindows.Count;}
        w.Show();w.Activate();
    }
    void OpenSelective(){
        if(raw==null){status.Text="Import a video or image to begin.";return;}
        if(editor!=null){editor.Activate();return;}
        var w=new LayerEditor(raw,Read()){Owner=this,Left=Left+ActualWidth-378,Top=Top+45};editor=w;
        viewport.Children.Add(w.Surface);w.Notify=Changed;
        w.Closed+=delegate{viewport.Children.Remove(w.Surface);if(pending){var state=Read();editor=null;pending=false;Execute(()=>Render(raw,state,true));}else editor=null;};
        w.Show();
    }
    static ComboBox Options(params string[] names){return new ComboBox{ItemsSource=names,SelectedIndex=0};}
    void BuildPalettes(){
        var m=Col(Row(32,"80 * * *",new Border(),Txt("Hue",12,mint),Txt("Saturation",12,mint),Txt("Brightness",12,mint)));
        string[] names={"Red","Orange","Yellow","Green","Cyan","Blue","Magenta"};
        string[] colors={"#EB3935","#F7B334","#CCDE14","#28D445","#25CFD4","#4756FA","#EA42E2"};
        for(int i=0;i<7;i++){
            var r=new List<FrameworkElement>{Txt("●",14,Ink(colors[i])),Txt(names[i])};
            for(int j=0;j<3;j++)r.Add(Line("",mixer[1+3*i+j],v=>v.ToString("0"),0));
            m.Children.Add(Row(32,"16 64 * * *",r.ToArray()));
        }
        m.Children.Add(Row(55,"144 * 110",Btn("Selective Color…",OpenSelective),new Border(),Btn("Reset Colors",delegate{for(int i=1;i<=21;i++)mixer[i].Value=0;})));
        Register("Color Mixer",615,m);
        channels=Options("Luminance","Red","Green","Blue","Chroma","Saturation");
        channels.SelectionChanged+=delegate{graph.Channel=channels.SelectedIndex;};
        graph.Height=264;
        Register("Curves",480,Col(Row(38,"*",Seg(channels)),Take(graph),Row(36,"* 95",Txt("Click to add  ·  Drag to adjust  ·  Right-click to remove",11),Btn("Reset All",delegate{graph.Reset(true);Changed();}))));
        var style=Options("Gaussian 3 bands","Classic");style.SelectionChanged+=delegate{classic.IsChecked=style.SelectedIndex==1;Changed();};
        classic.Checked+=delegate{style.SelectedIndex=1;};classic.Unchecked+=delegate{style.SelectedIndex=0;};
        var bands=Col(Row(32,"*",Seg(style)));
        for(int i=0;i<3;i++){
            var title=Txt(new[]{"Fine Wavelet","Medium Wavelet","Coarse Wavelet"}[i],14,mint);
            var row=Row(34,"* 61 70 22 22",title,Txt("Sharp"),Sharp(i),Step(i,-1),Step(i,1));int index=i;
            style.SelectionChanged+=delegate{
                if(index==2)title.Text=style.SelectedIndex==0?"Coarse Wavelet":"Local Contrast";
                foreach(UIElement e in row.Children)if(e!=title)e.IsEnabled=style.SelectedIndex==0;
            };bands.Children.Add(row);
            bands.Children.Add(Row(46,"* *",Band("Amount",sliders[i],v=>v+"%"),Band("Radius",control[12+i],v=>(v/100).ToString("0.00")+"×")));
            bands.Children.Add(Row(46,"* *",Band("Center",control[15+i],v=>v.ToString()),Band("Denoise",control[21+i],v=>v+"%")));
            bands.Children.Add(new Border{Height=1,Background=Ink("#374048")});
        }
        bands.Children.Add(Row(26,"*",Txt("CLAHE · Local Contrast",14,mint)));
        bands.Children.Add(Row(46,"* *",Band("Intensity",control[29],v=>v+"%"),Band("Luma ↔ Chroma",control[32],v=>((100-v)/2).ToString("0")+" / "+((100+v)/2).ToString("0"))));
        bands.Children.Add(Row(46,"* *",Band("Local scale",control[30],v=>v.ToString("0.0")+"%"),Band("Contrast limit",control[31],v=>v.ToString("0.0")+"×")));
        bands.Children.Add(Row(48,"* 100",Txt("Double-click any slider to reset it.",11),Btn("Reset All",delegate{for(int i=0;i<3;i++){sliders[i].Value=0;control[12+i].Value=100;control[15+i].Value=control[21+i].Value=0;control[18+i].Value=10;}control[29].Value=control[32].Value=0;control[30].Value=12.5;control[31].Value=2;})));
        Register("Detail Bands",450,bands);
        denoise=Options("Off","Non-Local Means","AI");
        denoise.SelectionChanged+=delegate{if(syncing)return;if(denoise.SelectedIndex!=1)sliders[6].Value=0;if(denoise.SelectedIndex!=2)sliders[5].Value=0;};
        Register("Denoise Lab",374,Col(Row(40,"*",Seg(denoise)),Row(32,"*",Seg(profile)),Band("Non-Local Means Amount",sliders[6],v=>v+"%"),Band("AI Amount",sliders[5],v=>v+"%"),Row(40,"*",Txt("One filter at a time, before Detail Bands.",11))));
        Register("Final Finish",374,Col(Row(26,"*",Txt("FINAL SHARPEN",12,mint)),Band("Amount",control[24],v=>v+"%"),Band("Masking",control[25],v=>v+"%"),Row(26,"*",Txt("ORTON EFFECT",12,mint)),
            Band("Intensity",control[33],v=>v+"%"),Band("Radius",control[34],v=>v+" px"),
            Row(32,"* *",Btn("Levels · Tone · Color",()=>Float("Levels · Tone · Color")),Btn("Dodge & Burn…",()=>Float("Dodge & Burn")))));
        Gallery();
    }
    Button Step(int i,int dir){return Btn(dir<0?"−":"+",()=>control[18+i].Value+=dir);}
    TextBox Sharp(int i){
        var s=control[18+i];var t=Number();Action update=()=>t.Text=(s.Value/100).ToString("0.00");
        update();s.ValueChanged+=delegate{update();};t.LostFocus+=delegate{double x;if(double.TryParse(t.Text,out x)&&!double.IsNaN(x))s.Value=Math.Round(x*100);update();};return t;
    }
    StackPanel Band(string title,Slider slider,Func<double,string> format){
        var t=Txt(format(slider.Value));t.TextAlignment=TextAlignment.Right;slider.ValueChanged+=delegate{t.Text=format(slider.Value);};
        return Col(Row(22,"* 58",Txt(title),t),Row(23,"*",slider));
    }
    string selectedPreset;
    int selectedFactory=-1;
    string OverrideFile(int k){return System.IO.Path.Combine(folder,"Factory","look"+k+".ppwin");}
    Task ApplyGallery(){
        if(selectedPreset!=null)return Load(selectedPreset,false);
        if(selectedFactory>=0)return Look(selectedFactory);
        return Task.FromResult(0);
    }
    Task ChooseTile(int k,string path){
        selectedFactory=k;selectedPreset=path;looks.SelectedIndex=k;strength.Value=100;
        return ApplyGallery();
    }
    UniformGrid tiles=new UniformGrid{Columns=2};
    string folder=System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Planetary Studio","Presets");
    void FillGallery(){
        tiles.Children.Clear();
        for(int i=0;i<titles.Length;i++){
            int k=i;string path=OverrideFile(k);
            if(!testing&&File.Exists(path+".hidden"))continue;
            string local=!testing&&File.Exists(path)?path:null;
            string photo=local==null?System.IO.Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"gallery",i+".jpg"):path+".jpg";
            Tile(titles[i],photo,()=>ChooseTile(k,local));
        }
        if(!testing&&Directory.Exists(folder))foreach(string path in Directory.GetFiles(folder,"*.ppwin")){
            string p=path;Tile(System.IO.Path.GetFileNameWithoutExtension(p),p+".jpg",()=>ChooseTile(-1,p));
        }
    }
    void Tile(string title,string path,Func<Task> action){
        var tile=Do("",action,"#202020");tile.Height=118;
        tile.BorderThickness=new Thickness(1);tile.BorderBrush=tiles.Children.Count==looks.SelectedIndex?mint:Ink("#434343");
        tile.Click+=delegate{foreach(Button b in tiles.Children)b.BorderBrush=b==tile?mint:Ink("#434343");};tile.Margin=new Thickness(2);
        var im=new Image{Width=144,Height=85};
        if(File.Exists(path))using(var f=File.OpenRead(path))im.Source=BitmapDecoder.Create(f,BitmapCreateOptions.None,BitmapCacheOption.OnLoad).Frames[0];
        var label=Txt(title);label.HorizontalAlignment=HorizontalAlignment.Center;
        tile.Content=Col(im,label);tiles.Children.Add(tile);
    }
    Task StorePreset(int mode){
        if(mode!=0&&selectedFactory<0&&selectedPreset==null)return Task.FromResult(0);
        if(mode==2){
            if(MessageBox.Show("Delete this preset?","Planetary Studio",MessageBoxButton.YesNo)==MessageBoxResult.Yes){
                if(selectedFactory>=0){
                    Directory.CreateDirectory(System.IO.Path.Combine(folder,"Factory"));
                    File.WriteAllText(OverrideFile(selectedFactory)+".hidden","");
                }else if(selectedPreset!=null&&System.IO.Path.GetDirectoryName(selectedPreset)==folder){
                    File.Delete(selectedPreset);File.Delete(selectedPreset+".jpg");
                }
                selectedPreset=null;selectedFactory=-1;looks.SelectedIndex=-1;
            }
        }else{
            Directory.CreateDirectory(folder);
            string path=selectedPreset;
            if(mode==1&&selectedFactory>=0){path=OverrideFile(selectedFactory);Directory.CreateDirectory(System.IO.Path.GetDirectoryName(path));}
            if(mode==0||path==null){
                var dlg=new Microsoft.Win32.SaveFileDialog{InitialDirectory=folder,Filter="Processing preset|*.ppwin"};
                if(!dlg.ShowDialog(this).GetValueOrDefault())return Task.FromResult(0);
                path=dlg.FileName;selectedFactory=-1;looks.SelectedIndex=-1;
            }
            if(mode==1&&MessageBox.Show("Update this preset and thumbnail?","Planetary Studio",MessageBoxButton.YesNo)!=MessageBoxResult.Yes)return Task.FromResult(0);
            Save(path,false);selectedPreset=path;
            strength.Value=100;
            if(selectedFactory>=0||System.IO.Path.GetDirectoryName(path)==folder){
                var enc=new JpegBitmapEncoder();double z=Math.Min(1,320.0/rendered.PixelWidth);
                enc.Frames.Add(BitmapFrame.Create(new TransformedBitmap(rendered,new ScaleTransform(z,z))));
                using(var f=File.Create(path+".jpg"))enc.Save(f);
            }
        }
        FillGallery();return Task.FromResult(0);
    }
    void Gallery(){
        strength.AddHandler(System.Windows.Input.Mouse.MouseUpEvent,new System.Windows.Input.MouseButtonEventHandler(delegate(object sender,System.Windows.Input.MouseButtonEventArgs e){
            if(e.ChangedButton==System.Windows.Input.MouseButton.Left&&raw!=null)Execute(ApplyGallery);
        }),true);
        strength.KeyUp+=delegate{if(raw!=null)Execute(ApplyGallery);};
        var mode=Options("All Processing","Color Only");mode.SelectionChanged+=delegate{colorOnly.IsChecked=mode.SelectedIndex==1;};
        colorOnly.Checked+=delegate{mode.SelectedIndex=1;};colorOnly.Unchecked+=delegate{mode.SelectedIndex=0;};
        FillGallery();
        var grid=new ScrollViewer{Content=tiles,Height=330,VerticalScrollBarVisibility=ScrollBarVisibility.Hidden};
        var body=Col(grid,Row(30,"*",Seg(mode)),Line("Strength",strength,null,70),Row(32,"*",Txt("Click a preset to apply it")),Row(30,"* * *",Do("Add Preset…",()=>StorePreset(0)),Do("Update…",()=>StorePreset(1)),Do("Delete Preset…",()=>StorePreset(2))));
        body.ContextMenu=new ContextMenu();
        var load=new MenuItem{Header="Load preset…"};load.Click+=delegate{Execute(async delegate{var p=Pick("Preset|*.ppwin",false);if(p!=null)await Load(p,false);});};
        var cube=new MenuItem{Header="Create .cube from color sliders…"};cube.Click+=delegate{Execute(async delegate{var p=Pick("3D LUT|*.cube",true);if(p!=null){var s=Read();await Task.Run(()=>Cube(p,s));}});};
        body.ContextMenu.Items.Add(load);body.ContextMenu.Items.Add(cube);Register("Processing Presets",398,body);
    }
}
