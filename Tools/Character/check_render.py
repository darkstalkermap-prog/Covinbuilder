"""Check pictures of a built character .blend: next to the Unreal mannequin, and in test poses.

    blender -b <human_build.blend> -P Tools/Character/check_render.py -- --manny <SKM_Manny.fbx> --out <dir> [--parts Body,Hair_Long]
"""
import bpy, math, os, sys
from mathutils import Vector, Euler
argv = sys.argv[sys.argv.index("--") + 1:]
arg = lambda k, d=None: argv[argv.index(k) + 1] if k in argv else d
OUT = arg("--out"); os.makedirs(OUT, exist_ok=True)
show = set((arg("--parts", "Body")).split(","))
for o in bpy.data.objects:
    if o.type == "MESH":
        o.hide_render = not any(o.name == "SKM_Human_" + p or o.name == "SKM_" + p for p in show)
for o in bpy.data.objects:
    if o.type == "MESH" and o.data.shape_keys:
        for k in o.data.shape_keys.key_blocks[1:]:
            k.value = float(dict(x.split("=") for x in arg("--morphs", "").split(",") if x).get(k.name, 0))
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=arg("--manny"))
for o in set(bpy.data.objects) - before:
    if o.type == "MESH":
        o.location.x += 0.9
        o.parent = None
        o.matrix_world.translation.x = 0.9
    elif o.type != "MESH":
        o.hide_render = True
sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sh = sc.display.shading
sh.light = "STUDIO"; sh.color_type = "SINGLE"; sh.single_color = (0.7, 0.62, 0.56)
sh.show_cavity = True; sh.cavity_type = "BOTH"
sc.display.render_aa = "8"
sc.world = bpy.data.worlds.new("w"); sc.world.color = (0.16, 0.17, 0.19)
cd = bpy.data.cameras.new("c"); cd.type = "ORTHO"; cam = bpy.data.objects.new("c", cd); sc.collection.objects.link(cam); sc.camera = cam


def shoot(name, d, c, ortho, res=(1000, 1000)):
    cd.ortho_scale = ortho
    cam.location = Vector(c) + Vector(d).normalized() * 10
    cam.rotation_euler = (Vector(c) - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)


shoot("compare_front", (0, -1, 0), (0.45, 0, 1.0), 2.3, (1100, 1000))
shoot("compare_side", (1, 0, 0), (0.0, 0, 1.0), 2.3, (1100, 1000))
shoot("face", (0.25, -1, 0.05), (0.0, -0.02, 1.70), 0.4, (800, 800))
for o in set(bpy.data.objects) - before:
    o.hide_render = True
# test pose: arms down and forward, one knee bent, head turned
pb = arm.pose.bones
def rot(b, x=0, y=0, z=0):
    if b in pb:
        pb[b].rotation_mode = "XYZ"; pb[b].rotation_euler = Euler((math.radians(x), math.radians(y), math.radians(z)))
rot("upperarm_l", 0, 0, -45); rot("upperarm_r", 0, 0, -45); rot("lowerarm_l", 0, 0, -60); rot("lowerarm_r", 0, 0, -30)
rot("thigh_l", 0, 0, 40); rot("calf_l", 0, 0, -70); rot("head", 0, 0, 25); rot("spine_03", 0, 0, 10)
for f in ("index", "middle", "ring", "pinky"):
    for k in (1, 2, 3):
        rot(f"{f}_0{k}_r", 0, 0, -50)
bpy.context.view_layer.update()
shoot("pose_front", (0, -1, 0), (0.0, 0, 1.0), 2.2)
shoot("pose_side", (1, -0.4, 0.1), (0.0, 0, 1.0), 2.2)
shoot("pose_hand", (-0.3, -1, 0.2), (-0.45, -0.25, 0.95), 0.45, (800, 800))
