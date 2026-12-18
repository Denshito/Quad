import unreal as u
src = u.Paths.convert_relative_path_to_full(u.Paths.project_dir()) + 'SourceAssets/UI/MechDirection.png'
task=u.AssetImportTask(); task.filename=src; task.destination_path='/Game/UI/MechDirection'; task.destination_name='T_MechDirection'; task.automated=True; task.save=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
tex=u.load_asset('/Game/UI/MechDirection/T_MechDirection')
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
tex.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_MechDirection','/Game/UI/MechDirection',u.Material,u.MaterialFactoryNew())
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided',True)
ml=u.MaterialEditingLibrary
sample=ml.create_material_expression(mat,u.MaterialExpressionTextureSample, -500,0); sample.texture=tex
inverse=ml.create_material_expression(mat,u.MaterialExpressionEyeAdaptationInverse,-200,0)
one=ml.create_material_expression(mat,u.MaterialExpressionConstant,-400,200); one.set_editor_property('r',1.0)
ml.connect_material_expressions(sample,'RGB',inverse,'Light Value')
ml.connect_material_expressions(one,'',inverse,'Alpha')
ml.connect_material_property(inverse,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
ml.connect_material_property(sample,'A',u.MaterialProperty.MP_OPACITY)
ml.recompile_material(mat)
u.EditorAssetLibrary.save_asset('/Game/UI/MechDirection/T_MechDirection')
u.EditorAssetLibrary.save_asset('/Game/UI/MechDirection/M_MechDirection')
u.log('MECH_DIRECTION_IMPORT_OK')