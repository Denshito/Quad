import unreal as u
bp=u.load_asset('/Game/Interactables/Camera/BP_camera');cdo=u.get_default_object(bp.generated_class())
for key in ['blend_seconds','exit_blend_seconds','hold_seconds']:cdo.set_editor_property(key,3.)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('CAMERA_ONESHOT enter=3 hold=3 return=3')
