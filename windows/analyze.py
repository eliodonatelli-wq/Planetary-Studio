import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(__file__),'runtime','analysis'))
from PIL import Image,ImageFilter
import numpy as np,base64,json
from pathlib import Path
data=[]
def run(im,name,row):
 a=np.array(im)/255.
 w=np.array([.2126,.7152,.0722])
 g=np.array(im.filter(ImageFilter.GaussianBlur(1.6)))/255.
 y=g@w
 j,i=np.where(y>np.percentile(y,99)*.21)
 x0,x1=np.percentile(i,[.1,99.9]);y0,y1=np.percentile(j,[.1,99.9])
 X=(np.arange(y.shape[1])-(x0+x1)/2)/((x1-x0)*.514)
 Y=(np.arange(len(y))[:,None]-(y0+y1)/2)/((y1-y0)*.514)
 r=X**2+Y**2
 conf=np.clip((1-r)/.14,0,1)*np.clip((y/np.percentile(y,99)-.16)/.25,0,1)
 log=np.log(g+.004)
 # Estimate channel falloff from independent horizontal strips relative to their own center
 # Same-latitude chord, symmetric robust channel profiles, low signal taper
 u=np.abs(X)/np.sqrt(np.maximum(.035,1-Y**2))
 knots=np.linspace(0,.96,13)
 profiles=[]
 for t in np.arange(-.96,1,.04):
  rows=abs(Y[:,0]-t)<.021
  z=log[rows];x=u[rows];ok=conf[rows]>.36
  core=ok&(x<.18)
  if core.sum()<12:continue
  base=np.median(z[core],0);profile=[np.zeros(3)]
  for q in knots[1:]:
   m=ok&(abs(x-q)<.057)
   profile.append(np.median(z[m],0)-base if m.sum()>10 else profile[-1])
  profiles.append((t,np.array(profile)))
 out=log.copy()
 for i,t in enumerate(Y[:,0]):
  near=[v for b,v in profiles if abs(t-b)<.125]
  if not near:continue
  d=np.median(near,0)
  d=(np.pad(d,((1,1),(0,0)),mode='edge')[:-2]+2*d+np.vstack([d[1:],d[-1]]))/4
  common=d.mean(1,keepdims=True)
  d=np.clip(common,-.68,0)+np.clip(d-common,-.075,.075)
  out[i]-=np.stack([np.interp(u[i],knots,col) for col in d.T],1)*conf[i,:,None]
 def feat(z):return z[:,:,[0,2]]-z[:,:,1:2]
 f=feat(out);valid=conf>.8;p=f[valid]
 noise=np.median(np.linalg.norm(f-np.roll(f,2,0),axis=-1)[valid])
 gap=max(.024,noise*4)
 c=np.median(p,0)[None,:]
 def dist(z):return ((z[...,None,:]-c)**2).sum(-1)
 for _ in range(6):
  d=dist(p).min(1)
  if np.percentile(d,96)<gap**2:break
  old=c.copy()
  c=np.vstack([c,np.median(p[d>=np.percentile(d,97)],0)])
  for step in range(6):
   k=dist(p).argmin(1)
   for i in range(len(c)):
    if (k==i).any():c[i]=np.median(p[k==i],0)
  ds=np.sort(dist(p),1)
  sure=ds[:,1]-ds[:,0]>.22*gap**2
  if np.min(np.bincount(dist(p[sure]).argmin(1),minlength=len(c)))<.025*len(p) or np.min(dist(c)+np.eye(len(c)))<gap**2:
   c=old;break
 # Opposing tails can cancel in the old radial seed. Retry only a collapsed split.
 if len(c)==1 and len(p)>100:
  from os import getenv
  z=p-np.median(p,0)
  clip=np.percentile(z,[2,98],axis=0)
  axis=np.linalg.eigh(np.cov(z.clip(*clip).T))[1][:,-1]
  proj=z@axis
  if getenv('PS_FAMILY_CHECK'):
   Path(getenv('PS_FAMILY_CHECK')+'.diag').write_text(str((gap,np.percentile(d,96)**.5,np.percentile(proj,[10,90]))))
  lo,hi=np.percentile(proj,[10,90])
  seeds=np.stack([np.median(p[proj<=lo],0),np.median(p[proj>=hi],0)])
  for _ in range(6):
   labels=((p[:,None]-seeds)**2).sum(-1).argmin(1)
   if min(labels.mean(),1-labels.mean())<.05:break
   seeds=np.stack([np.median(p[labels==i],0) for i in range(2)])
  else:
   # horizontal second difference reduces contamination from real latitude bands
   hf=(2*f-np.roll(f,1,1)-np.roll(f,-1,1))[valid]@axis
   floor=max(.024,6*np.median(abs(hf)))
   sep=abs((seeds[1]-seeds[0])@axis)
   spread=sum(np.median(abs(proj[labels==i]-np.median(proj[labels==i]))) for i in range(2))
   if sep>max(floor,1.65*spread):
    c=seeds;gap=min(gap,sep*.8)
 c=c[np.argsort(c[:,0]-c[:,1])]
 d=dist(f);v=np.exp(-(d-d.min(-1,keepdims=True))/(.48*gap**2))
 m=v/v.sum(-1,keepdims=True)*conf[...,None]
 masks=[];samples=[]
 for i in range(len(c)):
  z=np.array(Image.fromarray(np.uint8(m[:,:,i]*255+.5)).filter(ImageFilter.GaussianBlur(1.15)))
  masks.append(z);samples.append(np.median(np.array(im)[z>z.max()*.8],0).astype(int).tolist())
 # Fit the visible silhouette independently of the conservative colour mask.
 def smoothstep(t):
  t=np.clip(t,0,1)
  return t*t*(3-2*t)
 lum=y/max(1.e-6,np.percentile(y,99))
 ang=np.arange(256)*np.pi/128
 rr=np.linspace(.72,1.20,160)
 dx=np.cos(ang)[:,None]*rr
 dy=np.sin(ang)[:,None]*rr
 ix=np.rint((x0+x1)*.5+dx*(x1-x0)*.514).astype(int)
 iy=np.rint((y0+y1)*.5+dy*(y1-y0)*.514).astype(int)
 inside=(ix>=0)&(ix<y.shape[1])&(iy>=0)&(iy<len(y))
 ray=lum[iy.clip(0,len(y)-1),ix.clip(0,y.shape[1]-1)]
 # First low-signal crossing after the inner disk, excluding cropped rays.
 k=np.argmax(ray<.14,axis=1)
 aidx=np.arange(len(k))
 ok=(k>0)&inside[aidx,k]
 xx=dx[aidx,k];yy=dy[aidx,k]
 M=np.stack((xx*xx,2*xx*yy,yy*yy,xx,yy),axis=1)
 rho2=r
 if ok.sum()>140:
  weights=ok.astype(float)
  for _ in range(4):
   coef=np.linalg.lstsq(M*weights[:,None],weights,rcond=None)[0]
   err=np.abs(M@coef-1)
   weights=ok*np.minimum(1,.023/np.maximum(err,1.e-6))
  A,B,C,D,E=coef
  if min(np.linalg.eigvalsh([[A,B],[B,C]]))>.56 and np.median(err[ok])<.065:
   rho2=A*X**2+2*B*X*Y+C*Y**2+D*X+E*Y
 # Robust falloff slope from corresponding latitudes, extended to both poles.
 # Soften the logarithmic singularity and retain physical darkening.
 sel=(knots>=.48)&(knots<=.88)
 slopes=[-v[sel].mean(1)/(-np.log1p(-knots[sel]**2)) for t,v in profiles if abs(t)<.72]
 slope=np.clip(np.median(slopes),0,.50) if slopes else 0.
 depth=-np.log1p(-.94*np.clip(rho2,0,1))
 gain=.44*np.tanh(.64*slope*depth/.44)
 fade=smoothstep((lum-.035)/.17)*smoothstep((1.10-rho2)/.10)
 limb=np.uint16(np.clip(2*gain*fade,0,1)*65535+.5).astype('<u2')
 Path(name).write_bytes(bytes([len(samples)])+np.uint8(samples).tobytes()+np.stack(masks,axis=-1).tobytes()+limb.tobytes())
import sys
path,W,H=sys.argv[1:]
a=np.fromfile(path,dtype='<u2').reshape(int(H),int(W),3)
run(Image.fromarray(((a.astype('u4')+128)//257).astype('u1')),path+'.out',0)
