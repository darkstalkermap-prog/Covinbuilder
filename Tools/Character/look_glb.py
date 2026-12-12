"""Arcane Realms: textured orthographic views of a .glb (a generated figure, a fitted piece) with a height ruler.

    blender -b -P Tools/Character/look_glb.py -- <file.glb> <out_dir> [--albedo <png>] [--views front,left,back,right]
        [--box x0,x1,z0,z1] [--px 900] [--flat]

Writes <out_dir>/<view>.png. --box crops the views to a region (metres, after the figure is stood on z=0).
--albedo swaps the picture the mesh shows (e.g. the reference projection). --flat: grey, no picture.
"""
import math
import os
import sys

import bpy
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = argv[0], argv[1]


def arg(n, d=None):
    return argv[argv.index(n) + 1] if n in argv else d


os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.abspath(SRC))
obs = [o for o in bpy.data.objects if o.type == "MESH"]
alb = arg("--albedo")
if alb:
    img = bpy.data.images.load(os.path.abspath(alb))
    for o in obs:
        for m in o.data.materials:
            if m and m.use_nodes:
                for nd in m.node_tree.nodes:
                    if nd.type == "TEX_IMAGE":
                        nd.image = img
zs = [(o.matrix_world @ v.co).z for o in obs for v in o.data.vertices]
xs = [(o.matrix_world @ v.co).x for o in obs for v in o.data.vertices]
ys = [(o.matrix_world @ v.co).y for o in obs for v in o.data.vertices]
z0, z1 = min(zs), max(zs)
print("LOOK bbox x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f" % (min(xs), max(xs), min(ys), max(ys), z0, z1))
sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "FLAT" if not "--flat" in argv else "STUDIO"
sc.display.shading.color_type = "TEXTURE" if not "--flat" in argv else "SINGLE"
px = int(arg("--px", "900"))
box = arg("--box")
cx = 0.5 * (min(xs) + max(xs))
cy = 0.5 * (min(ys) + max(ys))
if box:
    bx0, bx1, bz0, bz1 = [float(v) for v in box.split(",")]
    w, h = bx1 - bx0, bz1 - bz0
    mz = z0 + 0.5 * (bz0 + bz1)
else:
    w, h = max(max(xs) - min(xs), max(ys) - min(ys)) * 1.1, (z1 - z0) * 1.04
    bx0 = -w / 2
    mz = 0.5 * (z0 + z1)
sc.render.resolution_x = max(64, int(px * w / h))
sc.render.resolution_y = px
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = "ORTHO"
cam.data.ortho_scale = max(w, h)
views = arg("--views", "front,left,back,right").split(",")
yaw = {"front": 0.0, "left": 90.0, "back": 180.0, "right": 270.0}
for v in views:
    a = math.radians(yaw[v])
    # front looks along +y at a figure facing -y; left = his left side (camera on +x)
    ox = (bx0 + w / 2) if box else 0.0
    off = Vector((math.cos(a) * ox, math.sin(a) * ox, 0.0)) if box else Vector((0, 0, 0))
    cam.location = Vector((cx + math.sin(a) * 10, cy - math.cos(a) * 10, mz)) + off
    cam.rotation_euler = (math.radians(90), 0, a)
    sc.render.filepath = os.path.join(OUT, v + ".png")
    bpy.ops.render.render(write_still=True)
print("LOOK done", OUT)
