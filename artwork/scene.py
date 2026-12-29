"""Blue Swirl: the panel as one 3D scene, for Blender's Python module (pip install bpy). render.py makes the pictures.
Places are panel pixels (x right, y down, the pedal is 392 wide); 10 pixels = 1 unit. Height z in units."""

import bpy, math, sys, os

HERE = os.path.dirname(os.path.abspath(__file__))
out = sys.argv[1]
SC = float(sys.argv[2]) if len(sys.argv) > 2 else 2
SPP = int(sys.argv[3]) if len(sys.argv) > 3 else 48
TITLE = sys.argv[4] if len(sys.argv) > 4 else "passion-one-latin-700-normal.ttf"
TILT = math.radians(10)
W, H = 408, 512
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
col = sc.collection
X = lambda x: (x - 196) / 10
Y = lambda y: -y / 10


def mat(name, rgb, rough, coat=0, bump=0, scale=60, emit=0, metal=0, wear=0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t = m.node_tree
    b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Coat Weight"].default_value = coat
    b.inputs["Coat Roughness"].default_value = 0.12
    if emit:
        b.inputs["Emission Color"].default_value = (*rgb, 1)
        b.inputs["Emission Strength"].default_value = emit
    co = t.nodes.new("ShaderNodeTexCoord")
    if bump:
        n = t.nodes.new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = 3
        u = t.nodes.new("ShaderNodeBump")
        u.inputs["Strength"].default_value = bump
        u.inputs["Distance"].default_value = 0.02
        t.links.new(co.outputs["Object"], n.inputs["Vector"])
        t.links.new(n.outputs[0], u.inputs["Height"])
        t.links.new(u.outputs[0], b.inputs["Normal"])
    if wear:  # smudges: roughness drifts over the surface
        n = t.nodes.new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value = 0.35
        n.inputs["Detail"].default_value = 8
        r = t.nodes.new("ShaderNodeMapRange")
        r.inputs["From Min"].default_value = 0.35
        r.inputs["From Max"].default_value = 0.7
        r.inputs["To Min"].default_value = rough
        r.inputs["To Max"].default_value = rough + wear
        t.links.new(co.outputs["Object"], n.inputs["Vector"])
        t.links.new(n.outputs[0], r.inputs["Value"])
        t.links.new(r.outputs[0], b.inputs["Roughness"])
    return m


BLACK = mat("black", (0.010, 0.010, 0.012), 0.22, 0.4, 0.10, 9, wear=0.16)
RUB = mat("treadle", (0.011, 0.012, 0.015), 0.27, 0.3, 0.16, 7, wear=0.18)
PLATE = mat("plate", (0.060, 0.072, 0.092), 0.34, 0.2, 0.05, 30, wear=0.10)
BAR = mat("bar", (0.010, 0.011, 0.014), 0.35)
BLUE = mat("blue", (0.006, 0.115, 0.47), 0.20, 0.7, 0.05, 8, wear=0.12)
INK = mat("ink", (0.88, 0.88, 0.86), 0.5)
KNOB = mat("knob", (0.009, 0.009, 0.010), 0.30, 0.25, 0.06, 25)
ORANGE = mat("orange", (0.95, 0.10, 0.015), 0.35, emit=0.25)
RED = mat("red", (1, 0.03, 0.015), 0.12, 1, emit=2.2)
CHROME = mat("bezel", (0.05, 0.05, 0.055), 0.25, metal=0.6)
DARK = mat("dark", (0.002, 0.002, 0.002), 0.8)


def obj(name, me, m):
    o = bpy.data.objects.new(name, me)
    col.objects.link(o)
    o.data.materials.append(m)
    return o


def bevel(o, w, seg=4, ang=40):
    b = o.modifiers.new("b", "BEVEL")
    b.width = w
    b.segments = seg
    b.limit_method = "ANGLE"
    b.angle_limit = math.radians(ang)
    o.data.polygons.foreach_set("use_smooth", [True] * len(o.data.polygons))
    w_ = o.modifiers.new("n", "WEIGHTED_NORMAL")
    w_.keep_sharp = True
    return o


def box(x0, y0, x1, y1, z0, z1, m, b=0.1, seg=4):
    v = [(X(x), Y(y), z) for z in (z0, z1) for x, y in ((x0, y1), (x1, y1), (x1, y0), (x0, y0))]
    me = bpy.data.meshes.new("box")
    me.from_pydata(v, [], [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
    o = obj("box", me, m)
    return bevel(o, b, seg) if b else o


def prism(profile, x0, x1, m, b=0.12):  # profile: (y, z) going down the panel, closed at z=0
    p = [(profile[0][0], 0)] + list(profile) + [(profile[-1][0], 0)]
    n = len(p)
    v = [(X(x), Y(y), z) for x in (x0, x1) for y, z in p]
    f = [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [
        (i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)
    ]
    me = bpy.data.meshes.new("prism")
    me.from_pydata(v, [], f)
    me.validate()
    o = obj("prism", me, m)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    o.select_set(False)
    return bevel(o, b, 4, 35)


def cut(o, c):
    m = o.modifiers.new("c", "BOOLEAN")
    m.operation = "DIFFERENCE"
    m.object = c
    m.solver = "EXACT"
    c.hide_render = True
    c.hide_viewport = True
    return o


def text(
    s, x, y, z, size, m=INK, font="../../Resources/fonts/PanelSans-Bold.ttf", align="CENTER", ex=0.012, sx=1, bev=0
):
    c = bpy.data.curves.new("t", "FONT")
    c.body = s
    c.font = bpy.data.fonts.load(os.path.join(HERE, "f", font), check_existing=True)
    c.size = size / 10
    c.align_x = align
    c.align_y = "CENTER"
    c.extrude = ex
    c.bevel_depth = bev
    o = bpy.data.objects.new("t", c)
    col.objects.link(o)
    c.materials.append(m)
    o.location = (X(x), Y(y), z)
    o.scale = (sx, 1, 1)
    return o


def cyl(x, y, z0, z1, r0, r1, m, b=0.08, n=96):
    bpy.ops.mesh.primitive_cone_add(
        vertices=n, radius1=r0, radius2=r1, depth=z1 - z0, location=(X(x), Y(y), (z0 + z1) / 2)
    )
    o = bpy.context.object
    o.data.materials.append(m)
    return bevel(o, b, 3) if b else o


def tri(x, y, z, s=6):
    me = bpy.data.meshes.new("tri")
    me.from_pydata([(-s * 0.075, 0, 0), (s * 0.075, s / 10, 0), (s * 0.075, -s / 10, 0)], [], [(0, 1, 2)])
    o = obj("tri", me, INK)
    o.location = (X(x), Y(y), z)
    return o


arc = lambda y0, y1, z, rise, n=14: [
    (y0 + (y1 - y0) * i / n, z + rise * (1 - (2 * i / n - 1) ** 2)) for i in range(n + 1)
]

# ---------------------------------------------------------------- places, measured on a photo of the hardware
LAB = "../../Resources/fonts/PanelSans-Bold.ttf"


def poly(pts, z0, z1, m, b=0.06):  # outline in panel pixels, counter-clockwise on screen
    n = len(pts)
    v = [(X(x), Y(y), z) for z in (z0, z1) for x, y in pts]
    f = [tuple(range(n))[::-1], tuple(range(n, 2 * n))] + [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)]
    me = bpy.data.meshes.new("poly")
    me.from_pydata(v, [], f)
    o = obj("poly", me, m)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    o.select_set(False)
    return bevel(o, b, 3) if b else o


def shell(
    profile, x0, x1, r, m, corner=0, seg=10
):  # lofted: every row has ends that curve down; the first rows are drawn in for round corners
    v = []
    y0 = profile[0][0]
    for y, z in profile:
        i = 0 if y - y0 >= corner else corner - math.sqrt(max(0, corner**2 - (corner - (y - y0)) ** 2))
        a, b = X(x0 + i), X(x1 - i)
        q = [t * math.pi / 2 / seg for t in range(seg + 1)]
        v += (
            [(a, Y(y), 0)]
            + [(a + r - r * math.cos(t), Y(y), z - r + r * math.sin(t)) for t in q]
            + [(b - r + r * math.sin(t), Y(y), z - r + r * math.cos(t)) for t in q]
            + [(b, Y(y), 0)]
        )
    n = 2 * seg + 4
    k = len(profile)
    f = (
        [(j * n + i, (j + 1) * n + i, (j + 1) * n + i + 1, j * n + i + 1) for j in range(k - 1) for i in range(n - 1)]
        + [(j * n, j * n + n - 1, (j + 1) * n + n - 1, (j + 1) * n) for j in range(k - 1)]
        + [tuple(range(n)), tuple(range(k * n - 1, (k - 1) * n - 1, -1))]
    )
    me = bpy.data.meshes.new("shell")
    me.from_pydata(v, [], f)
    o = obj("shell", me, m)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    o.select_set(False)
    return o


def rrect(x0, y0, x1, y1, r, n=8):
    return [
        (cx + r * math.cos(math.radians(a + 90 * i / n)), cy + r * math.sin(math.radians(a + 90 * i / n)))
        for cx, cy, a in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270))
        for i in range(n + 1)
    ]


ZB, ZS = 3.0, 4.6
ZP = 2.84
S0, S1 = 279, 393
# one black shell: low deck, rounded step, high deck with the strip let into it
EDGE = [(6 - 6 * math.cos(t * math.pi / 16), ZB - 0.6 + 0.6 * math.sin(t * math.pi / 16)) for t in range(9)]
STEP = [(246 + 26 * t / 16, ZB + (ZS - ZB) * (0.5 - 0.5 * math.cos(math.pi * t / 16))) for t in range(17)]
b = shell(
    EDGE
    + STEP
    + [
        (277.6, ZS),
        (278, ZS - 0.05),
        (279, ZS - 0.05),
        (393, ZS - 0.05),
        (394, ZS - 0.05),
        (394.4, ZS),
        (401, ZS),
        (404, ZS - 0.3),
    ],
    1,
    391,
    0.85,
    BLACK,
    14,
)
c = poly(rrect(23.4, 15.4, 368.6, 240.6, 9.6), ZP - 0.5, 9, DARK, 0)
cut(b, c)
eb = b.modifiers.new("e", "BEVEL")
eb.width = 0.05
eb.segments = 2
eb.limit_method = "ANGLE"
eb.angle_limit = math.radians(70)
poly(rrect(25, 17, 367, 239, 8), 1.5, ZP, PLATE, 0.02)
ZP += 0.004
IZ = ZP + 0.006  # print on top of the bars
# ---------------------------------------------------------------- upper row
SY = 60
KXS = (80, 196, 310)
LX = (KXS[1] + KXS[2]) / 2
M0, M1 = 103, 117  # the red line stands at M0 for Direct and at M1 for Stereo
text("DIRECT", 36, 34, ZP, 18, font=LAB, align="LEFT")
text("STEREO", 139, 34, ZP, 18, font=LAB, align="LEFT")
text("BSW\u20131", 357, 34, ZP, 18, font=LAB, align="RIGHT")
for x0, x in ((93, M0), (133, M1)):  # one piece each, so the corner is closed
    d = 1 if x0 < x else -1
    poly(
        [(x0, 33), (x + 0.8 * d, 33), (x + 0.8 * d, 46), (x - 0.8 * d, 46), (x - 0.8 * d, 34.6), (x0, 34.6)],
        ZP,
        ZP + 0.012,
        INK,
        0,
    )
for x0, x1 in ((30, LX - 14), (LX + 13, 362)):
    box(x0, SY - 9.5, x1, SY + 9.5, ZP - 0.1, ZP + 0.005, BAR, 0)
text("OUT 2", 169, SY + 0.5, IZ, 19, font=LAB, align="LEFT")
text("CHECK", 273, SY + 0.5, IZ, 19, font=LAB, align="LEFT")
cyl(LX, SY, ZP - 0.1, ZP + 0.16, 0.98, 0.92, CHROME, 0.05)
bpy.ops.mesh.primitive_uv_sphere_add(radius=0.74, segments=48, ring_count=24, location=(X(LX), Y(SY), ZP + 0.12))
o = bpy.context.object
o.scale = (1, 1, 0.9)
o.data.materials.append(RED)
bpy.ops.object.shade_smooth()


# slide switch: two low ribbed wings and a raised grip with the red line
def slider(cx):
    e = bpy.data.objects.new("sl", None)
    col.objects.link(e)
    parts = []
    half, h0, rr = 41, 15, 13.5
    h = lambda d: h0 if abs(d) <= half - rr else h0 - rr + math.sqrt(max(0, rr**2 - (abs(d) - (half - rr)) ** 2))
    parts.append(poly(rrect(cx - half, SY - h0, cx + half, SY + h0, rr), ZP, ZP + 0.50, KNOB, 0.16))
    for s_ in (-1, 1):
        for i in range(5):
            d = s_ * (15 + i * 5.2)
            parts.append(
                poly(
                    rrect(cx + d - 1.7, SY - h(abs(d) + 1.7) + 1.2, cx + d + 1.7, SY + h(abs(d) + 1.7) - 1.2, 1.2, 3),
                    ZP + 0.2,
                    ZP + 0.66 - 0.02 * i,
                    KNOB,
                    0.09,
                )
            )
    parts.append(poly(rrect(cx - 10, SY - 15.6, cx + 10, SY + 15.6, 2.5, 4), ZP, ZP + 0.95, KNOB, 0.22))
    parts.append(poly(rrect(cx - 7, SY - 15.2, cx + 7, SY + 14.6, 2, 4), ZP + 0.6, ZP + 1.75, KNOB, 0.24))
    parts.append(box(cx - 1.3, SY - 15.3, cx + 1.3, SY + 14.8, ZP + 1.2, ZP + 1.775, ORANGE, 0.05))
    for p in parts:
        p.parent = e
    return e


SL = slider(M1)
# ---------------------------------------------------------------- knobs and scales
KY = 139
SWEEP = 150


def knob(x, y, deg):
    e = bpy.data.objects.new("k", None)
    col.objects.link(e)
    parts = [cyl(196, 0, ZP, ZP + 0.18, 3.72, 3.72, KNOB, 0.06)]
    k = cyl(196, 0, ZP + 0.1, ZP + 3.6, 3.62, 3.22, KNOB, 0, 128)
    parts.append(k)
    for sx in (-2.12, -0.78, 0.78, 2.12):
        s = box(196 + 10 * (sx - 0.25), -60, 196 + 10 * (sx + 0.25), 60, ZP + 1.9, ZP + 9, KNOB, 0)
        cut(k, s)
        parts.append(s)
    bevel(k, 0.07, 3)
    parts.append(box(196 - 1.8, -31.8, 196 + 1.8, -3, ZP + 3.3, ZP + 3.63, ORANGE, 0.03))
    parts.append(box(196 - 1.8, -33, 196 + 1.8, -31, ZP + 1.9, ZP + 3.60, ORANGE, 0.03))
    for p in parts:
        p.parent = e
    e.location = (X(x), Y(y), 0)
    e.rotation_euler = (0, 0, -math.radians(deg))
    return e


KN = [knob(x, KY, v) for x, v in zip(KXS, (-90, 30, 0))]


def ring(x, y, r0, r1):
    n = 90
    v = []
    for i in range(n + 1):
        a = math.radians(-SWEEP + 2 * SWEEP * i / n)
        v += [(r * math.sin(a) / 10, r * math.cos(a) / 10, 0) for r in (r0, r1)]
    me = bpy.data.meshes.new("ring")
    me.from_pydata(v, [], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(n)])
    o = obj("ring", me, INK)
    o.location = (X(x), Y(y), ZP + 0.012)


