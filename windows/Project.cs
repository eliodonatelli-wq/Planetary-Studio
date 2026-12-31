using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections;
using System.Collections.Generic;
using System.Threading.Tasks;
using D=System.Collections.Generic.Dictionary<string,object>;

partial class Studio {
    // Only the property-list types used by Planetary Studio. No object activation.
    sealed class Plist {
        byte[] data;
        int trailer,offsets,os,rs,count,budget=6000000;
        long bytesLeft=400000000;
        ulong U(int p,int n){
            if(n<1||n>8||p<0||p>data.Length-n)throw new InvalidDataException();
            ulong x=0;for(int i=0;i<n;i++)x=(x<<8)|data[p+i];return x;
        }
        int N(int p,int n){return checked((int)U(p,n));}
        object Read(int id,int depth){
            if(id<0||id>=count||depth>20||--budget<0)throw new InvalidDataException();
            int p=N(offsets+id*os,os);
            if(p<8||p>=offsets)throw new InvalidDataException();
            int t=data[p++],k=t>>4,n=t&15;
            if(t==8||t==9)return t==9;
            if(k==1)return unchecked((long)U(p,1<<n));
            if(k==2&&n==2)return BitConverter.ToSingle(BitConverter.GetBytes((uint)U(p,4)),0);
            if(k==2&&n==3)return BitConverter.Int64BitsToDouble((long)U(p,8));
            if(n==15){
                int tag=data[p++];if(tag<16||tag>19)throw new InvalidDataException();
                int size=1<<(tag-16);n=N(p,size);p+=size;
            }
            if(n>offsets-p||(bytesLeft-=n)<0)throw new InvalidDataException();
            if(k==4){var a=new byte[n];Buffer.BlockCopy(data,p,a,0,n);return a;}
            if(k==5)return Encoding.ASCII.GetString(data,p,n);
            if(k==6)return Encoding.BigEndianUnicode.GetString(data,p,checked(2*n));
            if(n>budget||n>1000000||(long)n*rs*(k==13?2:1)>offsets-p)throw new InvalidDataException();
            if(k==10){
                var a=new object[n];for(int i=0;i<n;i++)a[i]=Read(N(p+i*rs,rs),depth+1);return a;
            }
            if(k==13){
                var d=new D();for(int i=0;i<n;i++)d.Add((string)Read(N(p+i*rs,rs),depth+1),Read(N(p+(n+i)*rs,rs),depth+1));return d;
            }
            throw new InvalidDataException("Unsupported project field.");
        }
        public D Open(string path){
            using(var f=File.OpenRead(path)){
                if(f.Length<41||f.Length>320000000)throw new InvalidDataException();
                data=new BinaryReader(f).ReadBytes((int)f.Length);
            }
            if(Encoding.ASCII.GetString(data,0,8)!="bplist00")throw new InvalidDataException("Expected a binary Planetary Studio project.");
            trailer=data.Length-32;os=data[trailer+6];rs=data[trailer+7];count=N(trailer+8,8);offsets=N(trailer+24,8);
            if(os<1||os>8||rs<1||rs>8||count>(trailer-offsets)/os)throw new InvalidDataException();
            return (D)Read(N(trailer+16,8),0);
        }
        List<long> index=new List<long>();
        Stream stream;
        void Put(long x,int size){for(int i=size-1;i>=0;i--)stream.WriteByte((byte)(x>>(8*i)));}
        void Header(int kind,int n){
            Put(kind+Math.Min(n,15),1);if(n>=15){Put(18,1);Put(n,4);}
        }
        int Add(object o){
            var d=o as D;var blob=o as byte[];var str=o as string;
            int[] refs=null;
            if(d!=null)refs=d.Keys.Cast<object>().Concat(d.Values).Select(Add).ToArray();
            else if(blob==null&&str==null&&o is IEnumerable)refs=((IEnumerable)o).Cast<object>().Select(Add).ToArray();
            int id=index.Count;index.Add(stream.Position);
            if(refs!=null){Header(d==null?160:208,d==null?refs.Length:d.Count);foreach(int i in refs)Put(i,4);}
            else if(blob!=null){Header(64,blob.Length);stream.Write(blob,0,blob.Length);}
            else if(str!=null){var b=Encoding.BigEndianUnicode.GetBytes(str);Header(96,str.Length);stream.Write(b,0,b.Length);}
            else if(o is bool)Put((bool)o?9:8,1);
            else if(o is double||o is float){Put(35,1);Put(BitConverter.DoubleToInt64Bits(Convert.ToDouble(o)),8);}
            else{Put(19,1);Put(Convert.ToInt64(o),8);}
            return id;
        }
        public void Write(string path,D value){
            string tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
            try{
                using(stream=new BufferedStream(new FileStream(tmp,FileMode.CreateNew,FileAccess.Write))){
                    stream.Write(Encoding.ASCII.GetBytes("bplist00"),0,8);int root=Add(value);long start=stream.Position;
                    foreach(long p in index)Put(p,4);
                    Put(0,6);Put(4,1);Put(4,1);Put(index.Count,8);Put(root,8);Put(start,8);
                    if(stream.Position>320000000)throw new InvalidDataException("Project exceeds 320 MB. Reduce the number of local brush masks.");
                }
                if(File.Exists(path))File.Replace(tmp,path,null);else File.Move(tmp,path);
            }finally{if(File.Exists(tmp))File.Delete(tmp);}
        }
    }
    static double Num(D d,string name,double fallback=0){
        double x=d.ContainsKey(name)?Convert.ToDouble(d[name]):fallback;
        if(double.IsInfinity(x)||double.IsNaN(x))throw new InvalidDataException(name);return x;
    }
    static object[] Items(D d,string name){return d.ContainsKey(name)?(object[])d[name]:new object[0];}
    static byte[] Bytes(Array a){var b=new byte[Buffer.ByteLength(a)];Buffer.BlockCopy(a,0,b,0,b.Length);return b;}
    static string[] valuesKeys="fine medium contrast ai radius denoiseAI denoiseNLM temp tint sat vib referenceAmount".Split(' ');
    static string[] effectsKeys="claheAmount claheScale claheLimit claheBalance ortonAmount ortonRadius".Split(' ');
    static string[] toolsKeys="fineNoise mediumNoise coarseNoise finalAmount finalMasking limb mix".Split(' ');
    static string[] layerKeys="manual enabled invert luma sampled - - - range feather lo hi hue sat light temp tint".Split(' ');
    static string[] refsNames={"Jupiter.cube","Jupiter.cube","Saturn.txt","Mars.txt","Embedded"};
    static float[] Numbers(object o){return ((object[])o).Select(x=>Convert.ToSingle(x)).ToArray();}
    static void Triple(D d,string key,float[] a,int pos,float scale=1){
        var items=Items(d,key);if(items.Length==3)for(int i=0;i<3;i++)a[pos+i]=Convert.ToSingle(items[i])*scale;
    }
    static D CubeData(State s){
        var d=new D{{"palette",Bytes(s.extra.Skip(30).ToArray())},{"name","Custom"},{"size",0},{"table",new byte[0]},{"lo",new[]{0,0,0}},{"hi",new[]{1,1,1}}};
        if(s.lut=="Embedded")return d;
        var table=new List<float>();
        foreach(string line in File.ReadLines(s.lut)){
            var tokens=line.Split('#')[0].Split((char[])null,StringSplitOptions.RemoveEmptyEntries);
            if(tokens.Length==0||tokens[0]=="TITLE")continue;
            Func<string,float> parse=v=>float.Parse(v,System.Globalization.CultureInfo.InvariantCulture);
            switch(tokens[0]){
                case "LUT_3D_SIZE":d["size"]=int.Parse(tokens[1]);break;
                case "DOMAIN_MIN":case "DOMAIN_MAX":d[tokens[0]=="DOMAIN_MIN"?"lo":"hi"]=tokens.Skip(1).Select(parse).ToArray();break;
                case "LUT_3D_INPUT_RANGE":d["lo"]=Enumerable.Repeat(parse(tokens[1]),3).ToArray();d["hi"]=Enumerable.Repeat(parse(tokens[2]),3).ToArray();break;
                default:table.AddRange(tokens.Select(parse));break;
            }
        }
        int n=(int)d["size"];if(n<2||n>65||table.Count!=3*n*n*n)throw new InvalidDataException("Invalid cube");
        d["table"]=Bytes(table.ToArray());return d;
    }
    static void Custom(D d,State s){
        var palette=(byte[])d["palette"];if(palette.Length!=60)throw new InvalidDataException();
        Buffer.BlockCopy(palette,0,s.extra,120,60);int n=(int)Num(d,"size");if(n==0)return;
        var data=(byte[])d["table"];if(n<2||n>65||data.Length!=12*n*n*n)throw new InvalidDataException();
        var lo=Numbers(d["lo"]);var hi=Numbers(d["hi"]);var table=new float[3*n*n*n];Buffer.BlockCopy(data,0,table,0,data.Length);
        if(lo.Length!=3||hi.Length!=3||lo.Concat(hi).Concat(table).Any(x=>float.IsNaN(x)||float.IsInfinity(x)))throw new InvalidDataException();
        string dir=System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Planetary Studio","LUT");
        Directory.CreateDirectory(dir);
        Func<float,string> fmt=x=>x.ToString("R",System.Globalization.CultureInfo.InvariantCulture);
        var text=new StringBuilder();text.AppendLine("LUT_3D_SIZE "+n);text.AppendLine("DOMAIN_MIN "+string.Join(" ",lo.Select(fmt)));text.AppendLine("DOMAIN_MAX "+string.Join(" ",hi.Select(fmt)));
        for(int i=0;i<table.Length;i+=3)text.AppendLine(fmt(table[i])+" "+fmt(table[i+1])+" "+fmt(table[i+2]));
        var encoded=Encoding.ASCII.GetBytes(text.ToString());
        using(var hash=System.Security.Cryptography.SHA256.Create())s.lut=System.IO.Path.Combine(dir,BitConverter.ToString(hash.ComputeHash(encoded)).Replace("-","")+".cube");
        if(!File.Exists(s.lut))File.WriteAllBytes(s.lut,encoded);
    }
    void SaveCommon(string path){
        State s=current.Clone();s.Upgrade();
        var v=s.values;var t=s.tools;var sl=new D{{"black",s.extra[0]},{"feather",t[5]}};
        for(int i=0;i<12;i++)sl[valuesKeys[i]]=v[i];
        for(int i=0;i<7;i++)sl[toolsKeys[i]]=t[i+21];
        for(int i=0;i<effectsKeys.Length;i++)sl[effectsKeys[i]]=t[29+i];
        int referenceIndex=Array.LastIndexOf(refsNames,s.lut);if(referenceIndex<0)referenceIndex=4;
        var p=new D{{"sliders",sl},{"deconv",v[3]>0?1:0},{"denoise",v[5]>0?2:v[6]>0?1:0},{"reference",v[11]==0?0:referenceIndex},
            {"gaussianBands",t[28]==0},{"gaussianSharp",t.Skip(18).Take(3).Select(x=>x/100f).ToArray()},
            {"bandRadius",t.Skip(12).Take(3).ToArray()},{"bandCenter",t.Skip(15).Take(3).ToArray()},
            {"flipH",t[10]!=0},{"flipV",t[11]!=0},{"selected",s.active},
            {"curves",s.curves.Select(a=>Enumerable.Range(0,a.Length/2).Select(i=>new[]{a[2*i],a[2*i+1]}).ToArray()).ToArray()},
            {"mixer",Enumerable.Range(0,7).Select(i=>s.extra.Skip(1+i*3).Take(3).ToArray()).ToArray()}};
        if(referenceIndex==4)p["custom"]=CubeData(s);
        if(t[8]>t[6])p["crop"]=t.Skip(6).Take(4).ToArray();
        if(t[2]>0)p["detailMask"]=new double[]{t[0],t[1],t[2],t[3],t[4]*Math.PI/180};
        var layers=new List<D>();
        foreach(var l in s.layers){
            var row=new D{{"sample",l.v.Skip(5).Take(3).ToArray()}};
            for(int j=0;j<17;j++)if(layerKeys[j]!="-")row[layerKeys[j]]=j<5?(object)(l.v[j]!=0):l.v[j];
            if(l.alpha!=null)row["brush"]=new D{{"w",raw.w},{"h",raw.h},{"a",l.alpha}};
            layers.Add(row);
        }
        p["selections"]=layers;Save19(p,sl,s);
        var doc=raw.metadata==null?new D():new D(raw.metadata);
        Local19(doc,s);doc["rgb08"]=RGB(s);doc["format"]="Planetary Studio Project";doc["version"]=2;doc["width"]=raw.w;doc["height"]=raw.h;
        doc["frames"]=raw.count;doc["rawRGB16"]=Bytes(raw.pixels);doc["processing"]=p;doc["zoom"]=zoom;doc["after"]=preview.Source==rendered;
        if(!doc.ContainsKey("disk"))doc["disk"]=raw.disk;
        if(!doc.ContainsKey("scale"))doc["scale"]=seq==null?1:raw.w/(double)seq.first.w;
        if(!doc.ContainsKey("pixfrac"))doc["pixfrac"]=pixfrac.Value/100;
        if(!doc.ContainsKey("local"))doc["local"]=alignment.IsChecked==true;
        if(!doc.ContainsKey("source"))doc["source"]=seq==null?"":seq.original;
        if(seq!=null&&frameIndex.Maximum==seq.order.Length&&raw.source==seq.original){
            var rows=new double[seq.first.valid][];
            for(int i=0;i<rows.Length;i++){rows[i]=new double[6];Array.Copy(seq.cache,6*i,rows[i],0,6);}
            doc["video"]=new D{{"frameCount",seq.order.Length},{"width",seq.first.w},{"height",seq.first.h},
                {"bayer",seq.pattern==0?-1:seq.pattern==1?0:seq.pattern+6},{"rank",rows},{"kept",Kept()},{"keepPercent",percent.Value},
                {"exact",true},{"selectedFrame",(int)frameIndex.Value-1},{"alignment",align.SelectedIndex},{"surface",seq.surface==1},
                {"scaleIndex",drizzle.SelectedIndex},{"pixfrac",pixfrac.Value},{"quality",rankText.Text}};
        }
        new Plist().Write(path,doc);
        if(testing&&result.Length<1000000)File.WriteAllBytes(path+".windows.rgb",Bytes(result));
    }
    async Task OpenCommon(string path){
        var doc=await Task.Run(()=>new Plist().Open(path));
        if((string)doc["format"]!="Planetary Studio Project"||!(Num(doc,"version")==1||Num(doc,"version")==2))throw new InvalidDataException("Unsupported project");
        var frame=new Frame((int)Num(doc,"width"),(int)Num(doc,"height")){count=checked((int)Num(doc,"frames",1))};
        var data=(byte[])doc["rawRGB16"];if(data.Length!=frame.pixels.Length*2||frame.count<1)throw new InvalidDataException();
        Buffer.BlockCopy(data,0,frame.pixels,0,data.Length);
        var p=(D)doc["processing"];var sl=(D)p["sliders"];var s=new State();var t=s.tools;
        for(int i=0;i<12;i++)s.values[i]=Math.Max(Min(i),Math.Min(max[i],checked((int)Math.Round(Num(sl,valuesKeys[i],i==11?100:0)))));
        s.values[Num(p,"deconv")==1?4:3]=0;Load19(p,sl,s,doc);
        if(Num(p,"denoise")!=2)s.values[5]=0;if(Num(p,"denoise")!=1)s.values[6]=0;
        for(int i=0;i<7;i++)t[21+i]=(float)Num(sl,toolsKeys[i],i==6?100:0);
        for(int i=0;i<effectsKeys.Length;i++){
            int k=29+i;t[k]=(float)Math.Max(lower[k],Math.Min(upper[k],Num(sl,effectsKeys[i],t[k])));
        }
        if(sl.ContainsKey("claheAmount")&&!sl.ContainsKey("claheBalance")){
            bool lum=Num(sl,"claheLuma",1)!=0,chr=Num(sl,"claheChroma")!=0;
            t[32]=lum==chr?0:lum?-100:100;if(!lum&&!chr)t[29]=0;
        }
        t[28]=Num(p,"gaussianBands")==0?1:0;t[5]=(float)Num(sl,"feather",16);
        t[10]=(float)Num(p,"flipH");t[11]=(float)Num(p,"flipV");s.extra[0]=(float)Num(sl,"black");
        Triple(p,"bandRadius",t,12);Triple(p,"bandCenter",t,15);Triple(p,"gaussianSharp",t,18,100);
        if(p.ContainsKey("crop"))Array.Copy(Numbers(p["crop"]),0,t,6,4);
        if(p.ContainsKey("detailMask")){Array.Copy(Numbers(p["detailMask"]),t,5);t[4]*=(float)(180/Math.PI);}
        for(int i=0;i<t.Length;i++)if(!((t[i]>=lower[i]-.001)&&(t[i]<=upper[i]+.001)))throw new InvalidDataException("Invalid processing value "+i);
        var curves=Items(p,"curves");var mix=Items(p,"mixer");
        if(curves.Length==6)for(int i=0;i<6;i++){
            var pts=((object[])curves[i]).SelectMany(a=>Numbers(a)).ToArray();
            if(pts.Length<4||pts.Length>32||pts.Length%2!=0)throw new InvalidDataException("Expected 2–16 curve points.");
            s.curves[i]=pts;
        }
        if(mix.Length==7)for(int i=0;i<7;i++)Array.Copy(Numbers(mix[i]),0,s.extra,1+3*i,3);
        if(s.extra.Any(x=>float.IsNaN(x)||float.IsInfinity(x)))throw new InvalidDataException();
        foreach(D row in Items(p,"selections")){
            var l=new Layer();
            for(int j=0;j<17;j++)if(layerKeys[j]!="-")l.v[j]=(float)Num(row,layerKeys[j],l.v[j]);
            Triple(row,"sample",l.v,5);l.Validate();
            if(row.ContainsKey("brush")){
                var b=(D)row["brush"];l.alpha=(byte[])b["a"];
                if(Num(b,"w")!=frame.w||Num(b,"h")!=frame.h||l.alpha.Length!=frame.w*frame.h)throw new InvalidDataException("Brush size");
            }
            s.layers.Add(l);
        }
        s.active=Math.Max(0,Math.Min(s.layers.Count-1,(int)Num(p,"selected")));
        int r=(int)Num(p,"reference");s.lut=refsNames[r];if(r==0)s.values[11]=0;if(r==4)Custom((D)p["custom"],s);
        frame.disk=Numbers(doc["disk"]).Select(x=>(double)x).ToArray();
        if(frame.disk.Length!=4||frame.disk.Any(x=>double.IsNaN(x)||Math.Abs(x)>320000)||frame.disk[2]<0||frame.disk[3]<0)throw new InvalidDataException("Invalid disk");
        doc.Remove("rawRGB16");doc.Remove("processing");frame.metadata=doc;
        double z=Math.Max(0,Math.Min(16,Num(doc,"zoom")));
        LoadDB(doc,s,frame);await Render(frame,s,false);Forget();Reflect();Zoom(z);
        await RestoreSource(path,doc,frame);

        if(Num(doc,"after",1)==0){preview.Source=frame.Bitmap(frame.pixels);before.Content="Show After";}
    }
    // Only reconnect local media. Never trust a project to select an arbitrary network path.
    async Task RestoreSource(string project,D doc,Frame f){
        if(!doc.ContainsKey("video")||!doc.ContainsKey("source"))return;
        try{
            var v=(D)doc["video"];string source=(string)doc["source"];
            if(string.IsNullOrEmpty(source))return;
            string name=System.IO.Path.GetFileName(source);
            if(!new[]{".ser",".avi",".mov",".wmv",".mp4",".m4v"}.Contains(System.IO.Path.GetExtension(name).ToLowerInvariant()))return;
            string nearby=System.IO.Path.Combine(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(project)),name);
            if(File.Exists(nearby))source=nearby;
            else if(source.Length<4||!char.IsLetter(source[0])||source[1]!=':'||source[2]!=System.IO.Path.DirectorySeparatorChar||!File.Exists(source)){
                status.Text="Stack restored · source unavailable";return;
            }
            int b=(int)Num(v,"bayer",-1);b=b==0?1:b>=8&&b<=11?b-6:0;
            int mode=Num(v,"surface")==1?1:0;
            var next=await Task.Run(()=>Sequence.ReadFile(source,b,mode));
            if(next.first.w!=Num(v,"width")||next.first.h!=Num(v,"height")||next.order.Length!=Num(v,"frameCount")){
                next.Dispose();status.Text="Stack restored · capture dimensions differ";return;
            }
            syncing=true;
            try{
                seq=next;f.source=source;f.scores=seq.first.scores;f.valid=seq.first.valid;doc["source"]=source;
                target.SelectedIndex=mode;bayer.SelectedIndex=b;
                align.SelectedIndex=mode==1?0:Math.Max(0,Math.Min(1,(int)Num(v,"alignment")));
                drizzle.SelectedIndex=mode==1?0:Math.Max(0,Math.Min(2,(int)Num(v,"scaleIndex")));
                pixfrac.Value=Num(v,"pixfrac",78);frameIndex.Maximum=seq.order.Length;
                frameIndex.Value=Num(v,"selectedFrame")+1;percent.IsSnapToTickEnabled=false;
                percent.Minimum=100.0/f.valid;percent.Value=100.0*Num(v,"kept",f.count)/f.valid;
                Reflect();status.Text="Stack restored · ready to restack";
            }finally{syncing=false;}
        }catch(Exception){status.Text="Stack restored · source unavailable";}
    }
}
