import unreal as u
src=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())+'SourceAssets/Audio/TubeTransit.wav'
t=u.AssetImportTask();t.filename=src;t.destination_path='/Game/Audio/Tube';t.destination_name='S_TubeTransit';t.automated=True;t.save=True;t.replace_existing=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
a=u.load_asset('/Game/Audio/Tube/S_TubeTransit');assert isinstance(a,u.SoundWave)
a.set_editor_property('looping',False)
u.EditorAssetLibrary.save_loaded_asset(a)
u.log_warning('TUBE_AUDIO_READY '+a.get_path_name()+' duration='+str(a.get_editor_property('duration')))