for x, (a, n, z) in zip(KXS, (("SLOW", "RATE", "FAST"), ("MIN", "DEPTH", "MAX"), ("LOW", "TONE", "HIGH"))):
    ring(x, KY, 45.6, 46.9)
    for t in range(11):
        q = box(196 - 0.65, -51.5, 196 + 0.65, -46, ZP, ZP + 0.012, INK, 0)
        q.location = (X(x), Y(KY), 0)
        q.rotation_euler = (0, 0, -math.radians(-SWEEP + 2 * SWEEP * t / 10))
    text(a, x - 35, KY + 57, ZP, 14.6, font=LAB)
    text(z, x + 35, KY + 57, ZP, 14.6, font=LAB)
box(30, KY + 67.5, 362, KY + 86.5, ZP - 0.1, ZP + 0.005, BAR, 0)
for x, n in zip(KXS, ("RATE", "DEPTH", "TONE")):
    text(n, x, KY + 77.5, IZ, 19, font=LAB)
# ---------------------------------------------------------------- blue strip: flat, flush, curved around both edges
shell([(S0, ZS), (S0 + 0.6, ZS + 0.03), (S1 - 0.6, ZS + 0.03), (S1, ZS)], 0.7, 391.3, 0.88, BLUE)
zs = ZS + 0.033


