import unreal as u
src=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())+'SourceAssets/UI/ControlDirectionHUD.png'
t=u.AssetImportTask();t.filename=src;t.destination_path='/Game/UI/MechDirection';t.destination_name='T_ControlDirectionHUD';t.automated=True;t.save=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
a=u.load_asset('/Game/UI/MechDirection/T_ControlDirectionHUD')
a.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
a.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
a.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
u.EditorAssetLibrary.save_loaded_asset(a)
