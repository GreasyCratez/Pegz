"""Blender helpers for Pegz. 1 unit = 100 screen px; the plane z = 0 lands exactly on the screen's pixels.
x to the right, y up, z towards the player. px(x, y) turns a screen position into scene units."""
import bpy, math, os, random
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__)); PROJ = os.path.abspath(HERE + '/../..'); OUT = PROJ + '/build/art'; FONTS = PROJ + '/tools/fonts'
os.makedirs(OUT, exist_ok=True)
DIST = 15.0
PEG = [(.02, .30, 1), (1, .04, .30), (.10, .90, .12), (1, .55, .02)]     # plain, target, power, bonus


def px(x, y, z=0.0): return Vector(((x - 640) / 100, (400 - y) / 100, z))


def start(w, h, samples=96, transparent=False, ortho=None, dof=None):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene
    s.render.engine = 'CYCLES'; pr = bpy.context.preferences.addons['cycles'].preferences
    for b in ('OPTIX', 'CUDA'):
        try: pr.compute_device_type = b
        except TypeError: continue
        pr.get_devices()
        if any(d.type == b for d in pr.devices):
            for d in pr.devices: d.use = d.type == b
            s.cycles.device = 'GPU'; break
    s.cycles.samples = samples; s.cycles.use_denoising = True; s.cycles.max_bounces = 8; s.render.film_transparent = transparent
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = w, h, 100
    s.view_settings.view_transform = 'Standard'; s.render.image_settings.file_format = 'PNG'; s.render.image_settings.color_mode = 'RGBA' if transparent else 'RGB'
    c = bpy.data.cameras.new('cam'); o = bpy.data.objects.new('cam', c); s.collection.objects.link(o); s.camera = o
    o.location = (0, 0, DIST); c.clip_end = 200
    if ortho: c.type = 'ORTHO'; c.ortho_scale = ortho
    else: c.sensor_width = 36; c.lens = 36 * DIST / 12.8
    if dof: c.dof.use_dof = True; c.dof.focus_distance = DIST; c.dof.aperture_fstop = dof
    s.world = bpy.data.worlds.new('w'); s.world.use_nodes = True
    return s


def world(col, k):
    b = bpy.context.scene.world.node_tree.nodes['Background']; b.inputs[0].default_value = (*col, 1); b.inputs[1].default_value = k


def sky():
    """Something for chrome to mirror: light above, a dark horizon, a violet floor."""
    t = bpy.context.scene.world.node_tree; b = t.nodes['Background']; n = t.nodes.new; c = n('ShaderNodeTexCoord'); x = n('ShaderNodeSeparateXYZ'); m = n('ShaderNodeMapRange'); m.inputs[1].default_value = -1; r = n('ShaderNodeValToRGB'); e = r.color_ramp.elements
    e[0].position = 0; e[0].color = (.30, .16, .55, 1); e[1].position = 1; e[1].color = (1, 1, 1, 1)
    for p, k in ((.40, (.10, .07, .20, 1)), (.50, (.012, .012, .03, 1)), (.58, (.45, .55, .80, 1)), (.75, (.80, .88, 1, 1))): q = e.new(p); q.color = k
    t.links.new(c.outputs['Generated'], x.inputs[0]); t.links.new(x.outputs['Y'], m.inputs[0]); t.links.new(m.outputs[0], r.inputs[0]); t.links.new(r.outputs[0], b.inputs[0]); b.inputs[1].default_value = 1


def mat(col=(.5, .5, .5), rough=.5, metal=0.0, emit=None, k=0.0, coat=0.0, trans=0.0, sss=0.0, alpha=1.0, ior=1.45):
    m = bpy.data.materials.new('m'); m.use_nodes = True; p = m.node_tree.nodes['Principled BSDF']; i = p.inputs
    i['Base Color'].default_value = (*col, 1); i['Roughness'].default_value = rough; i['Metallic'].default_value = metal; i['IOR'].default_value = ior
    i['Coat Weight'].default_value = coat; i['Coat Roughness'].default_value = .06; i['Transmission Weight'].default_value = trans; i['Alpha'].default_value = alpha
    if sss: i['Subsurface Weight'].default_value = sss; i['Subsurface Radius'].default_value = (.3, .3, .3); i['Subsurface Scale'].default_value = .5
    if emit: i['Emission Color'].default_value = (*emit, 1); i['Emission Strength'].default_value = k
    return m


