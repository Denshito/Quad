import unreal as u
bp=u.load_asset('/Game/Interactables/Tube2/BP_Tube2');mesh=u.load_asset('/Game/Interactables/tube2')
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
a=u.EditorLevelLibrary.spawn_actor_from_class(bp.generated_class(),u.Vector(0,0,5000),u.Rotator())
body=[c for c in a.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='Body'][0]
assert body.get_editor_property('static_mesh')==mesh,body.get_editor_property('static_mesh').get_path_name()
u.log_warning('TUBE2_RELOADED mesh='+body.get_editor_property('static_mesh').get_path_name()+' scale='+str(body.get_editor_property('relative_scale3d'))+' parent='+str(u.EditorAssetLibrary.find_asset_data('/Game/Interactables/Tube2/BP_Tube2').get_tag_value('ParentClass')))
u.EditorLevelLibrary.destroy_actor(a)
