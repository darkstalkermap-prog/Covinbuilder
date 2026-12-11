"""Arcane Realms: export rigged parts to FBX in centimetres.

Blender works in metres. Exported as-is, the armature reaches Unreal with a scale of 100 on its
root bone; any animation then sets that bone's scale back to 1 and the whole body shrinks to a
point at the feet. So the scene is switched to centimetres first (unit scale 0.01, armature and
parts scaled by 100 and the scale applied, shape keys included): bones, vertices and morph
targets then arrive in Unreal's own units with no scale anywhere in the skeleton.
"""
import os

import bpy


def to_centimetres(arm, parts):
    scene = bpy.context.scene
    if abs(scene.unit_settings.scale_length - 0.01) < 1e-9:
        return
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    bpy.ops.object.mode_set(mode="OBJECT") if bpy.context.object and bpy.context.object.mode != "OBJECT" else None
    arm.location = arm.location * 100.0
    arm.scale = arm.scale * 100.0
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    for ob in [arm] + list(parts):
        ob.hide_set(False)
        ob.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True, properties=False)


def export(arm, ob, out_dir, **extra):
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=os.path.join(out_dir, ob.name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                             add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE", use_mesh_modifiers=False,
                             apply_unit_scale=True, global_scale=1.0, use_tspace=False, armature_nodetype="NULL", **extra)
