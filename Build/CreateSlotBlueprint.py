import unreal as u
p='/Game/Interactables/Slot/BP_Slot'
bp=u.load_asset(p)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadSlot)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_Slot','/Game/Interactables/Slot',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp)
u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('SLOT_ASSET_READY '+bp.get_path_name())