def fit(o, left, right):
    bpy.context.view_layer.update()
    o.scale[0] *= (right - left) / 10 / o.dimensions.x
    bpy.context.view_layer.update()
    return o


def xs(o):
    bpy.context.view_layer.update()
    bb = [o.matrix_world @ __import__("mathutils").Vector(c) for c in o.bound_box]
    return min(v.x for v in bb), max(v.x for v in bb)


t = text("BLUE SWIRL", 52, 339, zs, 60, font=TITLE, align="LEFT")
fit(t, 52, 340)
q = text("BLUE ", 52, 339, zs, 60, font=TITLE, align="LEFT")
q.scale = t.scale
r_ = text("SWIRL", 52, 339, zs, 60, font=TITLE, align="LEFT")
r_.scale = t.scale
bpy.context.view_layer.update()
sx = xs(t)[1] - (xs(r_)[1] - xs(r_)[0])  # left edge of the S
for o in (q, r_):
    bpy.data.objects.remove(o)
m = text("BSW\u20131", 196, 370, zs, 25, font=LAB, align="LEFT")
m.location.x += sx - xs(m)[0]
for x, y in ((35, 299), (35, 375), (364, 375)):
    tri(x, y, zs + 0.01)
text("OUT 2", 44, 299.5, zs, 23, font=LAB, align="LEFT")
text("OUT 1", 44, 375.5, zs, 23, font=LAB, align="LEFT")
text("IN", 355, 375.5, zs, 23, font=LAB, align="RIGHT")
# ---------------------------------------------------------------- treadle, cut off by the window
T0 = 409
pr = arc(T0, T0 + 88, 4.7, 0.12, 8)
y = T0 + 88
for i in range(4):
    pr += [(y + 1, 3.9), (y + 7, 3.9)] + arc(y + 8, y + 34, 4.6, 0.22, 6)
    y += 34
