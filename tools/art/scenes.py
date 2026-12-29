"""blender -b -P scenes.py -- <name> : the full-screen pictures. title, plain, world0..4. Places match src/app.h."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
NAME = sys.argv[sys.argv.index('--') + 1]; fast = '--fast' in sys.argv; rnd = random.Random(11)
CARDS = ((24, 110, 192, 112), (24, 236, 192, 112), (24, 362, 192, 414), (1064, 124, 192, 316), (1064, 454, 192, 116))


def rect(x, y, w, h): return px(x + w / 2, y + h / 2), w / 100, h / 100
def card(x, y, w, h, face, rim, z=.12, r=.22):
    c, w, h = rect(x, y, w, h); slab(w, h, .26, r, rim, (c.x, c.y, z), .045, hole=(w - .16, h - .16, r - .07)); slab(w - .1, h - .1, .08, r - .06, face, (c.x, c.y, z - .10), .02)


def folds(a, b, k=1.0, z=-3.6, tint=(.045, .042, .066)):
    """Satin with slow, wide folds, and two soft pools of coloured light."""
    nx, ny = 200, 130; v = []
    for y in range(ny + 1):
        for x in range(nx + 1):
            X, Y = -13 + 26 * x / nx, -9 + 18 * y / ny; t = X * .42 + Y * .66
            v.append((X, Y, z + .42 * math.sin(t + .55 * math.sin(X * .23 - Y * .17)) + .16 * math.sin(t * 1.9 + 1.3)))
    n = nx + 1; add(v, [(y * n + x, y * n + x + 1, (y + 1) * n + x + 1, (y + 1) * n + x) for y in range(ny) for x in range(nx)], mat(tint, .68)); pools(a, b, k, z)
def pools(a, b, k=1.0, z=-3.6): lamp((-10, 6, 1.6), 6, 420 * k, a, (-3, 1, z)); lamp((10, -6, 1.6), 6, 420 * k, b, (3, -1, z))
def wall(col, z): add([(-20, -14, z), (20, -14, z), (20, 14, z), (-20, 14, z)], [(0, 1, 2, 3)], mat(col, .7), sm=False)
def disc(r, loc, rot, label, black=(.012, .012, .016)):
    """A record: grooves that catch the light, a label and a hole."""
    e = empty(loc, rot); p = [(0, r), (.05, r)]; q = r - .12
    while q > r * .36: p += [(.06, q), (.035, q - .03)]; q -= .06 if int(q * 9) % 11 else .14
    p += [(.05, r * .35), (.05, 0)]; o = lathe(p, mat(black, .22, .3, coat=.6), 'Y', e, 128); o.rotation_euler = (math.pi / 2, 0, 0)
    o = lathe([(.05, r * .33), (.09, r * .32), (.09, .12), (.02, .10)], label, 'Y', e, 96); o.rotation_euler = (math.pi / 2, 0, 0)


def behind(v, a, b):
    if v == 0: folds(a, b)
    if v == 1:                                                # records
        wall((.02, .04, .05), -6.5); disc(5.2, (.6, -.6, -4.2), (.16, -.22, 0), mat((.9, .25, .02), .4, emit=(1, .3, .02), k=.25)); disc(3.0, (-6.6, 3.2, -5), (-.1, .3, 0), mat((0, .5, .55), .4)); disc(3.0, (7.2, -4.2, -5), (.1, -.3, 0), mat((.6, .05, .3), .4)); pools(a, b, 2.4, -4.2); lamp((0, 9, 2), 9, 500, (1, 1, 1), (0, 0, -5), 1)
    if v == 2:                                                # speakers
        wall((.03, .022, .02), -5.0); cone = mat((.05, .045, .045), .5, coat=.3); rub = mat((.012, .012, .012), .35, coat=.4); ring = mat((.4, .38, .36), .25, 1)
        for x in range(-2, 3):
            for y in range(-1, 2):
                e = empty((x * 4.3, y * 4.3, -4.7)); q = 1.9
                for p, m in (([(.02, q + .15), (.16, q + .12), (.16, q), (.1, q - .04)], ring), ([(.1, q), (.30, q - .16), (.1, q - .34)], rub), ([(.1, q - .32), (-.7, .55)], cone), ([(-.7, .56), (-.45, .4), (-.32, .2), (-.28, 0)], rub)): o = lathe(p, m, 'Y', e, 72); o.rotation_euler = (math.pi / 2, 0, 0)
        pools(a, b, 2.0, -4.6)
    if v == 3:                                                # a wall of pads
        wall((.02, .022, .028), -5.0)
        for x in range(-7, 8):
            for y in range(-5, 6):
                on = rnd.random() < .16; c = rnd.choice((a, b, (.1, .9, .4))); slab(1.5, 1.5, .5, .22, lit(c, .55, .8, .1, .8) if on else mat((.035, .036, .045), .5, coat=.2), (x * 1.72, y * 1.72 + .3, -4.4), .1, 4)
        pools(a, b, 1.5, -4.4)
    if v == 4:                                                # a planet with grooves
        wall((.004, .004, .012), -14)
        for k in range(260): ball(rnd.uniform(.012, .045), mat((0, 0, 0), .5, emit=rnd.choice(((1, 1, 1), (.7, .8, 1), (1, .8, .7))), k=rnd.uniform(1, 5)) if k < 24 else stars[k % 24], (rnd.uniform(-17, 17), rnd.uniform(-11, 11), -13), seg=8) if k >= 24 else stars.append(mat((0, 0, 0), .5, emit=rnd.choice(((1, 1, 1), (.7, .8, 1), (1, .8, .7))), k=rnd.uniform(1, 5)))
        e = empty((1.2, -.4, -6.5), (.42, 0, -.38)); prof = [(4 * math.sin(t), 4 * math.cos(t) * (1 - .012 * (k % 2))) for k in range(121) for t in (math.radians(-90 + 1.5 * k),)]; lathe(prof, mat((.12, .06, .26), .4, coat=.4), 'Y', e, 128)
        for r, w, c in ((5.3, .45, a), (6.1, .25, b), (6.6, .1, a)): lathe([(0, r), (.02, r + w), (-.02, r + w), (0, r)], mat(tuple(.5 * q + .2 for q in c), .4, .3, emit=c, k=.12), 'Y', e, 160)
        lamp((-12, 9, 4), 4, 5200, (.75, .7, 1), (1, 0, -6)); lamp((12, -8, 0), 5, 2200, b, (1, 0, -6))
stars = []


def world_(v):
    a, b = [((.30, .08, 1), (.95, .06, .42)), ((0, .50, .75), (.10, .20, 1)), ((1, .26, .03), (.80, .03, .10)), ((0, .75, .55), (.15, .25, 1)), ((.55, .12, 1), (.05, .35, 1))][v]
    behind(v, a, b); world(tuple(.4 * c + .25 for c in a), .10)
    lamp((-6, 8, 7), 5, 340, (.9, .92, 1)); lamp((7, -5, 5), 5, 240, b); lamp((-8, -4, 4), 4, 200, a)
    metal = mat((.16, .16, .19), .30, 1.0); glass = mat((.006, .006, .013), .22, coat=.6)
    c, w, h = rect(250, 14, 780, 900)                         # the frame of the field runs out of the picture at the bottom
    slab(w + .30, h + .30, .75, .16, metal, (c.x, c.y, .34), .06, hole=(w + .02, h + .02, .06)); slab(w + .42, h + .42, .05, .21, mat((0, 0, 0), .4, emit=a, k=5), (c.x, c.y, .12), .02, hole=(w + .28, h + .28, .15))
    q = px(640, 14); slab(2.3, .5, .5, .2, metal, (q.x, q.y + .02, .5), .06)       # what the cannon hangs from
    for r in CARDS: card(*r, glass, metal)


def title(full):
    folds((.34, .10, 1), (.95, .08, .48), 1.3 if full else 1.0, tint=(.034, .026, .072)); world((.4, .35, .7), .12)
    lamp((-6, 8, 8), 5, 620, (1, .96, .95)); lamp((8, -4, 6), 5, 300, (.5, .5, 1)); lamp((-9, -4, 5), 4, 260, (1, .3, .6))
    if not full: return
    cols = [PEG[1], PEG[0], PEG[3], PEG[2]]
    for i, ch in enumerate('PEGZ'):
        q = px((318, 536, 762, 976)[i], 196 + (-8, 10, -8, 8)[i]); words(ch, 3.3, mat(tuple(c * .9 for c in cols[i]), .22, coat=1, emit=cols[i], k=.42, sss=.2), (q.x, q.y, .5), .34, .09, rot=(0, 0, (.07, -.05, .04, -.06)[i]))
    for k in range(15):                                       # a smile of pegs, some already lit
        t = (k - 7) / 7; t = t * (1.06 - .06 * t * t); q = px(600 + t * 520, 590 - 190 * t * t); peg((0, 1, 0, 3, 0, 1, 2, 0)[k % 8], k in (3, 4, 5, 6, 7), empty((q.x, q.y, .2), (0, 0, 0), 1.08))
    for x, y, r in ((716, 512, .27), (762, 462, .11), (800, 430, .07)): q = px(x, y); ball(r, chrome(), (q.x, q.y, .7), seg=96)
    q = px(1086, 582); crate(2.3, 1.0, empty((q.x, q.y, .5), (.12, -.3, -.08)))
    metal = mat((.16, .16, .19), .30, 1.0)
    for x, w in ((390, 500), (60, 300), (920, 300)): card(x, 660, w, 100, mat((.010, .008, .02), .25, coat=.6), metal, .3, .28)


s = start(1280, 800, 24 if fast else 100, dof=1.1)
if NAME.startswith('world'): world_(int(NAME[-1]))
else: title(NAME == 'title')
s.render.filepath = OUT + '/' + NAME + '.png'; bpy.ops.render.render(write_still=True)
