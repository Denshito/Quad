import unreal as u
root=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
for n in ['eee','fff']:
 t=u.AssetImportTask();t.filename=root+'SourceAssets/UI/ui'+n+'.png';t.destination_path='/Game/UI/ButtonPrompts';t.destination_name='T_ui'+n;t.automated=True;t.save=True;t.replace_existing=True
 u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
 tex=u.load_asset('/Game/UI/ButtonPrompts/T_ui'+n)
 tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON);tex.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI);tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
 u.EditorAssetLibrary.save_loaded_asset(tex)
m=u.load_asset('/Game/UI/Pilot/M_PilotMarker');m.set_editor_property('disable_depth_test',False);u.MaterialEditingLibrary.recompile_material(m);u.EditorAssetLibrary.save_loaded_asset(m)
