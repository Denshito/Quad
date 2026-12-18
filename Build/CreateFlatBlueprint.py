import unreal as u
p='/Game/Interactables/Flat/BP_Flat';bp=u.load_asset(p)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadFlat)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_Flat','/Game/Interactables/Flat',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('FLAT_READY '+bp.get_path_name())
