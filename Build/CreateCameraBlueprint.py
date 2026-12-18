import unreal as u
p='/Game/Interactables/Camera/BP_camera';bp=u.load_asset(p)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadCameraZone)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_camera','/Game/Interactables/Camera',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('CAMERA_BP_READY '+bp.get_path_name())