def lit(col, k, core=.9, edge=.12, size=.5, rough=.38):
    """Silicone with a lamp under it: bright in the middle, deep colour at the rim."""
    m = mat(tuple(c * .5 + .004 for c in col), rough, coat=.5); t = m.node_tree; p = t.nodes['Principled BSDF']; n = t.nodes.new; l = t.links.new
    co = n('ShaderNodeTexCoord'); mp = n('ShaderNodeMapping'); mp.inputs['Scale'].default_value = (1, 1, 0); g = n('ShaderNodeVectorMath'); g.operation = 'LENGTH'
    r = n('ShaderNodeMapRange'); r.inputs[1].default_value = 0; r.inputs[2].default_value = size * 1.35; r.inputs[3].default_value = core; r.inputs[4].default_value = edge; r.interpolation_type = 'SMOOTHSTEP'
    mu = n('ShaderNodeMath'); mu.operation = 'MULTIPLY'; mu.inputs[1].default_value = k
    mx = n('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.inputs[6].default_value = (*col, 1); mx.inputs[7].default_value = (*[c * .84 + .16 for c in col], 1)
    l(co.outputs['Object'], mp.inputs[0]); l(mp.outputs[0], g.inputs[0]); l(g.outputs['Value'], r.inputs[0]); l(r.outputs[0], mu.inputs[0]); l(mu.outputs[0], p.inputs['Emission Strength'])
    l(r.outputs[0], mx.inputs[0]); l(mx.outputs[2], p.inputs['Emission Color'])
    return m


def smooth(o):
    for f in o.data.polygons: f.use_smooth = True
    return o


def add(verts, faces, m, loc=(0, 0, 0), sm=True, parent=None):
    d = bpy.data.meshes.new('o'); d.from_pydata(verts, [], faces); d.update(); o = bpy.data.objects.new('o', d); bpy.context.scene.collection.objects.link(o)
    o.location = loc; d.materials.append(m)
    if parent: o.parent = parent
    return smooth(o) if sm else o


def slab(w, h, d, r, m, loc=(0, 0, 0), bevel=.05, seg=5, hole=None, parent=None):
    """A rounded plate, w x h, front face at loc.z, going back d. hole = (w, h, r) cut through its middle."""
    c = bpy.data.curves.new('c', 'CURVE'); c.dimensions = '2D'; c.fill_mode = 'BOTH'; c.extrude = d / 2 - bevel; c.bevel_depth = bevel; c.bevel_resolution = seg; c.offset = -bevel
    def ring(w, h, r, turn):
        p = []
        for cx, cy, a in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
            for k in range(13): t = math.radians(a + k * 7.5); p.append((cx + r * math.cos(t), cy + r * math.sin(t)))
        if turn: p.reverse()
        s = c.splines.new('POLY'); s.points.add(len(p) - 1); s.use_cyclic_u = True
        for q, v in zip(s.points, p): q.co = (*v, 0, 1)
    ring(w, h, r, False)
    if hole: ring(*hole, True)
    o = bpy.data.objects.new('slab', c); bpy.context.scene.collection.objects.link(o); o.location = Vector(loc) - Vector((0, 0, d / 2)); c.materials.append(m)
    if parent: o.parent = parent
    return o


def ball(r, m, loc=(0, 0, 0), scale=(1, 1, 1), parent=None, seg=48):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=seg // 2, radius=r, location=loc); o = bpy.context.object; o.scale = scale; o.data.materials.append(m)
    if parent: o.parent = parent
    return smooth(o)


def lathe(profile, m, axis='X', parent=None, seg=56):
    """profile: (along, radius) pairs, turned round the axis."""
    v, f = [], []; n = len(profile)
    for i in range(seg):
        a = 2 * math.pi * i / seg
        for x, r in profile: v.append((x, r * math.cos(a), r * math.sin(a)) if axis == 'X' else (r * math.cos(a), x, r * math.sin(a)))
    for i in range(seg):
        j = (i + 1) % seg
        for k in range(n - 1): f.append((i * n + k, i * n + k + 1, j * n + k + 1, j * n + k))
    return add(v, f, m, parent=parent)


def empty(loc=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
    e = bpy.data.objects.new('e', None); bpy.context.scene.collection.objects.link(e); e.location = loc; e.rotation_euler = rot; e.scale = scale if isinstance(scale, tuple) else (scale,) * 3
    return e


def lamp(loc, size, power, col=(1, 1, 1), at=(0, 0, 0), shape=None, seen=False):
    l = bpy.data.lights.new('l', 'AREA'); l.energy = power; l.color = col; l.size = size
    if shape: l.shape = 'RECTANGLE'; l.size_y = shape
    o = bpy.data.objects.new('l', l); bpy.context.scene.collection.objects.link(o); o.location = loc; o.rotation_euler = (Vector(at) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); o.visible_camera = seen
    return o


def words(t, size, m, loc=(0, 0, 0), depth=.12, bevel=.03, font='ArchivoBlack-Regular.ttf', parent=None, rot=(0, 0, 0), space=1.0):
    c = bpy.data.curves.new('t', 'FONT'); c.body = t; c.font = bpy.data.fonts.load(FONTS + '/' + font, check_existing=True); c.size = size; c.align_x = 'CENTER'; c.align_y = 'CENTER'
    c.space_character = space; c.extrude = depth; c.bevel_depth = bevel; c.bevel_resolution = 5; o = bpy.data.objects.new('t', c); bpy.context.scene.collection.objects.link(o); o.location = loc; o.rotation_euler = rot; c.materials.append(m)
    if parent: o.parent = parent
    return o


# --- the pieces of the game -------------------------------------------------------------------------------------------
def sign(kind, parent, z, r=1.0):
    """A small raised sign, so that the kinds can be told apart without their colour: star, bolt, plus."""
    m = mat((1, 1, 1), .3, emit=(1, 1, 1), k=.75)
    def flat(p): add([(x * r, y * r, z) for x, y in p], [tuple(range(len(p)))], m, sm=False, parent=parent)
    if kind == 1: flat([((.19 if k % 2 == 0 else .085) * math.sin(k * math.pi / 5), (.19 if k % 2 == 0 else .085) * math.cos(k * math.pi / 5)) for k in range(10)][::-1])
    if kind == 2: flat([(.05, .19), (-.12, -.03), (-.01, -.03), (-.05, -.19), (.12, .04), (.01, .04)])
    if kind == 3: flat([(-.05, .16), (-.05, .05), (-.16, .05), (-.16, -.05), (-.05, -.05), (-.05, -.16), (.05, -.16), (.05, -.05), (.16, -.05), (.16, .05), (.05, .05), (.05, .16)])


def peg(kind, on, parent, r=.35):
    col = PEG[kind]; ball(r, lit(col, 2.1 if on else .62, 1.0 if on else .55, .5 if on else .10, r), (0, 0, 0), (1, 1, .62), parent, 64); sign(kind, parent, r * .66 + .02, r / .35)
    bpy.ops.mesh.primitive_torus_add(major_radius=r * .99, minor_radius=.028 * r / .35, major_segments=64); o = bpy.context.object; o.data.materials.append(mat((.75, .78, .85), .2, 1)); o.parent = parent; smooth(o)


def brick(kind, on, parent):
    col = PEG[kind]; slab(1.30, .55, .36, .25, lit(col, 2.0 if on else .60, 1.0 if on else .55, .5 if on else .12, .55), (0, 0, .18), .10, 6, parent=parent); sign(kind, parent, .20)
    slab(1.36, .61, .12, .28, mat((.75, .78, .85), .2, 1), (0, 0, .0), .03, parent=parent)


def chrome(): return mat((.93, .94, .97), .06, 1)
def crate(w, h, parent, col=(1, .36, .01)):
    """A milk crate seen from the front: a lattice, and the far side behind it."""
    m = mat(col, .32, coat=.7, emit=col, k=.10); far = mat(tuple(c * .30 for c in col), .5)
    for z, q, t in ((-.55, far, .05), (0, m, .06)):
        slab(w, h, .12, .07, q, (0, 0, z), .025, hole=(w - .2, h - .22, .04), parent=parent)
        n = round(w / .17)
        for k in range(1, n): slab(t, h - .1, .07, .012, q, (-w / 2 + w * k / n, 0, z - .02), .01, parent=parent)
        for k in (-1, 0, 1): slab(w - .1, t * .8, .07, .012, q, (0, k * h * .2, z - .03), .01, parent=parent)
    slab(w + .06, .13, .16, .06, m, (0, h / 2 - .06, .04), .03, parent=parent)
    slab(w - .12, h - .1, .04, .05, mat((.01, .006, .004), .9), (0, 0, -.7), .01, parent=parent)
