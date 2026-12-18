import unreal as u
parent=u.load_asset('/Game/Interactables/Tube1/BP_Tube1')
mesh=u.load_asset('/Game/Interactables/tube2')
assert parent and isinstance(mesh,u.StaticMesh)
path='/Game/Interactables/Tube2/BP_Tube2'
bp=u.load_asset(path)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',parent.generated_class())
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_Tube2','/Game/Interactables/Tube2',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp)
cdo=u.get_default_object(bp.generated_class())
parts=cdo.get_components_by_class(u.StaticMeshComponent)
assert parts
for part in parts:
 u.log_warning('TUBE2_TEMPLATE '+part.get_name()+' outer='+part.get_outer().get_path_name())
 if part.get_name()=='Body':
  part.set_editor_property('static_mesh',mesh)
  part.set_editor_property('relative_scale3d',u.Vector(1,1,1))
 elif part.get_name()=='PilotSurface':
  part.set_editor_property('static_mesh',mesh)
e=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
count=e.get_simple_collision_count(mesh)
if count==0:
 assert e.add_simple_collisions(mesh,u.ScriptCollisionShapeType.BOX)>=0
 u.EditorAssetLibrary.save_loaded_asset(mesh,only_if_is_dirty=False)
u.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
u.log_warning('TUBE2_ASSET_SAVED parent='+parent.generated_class().get_path_name())
u.SystemLibrary.quit_editor()
