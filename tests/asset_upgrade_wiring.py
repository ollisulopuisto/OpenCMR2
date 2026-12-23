"""What the visual upgrade packs contain. That the game keeps the original contact is run by road_pack_contact.cpp."""
from pathlib import Path
import unittest
ROOT=Path(__file__).resolve().parents[1]
class Tests(unittest.TestCase):
 def test_finland_pack_is_built_without_contact(self):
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
