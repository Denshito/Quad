import unreal as u
bp=u.load_asset('/Game/Interactables/Tube2/BP_Tube2')
u.get_default_object(bp.generated_class()).set_editor_property('show_entry_prompt',True)
u.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
u.log_warning('TUBE2_PROMPT_ENABLED')
