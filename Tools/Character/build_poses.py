"""Arcane Realms: still poses for the look-development scene, on the mannequin skeleton.

    blender -b SourceAssets/Character/human_build.blend -P Tools/Character/build_poses.py -- --out SourceAssets/Character/Poses [--preview <dir>]

A_WW_SheetPose: a model-sheet stance like the wizard reference sheets: standing straight, arms hanging relaxed about
15 degrees out from the body, elbows a little bent, palms turned in towards the thighs, fingers loosely curled. The
idle clip leans the head forward and holds the hands in front, which made the turnarounds hard to compare with a
sheet; the turnaround stills use this pose, the clips keep the game's own idle and walk.

Written as a two-frame animation (FBX in centimetres, Tools/Character/fbx_cm.py) and imported by
Content/Python/ww_wizards.py onto SK_Mannequin.
"""
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fbx_cm  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


OUT = arg("--out", os.path.join(os.path.dirname(os.path.dirname(HERE)), "SourceAssets", "Character", "Poses"))
PREVIEW = arg("--preview")
ARM = bpy.data.objects["root"]
B = ARM.data.bones
P = ARM.pose.bones


def head(name):
    return B[name].head_local.copy()


def turn(name, q, pivot=None):
    """Rotates a pose bone (and so its children) by the armature-space rotation q about its own head."""
    bpy.context.view_layer.update()
    pb = P[name]
    c = pb.matrix.to_translation() if pivot is None else pivot
    pb.matrix = Matrix.Translation(c) @ q.to_matrix().to_4x4() @ Matrix.Translation(-c) @ pb.matrix
    bpy.context.view_layer.update()


def posed_head(name):
    bpy.context.view_layer.update()
    return P[name].matrix.to_translation()


def aim(name, child, want):
    """Turns bone `name` so the line from its head to `child`'s head points along `want` (shortest arc)."""
    cur = (posed_head(child) - posed_head(name)).normalized()
    turn(name, cur.rotation_difference(want.normalized()))


def unit_dir(out_deg, fwd_deg, sx):
    """A direction hanging down, out_deg away from the body sideways and fwd_deg forward (the body faces -y)."""
    o, f = math.radians(out_deg), math.radians(fwd_deg)
    return Vector((sx * math.sin(o) * math.cos(f), -math.sin(f), -math.cos(o) * math.cos(f))).normalized()


def palm_normal(sd):
    """The direction the palm faces (out of the palm), from the knuckle line and the hand's length."""
    hand = posed_head("hand_" + sd)
    mid = posed_head("middle_01_" + sd)
    across = posed_head("index_01_" + sd) - posed_head("pinky_01_" + sd)
    n = (mid - hand).cross(across).normalized()
    return n if sd == "l" else -n


CURL_SCALE = 1.0     # all finger curls times this (the wizards' fitting tool sets its own)


def curl(sd, finger, angles):
    """Curls a finger: each joint turns about the axis across the knuckles, towards the palm."""
    across = (posed_head("index_01_" + sd) - posed_head("pinky_01_" + sd)).normalized()
    if sd == "r":
        across = -across
    for j, a in zip(("01", "02", "03"), angles):
        nm = "%s_%s_%s" % (finger, j, sd)
        if nm in P:
            from mathutils import Quaternion
            # minus: about the knuckle line (index side first) a positive turn bends the finger towards the back of
            # the hand (checked against the thumb: for the left hand the palm faces finger x thumb side)
            turn(nm, Quaternion(across, -math.radians(a * CURL_SCALE)))


def sheet_pose(up=(13.0, 3.0), lo=(9.0, 11.0)):
    for pb in P:
        pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    for sd, sx in (("l", 1.0), ("r", -1.0)):
        aim("upperarm_" + sd, "lowerarm_" + sd, unit_dir(up[0], up[1], sx))
        aim("lowerarm_" + sd, "hand_" + sd, unit_dir(lo[0], lo[1], sx))
        # palm towards the thigh: turn the forearm about its own line, the twist bones take back part of the turn
        axis = (posed_head("hand_" + sd) - posed_head("lowerarm_" + sd)).normalized()
        want = Vector((-sx, 0.0, 0.0))
        n = palm_normal(sd)
        n_p = (n - axis * n.dot(axis)).normalized()
        w_p = (want - axis * want.dot(axis)).normalized()
        ang = math.atan2(axis.dot(n_p.cross(w_p)), n_p.dot(w_p))
        from mathutils import Quaternion
        turn("lowerarm_" + sd, Quaternion(axis, ang))
        for tw, share in (("lowerarm_twist_02_" + sd, -0.6), ("lowerarm_twist_01_" + sd, -0.3)):
            if tw in P:
                turn(tw, Quaternion(axis, ang * share))
        # hand in line with the forearm, bent a touch back at the wrist
        aim("hand_" + sd, "middle_01_" + sd, unit_dir(6.0, 6.0, sx))
        for f, ang3 in (("index", (14, 22, 14)), ("middle", (18, 26, 16)), ("ring", (22, 28, 16)), ("pinky", (26, 30, 16))):
            curl(sd, f, ang3)
        curl(sd, "thumb", (4, 10, 8))
        print("POSE", sd, "elbow", tuple(round(c, 3) for c in posed_head("lowerarm_" + sd)),
              "wrist", tuple(round(c, 3) for c in posed_head("hand_" + sd)), "palm", tuple(round(c, 2) for c in palm_normal(sd)))


def key_all(frame):
    for pb in P:
        pb.rotation_mode = "QUATERNION"
        pb.keyframe_insert("location", frame=frame)
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        pb.keyframe_insert("scale", frame=frame)


def main():
    sheet_pose()
    ARM.animation_data_create()
    act = bpy.data.actions.new("A_WW_SheetPose")
    ARM.animation_data.action = act
    key_all(1)
    key_all(2)
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = 1, 2
    if PREVIEW:
        preview(PREVIEW)
    os.makedirs(OUT, exist_ok=True)
    meshes = [o for o in bpy.data.objects if o.type == "MESH" and o.find_armature() == ARM]
    fbx_cm.to_centimetres(ARM, meshes)
    bpy.ops.object.select_all(action="DESELECT")
    ARM.select_set(True)
    for m in meshes:
        if m.name == "SKM_Human_Body":
            m.select_set(True)                # a skinned mesh gives the file a true bind pose (without one Unreal reads the pose as the rest)
    bpy.context.view_layer.objects.active = ARM
    path = os.path.join(OUT, "A_WW_SheetPose.fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0,
                             apply_unit_scale=True, global_scale=1.0, armature_nodetype="NULL")
    print("POSE written", path)


def preview(d):
    os.makedirs(d, exist_ok=True)
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "SINGLE"
    sc.render.resolution_x, sc.render.resolution_y = 600, 900
    cam = bpy.data.objects.new("pvcam", bpy.data.cameras.new("pvcam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 2.0
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.hide_render = o.name != "SKM_Human_Body"
    for nm, yaw in (("front", 0), ("side", 90), ("back", 180)):
        a = math.radians(yaw)
        cam.location = Vector((math.sin(a) * 6, -math.cos(a) * 6, 0.95))
        cam.rotation_euler = (math.radians(90), 0, a)
        sc.render.filepath = os.path.join(d, "pose_%s.png" % nm)
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__" and not globals().get("NO_POSE_MAIN"):
    main()
