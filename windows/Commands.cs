using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Imaging;
using System.Threading.Tasks;
using System.Diagnostics;
using D=System.Collections.Generic.Dictionary<string,object>;
partial class Studio {
 string progress="";double prevAngle,prevSharp;double brushSize=32,brushOpacity=100,brushSoft=50;
 static int Choice(string name,string choices){int i=Array.IndexOf(choices.Split(' '),name);Need(i>=0,"Unknown option");return i;}
 static string Ext(string name){return Path.GetExtension(name).TrimStart('.').ToLowerInvariant();}
 static bool Supported(string name){return "ser avi jpg jpeg png tif tiff fit fits fts bmp".Split(' ').Contains(Ext(name));}
 static string Encode(BitmapSource b){
  Need((long)b.PixelWidth*b.PixelHeight<=4000000,"Preview exceeds 4 MP");var e=new PngBitmapEncoder();e.Frames.Add(BitmapFrame.Create(b));
  using(var ms=new MemoryStream()){e.Save(ms);return Convert.ToBase64String(ms.ToArray());}
 }
 object WriteOutput(D args){
  string path=Allowed(Str(args,"path"),true);string ext=Ext(path);
  Need("jpg jpeg png tiff tif".Split(' ').Contains(ext),"PNG TIFF JPEG only");
  bool stack=Str(args,"kind")=="raw_stack";Need(stack?seq!=null&&raw!=seq.first:Str(args,"kind")=="finished","Specify current result or video stack");
  var b=stack?raw.Bitmap(raw.pixels):rendered;
  BitmapEncoder e=ext=="png"?(BitmapEncoder)new PngBitmapEncoder():ext.StartsWith("j")?(BitmapEncoder)new JpegBitmapEncoder{QualityLevel=95}:new TiffBitmapEncoder{Compression=TiffCompressOption.None};
  e.Frames.Add(BitmapFrame.Create(b));long n;
  using(var file=new FileStream(path,FileMode.CreateNew,FileAccess.ReadWrite,FileShare.None)){
   e.Save(file);file.Flush(true);n=file.Length;file.Position=0;
   var f=BitmapDecoder.Create(file,BitmapCreateOptions.PreservePixelFormat,BitmapCacheOption.OnLoad).Frames[0];
   Need(f.PixelWidth==b.PixelWidth&&f.PixelHeight==b.PixelHeight,"Export size mismatch");}
  return new{saved=Str(args,"path"),kind=Str(args,"kind"),bytes=n,width=b.PixelWidth,height=b.PixelHeight,receipt=Id(),image_id=imageID,revision};
 }
 object Report(){
  return new{receipt=Id(),image_id=imageID,revision,progress,phase=busy?"BUSY":raw==null?"EMPTY":frameMode?"FRAME":"READY",valid=seq==null?0:seq.first.valid,selected=Kept(),stacked=raw==null||frameMode?0:raw.count,
   width=rendered==null?0:rendered.PixelWidth,height=rendered==null?0:rendered.PixelHeight,rotation=current.opt[7],rgb_align=RGB(current),subject=current.opt[0]==0?"planet":"lunar_surface",
   values=current.values,tools=current.tools,finish=current.opt.Skip(8).Take(10),db=BrushDoc(current.db),strokes=current.paths.Count,profile=current.opt[1]==0?"strong":"detail",families=current.family==null?0:current.family[0],
   mode=startMode.SelectedIndex,alignment=align.SelectedIndex,scale=1+.5*drizzle.SelectedIndex,target=target.SelectedIndex,bayer=bayer.SelectedIndex,frame=frameIndex.Value,layer=current.active+1,layers=current.layers.Count};
 }
 async Task<object> Handle(int token,string op,D q){
  Need(token==session&&connect.Content.ToString()=="MCP ON","MCP OFF");
  string action=Str(q,"action"),view=Str(q,"view"),path=Str(q,"path");
  if(op=="ping")return new{message="PONG",receipt=Id()};
  if(op=="status")return Report();
  if(op=="cancel"){Need(progress=="STACKING"||progress=="AUTO_PICK","No stack or Auto Pick running");cancelStack(1);return new{message="Cancellation requested"};}
  Need(!busy&&!pending&&region==null&&painting==null,"Finish local edits first");
  if(op=="folders")return new{input=inputDir,export=outputDir};
  if(op=="files"){
   string folder=Allowed(path,false,true);int off=(int)Num(q,"offset");var list=new List<string>();var folders=new List<string>();
   foreach(var f in Directory.EnumerateFileSystemEntries(folder)){
    if((File.GetAttributes(f)&(FileAttributes.ReparsePoint|FileAttributes.Hidden))!=0)continue;
    string name=Path.GetFileName(f);
    if(Directory.Exists(f)){folders.Add(name);continue;}
    if(Supported(name)&&name.IndexOf(Str(q,"name"),StringComparison.OrdinalIgnoreCase)>=0&&(Str(q,"extension")==""||Str(q,"extension").ToLowerInvariant()==Ext(name)))list.Add(name);}
   list.Sort();folders.Sort();return new{files=list.Skip(off).Take(100),folders=folders.Skip(off).Take(100),next=(int?)(off+100<Math.Max(list.Count,folders.Count)?(int?)(off+100):null)};
  }
  busy=true;IsEnabled=false;
  try{
   if(op=="import"||op=="open_path"){
    if(op=="import"){Need(Str(q,"source")=="picker","Pinned Mac fixtures unavailable");await ImportDialog();}
    else{
     Need(raw==null||Str(q,"replace")=="replace_unedited"&&undo.Count==0&&projectPath==null&&current.values.All(value=>value==0)&&current.paths.Count==0,"Preserve current edits; use Import");
     Need(Supported(path),"Unsupported type");await Import(Allowed(path,false));}
    return Report();
   }
   Need(raw!=null,"Import first");
   if("bayer target seek preview quality pick_rank mode alignment scale pixfrac percent count auto_pick calculate save_stack rejections rejection_frame".Split(' ').Contains(op)){
    Need(seq!=null,"Import a video");int n=(int)Num(q,"frame",1),k=(int)Num(q,"rank");
    switch(op){
     case "rejections":return new{decode=seq.order.Count(x=>x==-1),stripes=seq.order.Count(x=>x==-2)};
     case "rejection_frame":Need(n>=1&&n<=seq.order.Length,"Invalid frame");return new{frame=n,reason=seq.order[n-1]==-1?"decode":seq.order[n-1]==-2?"stripe":"passed"};
     case "quality":case "pick_rank":
      Need(k>=0&&k<=seq.first.valid,"Rank unavailable");
      if(k==0)return new{curve=seq.first.scores,valid=seq.first.valid};
      int idx=Array.IndexOf(seq.order,k)+1;if(op=="pick_rank"){frameIndex.Value=idx;ShowIndex();}
      return new{rank=k,frame=idx,score=seq.cache[(k-1)*6+1]};
     case "seek":Need(n>0&&n<=seq.order.Length,"Frame outside capture");frameIndex.Value=n;ShowIndex();break;
     case "preview":if(view=="stack"){Need(raw!=seq.first,"No stack");frameMode=false;preview.Source=rendered;Info();}else{frameIndex.Value+=view=="previous"?-1:1;ShowIndex();}break;
     case "target":case "bayer":Need(undo.Count==0&&projectPath==null,"Preserve edits");syncing=true;
      try{if(op=="target")target.SelectedIndex=Choice(Str(q,"target"),"planet lunar_surface");else bayer.SelectedIndex=Choice(Str(q,"pattern"),"auto mono RGGB GRBG GBRG BGGR");}finally{syncing=false;}
      await Import(seq.original);break;
     case "mode":int m=Choice(Str(q,"mode"),"manual auto_a auto_b");Need(m==0||seq.surface==0,"Planet only");startMode.SelectedIndex=m;
      if(m!=0&&!frameMode&&raw.w==seq.first.w*2)await Change19(x=>StartMode(x,m));break;
     case "alignment":Need(seq.surface==0&&startMode.SelectedIndex==0,"Manual Planet only");align.SelectedIndex=Choice(Str(q,"alignment"),"global local");break;
     case "scale":Need(seq.surface==0&&startMode.SelectedIndex==0&&align.SelectedIndex==0,"Manual Global Planet only");drizzle.SelectedIndex=Choice(Str(q,"scale"),"native 1.5x 2x");break;
     case "pixfrac":pixfrac.Value=Num(q,"percent");break;
     case "percent":percent.Value=Num(q,"percent");break;
     case "count":Need(Num(q,"count")<=seq.first.valid,"Too many frames");percent.Value=100*Num(q,"count")/seq.first.valid;break;
     case "auto_pick":Need(seq.surface==0&&seq.first.valid>=32,"Need 32 valid planet frames");progress="AUTO_PICK";cancelStack(0);try{int keep=await Task.Run(()=>seq.Rank(true));percent.Value=100.0*keep/seq.first.valid;}finally{progress="";cancelStack(0);}break;
     case "calculate":Need(Str(q,"intent")=="configured"||startMode.SelectedIndex==0&&current.values.All(value=>value==0)&&current.opt.SequenceEqual(Defaults19())&&current.tools.SequenceEqual(new State().tools)&&current.layers.Count==0&&current.paths.Count==0&&current.extra.All(value=>value==0)&&current.curves.SelectMany(x=>x).SequenceEqual(Defaults().SelectMany(x=>x)),"Raw requires Manual and neutral processing");
      progress="STACKING";try{await CalculateStack();if(Str(q,"intent")=="raw_only")Need(result.SequenceEqual(raw.pixels),"Raw mismatch");progress="DONE "+raw.count;}catch{progress="Failed";throw;}break;
     case "save_stack":Need(raw!=seq.first,"No stack");await Output(true);break;
    }
    return Report();
   }
   Need(!frameMode&&preview.Source==rendered,"Show the processed stack");
   if(op=="details"||op=="color"||op=="db_status")return Report();
   if(op!="sharpening"&&op!="set_rotation")Need(imageID==Str(q,"image_id")&&revision==Num(q,"revision",-1),"Stale image or revision");
   if(op=="export_path")return WriteOutput(q);
   var s=current.Clone();var o=s.opt;var t=s.tools;var v=s.values;var dim=new int[2];
   if(op=="image"||op=="db_preview"||op=="color_map"){
    Need(Str(q,"share")=="send_png_to_client","Explicit share required");BitmapSource bmp=rendered;
    if(op=="image"&&view=="raw")bmp=raw.Bitmap(raw.pixels);
    if(op=="db_preview"&&view!="result"||op=="color_map"&&view=="selection"){
     var pixels=op=="color_map"?Calculate(raw,s,dim,2):Stage(raw,s,dim,view=="before"?1:2);
     bmp=BitmapSource.Create(dim[0],dim[1],96,96,System.Windows.Media.PixelFormats.Rgb48,null,pixels,dim[0]*6);}
    if(op=="color_map"&&view=="families")bmp=FamilyMap(s,rendered.PixelWidth,rendered.PixelHeight);
    Need(bmp!=null,"Analyze first");return new{png=Encode(bmp),image_id=imageID,revision,receipt=Id()};}
   Func<string,double,double> get=(key,old)=>Num(q,key,old);
   Func<string,int,int> integer=(key,old)=>(int)Math.Round(get(key,old));
   int band=Array.IndexOf(new[]{"fine","medium","coarse"},op);
   if(band>=0){v[band]=integer("gain_"+op,v[band]);t[21+band]=integer("noise_"+op,(int)t[21+band]);t[12+band]=(float)get("radius_"+op,t[12+band]/100.0)*100;t[15+band]=integer("center_"+op,(int)t[15+band]);t[18+band]=(float)get("sharp_"+op,t[18+band]/100.0)*100;}
   else switch(op){
    case "histogram":return new{histogram=Stats(raw,s,3),image_id=imageID,revision};
    case "rotation":case "set_rotation":
     if(action=="status")return Report();double a=o[7];o[7]=action=="previous"||Str(q,"angle")=="previous"?prevAngle:action=="reset"?0:op=="rotation"?Math.Round(Num(q,"angle_degrees"),2):Num(q,"angle");prevAngle=a;break;
    case "sharpening":case "final":
     if(action=="get")return Report();double oldSharp=t[24];t[24]=(float)(action=="previous"?prevSharp:get("amount",t[24]));prevSharp=oldSharp;t[25]=(float)get("masking",t[25]);break;
    case "rgb_align":
     if(action=="status")return Report();if(action=="auto")AutoRGB(s);else if(action=="reset")Array.Clear(o,2,4);else{int i=2;foreach(var key in RGB(s).Keys){Need(q.ContainsKey(key),"Four offsets required");o[i++]=Math.Round(Num(q,key),2);}}break;
    case "deconvolution":
     double planet=get("planet_amount",(o[0]==0?v[3]:o[6])/32),lunar=get("lunar_amount",(o[0]!=0?v[3]:o[6])/32);
     if(q.ContainsKey("subject"))o[0]=Choice(Str(q,"subject"),"planet lunar_surface");
     o[6]=Math.Round(32*(o[0]==0?lunar:planet));v[3]=(int)Math.Round(32*(o[0]==0?planet:lunar));v[4]=(int)Math.Round(get("radius_px",v[4]/10.0)*10);
     if(Str(q,"method")=="wiener"||Str(q,"method")==""&&v[4]!=0)v[3]=0;else v[4]=0;t[27]=(float)get("mix",t[27]);break;
    case "denoise":if(q.ContainsKey("profile"))o[1]=Choice(Str(q,"profile"),"strong detail");v[5]=integer("ai_amount",v[5]);v[6]=integer("nlm_amount",v[6]);
     string mode=Str(q,"mode");if(mode=="off"||mode=="ai")v[6]=0;if(mode=="off"||mode=="nlm")v[5]=0;Need(v[5]*v[6]==0,"Specify denoise mode");break;
    case "bands":t[28]=Choice(Str(q,"algorithm"),"gaussian classic");break;
    case "clahe":t[29]=(float)get("intensity",t[29]);t[30]=(float)get("local_scale",t[30]);t[31]=(float)get("contrast_limit",t[31]);t[32]=(float)get("balance",t[32]);break;
    case "orton":t[33]=(float)get("orton_intensity",t[33]);t[34]=(float)get("orton_radius_px",t[34]);break;
    case "mask":int j=0;foreach(string key in new[]{"x","y","rx","ry"}){double z=j%2==0?raw.w:raw.h;t[j]=(float)(get(key,t[j]*z)/z);Need(t[j]<=1,"Mask coordinates outside source");j++;}
     t[4]=(float)get("angle",t[4]);t[5]=(float)get("feather",t[5]);t[26]=(float)get("limb",t[26]);break;
    case "clear_mask":Array.Clear(t,0,4);break;
    case "global_color":v[7]=integer("temperature",v[7]);v[8]=integer("tint",v[8]);v[9]=integer("saturation",v[9]);v[10]=integer("vibrance",v[10]);s.extra[0]=(float)get("black_point",s.extra[0]);break;
    case "reference":string from=Str(q,"source");
     if(from=="picker"){syncing=true;reference.SelectedIndex=5;syncing=false;await ChangeReference();return Report();}
     if(from=="off")v[11]=0;else{if(from!=""&&from!="custom")s.lut=new[]{"Jupiter.cube","Saturn.txt","Mars.txt"}[Choice(from,"jupiter_cassini saturn_cassini mars_hubble")];v[11]=integer("mix",v[11]==0?100:v[11]);}break;
    case "mixer":int b=Choice(Str(q,"band"),"red orange yellow green cyan blue magenta");int z0=1+b*3;foreach(string key in new[]{"hue","saturation","brightness"}){s.extra[z0]=(float)get(key,s.extra[z0]*100)/100;z0++;}break;
    case "curve":int ch=Choice(Str(q,"channel"),"luminance red green blue chroma saturation");s.curves[ch]=q.ContainsKey("points")?Points(q).SelectMany(p=>new[]{(float)p.X,(float)p.Y}).ToArray():Identity(ch);Need(s.curves[ch].Length<=32,"Too many points");break;
    case "selection":case "selective":case "brush":case "sample_color":Selection19(s,q,op);break;
    case "analyze_families":await Task.Run(()=>AnalyzeFamilies(raw,s));break;
    case "families":case "family":
     Need(s.family!=null,"Analyze first");if(op=="family"){int k=24+2*(integer("family",1)-1);Need(k>=24&&k<24+s.family[0]*2,"Family unavailable");o[k]=get("hue",o[k]);o[k+1]=get("saturation",o[k+1]);}
     else{o[20]=get("apply",o[20]);o[21]=get("amount",o[21]);o[22]=get("softness",o[22]);o[23]=get("limb_correction",o[23]);}break;
    case "levels":case "tone":case "finish_color":int col=8;foreach(string key in "black white gamma exposure_ev contrast highlights shadows saturation temperature tint".Split(' ')){o[col]=get(key,o[col]);col++;}break;
    case "auto_levels":Array.Copy(Stats(raw,s,4),0,o,8,10);break;
    case "pick_white":PickWB(s,new Point(Num(q,"x"),Num(q,"y")));break;
    case "reset":case "color_reset":ResetGroup(s,Str(q,"group"));break;
    case "restore":case "color_undo":Need(undo.Count>0,"No changes to restore");await History(true);return Report();
    case "db_set":Controls(q,s.db);break;
    case "db_stroke":case "db_erase":if(op=="db_erase")s.db[0]=2;s.AddStroke(Points(q));break;
    case "db_undo":UndoStroke(s);break;
    case "db_reset":s.db[9]=60;if(Str(q,"scope")=="all"){s.paths.Clear();s.db=DBDefault();}break;
    default:throw new Exception("Unknown command");
   }
   await Render(raw,s,true);return Report();
  }finally{busy=false;IsEnabled=true;}
 }
 void ResetGroup(State s,string group){
  var d=new State();bool all=group=="all_details",color=group=="all_color";
  for(int i=0;i<3;i++)if(all||group=="bands"||group==new[]{"fine","medium","coarse"}[i]){
   s.values[i]=0;for(int j=12+i;j<24;j+=3)s.tools[j]=d.tools[j];}
  if(all||group=="bands")s.tools[28]=0;
  if(all||group=="deconvolution"){s.values[3]=s.values[4]=0;s.opt[0]=s.opt[6]=0;s.tools[27]=100;}
  if(all||group=="denoise"){s.values[5]=s.values[6]=0;s.opt[1]=0;}
  if(all||group=="mask"){Array.Copy(d.tools,s.tools,6);s.tools[26]=0;}
  if(all||group=="clahe")Array.Copy(d.tools,29,s.tools,29,4);
  if(all||group=="final")s.tools[24]=s.tools[25]=0;
  if(all||group=="orton")Array.Copy(d.tools,33,s.tools,33,2);
  if(color||group=="global_color"){Array.Clear(s.values,7,4);s.extra[0]=0;}
  if(color||group=="reference"){s.values[11]=0;s.lut=d.lut;Array.Clear(s.extra,30,15);}
  if(color||group=="mixer")Array.Clear(s.extra,1,21);
  if(color||group=="curves")s.curves=d.curves;
  if(color||group=="selections"){s.layers.Clear();s.active=0;}
  if(group=="selection"&&s.layers.Count>0)s.layers[s.active]=new Layer();
  if(color||group=="families"){s.family=null;Array.Copy(d.opt,20,s.opt,20,18);}
  if(color||group=="last"||group=="levels")Array.Copy(d.opt,8,s.opt,8,3);
  if(color||group=="last"||group=="tone")Array.Copy(d.opt,11,s.opt,11,4);
  if(color||group=="last"||group=="finish_color")Array.Copy(d.opt,15,s.opt,15,3);
 }
 void Selection19(State s,D q,string op){
  string act=Str(q,"action"),kind=Str(q,"kind");
  if(act=="add"){s.layers.Add(new Layer());s.active=s.layers.Count-1;}
  if(s.layers.Count==0)s.layers.Add(new Layer());
  if(q.ContainsKey("layer")){int index=(int)Num(q,"layer")-1;Need(index>=0&&index<s.layers.Count,"Invalid layer");s.active=index;}
  if(act=="remove"){s.layers.RemoveAt(s.active);s.active=Math.Max(0,s.active-1);return;}
  if(act=="reset")s.layers[s.active]=new Layer();
  var l=s.layers[s.active];var v=l.v;
  if(kind!=""&&l.Manual!=(kind=="manual")){l.alpha=null;v[0]=kind=="manual"?1:0;v[2]=0;}
  if(act=="clear_brush")l.alpha=null;
  if(op=="selective"){
   var keys="kind enabled invert luminance_only - - - - hue_range feather min_luma max_luma hue_shift saturation brightness temperature tint".Split(' ');
   for(int i=1;i<keys.Length;i++)if(q.ContainsKey(keys[i]))v[i]=(float)(Num(q,keys[i])/(i>=13?100:1));
   Need(v[10]<=v[11],"Invalid luminance range");l.Validate();
  }
  if(op=="sample_color"){
   Need(!l.Manual,"Automatic layer required");int[] dim=new int[2];var a=Calculate(raw,s,dim,1);
   int x=(int)(Num(q,"x")*dim[0]),y=(int)(Num(q,"y")*dim[1]);Need(x<dim[0]&&y<dim[1],"Outside image");
   for(int i=0;i<3;i++)v[5+i]=a[(x+dim[0]*y)*3+i];v[4]=1;v[3]=0;
  }
  if(op!="brush")return;
  brushSize=Num(q,"size_px",brushSize);brushOpacity=Num(q,"opacity",brushOpacity);brushSoft=Num(q,"softness",brushSoft);
  if(act=="settings")return;
  Need(l.Manual?(act=="paint"||act=="erase"):(act=="subtract"||act=="restore"),"Wrong brush mode");
  int[] g=Region(s,raw.w,raw.h);double angle=s.opt[7]*Math.PI/180;Point? prev=null;
  using(var stroke=new Stroke(raw,l))foreach(Point p in Points(q)){
   double x=(p.X-.5)*rendered.PixelWidth,y=(p.Y-.5)*rendered.PixelHeight;
   double u=x*Math.Cos(angle)+y*Math.Sin(angle),w=-x*Math.Sin(angle)+y*Math.Cos(angle);
   var cur=new Point((g[0]+g[2])*.5+(s.tools[10]>0?-u:u),(g[1]+g[3])*.5+(s.tools[11]>0?-w:w));
   stroke.Line(prev??cur,cur,brushSize,brushSoft,brushOpacity,act=="paint"||act=="restore");prev=cur;
  }
 }
 async Task Verify19(){
  var f=new Frame(80,60);for(int i=0;i<f.pixels.Length;i++)f.pixels[i]=(ushort)(16000+i%15000);
  var s=new State();int[] d=new int[2];var src=Calculate(f,s,d,0);
  s.opt[7]=90;Calculate(f,s,d,0);Assert13(d[0]==60&&d[1]==80,"Rotate 90");
  s.opt[7]=0;s.db[1]=0;s.db[2]=18;s.AddStroke(new List<Point>{new Point(.5,.5)});
  var full=Calculate(f,s,d,0);s.db[9]=0;Assert13(!src.SequenceEqual(full)&&src.SequenceEqual(Calculate(f,s,d,0)),"Dodge and zero Mix");
  s.db[9]=60;UndoStroke(s);Assert13(src.SequenceEqual(Calculate(f,s,d,0)),"Undo stroke");
  Forget();await Render(f,new State(),false);
  var testRoot=Path.Combine(Path.GetTempPath(),Guid.NewGuid().ToString("N"));
  var inbox=Directory.CreateDirectory(Path.Combine(testRoot,"input"));var outbox=Directory.CreateDirectory(Path.Combine(testRoot,"output"));
  File.Copy("auto.ser",Path.Combine(inbox.FullName,"planet.ser"));
  Toggle();Grant(inbox.FullName,false);Grant(outbox.FullName,true);
  try{
   var start=new ProcessStartInfo(Path.Combine(homeDir,@"runtime\python.exe"),"-I -B windows/pipe_test.py"){UseShellExecute=false,CreateNoWindow=true,RedirectStandardError=true,RedirectStandardOutput=true};
   start.EnvironmentVariables["PS_PIPE_TEST"]="test";
   using(var child=Process.Start(start)){
    var task=Task.Run(()=>child.WaitForExit(90000));
    if(!await task){child.Kill();throw new Exception("IPC timeout");}
    File.AppendAllText("smoke.log",child.StandardOutput.ReadToEnd()+child.StandardError.ReadToEnd());
    Assert13(child.ExitCode==0,"Packaged MCP");
   }
  }finally{StopServer();Forget();Directory.Delete(testRoot,true);}
 }
}
