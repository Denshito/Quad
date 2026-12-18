import unreal as u
p='/Game/Interactables/Flat/M_FlatYellow'
m=u.load_asset(p)
if not m:
 m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_FlatYellow','/Game/Interactables/Flat',u.Material,u.MaterialFactoryNew())
 c=u.MaterialEditingLibrary.create_material_expression(m,u.MaterialExpressionConstant3Vector,-200,0)
 c.set_editor_property('constant',u.LinearColor(1.,.7,.015,1.))
 u.MaterialEditingLibrary.connect_material_property(c,'',u.MaterialProperty.MP_BASE_COLOR)
 u.MaterialEditingLibrary.recompile_material(m)
u.EditorAssetLibrary.save_loaded_asset(m)
