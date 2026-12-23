"""Rain falling over the whole picture (the renderers' own particles) answers the car lights only with video.particle_light on.
Text only. Everything the game draws itself - dust, spray, chips, rain, snow - is run by particle_draw.cpp."""
import re

for path, gate in (('src/render/gfx_gpu.cpp', 'particleType == 1'), ('src/render/gl_effects_executor.h', 'weatherType == 1')):
    t = open(path).read()
    assert re.search(r'const bool rainLight = ' + re.escape(gate) + r' && fogLightCount > 0 && Sys_GetOption\("video.particle_light", 0\) != 0;', t), path
    j = t.index('} else if (rainLight) {')
    assert 'WeatherGlint_LightBoost(' in t[j:j + 600], path
print('particle light: overlay rain is gated')
