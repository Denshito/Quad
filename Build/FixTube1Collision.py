import unreal as u
m=u.load_asset('/Game/Interactables/Tube1/SM_Tube1')
e=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
u.log_warning('TUBE_COLLISION_BEFORE '+str(e.get_simple_collision_count(m)))
e.remove_collisions(m)
i=e.add_simple_collisions(m,u.ScriptCollisionShapeType.BOX)
assert i>=0
assert e.get_simple_collision_count(m)==1
u.EditorAssetLibrary.save_loaded_asset(m,only_if_is_dirty=False)
u.log_warning('TUBE_COLLISION_SAVED count='+str(e.get_simple_collision_count(m)))
u.SystemLibrary.quit_editor()
