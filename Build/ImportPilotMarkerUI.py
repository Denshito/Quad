import unreal as u
root=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
for source,name in [('PilotMarker.png','T_PilotMarker'),('PilotRecallMarker.png','T_PilotRecallMarker')]:
 t=u.AssetImportTask();t.filename=root+'SourceAssets/UI/'+source;t.destination_path='/Game/UI/Pilot';t.destination_name=name;t.automated=True;t.save=True;t.replace_existing=True
 u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
 tex=u.load_asset('/Game/UI/Pilot/'+name)
 tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON);tex.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI);tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
 u.EditorAssetLibrary.save_loaded_asset(tex)
p='/Game/UI/Pilot/M_PilotMarker';m=u.load_asset(p)
if not m:m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_PilotMarker','/Game/UI/Pilot',u.Material,u.MaterialFactoryNew())
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT);m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT);m.set_editor_property('two_sided',True);m.set_editor_property('disable_depth_test',True)
ml=u.MaterialEditingLibrary;ml.delete_all_material_expressions(m)
a=ml.create_material_expression(m,u.MaterialExpressionTextureSampleParameter2D,-600,0);a.set_editor_property('parameter_name','MarkerTexture');a.texture=u.load_asset('/Game/UI/Pilot/T_PilotMarker')
inv=ml.create_material_expression(m,u.MaterialExpressionEyeAdaptationInverse,-200,0);names=ml.get_material_expression_input_names(inv)
ml.connect_material_expressions(a,'RGB',inv,str(names[0]));one=ml.create_material_expression(m,u.MaterialExpressionConstant,-600,150);one.set_editor_property('r',1.);ml.connect_material_expressions(one,'',inv,str(names[1]));ml.connect_material_property(inv,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
op=ml.create_material_expression(m,u.MaterialExpressionScalarParameter,-600,300);op.set_editor_property('parameter_name','MarkerOpacity');op.set_editor_property('default_value',1.)
mul=ml.create_material_expression(m,u.MaterialExpressionMultiply,-200,300);ml.connect_material_expressions(a,'A',mul,'A');ml.connect_material_expressions(op,'',mul,'B');ml.connect_material_property(mul,'',u.MaterialProperty.MP_OPACITY)
ml.recompile_material(m);u.EditorAssetLibrary.save_loaded_asset(m)
