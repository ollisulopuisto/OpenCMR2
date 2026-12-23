# The shared vertex buffers of the stage meshes grow past the original 100 (Mesh_UploadVertices): a stage that
# needed more drew its last meshes from buffer 0, as holes and stray ground (Finland 1 with rounded crests).
import re
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text()
gh = read('game/Graphics.h'); g = read('game/Graphics.cpp'); m = read('game/Mesh.cpp'); s = read('game/SceneryPack.cpp')
size = int(re.search(r'#define SHARED_VERTEX_BUFFERS (\d+)', gh).group(1))
assert size >= 400, 'stage models hold up to 200000 vertices, plus scenery, in partly filled buffers of 2000'
assert 'pVertexBuffers[SHARED_VERTEX_BUFFERS]' in gh and 'vertexBufferFill[SHARED_VERTEX_BUFFERS]' in gh
up = m[m.index('void Mesh_UploadVertices('):]; up = up[:up.index('\n}\n')]
assert 'i < SHARED_VERTEX_BUFFERS;' in up
assert up.index('pVertexBuffers[i] == NULL') < up.index('Gfx_CreateVertexBuffer(2000)') < up.index('Gfx_LockVertexBuffer'), 'created before use'
assert 'does not fit' in up
rel = g[g.index('void CGraphics::ReleaseVertexBuffers('):]; rel = rel[:rel.index('\n}\n')]
assert 'index = SHARED_VERTEX_BUFFERS - 1' in rel, 'the added buffers are released too'
assert re.search(r'i < SHARED_VERTEX_BUFFERS; i\+\+\)\s*CGraphics::m_pTextureManager->vertexBufferFill\[i\] = 0', m), 'and emptied between stages'
assert 'vertexBufferIndex>=SHARED_VERTEX_BUFFERS' in s, 'replacement trees read colours from the added buffers too'
print('ok shared vertex buffers')
