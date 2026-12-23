import unittest,tempfile,hashlib,io
from pathlib import Path
from unittest.mock import patch
from PIL import Image
import uprez_prepare as u
# Hand-reviewed fin01/fra01/gre01 rows; the generic strip rollout (stage 'generic') is checked separately.
REVIEWED=[r for r in u.INDEX if r.get('stage')!='generic']
class Tests(unittest.TestCase):
 def test_runtime_metadata_and_stage_coverage(self):
  import json,re
  root=Path(__file__).resolve().parents[2]
  table=(root/'game/UprezSources.inc').read_text();actual=re.findall(r'\{"([0-9a-f]{64})","([^"]+)","([0-9a-f]{64})"\}',table)
  self.assertEqual(actual,[(r['sha256'],r['output'],r['output_sha256'])for r in REVIEWED])
  self.assertEqual(len({r['output']for r in u.INDEX}),len(u.INDEX))
  for archive in ['frahit.bfl','fralot.bfl']:
   selected=[r for r in REVIEWED if r['archive']==archive and 'temp.c3d' in r.get('usage','')]
   self.assertEqual(len(selected),51)
   self.assertTrue(all(r['repeat']==[False,False]and r['stage']=='fra01'for r in selected))
 def test_generic_strip_rollout_metadata(self):
  import re,collections
  root=Path(__file__).resolve().parents[2]
  generic=[r for r in u.INDEX if r.get('stage')=='generic']
  self.assertEqual(len(generic),215)   # + Finland fin02-10 bsht1a-e hedge rows (hi and lo)
  self.assertTrue(all(r['kind']=='full-canvas-cutout'and r['repeat']==[False,False]and r['category']in('hedge-strip','multi-tree-strip')for r in generic))
  self.assertEqual(len({r['sha256']for r in generic}),len(generic))   # Japan's shared bytes recorded once
  self.assertFalse({r['sha256']for r in generic}&{r['sha256']for r in REVIEWED})
  self.assertFalse([r for r in generic if r['member'].startswith(('pal_','tre_fal','tre_stp','tre_sd','tre_3','bsh_40','shr_lf4'))])
  table=(root/'game/StripCutoutSources.inc').read_text()
  actual=re.findall(r'\{"([0-9a-f]{64})","([^"]+)","([0-9a-f]{64})"\}',table)
  existing=[r for r in REVIEWED if r.get('kind')=='full-canvas-cutout'and re.match(r'^(tresh|tresbg|tresfg|tre_w2|tre_wl|bsh_st1|bsh_sh1|tre_s1_[abcz])',r['member'])]
  self.assertEqual(actual,[(r['sha256'],r['output'],r['output_sha256'])for r in existing+generic])
  counts=collections.Counter(r['archive'][:3] for r in generic)
  self.assertEqual(sorted(counts),['aus','fin','gre','ita','ken','swe','ukh','ukl'])   # Japan's strips are byte-identical to UK/Greece cards
 def test_fixed_trackside_coverage(self):
  counts={}
  for r in REVIEWED:
   if 'temp.sht' in r.get('usage',''):counts[r['archive']]=counts.get(r['archive'],0)+1
  self.assertEqual(counts,{'finhit.bfl':5,'finlot.bfl':5,'frahit.bfl':20,'fralot.bfl':20})
 def test_greece1_strip_coverage(self):
  rows=[r for r in u.INDEX if r['stage']=='gre01']
  self.assertEqual(len(rows),12)
  self.assertEqual(sorted({r['archive']for r in rows}),['grehit.bfl','grelot.bfl'])
  self.assertEqual(sorted({r['member']for r in rows}),['bsh_sh1a.dds','bsh_sh1c.dds','bsh_sh1z.dds','tre_s1_a.dds','tre_s1_b.dds','tre_s1_c.dds'])
  self.assertTrue(all(r['kind']=='full-canvas-cutout'and r['repeat']==[False,False]for r in rows))
 def test_opaque_object_coverage(self):
  import collections
  rows=[r for r in u.INDEX if r.get('category')=='opaque-object']
  self.assertEqual(collections.Counter(r['archive']for r in rows),{'finhit.bfl':55,'finlot.bfl':46,'frahit.bfl':27,'fralot.bfl':30})
  self.assertTrue(all('temp.obj' in r['usage']and r['repeat']==[False,False]for r in rows))
  self.assertTrue(all(r['width']<=256 and r['height']<=256 for r in rows))
  # One source hash must never name two different output pixel digests.
  by_hash={}
  for r in u.INDEX:
   self.assertEqual(by_hash.setdefault(r['sha256'],r['output_sha256']),r['output_sha256'])
 def test_experimental_alpha_and_bridge_coverage(self):
  import collections
  alpha=[r for r in u.INDEX if r.get('category')=='alpha-object-experimental']
  bridge=[r for r in u.INDEX if r.get('category')=='bridge-terrain-experimental']
  self.assertEqual(len(REVIEWED),623)
  self.assertEqual(collections.Counter(r['archive']for r in alpha),{'finhit.bfl':12,'finlot.bfl':8,'frahit.bfl':14,'fralot.bfl':8})
  self.assertEqual(len(bridge),7)
  self.assertTrue(all(r['repeat']==[False,False]for r in alpha+bridge))
  self.assertTrue(all(r['kind']=='full-canvas-cutout'for r in alpha))
 def test_foliage_fallback_coverage(self):
  import collections,json
  rows=[r for r in u.INDEX if r.get('category')=='foliage-fallback-experimental']
  self.assertEqual(collections.Counter(r['archive']for r in rows),{'finhit.bfl':20,'finlot.bfl':20,'frahit.bfl':13,'fralot.bfl':13})
  source=json.loads((Path(u.__file__).parent/'source-index.json').read_text())
  for r in rows:
   self.assertEqual(source[r['archive']+'/'+r['member']]['sha256'],r['sha256'])
   self.assertNotEqual(source[r['archive']+'/'+r['member']]['kind'],'spectator')
   self.assertEqual(r['kind'],'full-canvas-cutout');self.assertEqual(r['repeat'],[False,False])
 def test_source_refusal(self):
  with self.assertRaises(ValueError):u.encode(b'wrong',u.INDEX[0])
 def test_cutout_refusal(self):
  im=Image.new('RGBA',(8,8),(22,33,44,0));buf=io.BytesIO();im.save(buf,format='DDS');raw=buf.getvalue();row=dict(bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest(),width=8,height=8,repeat=[True,True])
  with self.assertRaises(ValueError):u.encode(raw,row)
 def test_cutout_nonsquare_and_mips(self):
  im=Image.new('RGBA',(8,4),(18,90,25,0));im.paste((50,120,30,255),(2,1,6,4));buf=io.BytesIO();im.save(buf,format='DDS');raw=buf.getvalue();row=dict(bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest(),width=8,height=4,repeat=[False,False],kind='full-canvas-cutout')
  import struct
  payload=u.encode(raw,row);self.assertEqual(struct.unpack_from('<III',payload,8),(16,8,5))
  self.assertEqual(len(payload),20+4*(16*8+8*4+4*2+2+1))
  row['repeat']=[True,True]
  with self.assertRaises(ValueError):u.encode(raw,row)
 def test_missing_archive_no_write(self):
  with tempfile.TemporaryDirectory()as tmp:
   root=Path(tmp).resolve();(root/'game').mkdir()
   with self.assertRaises(ValueError):u.prepare(root/'game',root/'cache')
   self.assertFalse((root/'cache').exists())
 def test_atomic_partial_countries_reuse_tamper(self):
  with tempfile.TemporaryDirectory()as tmp:
   root=Path(tmp).resolve();data=root/'game';data.mkdir();(data/'finhit.bfl').write_bytes(b'fixture')
   row=dict(archive='finhit.bfl',member='ground.dds',output='ground.rgba',sha256='a'*64,output_sha256=hashlib.sha256(b'rgba').hexdigest())
   with patch.object(u,'INDEX',[row]),patch.object(u._export,'members',return_value=[('ground.dds',b'input')]),patch.object(u,'encode',return_value=b'rgba'):
    pack=u.prepare(data,root/'cache');self.assertEqual(pack,u.prepare(data,root/'cache'));(pack/'ground.rgba').write_bytes(b'tamper')
    with self.assertRaises(ValueError):u.prepare(data,root/'cache')
    self.assertEqual((data/'finhit.bfl').read_bytes(),b'fixture')
if __name__=='__main__':unittest.main()
