from unittest.mock import patch
import unittest,hashlib
from random import Random
from PIL import Image
import numpy as np
from integer_filter import half,levels
class Tests(unittest.TestCase):
 def test_constant_and_sizes(self):
  for size in [(1,1),(1,8),(8,1),(4,8)]:
   im=Image.new('RGBA',size,(50,100,150,255));chain=levels(im)
   self.assertEqual(chain[0].size,(size[0]*2,size[1]*2));self.assertEqual(chain[-1].size,(1,1))
   for mip in chain:self.assertEqual(set(mip.getdata()),{(50,100,150,255)})
 def test_premultiplied_no_hidden_rgb(self):
  im=Image.new('RGBA',(2,2),(255,0,0,0));im.putpixel((1,1),(0,100,0,255))
  for mip in levels(im):
   for r,g,b,a in mip.getdata():self.assertEqual((r,b),(0,0))
 def test_repeat_seam(self):
  im=Image.new('RGBA',(2,1));im.putdata([(0,0,0,255),(200,200,200,255)])
  self.assertEqual([p[0]for p in levels(im,(True,False))[0].getdata()][:4],[50,50,150,150])
  self.assertEqual([p[0]for p in levels(im)[0].getdata()][:4],[0,50,150,200])
 def test_fixed_digest_and_no_mutation(self):
  im=Image.new('RGBA',(4,4));im.putdata([(i*13%256,i*23%256,i*7%256,0 if i%3 else 255)for i in range(16)]);raw=im.tobytes();dig=hashlib.sha256(b''.join(x.tobytes()for x in levels(im))).hexdigest()
  self.assertEqual(dig,'57a8f84357b57179751a31fc4a960d47e6ca8d3b725db489d8fd677371a0414d');self.assertEqual(raw,im.tobytes())
 def test_mixed_alpha_odd_dimensions_under_each_address_mode(self):
  size=(17,9);im=Image.frombytes('RGBA',size,Random(sum(size)).randbytes(size[0]*size[1]*4))
  cases={
   (False,False):'cbea0aaed81d3ac599e6d32dc2ffb97a7092b4b0d865bfd5ed5e773bb200d0d8',
   (True,False):'141780e02146e94f63065bdc2d111471758fdbaa52528fd77bb34f4ed04fa334',
   (False,True):'d41ae0533c657803bd6c102d3f52eaf3d589f7d9b2736c89126d6e45ae9fbb74',
   (True,True):'c846a85ec8c052251f6c23a912bd926c3034137b4f39de656e5883b3a916f428',
  }
  for repeat,expected in cases.items():
   with self.subTest(repeat=repeat):
    output=b''.join(mip.tobytes() for mip in levels(im,repeat))
    self.assertEqual(hashlib.sha256(output).hexdigest(),expected)
 def test_max_premultiplied_channels_survive_interpolation_and_mips(self):
  # Interpolation can round alpha separately, but an opaque saturated
  # source must stay saturated through sums that exceed 16 bits.
  im=Image.new('RGBA',(3,5),(255,0,255,255))
  for repeat in ((False,False),(True,True)):
   for mip in levels(im,repeat):
    self.assertEqual(mip.tobytes(),bytes((255,0,255,255))*(mip.width*mip.height))
 def test_opaque_and_nearly_opaque_mip_bytes(self):
  for alpha,repeat,expected in (
   (255,(False,False),'7165b8acc8b16405d5cf00b5324dfc401b7bede7745c0278f846863b00d66d0b'),
   (255,(True,True),'e3107b0ca5e1863184c5caadc3ab3b430fb12795652e2db2ae38362f2c9c9b58'),
   (254,(False,False),'a7d883d8f085bf8723b5db87ad91baa6951cdb22fa16f63408bff72cc80e8718'),
   (254,(True,True),'ec402bc9ade3990e61a9a2fa75c5d4db733e90a9c4aea8fc25b5ec06c196d73c'),
  ):
   with self.subTest(alpha=alpha,repeat=repeat):
    im=Image.new('RGBA',(9,5))
    im.putdata([(i*29%256,i*47%256,i*83%256,255 if i else alpha) for i in range(45)])
    output=b''.join(mip.tobytes() for mip in levels(im,repeat))
    self.assertEqual(hashlib.sha256(output).hexdigest(),expected)
 def test_half_reads_source_without_allocating_tap_copies(self):
  # Basic strided reads share storage; NumPy advanced-index gathers copy it.
  # Inspect memory sharing, not a timing threshold or the exact slice syntax.
  reads=[]
  class ReadProbe(np.ndarray):
   def __getitem__(self,key):
    result=super().__getitem__(key)
    if isinstance(result,np.ndarray):
     reads.append(np.shares_memory(result,plain))
    return result
  plain=np.arange(5*7*4,dtype=np.int32).reshape(5,7,4)
  result=half(plain.view(ReadProbe))
  self.assertEqual(result.shape,(2,3,4))
  self.assertTrue(reads,'probe did not see any array reads from the source')
  self.assertTrue(all(reads),'mip tap reads must not allocate gathered copies')
 def test_half_matches_scalar_taps_for_odd_and_singleton_axes(self):
  rng=np.random.default_rng(17)
  for h in range(1,10):
   for w in range(1,10):
    for channels in (3,4):
     with self.subTest(h=h,w=w,channels=channels):
      source=rng.integers(0,65026,(h,w,channels),dtype=np.int32)
      expected=np.empty((max(1,h//2),max(1,w//2),channels),dtype=np.int32)
      for y,x,c in np.ndindex(expected.shape):
       total=sum(int(source[min(2*y+dy,h-1),min(2*x+dx,w-1),c])
                 for dy in (0,1) for dx in (0,1))
       expected[y,x,c]=(total+2)//4
      np.testing.assert_array_equal(half(source),expected)
 def test_top_interpolation_uses_slices_not_expanded_gathers(self):
  source=Image.new('RGBA',(5,3),(0,0,0,255))
  with patch.object(np,'take',wraps=np.take) as gather:
   chain=levels(source,(True,False))
  self.assertEqual(chain[0].size,(10,6))
  self.assertEqual(chain[0].tobytes(),bytes((0,0,0,255))*60)
  self.assertEqual(gather.call_count,0,'top-level interpolation must not gather expanded arrays')
if __name__=='__main__':unittest.main()
