# The stage loader hands its scene to the snow material (video.snow_material, off by default). Text only: the loader needs a
# stage. What happens with the scene is run by snow_material_scene.cpp.
import pathlib

race = (pathlib.Path(__file__).resolve().parents[1] / "game/Race.cpp").read_text()
load = race[race.index("void Race_LoadStageModel(void)"):]
load = load[:load.index("\n}\n")]
assert load.index("Sector_BuildC3DModelScene(") < load.index("SnowMaterial_SetStageScene(root)")
print("snow material: the stage scene is handed over")
