import unreal as u
frames=0
def tick(dt):
 global frames
 frames+=1
 w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world()
 if w and frames>90:
  discs=[c for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor) for c in a.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='MechDirectionDisc']
  if discs:
   d=discs[0]
   assert d.get_material(0) is not None and d.is_visible()
   print('DIRECTION_DISC_RUNTIME_OK',d.get_world_location(),d.get_world_rotation())
   u.unregister_slate_post_tick_callback(handle); u.SystemLibrary.quit_editor()
 if frames>1500:
  u.log_error('DIRECTION_DISC_RUNTIME_TIMEOUT');u.unregister_slate_post_tick_callback(handle);u.SystemLibrary.quit_editor()
handle=u.register_slate_post_tick_callback(tick)
u.get_editor_subsystem(u.LevelEditorSubsystem).editor_play_simulate()