"""Build a shared, UV-driven grime material for instanced floor patches."""
import unreal


folder = "/Game/Breach/Environment/Materials/Master"
name = "M_IndustrialFloorWear"
path = f"{folder}/{name}"
library = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
material = library.load_asset(path) if library.does_asset_exist(path) else (
    unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
)
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided", True)
material.set_editor_property("used_with_instanced_static_meshes", True)
edit.delete_all_material_expressions(material)
uv = edit.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -680, 0)
mask = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -400, 0)
param = unreal.CustomInput()
param.set_editor_property("input_name", "UV")
mask.set_editor_property("inputs", [param])
mask.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
mask.set_editor_property("code", """
float2 p = UV * 2 - 1;
float ripple = sin(p.x * 9 + p.y * 4) * sin(p.y * 8 - p.x * 3);
float flecks = sin(p.x * 17 + p.y * 21) * sin(p.y * 23);
float mask = saturate((.76 - length(p) + ripple * .14 + flecks * .055) * 2.0);
return mask * (.32 + ripple * .09);
""")
color = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, -165)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(.021, .017, .012, 1))
assert edit.connect_material_expressions(uv, "", mask, "UV")
assert edit.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY)
assert edit.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert library.save_loaded_asset(material, False)
