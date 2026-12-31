"""Author the local steam and emergency containment shaders."""
import unreal


ROOT = "/Game/Breach/Environment/Architecture/Modular"
EDIT = unreal.MaterialEditingLibrary
LIBRARY = unreal.EditorAssetLibrary


def make(name, tint, alpha_code, density):
    path = f"{ROOT}/{name}"
    asset = LIBRARY.load_asset(path) if LIBRARY.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew()))
    for key, value in {
        "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT,
        "shading_model": unreal.MaterialShadingModel.MSM_UNLIT,
        "two_sided": True,
        "used_with_instanced_static_meshes": True,
    }.items():
        asset.set_editor_property(key, value)
    EDIT.delete_all_material_expressions(asset)
    sources = {}
    for label, expression_type in (
        ("UV", unreal.MaterialExpressionTextureCoordinate),
        ("Elapsed", unreal.MaterialExpressionTime),
        ("Density", unreal.MaterialExpressionScalarParameter),
    ):
        sources[label] = EDIT.create_material_expression(asset, expression_type, -620, len(sources) * 125)
    sources["Density"].set_editor_property("parameter_name", "Density")
    sources["Density"].set_editor_property("default_value", density)
    custom = EDIT.create_material_expression(asset, unreal.MaterialExpressionCustom, -375, 125)
    connections = []
    for label in sources:
        field = unreal.CustomInput()
        field.set_editor_property("input_name", label)
        connections.append(field)
    custom.set_editor_property("inputs", connections)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property("code", alpha_code)
    for label, source in sources.items():
        assert EDIT.connect_material_expressions(source, "", custom, label)
    color = EDIT.create_material_expression(asset, unreal.MaterialExpressionConstant3Vector, -320, -120)
    color.set_editor_property("constant", unreal.LinearColor(*tint, 1))
    assert EDIT.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert EDIT.connect_material_property(custom, "", unreal.MaterialProperty.MP_OPACITY)
    assert LIBRARY.save_loaded_asset(asset, False)


make("M_IncidentVapor", (.26, .29, .31), """
float bands = sin(UV.x*24 + UV.y*14 - Elapsed*1.7)*sin(UV.y*17 + UV.x*5);
float wisps = sin(UV.x*49 - UV.y*41 + Elapsed*1.3);
return Density * (.10 + .32*smoothstep(.12,.87,bands*.66+wisps*.21)) * sin(saturate(UV.y)*3.14159);
""", .19)

make("M_EmergencyField", (.16, .40, .61), """
float2 edge = min(UV,1-UV);
float rim = 1-smoothstep(0,.058,min(edge.x,edge.y));
float interference = smoothstep(.91,.997,sin(UV.y*79-Elapsed*1.8 + sin(UV.x*16)*.47));
return Density*(.14 + rim*.75 + interference*.10);
""", .31)
