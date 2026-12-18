import unreal as u
name='BP_L3R3';p='/Game/Interactables/ButtonPrompts/'+name;bp=u.load_asset(p)
if not bp:
 f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadButtonPromptZone)
 bp=u.AssetToolsHelpers.get_asset_tools().create_asset(name,'/Game/Interactables/ButtonPrompts',u.Blueprint,f)
cdo=u.get_default_object(bp.generated_class());cdo.set_editor_property('l3r3',True);cdo.set_editor_property('down_button',False)
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
u.log_warning('L3R3_READY '+bp.get_path_name())
m=u.load_asset('/Game/UI/Pilot/M_PilotMarker');assert not m.get_editor_property('disable_depth_test')
