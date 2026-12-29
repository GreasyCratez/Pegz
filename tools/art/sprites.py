"""blender -b -P sprites.py : every small picture of the game on see-through sheets. tools/pack.py cuts them up."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *


def begin(w, h, across, light=1.0):                          # across = width of the picture in scene units (1 unit = the size named in pack.py)
    s = start(w, h, 128, True, ortho=max(across, across * h / w)); world((.55, .6, .75), .35 * light)
    lamp((-7, 9, 12), 5, 1000 * light); lamp((8, -3, 9), 4, 240 * light, (.8, .85, 1)); lamp((0, 12, 3), 8, 400 * light, shape=2); return s
def save(s, n): s.render.filepath = OUT + '/' + n + '.png'; bpy.ops.render.render(write_still=True)


s = begin(1280, 640, 6, .55)                                 # pegs: 4 kinds, off above on
for k in range(8): peg(k % 4, k > 3, empty(((k % 4 - 1.5) * 1.5, (.5 - k // 4) * 1.5, 0)))
save(s, 'pegs')
s = begin(1600, 480, 8, .55)                                 # bricks: the same order
for k in range(8): brick(k % 4, k > 3, empty(((k % 4 - 1.5) * 2, (.5 - k // 4) * 1.2, 0)))
save(s, 'bricks')
s = begin(384, 384, 1.2); sky(); lamp((-3, 2, 5), 1.2, 160); ball(.5, chrome(), seg=96); save(s, 'ball')
s = begin(1000, 500, 2.0); crate(1.72, .66, empty((0, 0, 0), (.10, 0, 0))); save(s, 'crate')           # 200 x 100 on the screen
s = begin(900, 900, 1.8); sky()                                     # the cannon, straight down, turning round the middle: 180 x 180
dark = mat((.10, .10, .13), .28, 1); neon = mat((0, 0, 0), .4, emit=(1, .04, .30), k=5)
def pipe(p, m): lathe([(-a, r) for a, r in p], m, 'Y', None, 72)
pipe([(-.10, 0), (-.10, .24), (.18, .26), (.22, .22), (.60, .185), (.62, .235), (.76, .235), (.78, .21), (.78, .15), (.5, .15)], dark); pipe([(.24, .222), (.245, .245), (.29, .24), (.295, .21)], neon); pipe([(.52, .19), (.525, .212), (.56, .21), (.565, .185)], neon)
ball(.33, chrome(), (0, 0, .05), (1, 1, .8)); ball(.12, neon, (0, 0, .29), (1, 1, .4)); save(s, 'cannon')
for n, k in (('fire', .45), ('fire_on', 1.7)):               # the big pad on the right: 180 x 180
    s = begin(720, 720, 1.8, .5); slab(1.66, 1.66, .2, .28, mat((.12, .12, .15), .3, 1), (0, 0, 0), .04); slab(1.46, 1.46, .4, .22, lit((1, .04, .22), k, 1, .25, .8), (0, 0, .24), .1, 8); save(s, n)
