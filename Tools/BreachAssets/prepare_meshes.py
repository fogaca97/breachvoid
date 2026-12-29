"""Blender background script: prepare static FBX and orthographic mesh previews."""
import bpy
import json
import math
import re
import zipfile
from pathlib import Path
from mathutils import Matrix, Vector

root = Path.cwd()
sources = root / "Saved/BreachAssetSources"
stage = root / "Saved/BreachAssetStage"
stage.mkdir(exist_ok=True)
downloads = json.loads((sources/"downloads.json").read_text(encoding="utf-8"))
ledger = json.loads((root/"Art/BreachAssets/Manifesto.json").read_text(encoding="utf-8"))
data = {}
for key in ("A","C"):
    if "archive" in downloads[key]:
        folder = sources/key
        folder.mkdir(exist_ok=True)
        with zipfile.ZipFile(sources/downloads[key]["archive"]) as archive:
            for entry in archive.infolist():
                path = Path(entry.filename)
                if path.suffix.lower() == ".glb":
                    (folder/path.name).write_bytes(archive.read(entry))
        data[key] = sorted(folder.glob("*.glb"))

A = {
    "P01":"compact polymer pistol","P03":"compact polymer pistol","SM04":"drum magazine submachine gun",
    "AR05":"tactical carbine","SG02":"pump action shotgun","SG03":"pump action shotgun",
    "SR01":"bolt action sniper","SR02":"bolt action sniper","MG01":"belt fed light machine gun",
    "MG02":"belt fed light machine gun","MG03":"belt fed light machine gun","HW01":"handheld minigun",
    "HW02":"handheld flamethrower","HW03":"revolving grenade launcher","HW05":"rocket launcher",
    "EX01":"sci fi blaster pistol","EX02":"plasma rifle","EX03":"railgun sniper",
    "EX04":"handheld flamethrower","EX06":"railgun sniper","EX07":"retro ray gun","EX08":"handheld flamethrower",
}
B = {"P02":"Python","SM01":"UMP","SM03":"UMP","AR01":"M4","AR02":"AK","AR03":"M14",
     "AR04":"AUG","SG01":"CombatPump","SR03":"M14"}
C = {"ML01":"knife","ML04":"axe"}
ADAPTED = {"SM03","AR03","AR05","SG03","SR02","SR03","MG02","MG03","HW03","HW05",
           "EX01","EX04","EX06","EX07","EX08","ML10"}
COLORS = [(0.10,.14,.17),(.16,.25,.18),(.12,.26,.39),(.44,.12,.10),(.48,.24,.09),
          (.53,.42,.10),(.09,.11,.12),(.36,.14,.51)]


def material(name, color, metallic=.15):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = (*color,1)
    m.use_nodes = True
    node = m.node_tree.nodes.get("Principled BSDF")
    node.inputs["Base Color"].default_value = (*color,1)
    node.inputs["Metallic"].default_value = metallic
    node.inputs["Roughness"].default_value = .61
    return m


def primitive(name, dimensions, pos, appearance, roundness=0):
    if roundness:
        bpy.ops.mesh.primitive_cylinder_add(vertices=roundness, radius=.5, depth=1, location=pos)
    else:
        bpy.ops.mesh.primitive_cube_add(size=1, location=pos)
    obj = bpy.context.object
    obj.name = name
    obj.scale = dimensions
    obj.data.materials.append(appearance)
    return obj


