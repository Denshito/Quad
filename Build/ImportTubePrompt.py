import unreal as u
s=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())+'SourceAssets/UI/Bui.png'
t=u.AssetImportTask();t.filename=s;t.destination_path='/Game/UI/Tube';t.destination_name='T_Bui';t.automated=True;t.save=True;t.replace_existing=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
a=u.load_asset('/Game/UI/Tube/T_Bui');assert a
a.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
a.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
a.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
u.EditorAssetLibrary.save_loaded_asset(a)
