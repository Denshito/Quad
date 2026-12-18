import unreal as u
frames=0
finished=False
def tick(dt):
 global frames,finished
 frames+=1
 w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world()
 if w and frames>90 and not finished:
  pc=u.GameplayStatics.get_player_controller(w,0)
  if pc and not pc.get_controlled_pawn():
   pawns=u.GameplayStatics.get_all_actors_of_class(w,u.Pawn)
   for pawn in pawns:
    if pawn.get_component_by_class(u.QuadFootStepComponent): pc.possess(pawn);break
  widgets=[o for o in u.ObjectIterator(u.QuadDirectionWidget) if o.get_world()==w]
  if widgets:
   widget=widgets[0]
   assert widget.is_in_viewport()
   assert widget.get_name()
   print('CONTROL_DIRECTION_HUD_RUNTIME_OK')
   finished=True
   u.unregister_slate_post_tick_callback(handle)
   u.SystemLibrary.quit_editor()
 if frames>1800 and not finished:
  u.log_error('CONTROL_DIRECTION_HUD_TIMEOUT')
  u.unregister_slate_post_tick_callback(handle);u.SystemLibrary.quit_editor()
handle=u.register_slate_post_tick_callback(tick)
u.get_editor_subsystem(u.LevelEditorSubsystem).editor_play_simulate()
