"""Renders the plugin's pictures:   python3 render.py final    (about half an hour; `check` makes one quick picture)
panel.jpg: Stereo, lamp on. other.jpg: Direct, lamp off, button pressed. knobs.jpg: 61 positions of the three knobs.
LINE holds the choices for light, material and wear."""

import sys, os, runpy, time, math, random, json
import numpy as np
from PIL import Image, ImageDraw

LINE = "key=0.08 top=0 right=2 left=2 front=1.29 ambient=2.5 exposure=1 contrast=1.27 shine=0.01 hue=-1 sat=1.16 blue=0.76 black=0.47 plate=1.02 ink=1.24 lamp=0.03 edges=0.35 scratch=0.1"
V = {k: float(v) for k, v in (p.split("=") for p in LINE.split())}
MODE = sys.argv[1]
SC = 2.0
SPP = 48 if MODE == "check" else 96
sys.argv = ["scene.py", "x.png", str(SC), str(SPP)]
g = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "scene.py"), run_name="scene")
import bpy

sc = bpy.context.scene
r = sc.render
r.image_settings.file_format = "OPEN_EXR"
r.image_settings.color_depth = "32"
r.use_persistent_data = True
W, H = r.resolution_x, r.resolution_y
mats = {k: g[k] for k in "BLACK RUB PLATE BAR BLUE INK KNOB ORANGE RED CHROME DARK".split()}
bs = {k: next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED") for k, m in mats.items()}
for k in ("BLACK", "RUB", "PLATE", "BLUE", "KNOB"):
    b = bs[k]
    d = 0.27 * (1 - V["shine"])
    for n in mats[k].node_tree.nodes:
        if n.type == "MAP_RANGE":
            n.inputs["To Min"].default_value += d
            n.inputs["To Max"].default_value += d
    b.inputs["Roughness"].default_value += d
    b.inputs["Coat Weight"].default_value *= V["shine"]
for k, o in g["lamps"].items():
    o.data.energy *= V[k]
    o.hide_render = V[k] == 0
bg = g["w"].node_tree.nodes["Background"]
bg.inputs[1].default_value = V["ambient"]
lampE = bs["RED"].inputs["Emission Strength"].default_value
for k in ("RED", "ORANGE"):
    bs[k].inputs["Emission Strength"].default_value *= V["lamp"]
out = {k: next(n for n in m.node_tree.nodes if n.type == "OUTPUT_MATERIAL") for k, m in mats.items()}
lit = {k: o.inputs["Surface"].links[0].from_socket for k, o in out.items()}
em = {}
MASK = {"BLUE": (1, 0, 0), "INK": (0, 1, 0), "BLACK": (0, 0, 1), "RUB": (0, 0, 1), "KNOB": (0, 0, 1)}


def emis(k, tag):
    t = mats[k].node_tree
    if (k, tag) not in em:
        e = t.nodes.new("ShaderNodeEmission")
        em[k, tag] = e.outputs[0]
        if tag == "m":
            e.inputs[0].default_value = (*MASK.get(k, (0, 0, 0)), 1)
        else:
            c = t.nodes.new("ShaderNodeCombineColor")
            c.inputs[1].default_value = float(k == "PLATE")
            c.inputs[2].default_value = float(k == "KNOB")
            t.links.new(c.outputs[0], e.inputs[0])
            if k not in ("INK", "RED", "DARK", "ORANGE"):
                bv = t.nodes.new("ShaderNodeBevel")
                bv.samples = 8
                bv.inputs[0].default_value = 0.14
                ge = t.nodes.new("ShaderNodeNewGeometry")
                d = t.nodes.new("ShaderNodeVectorMath")
                d.operation = "DOT_PRODUCT"
                t.links.new(bv.outputs[0], d.inputs[0])
                t.links.new(ge.outputs["Normal"], d.inputs[1])
                mr = t.nodes.new("ShaderNodeMapRange")
                mr.inputs["From Min"].default_value = 0.995
                mr.inputs["From Max"].default_value = 0.88
                t.links.new(d.outputs["Value"], mr.inputs["Value"])
                t.links.new(mr.outputs[0], c.inputs[0])
    return em[k, tag]


def shoot(kind):
    for k, o in out.items():
        mats[k].node_tree.links.new(lit[k] if kind == "lit" else emis(k, kind), o.inputs["Surface"])
    for o in g["lamps"].values():
        o.hide_render = kind != "lit" or o.data.energy == 0
    bg.inputs[1].default_value = V["ambient"] if kind == "lit" else 0
    sc.cycles.use_denoising = kind == "lit"
    sc.cycles.samples = SPP if kind == "lit" else (10 if kind == "m" else 16)
    r.filepath = "/tmp/f.exr"
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load("/tmp/f.exr")
    a = np.array(im.pixels[:], dtype=np.float32).reshape(im.size[1], im.size[0], 4)[::-1].copy()
    bpy.data.images.remove(im)
    return a


random.seed(5)
S = 3
im = Image.new("L", (W * S, H * S))
d = ImageDraw.Draw(im)
f = SC * S
for _ in range(200):
    x, y = random.random() * 408, random.random() * 512
    a = random.gauss(0.3, 0.7)
    L = random.expovariate(1 / 19) + 3
    d.line(
        [
            (f * (x + L * t * math.cos(a + 0.15 * t)), f * (y + L * t * math.sin(a + 0.15 * t)))
            for t in (0, 0.33, 0.66, 1)
        ],
        fill=random.randint(50, 200),
        width=random.choice((1, 1, 2, 3)),
    )
SCR = np.array(im.resize((W, H), Image.LANCZOS)) / 255.0
rng = np.random.default_rng(3)
NO = np.zeros((H, W))
for k in (12, 29, 67):
    NO += np.array(Image.fromarray(rng.random((H // k + 2, W // k + 2)).astype("f")).resize((W, H), Image.BICUBIC)) / 3
NO = np.clip((NO - 0.42) * 5, 0, 1)


def grade(c4, m, e, box=(0, 0, W, H)):  # colour, wear and contrast
    x0, y0, x1, y1 = box
    no, scr = NO[y0:y1, x0:x1], SCR[y0:y1, x0:x1]
    c = c4[..., :3]
    al = np.clip(c4[..., 3:], 0, 1)
    a = np.clip(m[..., :3], 0, 1)
    b = np.clip(e[..., :3], 0, 1)
    kn = b[..., 2]
    flat = c.copy()
    y = (c @ np.array([0.2126, 0.7152, 0.0722]))[..., None]
    h = math.radians(V["hue"])
    k = 0.57735
    cr = np.stack([k * (c[..., 2] - c[..., 1]), k * (c[..., 0] - c[..., 2]), k * (c[..., 1] - c[..., 0])], -1)
    hs = c * math.cos(h) + cr * math.sin(h) + k * k * c.sum(-1, keepdims=True) * (1 - math.cos(h))
    bl = np.maximum(y + (hs - y) * V["sat"], 0) * V["blue"]
    c = c + (bl - c) * a[..., :1]
    c = (
        c
        * (1 + (V["ink"] - 1) * a[..., 1:2])
        * (1 + (V["black"] - 1) * a[..., 2:3])
        * (1 + (V["plate"] - 1) * b[..., 1:2])
    )
    lt = flat.mean(-1, keepdims=True) * 1.5 + 0.05
    w = (V["edges"] * b[..., 0] * (no * (1 - kn) + 0.45 * kn) * 0.8 * (1 - a[..., 1]))[..., None]
    c = c + (np.array([0.75, 0.76, 0.78]) * lt - c) * np.clip(w, 0, 1)
    c = (
        c
        + np.array([0.8, 0.82, 0.86])
        * lt
        * V["scratch"]
        * (scr * (1 - kn) * al[..., 0] * 0.9 * (1 - 0.7 * a[..., 1]))[..., None]
    )
    c = c * 2 ** V["exposure"]
    c = (np.maximum(c, 0) / 0.18) ** V["contrast"] * 0.18
    c = np.where(c < 0.0031308, 12.92 * c, 1.055 * np.maximum(c, 1e-5) ** (1 / 2.4) - 0.055)
    return np.array([0.106, 0.11, 0.118]) * (1 - al) + np.clip(c, 0, 1) * al


png = lambda a: Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype("uint8"))


def full():
    return grade(shoot("lit"), shoot("m"), shoot("e"))


t0 = time.time()
A = full()
print("panel", round(time.time() - t0), flush=True)
if MODE == "check":
    png(A).save("check.png")
    sys.exit()
# where things are on the picture, in window pixels
from bpy_extras.object_utils import world_to_camera_view as wc
from mathutils import Vector


def at(x, y, z):
    v = wc(sc, g["co"], Vector((g["X"](x), g["Y"](y), z)))
    return [round(v.x * 408, 2), round((1 - v.y) * 512, 2)]


ZP = g["ZP"]
K = [at(x, g["KY"], ZP + 1.6) for x in g["KXS"]]
info = {
    "knobs": K,
    "slide": at(110, g["SY"], ZP + 0.8),
    "lamp": at(g["LX"], g["SY"], ZP + 0.4),
    "button": at(196, (g["BY0"] + g["BY1"]) / 2, 5),
    "foot": at(0, g["T0"], 4.7),
}
print(json.dumps(info), flush=True)
json.dump(info, open("places.json", "w"))
# knob positions
SPP = 40
CELL = 92
half = int(CELL * SC / 2)
boxes = [(int(round(x * SC)) - half, int(round(y * SC)) - half) for x, y in K]
y0, y1 = boxes[0][1], boxes[0][1] + 2 * half
N = 61
COL = 21
r.use_border = True
r.use_crop_to_border = True
r.border_min_x = 0
r.border_max_x = 1
r.border_min_y = 1 - y1 / H
r.border_max_y = 1 - y0 / H
yy, xx = np.mgrid[: 2 * half, : 2 * half]
feather = np.clip(np.minimum.reduce([xx, yy, 2 * half - 1 - xx, 2 * half - 1 - yy]) / 8, 0, 1)[..., None]
sheet = np.zeros((9 * 2 * half, COL * 2 * half, 3))
keep = [e.rotation_euler.copy() for e in g["KN"]]
for i in range(N if MODE == "final" else 0):
    for e in g["KN"]:
        e.rotation_euler = (0, 0, -math.radians(-150 + 300 * i / (N - 1)))
    F = grade(shoot("lit"), shoot("m"), shoot("e"), (0, y0, W, y1))
    for k, (x, _) in enumerate(boxes):
        q = i + k * N
        R, C = divmod(q, COL)
        sheet[R * 2 * half : (R + 1) * 2 * half, C * 2 * half : (C + 1) * 2 * half] = F[
            :, x : x + 2 * half
        ] * feather + A[y0:y1, x : x + 2 * half] * (1 - feather)
    if i % 10 == 0:
        print("knob", i, round(time.time() - t0), flush=True)
if MODE == "final":
    png(sheet).save("knobs.jpg", quality=88, subsampling=0, optimize=True)
r.use_border = False
r.use_crop_to_border = False
for e, q in zip(g["KN"], keep):
    e.rotation_euler = q
g["SL"].location.x -= (g["M1"] - g["M0"]) / 10
for o in g["BTN"]:
    o.location.z -= 0.38
bs["RED"].inputs["Emission Strength"].default_value = 0
bs["RED"].inputs["Base Color"].default_value = (0.10, 0.006, 0.005, 1)
SPP = 96
B = full()
png(A).save("panel.jpg", quality=92, subsampling=0, optimize=True)
png(B).save("other.jpg", quality=92, subsampling=0, optimize=True)
print("done", round(time.time() - t0), boxes, flush=True)
