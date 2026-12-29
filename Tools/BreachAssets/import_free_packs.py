"""Run with UnrealEditor-Cmd's Python plugin."""
import json
from pathlib import Path
import unreal as ue

project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
stage = project / "Saved/BreachFreeAssets"
root = "/Game/Breach/FreeAssets"
tools = ue.AssetToolsHelpers.get_asset_tools()
library = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary


def ingest(file, folder, cls, options=None):
    target = root + "/" + folder + "/" + file.stem
    if file.suffix == ".glb":
        target += "/StaticMeshes/" + file.stem
    existing = library.load_asset(target) if library.does_asset_exist(target) else None
    if isinstance(existing, cls):
        return existing
    task = ue.AssetImportTask()
    task.filename = str(file)
    task.destination_path = root + "/" + folder
    task.destination_name = file.stem
    task.automated = True
    task.save = True
    if options:
        task.options = options
    tools.import_asset_tasks([task])
    objects = [ue.load_asset(path) for path in task.imported_object_paths]
    imported = next((asset for asset in objects if isinstance(asset, cls)), None)
    if not imported and library.does_asset_exist(target):
        imported = library.load_asset(target)
    if not isinstance(imported, cls):
        raise RuntimeError("Import failed: " + file.name)
    return imported


def material(name, textures, metallic=0.0):
    folder = root + "/Materials"
    path = folder + "/" + name
    asset = library.load_asset(path) if library.does_asset_exist(path) else (
        tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew()))
    edit.delete_all_material_expressions(asset)
    properties = (("Color", ue.MaterialProperty.MP_BASE_COLOR), ("Roughness", ue.MaterialProperty.MP_ROUGHNESS),
                  ("Normal", ue.MaterialProperty.MP_NORMAL))
    for i, (channel, prop) in enumerate(properties):
        if channel not in textures:
            continue
        texture = textures[channel]
        if channel != "Color":
            texture.set_editor_property("srgb", False)
            if channel == "Normal":
                texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_NORMALMAP)
            library.save_loaded_asset(texture, False)
        node = edit.create_material_expression(asset, ue.MaterialExpressionTextureSample, -440, i * 240)
        node.texture = texture
        node.sampler_type = {"Color": ue.MaterialSamplerType.SAMPLERTYPE_COLOR,
                             "Roughness": ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
                             "Normal": ue.MaterialSamplerType.SAMPLERTYPE_NORMAL}[channel]
        edit.connect_material_property(node, "R" if channel == "Roughness" else "RGB", prop)
    if metallic:
        node = edit.create_material_expression(asset, ue.MaterialExpressionConstant, -220, 540)
        node.r = metallic
        edit.connect_material_property(node, "", ue.MaterialProperty.MP_METALLIC)
    library.save_loaded_asset(asset, False)
    return asset


mapping = json.loads((stage/"weapons.json").read_text(encoding="utf-8"))
weapon_paths = {}
for mesh in sorted(set(mapping.values())):
    weapon_paths[mesh] = ingest(stage/(mesh+".glb"), "Weapons/"+mesh, ue.StaticMesh).get_path_name()
receipt = {"weapons": {key: weapon_paths[mesh] for key, mesh in mapping.items()}}
(stage/"imported.json").write_text(json.dumps(receipt, indent=2), encoding="utf-8")

options = ue.FbxImportUI()
options.automated_import_should_detect_type = False
options.mesh_type_to_import = ue.FBXImportType.FBXIT_SKELETAL_MESH
options.import_as_skeletal = True
options.import_animations = True
options.import_materials = False
options.import_textures = False
options.anim_sequence_import_data.set_editor_property("snap_to_closest_frame_boundary", True)
options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", False)
options.anim_sequence_import_data.set_editor_property("custom_sample_rate", 30)
zombie = ingest(stage/"Zombie.fbx", "Infected/Rig", ue.SkeletalMesh, options)
skin = material("M_Infected", {"Color": ingest(stage/"ZombieTexture.png", "Textures", ue.Texture2D)})
slots = zombie.get_editor_property("materials")
for slot in slots:
    slot.set_editor_property("material_interface", skin)
zombie.set_editor_property("materials", slots)
library.save_loaded_asset(zombie, False)
library.save_directory(root+"/Infected/Rig", False, True)
receipt["zombie"] = zombie.get_path_name()
receipt["animations"] = [path for path in library.list_assets(root+"/Infected/Rig")
                         if isinstance(library.load_asset(path), ue.AnimSequence)]

receipt["materials"] = {}
for name in ("RustSteel", "TreadSteel"):
    textures = {channel: ingest(stage/f"T_{name}_{channel}.jpg", "Textures", ue.Texture2D)
                for channel in ("Color", "Normal", "Roughness")}
    receipt["materials"][name] = material("M_" + name, textures, .58).get_path_name()
receipt["sounds"] = {name: ingest(stage/f"{name}.wav", "Sounds", ue.SoundWave).get_path_name()
                     for name in ("S_DoorSlide", "S_CrateLatch") if (stage/f"{name}.wav").is_file()}
(stage/"imported.json").write_text(json.dumps(receipt, indent=2), encoding="utf-8")
ue.log("BREACH Free Assets import complete")