tr = prism(pr, 0, 392, RUB, 0.16)
BX0, BX1, BY0, BY1 = 92, 300, T0 + 15, T0 + 72
well = box(BX0 - 6, BY0 - 5, BX1 + 6, BY1 + 5, 4.1, 9, RUB, 0.0)
cut(tr, well)
tr.modifiers.move(len(tr.modifiers) - 1, 0)
for gx in (17, 313):
    for i in range(4):
        g = box(gx, T0 + 15 + i * 16, gx + 62, T0 + 24 + i * 16, 4.35, 9, RUB, 0.0)
        cut(tr, g)
        tr.modifiers.move(len(tr.modifiers) - 1, 0)
BTN = [box(BX0, BY0, BX1, BY1, 3.9, 5.25, BLACK, 0.4, 6)]
BTN += [text("BYPASS", 196, (BY0 + BY1) / 2 + 1, 5.252, 24, font=LAB)]


# ---------------------------------------------------------------- light, camera
def area(loc, size, power, rgb=(1, 1, 1), target=(0, -25, 2)):
    l = bpy.data.lights.new("a", "AREA")
    l.shape = "RECTANGLE"
    l.size, l.size_y = size
    l.energy = power
    l.color = rgb
    o = bpy.data.objects.new("a", l)
    col.objects.link(o)
    o.location = loc
    from mathutils import Vector

    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


