"""Portable integer-only source2x filter, no native floating-point resize.
RGBA input, premultiplied bilinear top level, area mips. Alpha coverage is
preserved per mip using exact rational comparisons. Original samples, dimensions and UV layout stay put.
All round-to-nearest ties round up. Explicit clamp/repeat addressing is supported.
"""
from PIL import Image
import numpy as np
from fractions import Fraction

def half(a):
 h,w,_=a.shape
 # Discard a trailing odd row/column; duplicate the tap on singleton axes.
 y0=slice(0,max(1,h//2)*2,2);y1=y0 if h==1 else slice(1,h//2*2,2)
 x0=slice(0,max(1,w//2)*2,2);x1=x0 if w==1 else slice(1,w//2*2,2)
 return (a[y0,x0]+a[y0,x1]+a[y1,x0]+a[y1,x1]+2)//4


def levels(image,repeat=(False,False)):
 # Premultiplied channels max at 255*255; interpolation and mip sums
 # max at 4*255*255+2 before rounding. Keep pixel math in signed 32 bits.
 src=np.array(image.convert('RGBA'),dtype=np.int32);h,w,_=src.shape
 # Premultiply without division so alpha association loses no source bits.
 opaque=bool(np.all(src[:,:,3]==255))
 # Keep RGB premultiplied even here: dividing by 255 before mip filtering
 # would introduce extra rounding. Constant alpha need not be filtered.
 if opaque:p=src[:,:,:3]*255
 else:
  p=src.copy();p[:,:,:3]*=p[:,:,3:4]
 def axis(a,axis):
  # Write the even and odd phases directly: their nearest sample has weight
  # three; the adjacent sample has weight one. Handle the two edge taps
  # explicitly for clamp/repeat, including singleton axes.
  src=np.moveaxis(a,axis,0)
  shape=list(a.shape);shape[axis]*=2
  out=np.moveaxis(np.empty(shape,dtype=a.dtype),axis,0)
  weighted=np.moveaxis(3*a+2,axis,0)
  np.add(weighted[1:],src[:-1],out=out[2::2])
  np.add(weighted[:-1],src[1:],out=out[1:-1:2])
  out[1:-1]//=4
  if repeat[0 if axis==1 else 1]:
   out[0]=(weighted[0]+src[-1])//4
   out[-1]=(weighted[-1]+src[0])//4
  else:
   out[0]=src[0];out[-1]=src[-1]
  return np.moveaxis(out,0,axis)
 pixels=w*h
 target=pixels if opaque else int(np.count_nonzero(src[:,:,3]>=128))
 a=axis(axis(p,1),0);out=[]
 while True:
  if opaque:
   rgba=np.empty((*a.shape[:2],4),dtype=np.uint8)
   rgba[:,:,:3]=(a+127)//255
   rgba[:,:,3]=255
  else:
   rgba=np.empty(a.shape,dtype=np.uint8);alpha=a[:,:,3];rgba[:,:,3]=np.clip(alpha,0,255)
   den=np.maximum(1,alpha[:,:,None]);rgb=(a[:,:,:3]+den//2)//den;rgb=np.where(alpha[:,:,None]>0,rgb,0);rgba[:,:,:3]=np.clip(rgb,0,255)
   if out and target!=pixels:
    hist=np.bincount(alpha.ravel(),minlength=256)
    wanted=(target*alpha.size*2+pixels)//(pixels*2)
    # Each candidate makes one populated alpha the first covered bucket.
    # A suffix sum scores it without rescanning the histogram.
    remaining=np.cumsum(hist[::-1])[::-1]
    candidates=[(Fraction(1),int(remaining[128]))]
    candidates.extend((Fraction(255,2*v),int(remaining[v])) for v in range(1,256) if hist[v])
    scale,_=min(candidates,key=lambda item:(abs(item[1]-wanted),abs(item[0]-1),item[0]))
    def rounded(v,s):return min(255,(v*s.numerator*2+s.denominator)//(2*s.denominator))
    lut=np.array([rounded(v,scale)for v in range(256)],dtype=np.uint8);rgba[:,:,3]=lut[alpha]
  out.append(Image.fromarray(rgba))
  if a.shape[:2]==(1,1):return out
  a=half(a)
