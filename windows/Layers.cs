using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Threading.Tasks;

partial class Studio {
    sealed class Layer {
        // manual, enabled, invert, luma, sampled, RGB, range, feather,
        // low, high, hue, saturation, light, temp, tint, hasBitmap
        public float[] v={0,1,0,0,0,0,0,0,24,50,0,100,0,0,0,0,0,0};
        public byte[] alpha;
        public bool Manual {get{return v[0]!=0;}}
        // Alpha is immutable between strokes. StartStroke allocates a new copy.
        public Layer Clone(){return new Layer{v=(float[])v.Clone(),alpha=alpha};}
        public void Validate(){
            float[] limit={1,1,1,1,1,65535,65535,65535,180,100,100,100,180,1,1,1,1,1};
            for(int i=0;i<v.Length;i++)
                if(!(Math.Abs(v[i])<=limit[i])||(i<12&&v[i]<0))throw new InvalidDataException("Invalid layer");
        }
    }
    partial class State {
        public List<Layer> layers=new List<Layer>();
        public int active;
        public void Upgrade(){
            if(extra[25]!=0&&layers.Count==0){
                var l=new Layer();l.v[3]=1;l.v[15]=extra[22];l.v[13]=extra[23];l.v[16]=extra[24];
                l.v[10]=extra[26];l.v[11]=extra[27];l.v[9]=extra[28];l.v[8]=extra[29];
                layers.Add(l);
            }
            Array.Clear(extra,22,8);
        }
        public State Portable(){
            var s=Clone();s.Upgrade();
            s.layers.RemoveAll(l=>l.Manual);
            foreach(var l in s.layers){l.alpha=null;l.v[17]=0;}
            s.family=null;s.paths.Clear();s.db=DBDefault();s.opt[7]=0;Array.Clear(s.opt,2,4);Array.Copy(Defaults19(),20,s.opt,20,18);s.tools[33]=0;s.tools[34]=6;Array.Clear(s.tools,0,5);s.active=0;return s;
        }
        public void WriteLayers(BinaryWriter b){
            b.Write(layers.Count);b.Write(active);
            foreach(var l in layers){
                foreach(float f in l.v)b.Write(f);
                b.Write(l.alpha==null?0:l.alpha.Length);
                if(l.alpha!=null)b.Write(l.alpha);
            }
        }
        public void ReadLayers(BinaryReader b,bool project){
            int n=b.ReadInt32();active=b.ReadInt32();
            if(n<0||n>(b.BaseStream.Length-b.BaseStream.Position)/76||active<0||active>=Math.Max(1,n))throw new InvalidDataException("Layer index");
            for(int i=0;i<n;i++){
                var l=new Layer();
                for(int k=0;k<18;k++)l.v[k]=b.ReadSingle();
                l.Validate();
                int bytes=b.ReadInt32();
                if(bytes<0||bytes>32000000||bytes>b.BaseStream.Length-b.BaseStream.Position)throw new InvalidDataException("Mask length");
                if(bytes>0){
                    if(project)l.alpha=b.ReadBytes(bytes);
                    else b.BaseStream.Seek(bytes,SeekOrigin.Current);
                }
                layers.Add(l);
            }
        }
    }
    // Bound peak RAM when slider, mask and preview work overlap on a large image.
    static readonly object renderLock=new object();
    static ushort[] Calculate(Frame f,State s,int[] dims,int view){
        lock(renderLock)return RenderPixels(f,s,dims,view);
    }
    static ushort[] RenderPixels(Frame f,State s,int[] dims,int view,int mode=0,double[] stats=null){
        long maskBytes=(long)f.w*f.h*s.layers.Count(l=>l.alpha!=null);
        if(maskBytes>320000000)throw new InvalidDataException("Masks exceed the 320 MB project budget.");
        var output=new ushort[f.pixels.Length];
        string lut=!Path.IsPathRooted(s.lut)?Path.Combine(AppDomain.CurrentDomain.BaseDirectory,s.lut):s.lut;
        var layers=new float[checked(18*s.layers.Count)];
        int area=f.w*f.h;
        var masks=new byte[checked((int)maskBytes)];
        int pos=0;
        for(int i=0;i<s.layers.Count;i++){
            var l=s.layers[i];l.Validate();l.v.CopyTo(layers,18*i);
            layers[18*i+17]=l.alpha==null?0:1;
            if(l.alpha!=null){
                if(l.alpha.Length!=area)throw new InvalidDataException("Mask size");
                l.alpha.CopyTo(masks,pos);pos+=area;
            }
        }
        Check(process(f.w,f.h,f.pixels,s.values,lut,output,s.Pack(),dims,layers,s.layers.Count,masks,pos,s.active,view,f.disk,s.opt));
        return FinishPixels(s,dims,output,mode,stats);
    }
    [DllImport("Engine.dll")]static extern IntPtr beginStroke(int w,int h,byte[] alpha,out IntPtr handle);
    [DllImport("Engine.dll")]static extern void endStroke(IntPtr handle);
    [DllImport("Engine.dll")]static extern IntPtr dab(IntPtr handle,double ax,double ay,double bx,double by,
        double size,double softness,double opacity,int paint,[Out]byte[] alpha);
    sealed class Stroke : IDisposable {
        IntPtr handle;
        Layer layer;
        public Stroke(Frame f,Layer l){
            layer=l;
            l.alpha=l.alpha==null?(l.Manual?new byte[f.w*f.h]:Enumerable.Repeat((byte)255,f.w*f.h).ToArray()):(byte[])l.alpha.Clone();
            Check(beginStroke(f.w,f.h,l.alpha,out handle));
        }
        public void Line(Point a,Point b,double size,double softness,double opacity,bool add){
            Check(dab(handle,a.X,a.Y,b.X,b.Y,size,softness/100,opacity/100,add?1:0,layer.alpha));
        }
        public void Dispose(){if(handle!=IntPtr.Zero){endStroke(handle);handle=IntPtr.Zero;}}
    }
}
