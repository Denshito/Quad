import unreal as u
path='/Game/Interactables/Tube1/BP_Tube1'
bp=u.load_asset(path)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadTube1)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset('BP_Tube1','/Game/Interactables/Tube1',u.Blueprint,f)
u.BlueprintEditorLibrary.compile_blueprint(bp)
u.EditorAssetLibrary.save_loaded_asset(bp)
assert bp
u.log_warning('TUBE1_BLUEPRINT_READY '+bp.get_path_name())
