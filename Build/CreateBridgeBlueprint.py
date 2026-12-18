import unreal as u
p='/Game/Interactables/Bridge/BP_BridgeGroup';bp=u.load_asset(p)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadBridgeGroup)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_BridgeGroup','/Game/Interactables/Bridge',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('BRIDGE_BP_READY '+bp.get_path_name())
