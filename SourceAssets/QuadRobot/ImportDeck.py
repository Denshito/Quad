import unreal as u
from pathlib import Path
base = '/Game/ArtRes/Meshes/QuadRobot'
original = u.load_asset(base+'/SKM_QuadRobot')
for path in sorted((Path(u.Paths.project_dir()).resolve()/'SourceAssets/QuadRobot/Deck').glob('*.fbx')):
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = base+'/Deck'
    task.destination_name = path.stem
    task.automated = True
    task.save = True
    task.replace_existing = True
    ui = u.FbxImportUI()
    skeletal = path.stem.startswith('SKM')
    ui.import_mesh = True
    ui.automated_import_should_detect_type = False
    ui.import_as_skeletal = skeletal
    ui.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH if skeletal else u.FBXImportType.FBXIT_STATIC_MESH
    ui.import_materials = ui.import_textures = ui.import_animations = ui.create_physics_asset = False
    if skeletal:
        ui.skeleton = original.skeleton
    else:
        ui.static_mesh_import_data.set_editor_property('auto_generate_collision',False)
    task.options = ui
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = u.load_asset(base+'/Deck/'+path.stem)
    assert asset
    if skeletal:
        assert asset.skeleton == original.skeleton
        # Runtime installation copies mesh-only sockets from the live source mesh.
        asset.set_editor_property('physics_asset',original.physics_asset)
        asset.set_editor_property('materials',original.materials)
        u.EditorAssetLibrary.save_loaded_asset(asset,False)
    else:
        u.log('DECK bounds '+str(asset.get_bounding_box()))
    u.log('DECK imported '+path.stem)
