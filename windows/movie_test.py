"""Tiny uncompressed AVI for the Windows Media Foundation smoke test."""
import struct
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
    data=bytes(115+(x*y+i)%32+c*5 if (x-48-i%2)**2+(y-43)**2<900 else 0
               for y in reversed(range(h)) for x in range(w) for c in range(3))
    index+=struct.pack('<4sIII',b'00db',16,4+len(movie),size)
    movie+=chunk(b'00db',data)
Path('video.avi').write_bytes(chunk(b'RIFF',b'AVI '+hdrl+group(b'movi',movie)+chunk(b'idx1',index)))
