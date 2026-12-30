"""Build the two lightweight world-space shot materials."""
import unreal


FOLDER = "/Game/Breach/Effects"
EDIT = unreal.MaterialEditingLibrary


def make_sprite(name, blend, tint, code):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.EditorAssetLibrary.load_asset(path)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew()
        )
    material.set_editor_property("blend_mode", blend)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    EDIT.delete_all_material_expressions(material)

    coordinates = EDIT.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -800, 0)
    spread = EDIT.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -800, 140)
    spread.set_editor_property("parameter_name", "Spread")
    spread.set_editor_property("default_value", 1.0)
    shape = EDIT.create_material_expression(material, unreal.MaterialExpressionCustom, -560, 0)
    inputs = []
    for label in ("UV", "Spread"):
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", label)
        inputs.append(entry)
    shape.set_editor_property("inputs", inputs)
    shape.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    shape.set_editor_property("code", code)
    assert EDIT.connect_material_expressions(coordinates, "", shape, "UV")
    assert EDIT.connect_material_expressions(spread, "", shape, "Spread")

    strength = EDIT.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -560, 180)
    strength.set_editor_property("parameter_name", "Strength")
    strength.set_editor_property("default_value", 1.0)
    opacity = EDIT.create_material_expression(material, unreal.MaterialExpressionMultiply, -260, 100)
    assert EDIT.connect_material_expressions(shape, "", opacity, "A")
    assert EDIT.connect_material_expressions(strength, "", opacity, "B")
    assert EDIT.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    color = EDIT.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -260, -120)
    color.set_editor_property("parameter_name", "Tint")
    color.set_editor_property("default_value", unreal.LinearColor(*tint, 1))
    assert EDIT.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material, False)


make_sprite("M_MuzzleFlash", unreal.BlendMode.BLEND_ADDITIVE, (3.2, 1.6, .46), """
float2 p = (UV * 2 - 1) / max(Spread, 0.1);
float r = length(p);
float a = atan2(p.y, p.x + 0.00001);
float tip = pow(saturate(0.5 + 0.5 * cos(5 * a + 0.4)), 3.0);
float rays = saturate(1 - r / (0.28 + tip * 0.68));
return saturate(rays * rays * 1.1 + saturate(1 - r * 4) * .7);
""")

make_sprite("M_MuzzleSmoke", unreal.BlendMode.BLEND_TRANSLUCENT, (.26, .28, .30), """
float2 p = (UV * 2 - 1) / max(Spread, 0.1);
float n = sin(p.x * 12 + p.y * 8) * sin(p.y * 10 - p.x * 5);
float edge = saturate((1 - length(p) + n * 0.09) * 1.12);
return edge * edge * (0.72 + 0.28 * n);
""")
