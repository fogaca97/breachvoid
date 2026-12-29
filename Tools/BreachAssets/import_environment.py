"""Unreal commandlet import of the small, curated runtime subset."""
import json
from pathlib import Path
import shutil
import zipfile
import unreal as ue

project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
sources = project / "Saved/BreachAssetSources"
stage = project / "Saved/BreachEnvironment"
stage.mkdir(exist_ok=True)
provenance = json.loads((sources/"environment.json").read_text(encoding="utf-8"))
root = "/Game/Breach/Environment/"
selection = {
    "ENV-01": {
        "Architecture/Walls": "WallAstra_Straight WallBand_Straight WallWindow_Straight",
        "Architecture/Doors": "Door_DarkMetal",
        "Architecture/Columns": "Column_MetalSupport Column_Pipes",
        "Lighting": "Prop_Light_Wide",
        "Props/Electronic": "Prop_Computer Prop_AccessPoint",
        "Props/Industrial": "Prop_Barrel_Large Prop_Vent_Big Prop_PipeHolder",
    },
    "ENV-03": {
        "Props/Storage": "Prop_Locker Prop_Shelves_WideTall",
        "Props/Furniture": "Prop_Desk_Medium Prop_Chair",
        "Props/Medical": "Prop_HealthPack_Tube",
        "Interactive/Searchable": "Prop_Chest Prop_Crate_Large",
    },
}
assets = ue.AssetToolsHelpers.get_asset_tools()
receipt = []

def import_file(file, folder, options=None):
    path = root + folder + "/" + file.stem
    if ue.EditorAssetLibrary.does_asset_exist(path):
        return ue.EditorAssetLibrary.load_asset(path)
    task = ue.AssetImportTask()
    task.filename = str(file)
    task.destination_path = root + folder
    task.destination_name = file.stem
    task.automated = True
    task.save = True
    if options:
        task.options = options
    assets.import_asset_tasks([task])
    return ue.EditorAssetLibrary.load_asset(path)

for pack, groups in selection.items():
    with zipfile.ZipFile(sources/provenance[pack]["archive"]) as archive:
        files = {Path(name).stem: name for name in archive.namelist() if name.lower().endswith(".fbx")}
        for folder, names in groups.items():
            for name in names.split():
                file = stage/(name+".fbx")
                with archive.open(files[name]) as src, file.open("wb") as dest:
                    shutil.copyfileobj(src, dest)
                options = ue.FbxImportUI()
                options.automated_import_should_detect_type = False
                options.mesh_type_to_import = ue.FBXImportType.FBXIT_STATIC_MESH
                options.import_materials = False
                options.import_textures = False
                options.static_mesh_import_data.combine_meshes = True
                options.static_mesh_import_data.auto_generate_collision = False
                mesh = import_file(file, folder, options)
                if not isinstance(mesh, ue.StaticMesh):
                    raise RuntimeError("Static mesh missing: " + name)
                receipt.append(dict(id=name, path=mesh.get_path_name(), source=pack))

if "ENV-04" in provenance:
    textures = {channel: import_file(sources/record["file"], "Materials/Textures")
                for channel, record in provenance["ENV-04"]["textures"].items()}
    folder = root + "Materials/Master"
    path = folder + "/M_ConcreteFloor"
    material = ue.EditorAssetLibrary.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else (
        assets.create_asset("M_ConcreteFloor", folder, ue.Material, ue.MaterialFactoryNew()))
    edit = ue.MaterialEditingLibrary
    edit.delete_all_material_expressions(material)
    channels = (("diff", ue.MaterialProperty.MP_BASE_COLOR), ("rough", ue.MaterialProperty.MP_ROUGHNESS),
                ("nor_gl", ue.MaterialProperty.MP_NORMAL))
    for index, (channel, prop) in enumerate(channels):
        texture = textures[channel]
        if channel == "nor_gl":
            texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_NORMALMAP)
            texture.set_editor_property("flip_green_channel", True)
        if channel != "diff":
            texture.set_editor_property("srgb", False)
        ue.EditorAssetLibrary.save_loaded_asset(texture)
        node = edit.create_material_expression(material, ue.MaterialExpressionTextureSample, -400, 240 * index)
        node.texture = texture
        node.sampler_type = {"diff": ue.MaterialSamplerType.SAMPLERTYPE_COLOR,
                             "rough": ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
                             "nor_gl": ue.MaterialSamplerType.SAMPLERTYPE_NORMAL}[channel]
        edit.connect_material_property(node, "R" if channel == "rough" else "RGB", prop)
    ue.EditorAssetLibrary.save_loaded_asset(material, False)
    receipt.append(dict(id="M_ConcreteFloor", path=material.get_path_name(), source="ENV-04"))

(stage/"imported.json").write_text(json.dumps(receipt, indent=2), encoding="utf-8")
ue.log(f"BREACH environment: {len(receipt)} imported assets")
