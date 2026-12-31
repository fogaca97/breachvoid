"""Build a seeded star field and shared materials for orbital scenery."""
import unreal


ROOT = "/Game/Breach/Environment/Architecture/Modular"
EDIT = unreal.MaterialEditingLibrary
LIBRARY = unreal.EditorAssetLibrary


def material(name, shader, inputs, sky=False, two_sided=False):
    path = f"{ROOT}/{name}"
    asset = LIBRARY.load_asset(path) if LIBRARY.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew()))
    asset.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    asset.set_editor_property("used_with_instanced_static_meshes", True)
    asset.set_editor_property("is_sky", sky)
    asset.set_editor_property("two_sided", two_sided)
    EDIT.delete_all_material_expressions(asset)

    sources = {}
    for index, (name, kind, properties) in enumerate(inputs):
        expression = EDIT.create_material_expression(asset, kind, -700, index * 130)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        sources[name] = expression

    expression = EDIT.create_material_expression(asset, unreal.MaterialExpressionCustom, -350, 100)
    bindings = []
    for name in sources:
        binding = unreal.CustomInput()
        binding.set_editor_property("input_name", name)
        bindings.append(binding)
    expression.set_editor_property("inputs", bindings)
    expression.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    expression.set_editor_property("code", shader)
    for name, source in sources.items():
        assert EDIT.connect_material_expressions(source, "", expression, name)
    assert EDIT.connect_material_property(expression, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert LIBRARY.save_loaded_asset(asset, False)


def scalar(name, value):
    return name, unreal.MaterialExpressionScalarParameter, {"parameter_name": name, "default_value": value}


def color(name, value):
    return name, unreal.MaterialExpressionVectorParameter, {
        "parameter_name": name, "default_value": unreal.LinearColor(*value, 1)}


uv = ("UV", unreal.MaterialExpressionTextureCoordinate, {})
normal = ("Normal", unreal.MaterialExpressionPixelNormalWS, {})
view = ("View", unreal.MaterialExpressionCameraVectorWS, {})

material("M_OrbitalSky", """
float2 grid = UV * float2(670, 342);
float2 cell = floor(grid);
float seed = frac(sin(dot(cell, float2(127.1,311.7)) + Variation*9.57)*43758.55);
float2 offset = 0.24 + 0.52*frac(sin(float2(seed*215.7, seed*94.3))*3524.7);
float r = length(frac(grid)-offset);
float radius = lerp(.042,.16,pow(seed,6));
float edge = max(length(fwidth(grid))*.37,.038);
float star = (1-smoothstep(radius,radius+edge,r))*step(.86,seed)*lerp(.17,1.36,pow(seed,5));
float3 starColor = lerp(float3(.61,.76,1),float3(1,.76,.56),frac(seed*141.));
float band = UV.y-.49+sin(UV.x*18 + Variation)*.17;
float cloud = pow(saturate(1-abs(band)*3),4);
float variation = .56+.24*sin(UV.x*51+UV.y*19+Variation)*sin(UV.y*64);
return star*starColor + float3(.001,.0012,.0019)*cloud*variation*Nebula;
""", [uv,scalar("Variation",1),scalar("Nebula",.3)], sky=True,two_sided=True)

material("M_OrbitalPlanet", """
float3 n = normalize(Normal);
float3 light = normalize(SunDirection);
float l = dot(n, light);
float rim = pow(1-saturate(dot(n,normalize(View))),4);
float horizon = smoothstep(-.09,.27,l);
float a = sin(UV.y*43+sin(UV.x*25+Variation)*1.8);
float b = sin(UV.x*38+UV.y*17+Variation)*sin(UV.y*53-UV.x*21);
float detail = .12*sin(UV.x*99+UV.y*69+Variation)*sin(UV.y*143-UV.x*92);
float clouds = smoothstep(.38,.88,a*.43+b*.57+detail);
float3 surface = Color*(.60+.35*b+.22*a+detail) + clouds*float3(.23,.235,.25);
return surface*(.022+.94*pow(saturate(l),.63))*horizon +
       float3(.28,.49,.68)*rim*horizon*.68 + Color*.014;
""", [uv,normal,view,color("Color",(.21,.32,.41)),color("SunDirection",(-.8,.4,.4)),scalar("Variation",1)],sky=True)

material("M_OrbitalStructure", """
float facing = saturate(dot(normalize(Normal),normalize(SunDirection)));
float rib = .85+.15*cos(UV.y*115)*cos(UV.x*39);
return Color*(.22+.68*facing)*rib;
""", [uv,normal,color("Color",(.13,.18,.22)),color("SunDirection",(-.8,.4,.4))],sky=True)
