from random import Random
import unittest
from unittest.mock import patch
from PIL import Image,ImageChops
import road_periodic as p
class Tests(unittest.TestCase):
 def test_explicit_policy_and_opaque_required(self):
  for policy in (None,(),'repeat'):
   with self.assertRaises(ValueError):p.resize(Image.new('RGB',(8,8)),(16,16),policy)
  with self.assertRaises(ValueError):p.resize(Image.new('RGBA',(8,8)),(16,16),(True,True))
 def test_clamp_matches_pillow(self):
  im=Image.new("RGB",(8,8));im.putdata([(x*31,y*29,(x+y)*13)for y in range(8)for x in range(8)])
  self.assertIsNone(ImageChops.difference(p.resize(im,(16,16),(False,False)),im.resize((16,16),Image.Resampling.LANCZOS).convert("RGBA")).getbbox())
 def test_constant_and_small_mips(self):
  im=Image.new('RGB',(9,5),(30,70,110));levels=p.mip_chain(im,(True,True))
  self.assertEqual([i.size for i in levels],[(9,5),(4,2),(2,1),(1,1)])
  for level in levels:self.assertEqual(set(level.getdata()),{(30,70,110,255)})
 def test_repeat_translation_equivariance(self):
  im=Image.new('RGB',(8,8));im.putdata([(x*31,y*29,(x+y)*13)for y in range(8)for x in range(8)])
  for policy in ((True,False),(False,True),(True,True)):
   dx,dy=(2 if policy[0]else 0),(2 if policy[1]else 0)
   actual=p.resize(ImageChops.offset(im,dx,dy),(16,16),policy)
   expected=ImageChops.offset(p.resize(im,(16,16),policy),dx*2,dy*2)
   self.assertIsNone(ImageChops.difference(actual.convert("RGB"),expected.convert("RGB")).getbbox())
 def test_repeat_matches_large_tiled_reference(self):
  im=Image.new('RGB',(8,8));im.putdata([(x*31,y*29,(x+y)*13)for y in range(8)for x in range(8)])
  for n in (1,2,4,16):
   tiled=Image.new('RGB',(72,72))
   for y in range(9):
    for x in range(9):tiled.paste(im,(x*8,y*8))
   ref=tiled.resize((n*9,n*9),Image.Resampling.LANCZOS).crop((n*4,n*4,n*5,n*5)).convert('RGBA')
   self.assertIsNone(ImageChops.difference(ref.convert("RGB"),p.resize(im,(n,n),(True,True)).convert("RGB")).getbbox())
 def test_repeat_resizes_only_the_requested_output(self):
  im=Image.new('RGB',(8,8),(30,70,110));original=Image.Image.resize;dimensions=[]
  def observed(image,size,*args,**kwargs):
   dimensions.append(size)
   return original(image,size,*args,**kwargs)
  with patch.object(Image.Image,'resize',observed):
   result=p.resize(im,(16,16),(True,True))
  self.assertEqual(result.size,(16,16))
  self.assertTrue(dimensions)
  self.assertTrue(all(w<=16 and h<=16 for w,h in dimensions),'do not resize discarded output tiles')
 def test_repeat_box_matches_the_original_tiled_resize_bytes(self):
  rng=Random(51)
  for w,h in ((1,3),(8,8),(17,13),(64,64),(128,128),(48,95),(110,32)):
   im=Image.frombytes('RGB',(w,h),rng.randbytes(w*h*3))
   for rx,ry in ((False,False),(True,False),(False,True),(True,True)):
    nx,ny=(7 if rx else 1),(7 if ry else 1);tx,ty=nx//2,ny//2
    tiled=Image.new('RGB',(w*nx,h*ny))
    for y in range(ny):
     for x in range(nx):tiled.paste(im,(x*w,y*h))
    for a,b in ((1,1),(1,3),(5,11),(w,h),(2*w,2*h),(w*2,max(1,h//2))):
     with self.subTest(source=(w,h),repeat=(rx,ry),size=(a,b)):
      ref=tiled.resize((a*nx,b*ny),Image.Resampling.LANCZOS).crop((a*tx,b*ty,a*(tx+1),b*(ty+1))).convert('RGBA')
      self.assertTrue(p.resize(im,(a,b),(rx,ry)).tobytes()==ref.tobytes(),
                      'RGBA bytes differ from the full tiled reference')
if __name__=='__main__':unittest.main()
