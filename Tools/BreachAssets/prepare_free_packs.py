"""Normalize the supplied archives into assets for the BREACH arsenal and infected."""
import json
import math
from pathlib import Path
import sys
import zipfile

import bpy
from mathutils import Matrix, Vector

source = Path(sys.argv[sys.argv.index("--") + 1])
stage = Path.cwd() / "Saved/BreachFreeAssets"
stage.mkdir(exist_ok=True)
guns = {
    "compact_polymer_pistol": "P01 P03", "six_shot_revolver": "P02",
    "compact_submachine_gun": "SM01 SM03", "drum_magazine_submachine_gun": "SM04",
    "wood_furniture_assault_rifle": "AR02", "modern_tactical_carbine": "AR01 AR05",
    "bullpup_rifle": "AR04", "lever_action_rifle": "AR03",
    "pump_action_shotgun": "SG02 SG03", "sawed_off_double_barrel": "SG01",
    "bolt_action_sniper_rifle": "SR01 SR02", "belt_fed_light_machine_gun": "MG01 MG02 MG03",
    "handheld_minigun": "HW01", "handheld_flamethrower": "HW02 EX04 EX08",
    "revolving_grenade_launcher": "HW03", "rocket_launcher": "HW05",
    "retro_ray_gun": "EX07", "plasma_rifle": "EX02 EX05",
    "sci_fi_blaster_pistol": "EX01", "railgun_sniper": "EX03 EX06",
}
melee = {"knife": "ML01", "axe": "ML04", "cudgel": "ML03", "spear": "ML09"}
entries = {}
for filename, mapping in (("3D_low_poly_guns_pack.zip", guns), ("all_melee_weapon.zip", melee)):
    with zipfile.ZipFile(source / filename) as archive:
        for entry in archive.infolist():
            path = Path(entry.filename)
            if path.suffix.lower() != ".glb" or path.stem not in mapping:
                continue
            local = stage / path.name
            local.write_bytes(archive.read(entry))
            bpy.ops.wm.read_factory_settings(use_empty=True)
            bpy.ops.import_scene.gltf(filepath=str(local))
            meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
            verts = [obj.matrix_world @ v.co for obj in meshes for v in obj.data.vertices]
            axes = [max(v[i] for v in verts) - min(v[i] for v in verts) for i in range(3)]
            axis = max(range(3), key=axes.__getitem__)
            rotate = (Matrix.Rotation(-math.pi / 2, 4, "Z") if axis == 1 else
                      Matrix.Rotation(math.pi / 2, 4, "Y") if axis == 2 else Matrix.Identity(4))
            points = [rotate @ v for v in verts]
            low = Vector(tuple(min(v[i] for v in points) for i in range(3)))
            high = Vector(tuple(max(v[i] for v in points) for i in range(3)))
            length = .42 if mapping[path.stem].startswith("P") else .73
            fit = Matrix.Scale(length / (high.x - low.x), 4) @ Matrix.Translation(-(low + high) / 2) @ rotate
            bpy.ops.object.select_all(action="DESELECT")
            transforms = [(obj, obj.matrix_world.copy()) for obj in meshes]
            for obj, world in transforms:
                obj.parent = None
                obj.matrix_world = fit @ world
                obj.select_set(True)
            bpy.context.view_layer.objects.active = meshes[0]
            bpy.ops.object.join()
            bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
            mesh_name = "SM_" + path.stem
            bpy.context.object.name = mesh_name
            bpy.ops.export_scene.gltf(filepath=str(stage / (mesh_name + ".glb")),
                                      export_format="GLB", use_selection=True, export_animations=False)
            for identifier in mapping[path.stem].split():
                entries[identifier] = mesh_name

zombie_archive = next(source.glob("Zombie by @Quaternius-*.zip"))
with zipfile.ZipFile(zombie_archive) as archive:
    for basename in ("Zombie.fbx", "ZombieTexture.png"):
        entry = next(n for n in archive.namelist() if n.endswith("/" + basename))
        (stage / basename).write_bytes(archive.read(entry))
(stage / "weapons.json").write_text(json.dumps(entries, indent=2), encoding="utf-8")
