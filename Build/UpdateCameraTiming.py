import unreal as u
bp=u.load_asset('/Game/Interactables/Camera/BP_camera');cdo=u.get_default_object(bp.generated_class())
cdo.set_editor_property('pull_back_distance',1000.);cdo.set_editor_property('blend_seconds',2.);cdo.set_editor_property('exit_blend_seconds',1.)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('CAMERA_DEFAULTS_UPDATED 1000cm enter=2 exit=1')
