import unreal as u
p='/Game/Interactables/Tube3/BP_Tube3';bp=u.load_asset(p)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadTube3)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_Tube3','/Game/Interactables/Tube3',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('TUBE3_READY '+bp.get_path_name())