def temporary_item(id):
    i = int(id[-2:])
    stock = material(f"Kit_{i:02}", COLORS[i % len(COLORS)])
    trim = material("Graphite", (.045,.055,.07))
    cue = material(f"Signal_{i:02}", COLORS[i % len(COLORS)] if i > 8 else COLORS[(i-1) % len(COLORS)], .3)
    if i == 24:
        chain = material("Bronze", (.54,.36,.15), .75)
        enamel = material("Clover", (.07,.43,.22), .25)
        for n in range(26):
            t = n * math.tau/26
            bpy.ops.mesh.primitive_torus_add(major_segments=10, minor_segments=4, major_radius=.014,
                minor_radius=.0028, location=(.155*math.cos(t),.101*math.sin(t),.006+(n%2)*.003),
                rotation=(0,(n%2)*.55,t))
            bpy.context.object.scale.y = .74
            bpy.context.object.data.materials.append(chain)
        primitive("Bail",(.027,.028,.012),(0,-.111,.006),chain,8)
        for x,y in [(-.023,-.153),(.023,-.153),(0,-.131),(0,-.174)]:
            primitive("Leaf",(.041,.042,.011),(x,y,.007),enamel,8)
        primitive("Stem",(.013,.046,.01),(.011,-.193,.005),enamel)
        return
    if i == 10:
        primitive("Carrier",(.31,.075,.38),(0,0,.19),stock)
        for x in (-.095,.095):
            primitive("Strap",(.067,.084,.15),(x,0,.42),trim)
            primitive("Pouch",(.12,.045,.13),(x,-.05,.16),cue)
        return
    if i == 11:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=6,radius=.16,location=(0,0,.15))
        bpy.context.object.scale.z=.72
        bpy.context.object.data.materials.append(stock)
        primitive("Visor",(.30,.12,.025),(0,-.10,.10),trim)
        return
    dims = {
        2:(.29,.17,.12),3:(.39,.23,.17),4:(.53,.29,.23),5:(.31,.19,.14),6:(.48,.27,.23),
        7:(.23,.15,.33),8:(.13,.13,.29),12:(.17,.12,.12),14:(.10,.13,.24),15:(.09,.09,.35),
        16:(.16,.05,.24),17:(.29,.28,.20),18:(.25,.24,.12),19:(.16,.09,.28),22:(.24,.018,.15)
    }
    x,y,z = dims.get(i,(.30,.19,.13))
    primitive("Housing",(x,y,z),(0,0,z/2),stock,10 if i in (8,12,15,17) else 0)
    if 2 <= i <= 6:
        primitive("Lid",(x*1.04,y*1.06,.029),(0,0,z),trim)
        primitive("Plate",(x*.63,.013,z*.5),(0,-y*.50,z*.55),cue)
        for n in range(i-1):
            primitive("ResourceMark",(.014,.011,z*.29),((n-(i-2)*.5)*.033,-y*.53,z*.55),material("Mark",(.71,.74,.75)))
    elif i in (8,12,15,17):
        primitive("Cap",(x*.85,y*.85,.028),(0,0,z),cue,10)
        primitive("Seat",(x*1.1,y*1.1,.022),(0,0,.012),trim,10)
    elif i == 18:
        for a in (-1,1):
            for b in (-1,1):
                primitive("Wing",(.23,.045,.03),(a*x*.5,b*y*.42,z*.5),trim)
                primitive("Duct",(.12,.12,.044),(a*x*.82,b*y*.42,z*.5),cue,8)
    else:
        primitive("Badge",(x*.66,.018,z*.45),(0,-y*.5,z*.55),cue)
        primitive("Grip",(x*.66,y*.26,z*.15),(0,0,z*1.02),trim)


def blank():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def glb(path):
    bpy.ops.import_scene.gltf(filepath=str(path))


def normalized(text):
    return re.sub(r"[^a-z0-9]+"," ",text.lower()).strip()


def load_approved(id):
    if id in downloads and "archive" in downloads[id]:
        glb(sources/downloads[id]["archive"])
        return id
    if id in B and "archive" in downloads["B"]:
        prefix = B[id] + "_"
        with bpy.data.libraries.load(str(sources/downloads["B"]["archive"])) as (origin,target):
            target.objects = [name for name in origin.objects if name.startswith(prefix)]
        for obj in target.objects:
            if obj and obj.type == "MESH":
                bpy.context.collection.objects.link(obj)
                if not obj.data.materials:
                    obj.data.materials.append(material("Duty graphite", (.13,.17,.21), .40))
        if bpy.context.scene.objects:
            return "B"
    for key, mappings in [("A", A), ("C", C)]:
        if id not in mappings or key not in data:
            continue
        word = mappings[id]
        candidates = [file for file in data[key] if word in normalized(file.stem)]
        if not candidates:
            equivalents = [file for file in data[key]
                           if word.replace(" ", "") in normalized(file.stem).replace(" ", "")]
            candidates = equivalents
        if candidates:
            glb(candidates[0])
            return key
    return None


def vertices(objects):
    return [obj.matrix_world @ vert.co for obj in objects for vert in obj.data.vertices]


