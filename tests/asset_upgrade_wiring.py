"""Source contract: Finland visual upgrade must never swap contact or physics."""
from pathlib import Path
import unittest
ROOT=Path(__file__).resolve().parents[1]
class Tests(unittest.TestCase):
 def test_finland_never_allocates_contact_or_enables_exact_edges(self):
  text=(ROOT/'game/CurvedRoad.cpp').read_text()
  # Contact is allocated and exact edges enabled only for paired table rows.
  self.assertIn('auto*hp=paired?CFileBuffer::AllocateLockedBuffer(h.size()):nullptr;',text)
  self.assertIn('Track_ResearchExactEdges(paired);',text)
  self.assertIn('Original(a,(id+".hpc").c_str(),row->hpc)',text)
  self.assertIn('Original(a,(id+"fin.dat").c_str(),row->fin)',text)
  gates=(ROOT/'game/StageGates.h').read_text()
  fin=gates[gates.index('{"fin01",'):gates.index('{"fra01",')]
  self.assertIn('{"fin01",false,',fin)
  self.assertIn('nullptr,nullptr,2,{',fin)
  helper=(ROOT/'tools/scenery-patch/finland1_roads.py').read_text()
  self.assertIn("payloads[variant+'-curved.c3d']=r",helper)
  self.assertNotIn("payloads[variant+'-curved.hpc']",helper)
 def test_fixed_part_features_follow_the_stage_row(self):
  text=(ROOT/'game/SceneryPack.cpp').read_text()
  for feature in ('kTreeRows','kBrushWalls','kStripHedge','kFixedStrips'):
   self.assertIn('France1Textures_StageAllows(StageGates::'+feature+')',text)
  self.assertIn('stageFeatures=StageGates::StageFeatures(stage,uprez,',(ROOT/'game/France1Textures.cpp').read_text())
 def test_package_contains_every_helper_dependency(self):
  text=(ROOT/'tools/package_release.py').read_text()
  for leaf in ['finland1_roads.py','finland1-roads.json','uprez_prepare.py','uprez-textures.json','strip_sources.py','road_periodic.py','export-evidence.py']:self.assertIn(leaf,text)
if __name__=='__main__':unittest.main()
