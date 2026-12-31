"""Generate reusable faceted modules and the BREACH architecture materials."""
from itertools import permutations, product
from math import atan2
from pathlib import Path

import unreal


ROOT = "/Game/Breach/Environment/Architecture/Modular"
EDIT = unreal.MaterialEditingLibrary
LIBRARY = unreal.EditorAssetLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()


def make_module():
    name = "SM_IndustrialChamfer"
    points = sorted({tuple(a * b for a, b in zip(coords, signs))
                     for coords in permutations((50, 45, 45))
                     for signs in product((-1, 1), repeat=3)})

    def dot(a, b):
        return sum(x * y for x, y in zip(a, b))

    def cross(a, b):
        return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                a[0] * b[1] - a[1] * b[0])

    lines = ["o " + name, "s off"] + [f"v {x} {y} {z}" for x, y, z in points]
    uv_index = 0
    normal_index = 0
    for normal in product((-1, 0, 1), repeat=3):
        count = sum(abs(i) for i in normal)
        if not count:
            continue
        indices = [i for i, point in enumerate(points) if dot(normal, point) == 50 + 45 * (count - 1)]
        center = tuple(sum(points[i][axis] for i in indices) / len(indices) for axis in range(3))
        u = cross((0, 0, 1) if normal[:2] != (0, 0) else (1, 0, 0), normal)
        v = cross(normal, u)
        scale_u = dot(u, u) ** .5
        scale_v = dot(v, v) ** .5

        def angle(index):
            delta = tuple(x - y for x, y in zip(points[index], center))
            return atan2(dot(v, delta) / scale_v, dot(u, delta) / scale_u)

        indices.sort(key=angle)
        normal_index += 1
        lines.append("vn " + " ".join(str(value/count**.5) for value in normal))
        uv_start = uv_index + 1
        for index in indices:
            lines.append(f"vt {.5 + dot(u,points[index])/(scale_u*160)} {.5 + dot(v,points[index])/(scale_v*160)}")
            uv_index += 1
        for step in range(1, len(indices) - 1):
            lines.append("f " + " ".join(f"{indices[i]+1}/{uv_start+i}/{normal_index}" for i in (0, step, step+1)))

    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    file = project / "Saved" / f"{name}.obj"
    file.write_text("\n".join(lines) + "\n", encoding="ascii")
    task = unreal.AssetImportTask()
    task.filename = str(file)
    task.destination_path = ROOT
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    ASSETS.import_asset_tasks([task])
    mesh = LIBRARY.load_asset(f"{ROOT}/{name}")
    assert mesh, task.imported_object_paths
    mesh.set_editor_property("lod_group", unreal.Name("LevelArchitecture"))
    assert LIBRARY.save_loaded_asset(mesh, False)


def make_material(name, glow):
    path = f"{ROOT}/{name}"
    material = LIBRARY.load_asset(path) if LIBRARY.does_asset_exist(path) else (
        ASSETS.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew()))
    material.set_editor_property("used_with_instanced_static_meshes", True)
    if glow:
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    EDIT.delete_all_material_expressions(material)
    color = EDIT.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -510, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(.22, .24, .25, 1))
    if glow:
        power = EDIT.create_material_expression(material, unreal.MaterialExpressionConstant, -510, 180)
        power.set_editor_property("r", 1.65)
        multiply = EDIT.create_material_expression(material, unreal.MaterialExpressionMultiply, -270, 0)
        assert EDIT.connect_material_expressions(color, "", multiply, "A")
        assert EDIT.connect_material_expressions(power, "", multiply, "B")
        assert EDIT.connect_material_property(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        uv = EDIT.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, -120)
        grain = EDIT.create_material_expression(material, unreal.MaterialExpressionCustom, -665, -125)
        sample = unreal.CustomInput()
        sample.set_editor_property("input_name", "UV")
        grain.set_editor_property("inputs", [sample])
        grain.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        grain.set_editor_property("code", """
float variation = sin(UV.x*16 + UV.y*8) * sin(UV.y*13 - UV.x*11);
float grain = sin(UV.x*57 + UV.y*16) * sin(UV.y*46 - UV.x*13);
return 0.975 + 0.036*variation + 0.013*grain;
""")
        tint = EDIT.create_material_expression(material, unreal.MaterialExpressionMultiply, -315, -85)
        assert EDIT.connect_material_expressions(uv, "", grain, "UV")
        assert EDIT.connect_material_expressions(color, "", tint, "A")
        assert EDIT.connect_material_expressions(grain, "", tint, "B")
        assert EDIT.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
        for idx, (field, value) in enumerate(((unreal.MaterialProperty.MP_ROUGHNESS, .74),
                                                  (unreal.MaterialProperty.MP_METALLIC, .21))):
            number = EDIT.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -510, 155 + 120 * idx)
            number.set_editor_property("parameter_name", ("Roughness", "Metallic")[idx])
            number.set_editor_property("default_value", value)
            assert EDIT.connect_material_property(number, "", field)
    assert LIBRARY.save_loaded_asset(material, False)


def make_dust():
    name = "M_SceneryDust"
    path = f"{ROOT}/{name}"
    material = LIBRARY.load_asset(path) if LIBRARY.does_asset_exist(path) else (
        ASSETS.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew()))
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    EDIT.delete_all_material_expressions(material)
    color = EDIT.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -350, -150)
    color.set_editor_property("constant", unreal.LinearColor(.27,.25,.20,1))
    time = EDIT.create_material_expression(material, unreal.MaterialExpressionTime, -550, 105)
    wave = EDIT.create_material_expression(material, unreal.MaterialExpressionSine, -350, 105)
    wave.set_editor_property("period", 9.0)
    motion = EDIT.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -350, 245)
    motion.set_editor_property("constant", unreal.LinearColor(13,5,9,1))
    product = EDIT.create_material_expression(material, unreal.MaterialExpressionMultiply, -125, 105)
    assert EDIT.connect_material_expressions(time,"",wave,"Input")
    assert EDIT.connect_material_expressions(wave,"",product,"A")
    assert EDIT.connect_material_expressions(motion,"",product,"B")
    assert EDIT.connect_material_property(product,"",unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    assert EDIT.connect_material_property(color,"",unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert LIBRARY.save_loaded_asset(material,False)


make_module()
make_material("M_IndustrialAlloy", False)
make_material("M_SceneryIndicator", True)
make_dust()
