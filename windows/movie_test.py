"""Tiny uncompressed AVI for the Windows Media Foundation smoke test."""
import struct,math
from pathlib import Path

def chunk(name, data):
    return name + struct.pack('<I', len(data)) + data + bytes(len(data) % 2)

def group(name, data):
    return chunk(b'LIST', name + data)

n = 6
w = h = 96
size = w*h*3
avih=struct.pack('<14I',40000,size*25,0,16,n,0,1,size,w,h,0,0,0,0)
strh=struct.pack('<4s4sIHH8I4h',b'vids',b'DIB ',0,0,0,0,1,25,0,n,size,0xffffffff,0,0,0,w,h)
strf=struct.pack('<IiiHH6I',40,w,h,1,24,0,size,0,0,0,0)
hdrl=group(b'hdrl',chunk(b'avih',avih)+group(b'strl',chunk(b'strh',strh)+chunk(b'strf',strf)))
movie=index=b''
for i in range(n):
    # Limb darkening and a six-pixel optical transition. The old hard limb
    # remains a documented false-positive regression in check.cpp.
    data=bytes(int((125+6*c+(x*y+i)%9)*min(1,max(0,(32-r)/6))*(1-.28*min(1,r/30)**2))
               for y in reversed(range(h)) for x in range(w)
               for r in [math.hypot(x-48-i%2,y-43)] for c in range(3))
    index+=struct.pack('<4sIII',b'00db',16,4+len(movie),size)
    movie+=chunk(b'00db',data)
Path('video.avi').write_bytes(chunk(b'RIFF',b'AVI '+hdrl+group(b'movi',movie)+chunk(b'idx1',index)))

# Existing public factory thumbnails only. Never scan user image folders.
import plistlib
gallery=plistlib.loads(Path('release_rc_build9/Processing Presets.plist').read_bytes())
for idx,title in [(0,'Jupiter'),(4,'Saturn')]:
    Path(title+'.jpg').write_bytes(gallery[idx]['thumbnail'])

# Full-frame texture with sub-frame translations, no disk or black margins.
import math, random
random.seed(47)
w,h=256,192
craters=[(random.uniform(0,w),random.uniform(0,h),random.uniform(3,32)) for _ in range(42)]
def terrain(x,y):
    level=126+13*math.cos(.084*x+.18*y)+8*math.sin(.156*x-.07*y)
    for cx,cy,r in craters:
        dx=(x-cx)/r;dy=(y-cy)/r;d=dx*dx+dy*dy
        if d<2:
            level+=68*dx*math.exp(-14*(d-.86)**2)-17*max(0,1-d)
    return max(14,min(235,int(level+random.random()*14)))
base=[[terrain(x,y) for x in range(w+8)] for y in range(h+8)]
with open('Surface.ser','wb') as out:
    out.write(b'LUCAM-RECORDER'+struct.pack('<7I',0,0,0,w,h,8,12)+bytes(136))
    for i in range(12):
        dx,dy=2*(i%4),2*(i//4)
        out.write(bytes(base[y+dy][x+dx] for y in range(h) for x in range(w)))
Path('gallery').mkdir(exist_ok=True)
for i,item in enumerate(gallery):
    if item.get('thumbnail'):
        Path('gallery',str(i)+'.jpg').write_bytes(item['thumbnail'])
for depth in (8,16,32):
    for planes in (1,3):
        cards={'SIMPLE':'T','BITPIX':-32 if depth==32 else depth,'NAXIS':2 if planes==1 else 3,'NAXIS1':24,'NAXIS2':16}
        if planes==3:cards['NAXIS3']=3
        if depth==16:cards['BZERO']=32768
        header=(''.join(f'{key:<8}= {str(val):>20}'.ljust(80) for key,val in cards.items())+'END').ljust(2880).encode()
        pixels=bytearray()
        for c in range(planes):
            for y in range(16):
                v=y+2*c+1
                pixels.extend((bytes([v]) if depth==8 else struct.pack('>h',v*256-32768) if depth==16 else struct.pack('>f',v/255))*24)
        Path(f'test{depth}-{planes}.fit').write_bytes(header+pixels+bytes(-len(pixels)%2880))

# Synthetic sensor-size fixtures, with values chosen to check row direction.
def large_fits(name,w,h,header_only=False):
    cards={'SIMPLE':'T','BITPIX':16,'NAXIS':2,'NAXIS1':w,'NAXIS2':h,'BZERO':32768}
    with open(name,'wb') as f:
        f.write((''.join(f'{k:<8}= {str(v):>20}'.ljust(80) for k,v in cards.items())+'END').ljust(2880).encode())
        if not header_only:
            for y in range(h):
                f.write(struct.pack('>h',y-27000)*w)
            f.write(bytes((-w*h*2)%2880))
large_fits('full585.fits',3840,2160)
large_fits('boundary.fits',8000,4000)
large_fits('oversize.fits',8001,4000,True)
large_fits('overflow.fits',2147483647,2147483647,True)

def disk_ser(name,w,h):
    import math
    r=h//3
    with open(name,'wb') as f:
        f.write(b'LUCAM-RECORDER'+struct.pack('<7I',0,0,0,w,h,8,2)+bytes(136))
        line=bytes([120,124,125,127,136,152,164,173,182,170,155,143,131,126,122,118])*(w//16+1)
        for frame in range(2):
            for y in range(h):
                half=int(math.sqrt(max(0,r*r-(y-h//2)**2)))
                pad=w//2-half
                f.write(bytes(pad)+line[:2*half]+bytes(pad))
disk_ser('full585.ser',3840,2160)
disk_ser('drizzle-limit.ser',2000,1250)