def export(id, imported):
    bpy.context.view_layer.update()
    objects = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    if not objects:
        return
    is_weapon = not id.startswith("ITM-")
    if is_weapon:
        mesh = vertices(objects)
        spread = [max(v[i] for v in mesh)-min(v[i] for v in mesh) for i in range(3)]
        axis = max(range(3), key=spread.__getitem__)
        rotation = Matrix.Rotation(-math.pi/2,4,"Z") if axis == 1 else (
            Matrix.Rotation(math.pi/2,4,"Y") if axis == 2 else Matrix.Identity(4))
        for obj in objects:
            obj.matrix_world = rotation @ obj.matrix_world
    bpy.context.view_layer.update()
    mesh = vertices(objects)
    mins = Vector([min(v[i] for v in mesh) for i in range(3)])
    maxs = Vector([max(v[i] for v in mesh) for i in range(3)])
    size = max(maxs-mins)
    if size <= 0:
        return
    center = (mins+maxs)/2
    target = (.42 if id.startswith("P") else .73) if is_weapon else .38
    transform = Matrix.Scale(target/size,4) @ Matrix.Translation(-center)
    if is_weapon and id in ADAPTED:
        transform = Matrix.Diagonal((1.12,1.13,1.07,1)) @ transform
    # Detach mesh data from imported parents before combining transforms.
    saved = [(obj, obj.matrix_world.copy()) for obj in objects]
    for obj,matrix in saved:
        obj.parent = None
        obj.matrix_world = transform @ matrix
        obj.animation_data_clear()
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    gun = bpy.context.object
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    bpy.ops.export_scene.fbx(filepath=str(stage/("SM_"+id.replace("-","_")+".fbx")),
        use_selection=True, object_types={"MESH"}, bake_anim=False, embed_textures=True, path_mode="COPY",
        axis_forward="X", axis_up="Z")
    if is_weapon:
        orthographic(id,gun)
    return {"id":id,"sourceKey":imported, "fbx":"SM_"+id.replace("-","_")+".fbx",
            "modifications":["Pivô central", "Escala métrica", "Normalização de orientação"]+
            (["Adaptação proporcional por ID"] if id in ADAPTED else [])}


def orthographic(id, obj):
    d = obj.data
    d.calc_loop_triangles()
    side = Vector((.03,-1,.36)).normalized()
    right = Vector((1,.03,0)).normalized()
    up = right.cross(side) * -1
    coords = [(v.co.dot(right),v.co.dot(up),v.co.dot(side)) for v in d.vertices]
    l,r = min(x for x,y,z in coords),max(x for x,y,z in coords)
    b,t = min(y for x,y,z in coords),max(y for x,y,z in coords)
    if r-l < 1e-7 or t-b < 1e-7:
        return
    scale = min(440/(r-l), 344/(t-b)) * (.77 if id == "P03" else 1)
    body = []
    for tri in sorted(d.loop_triangles,key=lambda q:sum(coords[i][2] for i in q.vertices)):
        x = tri.normal
        gray = int(112+105*abs(x.dot(Vector((.35,-.57,.73)).normalized())))
        positions = []
        for i in tri.vertices:
            a,c,_ = coords[i]
            positions.append(f"{256+(a-(l+r)/2)*scale:.2f},{256-(c-(b+t)/2)*scale:.2f}")
        body.append(f'<polygon points="{" ".join(positions)}" fill="rgb({gray},{gray},{min(gray+9,255)})"/>')
    fragments = "".join(body)
    if id == "P03":
        fragments = '<g transform="translate(-33 -56)">'+fragments+'</g><g transform="translate(35 50)">'+fragments+"</g>"
    (stage/(id+".svg")).write_text('<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512">'+fragments+'</svg>')


results = []
for row in ledger["models"]:
    id = row["id"]
    if id == "SM02":  # Preserve the project-specific Vector.
        continue
    blank()
    imported = load_approved(id)
    if not imported and id.startswith("ITM-"):
        temporary_item(id)
    result = export(id, imported)
    if result:
        results.append(result)
    print(f"{id}: {imported or ('provisório' if result else 'malha existente')}",flush=True)
(stage/"exports.json").write_text(json.dumps(results,ensure_ascii=False,indent=2),encoding="utf-8")
