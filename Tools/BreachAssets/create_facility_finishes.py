"""Author the shared concrete, glazing and painted marking materials."""
import unreal


ROOT = "/Game/Breach/Environment/Architecture/Modular"
EDIT = unreal.MaterialEditingLibrary
LIBRARY = unreal.EditorAssetLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()


def create(name, blend=unreal.BlendMode.BLEND_OPAQUE, unlit=False):
    path = f"{ROOT}/{name}"
    material = LIBRARY.load_asset(path) if LIBRARY.does_asset_exist(path) else (
        ASSETS.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew()))
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("blend_mode", blend)
    material.set_editor_property("shading_model",
                                 unreal.MaterialShadingModel.MSM_UNLIT if unlit else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    EDIT.delete_all_material_expressions(material)
    return material


def node(material, kind, x, y, **properties):
    expression = EDIT.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        expression.set_editor_property(key, value)
    return expression


def scalar(material, name, value, y):
    return node(material, unreal.MaterialExpressionScalarParameter, -910, y,
                parameter_name=name, default_value=value)


def color(material, value):
    return node(material, unreal.MaterialExpressionVectorParameter, -910, -100,
                parameter_name="Color", default_value=unreal.LinearColor(*value, 1))


def link(source, target, slot, output=""):
    assert EDIT.connect_material_expressions(source, output, target, slot), slot


def output(source, field):
    assert EDIT.connect_material_property(source, "", getattr(unreal.MaterialProperty, field)), field


def custom(material, x, y, code, inputs, vector=False):
    bindings = []
    for name in inputs:
        binding = unreal.CustomInput()
        binding.set_editor_property("input_name", name)
        bindings.append(binding)
    expression = node(material, unreal.MaterialExpressionCustom, x, y, code=code, inputs=bindings,
                      output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3 if vector
                      else unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    for name, source in inputs.items():
        link(source, expression, name)
    return expression


def build_concrete():
    mat = create("M_ArchitecturalConcrete")
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -930, 51)
    tint = color(mat, (.33,.32,.30))
    wear = scalar(mat, "Wear", .26, 180)
    rough = scalar(mat, "Roughness", .55, 300)
    metal = scalar(mat, "Metallic", .035, 413)
    ao = scalar(mat, "Occlusion", .91, 515)
    normal_detail = scalar(mat, "NormalStrength", .31, 640)
    texture_root = "/Game/Breach/Environment/Materials/Textures"
    texture = LIBRARY.load_asset(f"{texture_root}/Concrete_nor_gl")
    assert texture
    normal = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -670, 640,
                  parameter_name="NormalMap", texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(uv, normal, "Coordinates")
    diffuse = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -275,
                   parameter_name="ConcreteAlbedo", texture=LIBRARY.load_asset(f"{texture_root}/Concrete_diff"),
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    rough_tex = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -675, 320,
                     parameter_name="ConcreteRoughness", texture=LIBRARY.load_asset(f"{texture_root}/Concrete_rough"),
                     sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    link(uv, diffuse, "Coordinates")
    link(uv, rough_tex, "Coordinates")
    finish = custom(mat, -650, 120, """
float cloud = sin(UV.x*18 + UV.y*7)*sin(UV.y*19 - UV.x*12);
float n = frac(sin(dot(floor(UV*83),float2(41.37,92.13)))*14171.43);
float seam = 1 - smoothstep(.012,.057,min(frac(UV.x),1-frac(UV.x)));
float nick = smoothstep(.91,.99,n)*seam;
return float3(cloud,seam,nick);
""", {"UV": uv}, True)
    result = custom(mat, -352, -90, """
float grain=dot(Surface,float3(.2126,.7152,.0722));
float textureTone=lerp(.87,1.20,smoothstep(.075,.59,grain));
return Tint * textureTone * (1+Detail.x*.055-Detail.y*Wear*.15+Detail.z*Wear*.36);
""", {"Tint": tint, "Detail": finish, "Wear": wear, "Surface": diffuse}, True)
    gloss = custom(mat, -350, 210,
                   "return saturate(Rough + (TextureRough.r-.53)*.24 + Detail.x*.065 + Detail.y*.08 - Detail.z*Wear*.18);",
                   {"Rough": rough, "Detail": finish, "Wear": wear, "TextureRough": rough_tex})
    cavity = custom(mat, -330, 410, "return saturate(AO - Detail.y*Wear*.20);",
                    {"AO": ao, "Detail": finish, "Wear": wear})
    bump = custom(mat, -290, 640, "return normalize(lerp(float3(0,0,1),Surface,Strength));",
                  {"Surface": normal, "Strength": normal_detail}, True)
    for expression, field in ((result,"MP_BASE_COLOR"), (gloss,"MP_ROUGHNESS"), (metal,"MP_METALLIC"),
                              (cavity,"MP_AMBIENT_OCCLUSION"), (bump,"MP_NORMAL")):
        output(expression,field)
    assert LIBRARY.save_loaded_asset(mat,False)


def build_glass():
    mat = create("M_ObservationGlass",unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("translucency_lighting_mode",unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property("two_sided",True)
    tone = color(mat,(.57,.67,.69))
    rim = node(mat,unreal.MaterialExpressionFresnel,-910,100)
    transmission = scalar(mat,"Opacity",.085,250)
    tint = custom(mat,-390,-90,"return Tint * (.075 + Facing*.38);",{"Tint":tone,"Facing":rim},True)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -910, 395)
    alpha = custom(mat,-390,160,"""
float scratchCoordinate = frac(UV.x*27 + UV.y*4.);
float scratch = (1-smoothstep(.002,.025,scratchCoordinate))*smoothstep(.86,.98,sin(UV.y*34+floor(UV.x*27)));
return saturate(Opacity + Facing*.39 + scratch*.095);
""",{"Opacity":transmission,"Facing":rim,"UV":uv})
    output(tint,"MP_EMISSIVE_COLOR")
    output(alpha,"MP_OPACITY")
    output(tone,"MP_BASE_COLOR")
    output(scalar(mat,"GlassRoughness",.12,520),"MP_ROUGHNESS")
    output(scalar(mat,"GlassSpecular",.52,635),"MP_SPECULAR")
    assert LIBRARY.save_loaded_asset(mat,False)


def build_paint():
    mat = create("M_CirculationPaint",unreal.BlendMode.BLEND_MASKED)
    tone = color(mat,(.53,.50,.43))
    wear = scalar(mat,"Wear",.23,220)
    rough = scalar(mat,"Roughness",.57,320)
    uv = node(mat,unreal.MaterialExpressionTextureCoordinate,-940,24)
    chip = custom(mat,-520,30,"""
float2 grid = floor(UV * float2(61,29));
float noise = frac(sin(dot(grid,float2(14.19,53.77)))*32717.37);
float larger = sin(UV.x*11 + UV.y*28)*sin(UV.x*17 - UV.y*5);
return step(Wear * (.26 + .64*saturate(larger)), noise);
""",{"UV":uv,"Wear":wear})
    output(chip,"MP_OPACITY_MASK")
    output(tone,"MP_BASE_COLOR")
    output(rough,"MP_ROUGHNESS")
    assert LIBRARY.save_loaded_asset(mat,False)


build_concrete()
build_glass()
build_paint()

puddle = create("M_FacilitySpill",unreal.BlendMode.BLEND_MASKED)
puddle_uv = node(puddle,unreal.MaterialExpressionTextureCoordinate,-760,40)
puddle_edge = custom(puddle,-420,40,"""
float2 p = UV*2-1;
float radial = length(p*float2(.93,1.18));
float irregular = sin(p.x*11+p.y*7)*sin(p.y*12-p.x*5)*.12;
return step(radial,.76+irregular);
""",{"UV":puddle_uv})
output(puddle_edge,"MP_OPACITY_MASK")
output(color(puddle,(.072,.082,.081)),"MP_BASE_COLOR")
output(scalar(puddle,"Roughness",.083,180),"MP_ROUGHNESS")
assert LIBRARY.save_loaded_asset(puddle,False)

retro = "/Game/CR_Computer_1_Demo/Materials/M_CR_Computers"
retro_instance = f"{ROOT}/M_RetroComputersInstanced"
if LIBRARY.does_asset_exist(retro):
    finish = LIBRARY.load_asset(retro_instance) if LIBRARY.does_asset_exist(retro_instance) else (
        LIBRARY.duplicate_asset(retro, retro_instance))
    assert finish
    finish.set_editor_property("used_with_instanced_static_meshes", True)
    assert LIBRARY.save_loaded_asset(finish, False)
