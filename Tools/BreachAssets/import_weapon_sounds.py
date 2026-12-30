"""Import the supplied clips staged under Saved/BreachWeaponSounds."""
from pathlib import Path
import unreal as ue

stage = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "BreachWeaponSounds"
destination = "/Game/Breach/Audio/Weapons"
tasks = []
for path in sorted(stage.glob("*.wav")):
    task = ue.AssetImportTask()
    task.filename = str(path)
    task.destination_path = destination
    task.destination_name = path.stem
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for task in tasks:
    path = f"{destination}/{task.destination_name}"
    if not isinstance(ue.EditorAssetLibrary.load_asset(path), ue.SoundWave):
        raise RuntimeError("Falha na importação: " + path)
ue.log(f"BREACH: {len(tasks)} sons de armas importados")
