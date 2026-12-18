import unreal as u
for name,down in [('BP_upbuttonBP',False),('_downbutton',True)]:
 path='/Game/Interactables/ButtonPrompts/'+name;bp=u.load_asset(path)
 if not bp:
  f=u.BlueprintFactory();f.set_editor_property('parent_class',u.QuadButtonPromptZone)
  bp=u.AssetToolsHelpers.get_asset_tools().create_asset(name,'/Game/Interactables/ButtonPrompts',u.Blueprint,f)
 cdo=u.get_default_object(bp.generated_class());cdo.set_editor_property('down_button',down)
 u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
 u.log_warning('PROMPT_BP_READY '+bp.get_path_name())