LIGHTS = {
    "key": ((-15, 6, 46), (26, 14), 4200, (1, 0.97, 0.93), (-6, -14, 2)),
    "top": ((3, -14, 46), (60, 5), 2000, (1, 0.98, 0.96), (3, -32, 4)),
    "right": ((46, -22, 30), (8, 60), 4200, (0.86, 0.92, 1), (0, -25, 2)),
    "left": ((-46, -34, 26), (8, 50), 3200, (1, 1, 1), (0, -25, 2)),
    "front": ((0, -100, 46), (60, 18), 7000, (1, 1, 1), (0, -35, 3)),
}
lamps = {k: area(*v) for k, v in LIGHTS.items()}
w = bpy.data.worlds.new("w")
sc.world = w
w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.055, 0.06, 1)
w.node_tree.nodes["Background"].inputs[1].default_value = 1
cam = bpy.data.cameras.new("c")
cam.type = "ORTHO"
cam.ortho_scale = max(W, H) / 10
co = bpy.data.objects.new("c", cam)
col.objects.link(co)
sc.camera = co
# screen: right = x, up = y cos + z sin. Top of the picture 12 px above the body
topv = (Y(0)) * math.cos(TILT) + ZB * math.sin(TILT) + 0.55
midv = topv - H / 20
d = 200
co.rotation_euler = (TILT, 0, 0)
co.location = (0, midv * math.cos(TILT) - d * math.sin(TILT), midv * math.sin(TILT) + d * math.cos(TILT))
cam.clip_end = 500
r = sc.render
r.engine = "CYCLES"
sc.cycles.samples = SPP
sc.cycles.use_denoising = True
sc.cycles.max_bounces = 6
r.resolution_x = int(W * SC)
r.resolution_y = int(H * SC)
r.film_transparent = True
r.filepath = os.path.abspath(out)
r.image_settings.file_format = "PNG"
sc.view_settings.view_transform = (
    "AgX"
    if "AgX" in [i.identifier for i in sc.view_settings.bl_rna.properties["view_transform"].enum_items]
    else "Standard"
)
sc.view_settings.view_transform = "Standard"
sc.view_settings.exposure = 0
if __name__ == "__main__":
    bpy.ops.render.render(write_still=True)
