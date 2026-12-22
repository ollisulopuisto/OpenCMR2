"""Particle light response (video.particle_light) wiring: every requested
particle class is shaded from the shared light field at draw time, on both
renderers, behind the one flag, and the maths stays stateless (replay-stable,
frame-rate independent). Source pins only; the maths is in
tests/particle_light.cpp and the pixels in tests/particle_light_render.cpp."""
import re
import sys

ok = True


def need(cond, msg):
    global ok
    if not cond:
        print('FAIL', msg)
        ok = False


def body(text, start, length=9000):
    i = text.index(start)
    return text[i:i + length]


h = open('game/ParticleLight.h').read()
need('SnowGlint_ConeBoost(' in h, 'reuses the shared beam cone, no second light model')
need('g_fogLightSources' in h and 'LightField.h' in h, 'reads the shared light field')
need('rand(' not in h and 'Sys_GetOption' not in h, 'maths has no random numbers and no option reads')
need(not re.search(r'\bstatic\s+(?!inline|constexpr|const)\w', h), 'maths keeps no mutable static state')
need('dt' not in re.findall(r'\b\w+\b', h), 'no time step: frame-rate independent')

g = open('game/Graphics.cpp').read()
d = body(g, 'void Particle_DrawAll', 12000)
need('Sys_GetOption("video.particle_light",0)' in d, 'pool draw gated on video.particle_light (default 0)')
i_lobe = d.find('PARTICLE_LIGHT_DUST,g_fogLightSources')
i_vol = d.find('Gfx_DrawDustVolume(lobes')
need(0 <= i_lobe < i_vol, 'GPU dust volume lobes shaded before the volume is queued')
i_shade = d.find('ParticleLight_ShadeRGB(true,baselineDryCloud?PARTICLE_LIGHT_DUST:ParticleLight_PoolMaterial(')
i_add = d.find('Billboard_Add(&def, texture)')
need(0 <= i_shade < i_add, 'pool particles (spray, chips, clouds, plume sheets) shaded before Billboard_Add')
need('DRAW_PARTICLE.colour' not in d[i_shade:i_add], 'draw-time only: particle state colour is never written')

s = open('game/StageObjects.cpp').read()
p = body(s, 'void StageWeather_DrawViewPrecipitation(int index, int view)\n{', 16000)
need('rainLight.Begin(view);' in p, 'rain light begins per view')
need(p.count('rainLight.Streak(pNode);\n            Quad2D_Queue(&g_precipitation.quad') == 2,
     'original and sidecar rain streaks both shaded right before queueing')
need(p.count('rainLight.Splash(&g_rainSplashBillboard.pos);\n                Billboard_Add(&g_rainSplashBillboard') == 2,
     'original and sidecar splashes both shaded right before queueing')
need(p.find('rainLight.End();') < p.find('CarDamage_EmitBodySparkBillboards'), 'templates restored before the body sparks')
r = body(s, 'struct RainLight', 2500)
need('Sys_GetOption("video.particle_light", 0)' in r, 'rain gated on video.particle_light (default 0)')
need('PARTICLE_LIGHT_RAIN' in r, 'rain uses the rain material')

for path, gate in (('src/render/gfx_gpu.cpp', 'particleType == 1'), ('src/render/gl_effects_executor.h', 'weatherType == 1')):
    t = open(path).read()
    m = re.search(r'const bool rainLight = ' + re.escape(gate) + r' && fogLightCount > 0 && Sys_GetOption\("video.particle_light", 0\) != 0;', t)
    need(m is not None, path + ': rain overlay gated on the flag')
    j = t.find('} else if (rainLight) {')
    need(j > 0 and 'WeatherGlint_LightBoost(' in t[j:j + 600], path + ': rain overlay uses the shared beam boost')

e = open('src/platform/enhancements.h').read()
need('key!="--particle-light"' in e and 'overrides["video.particle_light"]' in e, 'CLI --particle-light wired')
need('--particle-light 0|1' in e, 'CLI help lists --particle-light')
need('"video.particle_light",0,2}' in open('game/FrontendScreens.cpp').read(), 'Atmosphere menu row')
need('"video.particle_light", 0, 1, 1, 0}' in open('game/TuningPanel.h').read(), 'F10 row')
need('--particle-light)' in open('rebuild.sh').read(), 'rebuild.sh passes --particle-light through')

sys.exit(0 if ok else 1)
