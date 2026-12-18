import unreal as u
for p in ['/Game/Interactables/Tube1/BP_Tube1','/Game/Interactables/Tube2/BP_Tube2']:
 bp=u.load_asset(p);assert bp
 u.get_default_object(bp.generated_class()).set_editor_property('show_entry_prompt',True)
 u.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
 u.log_warning('TUBE_PROMPT_ENABLED '+p)
