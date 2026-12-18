import unreal as u
path='/Game/Otto/Materials/M_OttoWallPlane'
m=u.load_asset(path)
if not m:
 source=u.load_asset('/Paper2D/TranslucentUnlitSpriteMaterial')
 while isinstance(source,u.MaterialInstanceConstant):
  source=source.get_editor_property('parent')
 assert isinstance(source,u.Material)
 m=u.AssetToolsHelpers.get_asset_tools().duplicate_asset('M_OttoWallPlane','/Game/Otto/Materials',source)
 assert m
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('disable_depth_test',False)
m.set_editor_property('two_sided',True)
u.MaterialEditingLibrary.recompile_material(m)
u.EditorAssetLibrary.save_loaded_asset(m)
m=u.load_asset('/Game/UI/Pilot/M_PilotMarker')
m.set_editor_property('disable_depth_test',True)
u.MaterialEditingLibrary.recompile_material(m)
u.EditorAssetLibrary.save_loaded_asset(m)
