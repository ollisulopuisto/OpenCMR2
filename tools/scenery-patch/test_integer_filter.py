import unittest,hashlib
from random import Random
from PIL import Image
from integer_filter import levels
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
if __name__=='__main__':unittest.main()
