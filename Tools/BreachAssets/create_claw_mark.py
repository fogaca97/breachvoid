"""Build a thin, chipped gouge finish for real wall panels."""
import unreal

path = "/Game/Breach/Environment/Architecture/Modular/M_ClawMark"
library = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
material = library.load_asset(path) if library.does_asset_exist(path) else (
    unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_ClawMark", path.rsplit("/", 1)[0], unreal.Material, unreal.MaterialFactoryNew()))
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
material.set_editor_property("used_with_instanced_static_meshes", True)
material.set_editor_property("two_sided", True)
material.set_editor_property("opacity_mask_clip_value", .32)
edit.delete_all_material_expressions(material)

uv = edit.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -950, 40)
tone = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -740, 240)
tone.set_editor_property("parameter_name", "Color")
tone.set_editor_property("default_value", unreal.LinearColor(.31, .29, .25, 1))
binding = unreal.CustomInput()
binding.set_editor_property("input_name", "UV")
gouges = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -710, 40)
gouges.set_editor_property("inputs", [binding])
gouges.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
gouges.set_editor_property("code", """
float cut=0, chip=0, scoring=0;
for(int i=0;i<4;i++)
{
    float begin=.09+i*.044+(i%2)*.042;
    float end=.88-i*.075+(i%2)*.036;
    float t=saturate((UV.y-begin)/(end-begin));
    float taper=pow(saturate(4*t*(1-t)),.65);
    float curve=.11+i*.166+.25*t+sin(t*5.6+i*1.2)*.034;
    float rough=sin(t*68+i*19)*.002+sin(t*143+i*13)*.0017;
    float d=(UV.x-curve)+rough;
    float w=taper*(i==3?.008:.014)*(1+.28*sin(t*11+i));
    float inside=step(begin,UV.y)*step(UV.y,end);
    float inner=(1-smoothstep(w*.57,w+.002,abs(d)))*inside;
    float outer=(1-smoothstep(w*.33,w*.67+.0018,abs(d-w*.79)))*inside;
    cut=max(cut,inner);
    chip=max(chip,outer*(.45+.55*smoothstep(-.25,.72,sin(t*24+i*2.))));
    scoring=max(scoring,(1-smoothstep(.001,.0035,abs(d+w*.61+.008)))*
        inside*smoothstep(.15,.94,t)*.53);
}
return float3(cut,chip,scoring);
""")
assert edit.connect_material_expressions(uv, "", gouges, "UV")

def wire(code, arguments, field, vector=False, y=0):
    node = edit.create_material_expression(material, unreal.MaterialExpressionCustom, -340, y)
    inputs = []
    for name in arguments:
        binding = unreal.CustomInput()
        binding.set_editor_property("input_name", name)
        inputs.append(binding)
    node.set_editor_property("inputs", inputs)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3 if vector
                             else unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    for name, source in arguments.items():
        assert edit.connect_material_expressions(source, "", node, name)
    assert edit.connect_material_property(node, "", field)

wire("return max(Damage.x,max(Damage.y,Damage.z));", {"Damage": gouges}, unreal.MaterialProperty.MP_OPACITY_MASK)
wire("return lerp(Base*.22, Base*.79+float3(.08,.065,.05),saturate(Damage.y+Damage.z*.32));",
     {"Damage": gouges, "Base": tone}, unreal.MaterialProperty.MP_BASE_COLOR, vector=True, y=170)
roughness = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -340, 420)
roughness.set_editor_property("r", .83)
assert edit.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
assert library.save_loaded_asset(material, False)
