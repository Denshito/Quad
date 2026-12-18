import unreal as u
root=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
for source,name in [('MechDirection.png','T_MechDirection'),('ControlDirectionHUD.png','T_ControlDirectionHUD')]:
 t=u.AssetImportTask();t.filename=root+'SourceAssets/UI/'+source;t.destination_path='/Game/UI/MechDirection';t.destination_name=name;t.automated=True;t.save=True;t.replace_existing=True
 u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
 a=u.load_asset('/Game/UI/MechDirection/'+name)
 a.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON);a.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI);a.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
 u.EditorAssetLibrary.save_loaded_asset(a)
p='/Game/Interactables/Bridge/M_BridgeButton'
m=u.load_asset(p)
if not m:
 m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_BridgeButton','/Game/Interactables/Bridge',u.Material,u.MaterialFactoryNew())
 ml=u.MaterialEditingLibrary;c=ml.create_material_expression(m,u.MaterialExpressionConstant3Vector,-200,0);c.set_editor_property('constant',u.LinearColor(0.8,0.015,0.01,1));ml.connect_material_property(c,'',u.MaterialProperty.MP_BASE_COLOR);ml.recompile_material(m)
u.EditorAssetLibrary.save_loaded_asset(m)
