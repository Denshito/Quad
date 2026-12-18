import unreal as u
path='/Game/Interactables/Slot/M_Slot'
m=u.load_asset(path)
if not m:
 m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_Slot','/Game/Interactables/Slot',u.Material,u.MaterialFactoryNew())
 ml=u.MaterialEditingLibrary
 color=ml.create_material_expression(m,u.MaterialExpressionConstant3Vector,-200,0)
 color.set_editor_property('constant',u.LinearColor(1.0,0.18,0.015,1.0))
 ml.connect_material_property(color,'',u.MaterialProperty.MP_BASE_COLOR)
 rough=ml.create_material_expression(m,u.MaterialExpressionConstant,-200,150);rough.set_editor_property('r',0.8)
 ml.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
 ml.recompile_material(m)
u.EditorAssetLibrary.save_loaded_asset(m)
