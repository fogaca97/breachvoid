"""Run inside UnrealEditor-Cmd with the PythonScriptPlugin enabled."""
import json
from pathlib import Path
import unreal

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.SystemLibrary.execute_console_command(world, "Interchange.FeatureFlags.Import.FBX 0")

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
stage = project / "Saved/BreachAssetStage"
results = json.loads((stage / "exports.json").read_text(encoding="utf-8"))
receipt = stage / "imported.json"
previous = {row["id"]: row["unreal"] for row in json.loads(receipt.read_text(encoding="utf-8"))} if receipt.exists() else {}
recovery = bool(previous)
tasks = []
for row in results:
    if recovery and previous.get(row["id"]):
        row["unreal"] = previous[row["id"]]
        continue
    path = stage / row["fbx"]
    task = unreal.AssetImportTask()
    task.filename = str(path)
    task.destination_path = "/Game/Breach/Items" if row["id"].startswith("ITM-") else "/Game/Breach/Weapons"
    task.destination_name = path.stem
    task.automated = True
    task.replace_existing = True
    task.save = True
    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh = True
    options.import_materials = not recovery
    options.import_textures = not recovery
    options.import_animations = False
    options.static_mesh_import_data.combine_meshes = True
    options.static_mesh_import_data.auto_generate_collision = False
    options.static_mesh_import_data.generate_lightmap_u_vs = False
    task.options = options
    tasks.append((row, task))
if tasks:
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task for _, task in tasks])
for row,task in tasks:
    expected = task.destination_path + "/" + task.destination_name
    mesh = unreal.EditorAssetLibrary.load_asset(expected) if unreal.EditorAssetLibrary.does_asset_exist(expected) else None
    row["unreal"] = mesh.get_path_name() if isinstance(mesh, unreal.StaticMesh) else next(
        (p for p in task.imported_object_paths if isinstance(unreal.load_asset(p), unreal.StaticMesh)), None)
(stage/"imported.json").write_text(json.dumps(results,ensure_ascii=False,indent=2),encoding="utf-8")
unreal.log(f"BREACH import: {sum(bool(row['unreal']) for row in results)}/{len(results)} static meshes")
