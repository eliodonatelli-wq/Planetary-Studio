using System;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Imaging;
using System.Web.Script.Serialization;
using System.Collections.Generic;
using D=System.Collections.Generic.Dictionary<string,object>;
partial class Studio {
 static JavaScriptSerializer Serializer(){return new JavaScriptSerializer{MaxJsonLength=96000000,RecursionLimit=48};}
 static string Json(object o){return Serializer().Serialize(o);}
 static string Id(){return Guid.NewGuid().ToString("N");}
 static void Need(bool b,string text){if(!b)throw new InvalidOperationException(text);}
 static string Str(D d,string k){return d.ContainsKey(k)?Convert.ToString(d[k]):"";}
 static double[] Vec(object o){return ((System.Collections.IEnumerable)o).Cast<object>().Select(x=>Convert.ToDouble(x)).ToArray();}
 static string homeDir=AppDomain.CurrentDomain.BaseDirectory;
 static string[] brushKeys="tool mode radius_px opacity erase_opacity softness min_luma max_luma blur_px mix chroma".Split(' ');
 static string[] brushTools={"dodge","burn","erase"},brushMode={"free","mask","balanced"};
 static D BrushDoc(double[] v){
  var d=new D();for(int i=0;i<11;i++)d[brushKeys[i]]=i==0?(object)brushTools[(int)v[i]]:i==1?(object)brushMode[(int)v[i]]:v[i];return d;
 }
 static double[] Controls(D d,double[] v){
  for(int i=0;i<11;i++)if(d.ContainsKey(brushKeys[i]))v[i]=i==0?Array.IndexOf(brushTools,Str(d,"tool")):i==1?Array.IndexOf(brushMode,Str(d,"mode")):Num(d,brushKeys[i]);
  CheckDB(v);return v;
 }
 static void CheckDB(double[] v){
  double[] lo={0,0,1,.1,1,0,0,0,0,0,0},hi={2,2,750,12,100,100,100,100,60,100,100};
  Need(v.Length>=11&&v[6]<=v[7],"Brush settings");for(int i=0;i<11;i++)Need(v[i]>=lo[i]&&v[i]<=hi[i],"Invalid brush");
 }
 static D RGB(State s){return new D{{"red_x",s.opt[2]},{"red_y",s.opt[3]},{"blue_x",s.opt[4]},{"blue_y",s.opt[5]}};}
 partial class State {
  public void Restore19(object[] a,bool project){
   opt=Vec(a[0]);db=Vec(a[1]);CheckDB(db);Need(opt.Length==38&&opt.All(x=>Math.Abs(x)<=3200)&&opt[0]>=0&&opt[0]<=1&&opt[1]>=0&&opt[1]<=1&&opt[10]>0,"Invalid project");
   if(!project)return;
   foreach(object path in (System.Collections.IEnumerable)a[2]){
    var pts=Vec(path);CheckDB(pts);Need(pts.Length>=14&&pts.Length==12+2*pts[11]&&pts.Skip(12).All(x=>x>=0&&x<=1),"Brush path");paths.Add(pts);}
   regionKey=(string)a[3];if(a[4]!=null)family=((System.Collections.IEnumerable)a[4]).Cast<object>().Select(Convert.ToByte).ToArray();
  }
 }
 void Save19(D p,D sl,State s){
  p["deconvLunar"]=s.opt[0]!=0;p["aiProfile"]=s.opt[1]!=0;p["rotationDegrees"]=s.opt[7];
  sl["planetPosition"]=s.opt[0]==0?s.values[3]:s.opt[6];sl["lunarPosition"]=s.opt[0]==1?s.values[3]:s.opt[6];
  if(s.opt[0]==1){double x=s.values[3]/3200.0;sl["ai"]=Math.Round(3200*x*(.1+.9*x*x));}
  p["lastFinish"]=s.opt.Skip(8).Take(10).ToArray();
 }
 static int[] Region(State s,int w,int h){
  return s.tools[8]>s.tools[6]?Enumerable.Range(0,4).Select(k=>(int)Math.Floor(.5+s.tools[6+k]*(k%2==0?w:h))).ToArray():new[]{0,0,w,h};
 }
 void Local19(D doc,State s){
  int[] g=Region(s,raw.w,raw.h);doc.Remove("colorFamilies");doc.Remove("dodgeBurn01");
  if(s.family!=null){int n=s.family[0],len=1+3*n+(g[2]-g[0])*(g[3]-g[1])*n;
   doc["colorFamilies"]=new D{{"masks",s.family.Take(len).ToArray()},{"limbMap",s.family.Skip(len).ToArray()},{"region",g},{"limb",s.opt[23]},{"values",s.opt.Skip(24).Take(2*n).ToArray()},{"soft",s.opt[22]},{"amount",s.opt[21]},{"apply",s.opt[20]!=0}};}
  if(s.paths.Count>0)doc["dodgeBurn01"]=new D{{"controls",BrushDoc(s.db)},{"geometry",g.Select(x=>(double)x).Concat(new[]{s.opt[7],s.tools[10],s.tools[11]}).ToArray()},{"strokes",s.paths.Select(a=>new D{{"controls",BrushDoc(a)},{"points",Enumerable.Range(0,(int)a[11]).Select(i=>new[]{a[12+i*2],a[13+i*2]}).ToArray()}}).ToArray()}};
 }
 void Load19(D p,D sl,State s,D doc){
  s.opt[0]=Num(p,"deconvLunar")==0?0:1;s.opt[1]=Num(p,"aiProfile")==0?0:1;s.opt[7]=Math.IEEERemainder(Num(p,"rotationDegrees"),360);
  if(sl.ContainsKey("planetPosition")){s.opt[6]=Num(sl,s.opt[0]==0?"lunarPosition":"planetPosition");if(Num(p,"deconv")==1)s.values[3]=(int)Num(sl,s.opt[0]==1?"lunarPosition":"planetPosition");}
  if(p.ContainsKey("lastFinish")){var a=Vec(p["lastFinish"]);Need(a.Length==10&&a[2]>0&&a.All(x=>Math.Abs(x)<=100),"Invalid levels");a.CopyTo(s.opt,8);}
  if(doc.ContainsKey("rgb08")){var a=(D)doc["rgb08"];int i=2;foreach(var k in new[]{"red_x","red_y","blue_x","blue_y"})s.opt[i++]=Math.Max(-12,Math.Min(12,Num(a,k)));}
  if(doc.ContainsKey("colorFamilies")){var f=(D)doc["colorFamilies"];var m=(byte[])f["masks"];int n=m[0];Need(n>0&&n<=7,"Family count");
   s.family=m.Concat(f.ContainsKey("limbMap")?(byte[])f["limbMap"]:new byte[0]).ToArray();
   s.opt[20]=Num(f,"apply");s.opt[21]=Num(f,"amount",100);s.opt[22]=Num(f,"soft",20);s.opt[23]=Num(f,"limb");Vec(f["values"]).CopyTo(s.opt,24);}
 }
 void LoadDB(D doc,State s,Frame f){
  if(!doc.ContainsKey("dodgeBurn01"))return;
  var d=(D)doc["dodgeBurn01"];var cfg=Controls((D)d["controls"],DBDefault());
  Need(Vec(d["geometry"]).SequenceEqual(Region(s,f.w,f.h).Select(x=>(double)x).Concat(new[]{s.opt[7],s.tools[10],s.tools[11]})),"Dodge & Burn geometry mismatch");
  foreach(D stroke in Items(d,"strokes")){s.db=Controls((D)stroke["controls"],DBDefault());s.AddStroke(Points(stroke));}s.db=cfg;
 }
 static List<Point> Points(D q){
  var a=((System.Collections.IEnumerable)q["points"]).Cast<object>().Select(Vec).ToList();
  Need(a.Count>0&&a.Count<=4096&&a.All(p=>p.Length==2&&p.All(x=>x>=0&&x<=1)),"Invalid points");return a.Select(p=>new Point(p[0],p[1])).ToList();
 }
 Button connect;TextBlock skipped;string inputDir,outputDir;
 int session;volatile NamedPipeServerStream pipe;
 string imageID=Id();long revision;
 void StopServer(){Interlocked.Increment(ref session);inputDir=outputDir=null;var p=pipe;pipe=null;if(p!=null)p.Dispose();connect.Content="MCP OFF";connect.Background=Ink("#96252B");}
 void Toggle(){
  if((string)connect.Content=="MCP ON"){StopServer();return;}
  int s=Interlocked.Increment(ref session);connect.Content="MCP ON";connect.Background=Ink("#24734C");
  Task.Run(()=>Listen(s));
 }
 string PipeName(){return "PlanetaryStudio1961"+(testing?"test":"");}
 async Task Listen(int s){
  var sid=WindowsIdentity.GetCurrent().User;var acl=new PipeSecurity();acl.SetAccessRuleProtection(true,false);
  acl.AddAccessRule(new PipeAccessRule(sid,PipeAccessRights.FullControl,AccessControlType.Allow));
  while(session==s)try{
   using(var p=new NamedPipeServerStream(PipeName(),PipeDirection.InOut,1,PipeTransmissionMode.Byte,PipeOptions.Asynchronous,65536,65536,acl)){
    pipe=p;if(s!=session)return;await p.WaitForConnectionAsync();
    string line=await new StreamReader(p).ReadLineAsync();if(line==null||line.Length>131072)continue;
    string response;
    try{D q=Serializer().Deserialize<D>(line);var task=Dispatcher.InvokeAsync(()=>Handle(s,(string)q["op"],(D)q["args"]));response=Json(await (await task.Task));}
    catch(Exception e){response=Json(new{error=e.Message});}
    if(session==s){byte[] b=Encoding.UTF8.GetBytes(response+"\n");await p.WriteAsync(b,0,b.Length);p.WaitForPipeDrain();}
   }
  }catch(Exception e){if(session==s){Dispatcher.BeginInvoke(new Action(()=>{if(s==session){StopServer();status.Text=e.Message;}}));}return;}
 }
 void AddMCP(Menu menu){
  var m=new MenuItem{Header="MCP"};menu.Items.Add(m);
  foreach(string key in new[]{"Allow Input Folder…","Allow Export Folder…","Revoke Both","Plugin Status","Install","Update","Remove"}){
   string k=key;MenuAction(m,key,async delegate{
    if(k.StartsWith("Allow")){
     using(var f=new System.Windows.Forms.FolderBrowserDialog()){
      if(f.ShowDialog()!=System.Windows.Forms.DialogResult.OK)return;
      Grant(f.SelectedPath,k.Contains("Export"));}return;}
    if(k=="Revoke Both"){inputDir=outputDir=null;return;}
    if(k!="Plugin Status"&&MessageBox.Show(this,k+" Planetary Studio MCP in the personal catalog? A backup will be kept. Windows client support is unverified.","Planetary Studio",MessageBoxButton.YesNo)!=MessageBoxResult.Yes)return;
    var start=new System.Diagnostics.ProcessStartInfo(Path.Combine(homeDir,@"runtime\python.exe"),"-I -B \""+Path.Combine(homeDir,"manage.py")+"\" "+(k=="Plugin Status"?"status":k.ToLowerInvariant())){UseShellExecute=false,RedirectStandardError=true,RedirectStandardOutput=true,CreateNoWindow=true};
    using(var p=System.Diagnostics.Process.Start(start)){var err=await p.StandardError.ReadToEndAsync();string msg=p.StandardOutput.ReadToEnd();p.WaitForExit();Need(p.ExitCode==0,err);MessageBox.Show(this,k=="Plugin Status"?msg:"Restart the desktop client and start a new chat. Enable MCP and test ping. Backup: "+msg);}
   });
  }
 }
 static void SafeEntry(string path){Need((File.GetAttributes(path)&FileAttributes.ReparsePoint)==0,"Links not allowed");}
 void Grant(string path,bool output){
  var p=Path.GetFullPath(path).TrimEnd('\\')+"\\";
  Need(!p.StartsWith(@"\\")&&p.Length>3&&new DriveInfo(p.Substring(0,3)).DriveType!=DriveType.Network,"Choose a local folder");
  for(var d=new DirectoryInfo(p);d!=null;d=d.Parent)SafeEntry(d.FullName);
  var other=output?inputDir:outputDir;
  Need(other==null||(!p.StartsWith(other,StringComparison.OrdinalIgnoreCase)&&!other.StartsWith(p,StringComparison.OrdinalIgnoreCase)),"Choose separate folders");
  if(output)outputDir=p;else inputDir=p;
 }
 string Allowed(string path,bool output,bool folder=false){
  var root=output?outputDir:inputDir;Need(root!=null,"Authorize the folder locally first");
  for(var d=new DirectoryInfo(root);d!=null;d=d.Parent)SafeEntry(d.FullName);
  if(folder&&path=="")return root;
  Need(!Path.IsPathRooted(path)&&path.Length<230,"Relative paths only");var parts=path.Replace('/','\\').Split('\\');string full=root;
  for(int i=0;i<parts.Length;i++){
   string a=parts[i];Need(a.Length>0&&!a.StartsWith(".")&&!a.EndsWith(".")&&a==a.Trim()&&a.IndexOfAny(Path.GetInvalidFileNameChars())<0&&!System.Text.RegularExpressions.Regex.IsMatch(a,@"^(CON|AUX|PRN|NUL|COM\d|LPT\d)(\.|$)",System.Text.RegularExpressions.RegexOptions.IgnoreCase),"Unsafe name");
   full=Path.GetFullPath(Path.Combine(full,a));Need(full.StartsWith(root,StringComparison.OrdinalIgnoreCase),"Outside authorized folder");if(!output||i<parts.Length-1)SafeEntry(full);
  }
  return full;
 }
}
