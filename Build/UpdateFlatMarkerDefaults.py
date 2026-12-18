import unreal as u
bp=u.load_asset('/Game/Interactables/Flat/BP_Flat')
cdo=u.get_default_object(bp.generated_class())
v=cdo.get_editor_property('region_extent')
if v==u.Vector(200,350,250):cdo.set_editor_property('region_extent',u.Vector(140,260,180))
u.BlueprintEditorLibrary.compile_blueprint(bp);u.EditorAssetLibrary.save_loaded_asset(bp)
cdo=u.get_default_object(bp.generated_class());u.log_warning('FLAT_REGION '+str(cdo.get_editor_property('region_extent')))
for n in ['T_PilotMarker','T_PilotRecallMarker']:
 t=u.load_asset('/Game/UI/Pilot/'+n);assert t
 u.log_warning(n+' '+str(t.blueprint_get_size_x())+'x'+str(t.blueprint_get_size_y()))
