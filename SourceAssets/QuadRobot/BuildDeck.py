"""Run Blender --background --factory-startup Quad_named.blend --python-expr ... or -P BuildDeck.py."""
import bpy, bmesh
from mathutils import Matrix, Vector
from pathlib import Path

root = Path(bpy.data.filepath).parent / 'Deck'
root.mkdir(exist_ok=True)
rig = bpy.data.objects['SK_Quad_Rig']
mesh = bpy.data.objects['SKM_Quad']
if bpy.context.mode != 'OBJECT':
    bpy.ops.object.mode_set(mode='OBJECT')
for p in rig.pose.bones:
    p.matrix_basis = Matrix.Identity(4)
bpy.context.view_layer.update()
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
mesh.select_set(True)
bpy.context.view_layer.objects.active = rig
world = mesh.matrix_world.copy()
rig.matrix_world = Matrix.Scale(100,4) @ rig.matrix_world
mesh.matrix_world = Matrix.Scale(100,4) @ world
bpy.context.view_layer.update()
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
rig.name = 'Armature'
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = .01

def export(name, objects):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(root/(name+'.fbx')),use_selection=True,
        object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,
        axis_forward='-Y',axis_up='Z',primary_bone_axis='X',secondary_bone_axis='Y',
        use_armature_deform_only=False,mesh_smooth_type='FACE')

# Flood the original folded cover from the largest outward face, retaining the rolled edge.
bm = bmesh.new()
bm.from_mesh(mesh.data)
seed = max((f for f in bm.faces if f.calc_center_median().z>264),key=lambda f:f.calc_area())
island = [seed.verts[0]]
island[0].tag = True
for v in island:
    for e in v.link_edges:
        w = e.other_vert(v)
        if not w.tag:
            island.append(w)
            w.tag = True
assert len(island)==32 and abs(seed.calc_area()-137.5*187.5)<1
center = Vector((56.25,0,255.86415))
data = bpy.data.meshes.new('SM_DeckPlate')
data.from_pydata([v.co-center for v in island],[],[[island.index(v) for v in f.verts] for f in bm.faces if all(v.tag for v in f.verts)])
plate = bpy.data.objects.new(data.name,data)
bpy.context.collection.objects.link(plate)
bmesh.ops.delete(bm,geom=island,context='VERTS')
bm.to_mesh(mesh.data)
bm.free()
export('SKM_QuadDeck',[rig,mesh])
export('SM_DeckPlate',[plate])
plate.location = center
# Sleeve and telescoping piston, along X. Pin axis passes through the sliding end.
for name, parts in [('SM_DeckSleeve',[(0,1,8),(.04,.08,10),(.88,.1,10)]),
                    ('SM_DeckPiston',[(0,1,5),(.92,.08,7)]),
                    ('SM_DeckPin',[(0,1,9),(0,.12,11),(.88,.12,11)])]:
    bm = bmesh.new()
    for start,length,r in parts:
        mat = Matrix.Translation((100*(start+length/2),0,0)) @ Matrix.Rotation(1.570796327,4,'Y')
        bmesh.ops.create_cone(bm,cap_ends=True,segments=16,radius1=r,radius2=r,depth=100*length,matrix=mat)
    data = bpy.data.meshes.new(name)
    bm.to_mesh(data)
    bm.free()
    obj = bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    export(name,[obj])
    obj.hide_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Quad_Deck.blend'),compress=True)
