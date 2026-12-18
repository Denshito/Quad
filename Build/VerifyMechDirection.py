import unreal as u
mat=u.load_asset('/Game/UI/MechDirection/M_MechDirection')
assert mat and u.load_asset('/Game/UI/MechDirection/T_MechDirection')
print('MATERIAL_INPUT',u.MaterialEditingLibrary.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR))
plane=u.load_asset('/Engine/BasicShapes/Plane')
plane.set_editor_property('allow_cpu_access', True)
verts, tris, normals, uvs, tangents=u.ProceduralMeshLibrary.get_section_from_static_mesh(plane,0,0)
for v,uv in zip(verts,uvs): print('PLANE_VERTEX',v,uv)