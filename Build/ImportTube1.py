import unreal as u, math, os
root=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
os.makedirs(root+'SourceAssets/Interactables',exist_ok=True)
p=root+'SourceAssets/Interactables/Tube1.obj'
# Rectangular hollow section: thin in wall depth (X), long along Y.
n=4; verts=[]
for y,dx,dz in [(-325,50,130),(325,50,130),(-325,36,110),(325,36,110)]:
 for x,z in [(dx,-dz),(dx,dz),(-dx,dz),(-dx,-dz)]:
  verts.append((x,y,z))
faces=[]
for i in range(n):
 j=(i+1)%n
 faces += [(i,j,n+j,n+i),(2*n+i,3*n+i,3*n+j,2*n+j),(i,2*n+i,2*n+j,j),(n+i,n+j,3*n+j,3*n+i)]
with open(p,'w') as f:
 f.write('o Tube1\n')
 for v in verts:f.write('v %f %f %f\n'%v)
 for q in faces:f.write('f '+' '.join(str(i+1) for i in reversed(q))+'\n')
t=u.AssetImportTask();t.filename=p;t.destination_path='/Game/Interactables/Tube1';t.destination_name='SM_Tube1';t.automated=True;t.save=True;t.replace_existing=True
opt=u.FbxImportUI();opt.import_mesh=True;opt.import_materials=False;opt.import_textures=False;opt.static_mesh_import_data.combine_meshes=True;t.options=opt
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
m=u.load_asset('/Game/Interactables/Tube1/SM_Tube1');assert m
# Collision editing requires the full editor, not the Python commandlet.
# After commandlet import, run Build/FixTube1Collision.py using ExecCmds=py.
if hasattr(u,'StaticMeshEditorSubsystem'):
 e=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
 e.remove_collisions(m)
 assert e.add_simple_collisions(m,u.ScriptCollisionShapeType.BOX)>=0
 assert e.get_simple_collision_count(m)==1
else:
 u.log_warning('Tube mesh imported; run FixTube1Collision.py in the full editor before use.')
m.set_material(0,u.load_asset('/Engine/BasicShapes/BasicShapeMaterial'))
u.EditorAssetLibrary.save_loaded_asset(m)
u.log_warning('TUBE1_MESH_READY bounds='+str(m.get_bounds()))
