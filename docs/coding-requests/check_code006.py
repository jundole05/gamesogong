"""Read-only occlusion math and render-order checks, not a C++/GPU execution."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def obscures(centre,target,width=4,depth=4,height=4):
    sx,sy=39*(centre[0]-centre[1]),19.5*(centre[0]+centre[1])
    tx,ty=39*(target[0]-target[1]),19.5*(target[0]+target[1])
    ex,ez=width/2,depth/2
    if sum(centre)-ex-ez <= sum(target)+.05: return False
    radius=39*(ex+ez);bottom=19.5*(ex+ez)
    return sx-radius<tx+22 and sx+radius>tx-22 and sy+bottom>ty-84 and sy-height*47.76505-bottom<ty
assert obscures((3,3),(0,0))
assert not obscures((-3,-3),(0,0))
assert not obscures((8,-2),(0,0))
assert not obscures((0,0),(0,0))
for dt in [1/30,1/60,1/144]:
    alpha=1
    for _ in range(round(.15/dt)+1):alpha=max(.35,alpha-.65*dt/.15)
    assert abs(alpha-.35)<1e-6
    for _ in range(round(.3/dt)+1):alpha=min(1,alpha+.65*dt/.3)
    assert abs(alpha-1)<1e-6
source=(ROOT/'SimpleGame/WorldSet.cpp').read_text(encoding='utf-8')
assert source.index('glColorMask(GL_FALSE')<source.index('glColorMask(GL_TRUE')
assert 'Distance(centre, player) < 2.8f' not in source
renderer=(ROOT/'SimpleGame/TutorialRenderer.cpp').read_text(encoding='utf-8')
assert '!transparentDraws[extra].afterSprites' in renderer
assert 'CharacterSilhouetteEnabled = false' in (ROOT/'SimpleGame/SkinnedRenderer.h').read_text(encoding='utf-8')
print('CODE-006 static checks passed: front/back/side cases, fade timing at 30/60/144 Hz, transparent pass contracts. Build/game/GPU not run.')
