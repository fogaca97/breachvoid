"""Prepare the BREACH icon library and asset ledger from the approved brief."""
import argparse
import hashlib
import io
import json
import re
from pathlib import Path
from urllib.request import urlopen

from PIL import Image, ImageDraw
import resvg_py

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/BreachAssets"
RUNTIME = ROOT / "Content/BreachVisuals/Icons"
LUCIDE = "4af018d9c1fca83157ecc79ecc74da629bce4071"
GAME_ICONS = "82d948812bfe3f269ef8f731dcdb07b08160edc4"
GROUPS = {
    "hud": "health:heart armor:vest helmet:hard-hat ammo:ammo-box reserve:boxes reload:rotate-cw stamina:activity sprint:footprints crouch:arrow-down-to-line flashlight:flashlight noise:audio-lines level:chevrons-up xp:sparkles round:timer luck:clover",
    "interaction": "search:search double-search:clover-search searched:circle-check collect:hand full:circle-alert swap:arrow-left-right drop:arrow-down-to-line inspect:scan open:door-open close:door-closed locked:lock unlocked:lock-open card:key-round mechanism:cog barricade:construction no-power:zap-off restore:zap container:package unavailable:ban",
    "combat": "hit:crosshair critical:target kill:skull insufficient:shield-minus break:shield-off empty:circle-alert incompatible:ban burn:flame freeze:snowflake stun:zap corrosion:droplet explosion:bomb gravity:orbit repel:move-up-right recovery:rotate-ccw",
    "coop": "ally:users down:heart-pulse revive:plus drag:hand dead:skull spectator:eye voice:mic mute:mic-off leader:crown ready:check waiting:hourglass unstable:wifi-low disconnected:wifi-off",
    "map": "player:navigation ally:users partial:scan objective:crosshair secondary:flag extraction:log-out stairs:trending-up elevator:arrow-up-down locked:lock energy:zap infirmary:heart laboratory:flask-conical servers:server machines:cog containment:shield ventilation:fan",
}
ITEMS = [
    ("Medical", "medkit"), ("Ammunition", "bullet-light"), ("RifleAmmo", "bullet-medium"),
    ("HeavyAmmo", "bullet-heavy"), ("ShotgunAmmo", "shells"), ("ExplosiveAmmo", "bomb"),
    ("Fuel", "fuel"), ("SpecialAmmo", "battery-charging"), ("XPSupply", "cpu"),
    ("Vest", "vest"), ("Helmet", "hard-hat"), ("Sight", "target"), ("Light", "flashlight"),
    ("Grip", "grip"), ("Suppressor", "cylinder"), ("AlternateMagazine", "magazine"),
    ("Turret", "crosshair"), ("Robot", "bot"), ("Detector", "radar"), ("Decoy", "radio"),
    ("Defense", "shield-check"), ("Keycard", "credit-card"), ("AccessTool", "scan-line"),
    ("Spotlight", "necklace"),
]
GAME = {"clover": "lorc/clover", "vest": "skoll/kevlar-vest", "ammo-box": "sbed/ammo-box",
        "medkit": "sbed/health-increase", "search": "lorc/magnifying-glass"}
ID_LINKS = {"A": "https://polyyai.itch.io/3d-low-poly-guns-pack",
            "B": "https://chilly-durango.itch.io/low-poly-firearms",
            "C": "https://drxwat.itch.io/melee-weapon-pack"}
PACK_AUTHORS = {"A": "Polyy.AI", "B": "Chilly Durango", "C": "Frontend Pashtet"}


def svg(body, view="0 0 24 24"):
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{view}" width="512" height="512">{body}</svg>'


def original(icon):
    stroke = 'fill="none" stroke="white" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"'
    clover = '<path fill="white" d="M12 14C5 15 4 8 9 9C7 4 14 4 13 9C19 6 21 13 14 14L15 19H13Z"/>'
    paths = {
        "necklace": f'<ellipse cx="12" cy="9" rx="8" ry="6" {stroke}/><g transform="translate(4 8) scale(.67)">{clover}</g>',
        "clover-search": f'<circle cx="10" cy="10" r="7" {stroke}/><path d="m15 15 6 6" {stroke}/><g transform="translate(3 3) scale(.58)">{clover}</g>',
        "bullet-light": f'<path d="M9 20V9l3-5 3 5v11zm0-3h6" {stroke}/>',
        "bullet-medium": f'<path d="M8 21V10l2-2 2-6 2 6 2 2v11zm0-3h8" {stroke}/>',
        "bullet-heavy": f'<path d="M7 21V9l3-2 2-5 2 5 3 2v12zm0-4h10m-7-8h4" {stroke}/>',
        "shells": f'<path d="M4 9h6v12H4zm10-5h6v17h-6zM4 17h6m4 0h6" {stroke}/>',
        "magazine": f'<path d="M7 4h9v7l-3 9-6-2 2-7zM9 8h5m-4 4h3" {stroke}/>',
    }
    return svg(paths.get(icon, f'<path d="M5 5h14v14H5zM8 15l7-7m-7 3h3m2 5h3" {stroke}/>'))


def weapon_silhouette(id):
    group, number = re.fullmatch(r"([A-Z]+)(\d+)", id).groups()
    n = int(number)
    if group == "ML":
        profiles = [
            "M7 57 24 53 31 48 81 17 96 18 89 25 53 54 30 60 11 66Z",
            "M5 65 25 55 28 49 88 17 96 25 94 34 35 58 26 60 13 68Z",
            "M9 70 13 76 73 26 89 33 99 20 80 6 66 23Z",
            "M10 71 16 75 65 30 80 44 96 26 82 10 65 19Z",
            "M5 34H39L44 29H94V43H45L33 55H7Z",
            "M8 63 26 54 32 43 91 12 97 23 89 33 39 55 30 57 17 70Z",
            "M6 44H39L44 36H65L82 23 95 32 96 48 85 56H20Z",
            "M13 39 25 28 43 29 52 17 86 12 90 22 83 31 94 35 86 46 70 50 48 64 26 59Z",
            "M8 63 26 52 33 42 83 16 97 12 86 25 36 56 26 57 14 68Z",
            "M6 56 17 62 54 42 73 40 96 25 82 22 58 32 17 38 7 44 47 40Z",
        ]
        body = f'<path fill="white" d="{profiles[n-1]}"/>'
    elif group == "P":
        grip = f'<path fill="white" d="M12 29H{78+n*3}L92 34V40H51L41 46 38 61H24L21 41H12Z"/>'
        body = grip if n != 3 else '<g transform="translate(6 0) scale(.72)">' + grip + '</g><g transform="translate(23 21) scale(.72)">' + grip + '</g>'
    else:
        length = {"SM": 76, "AR": 88, "SG": 87, "SR": 94, "MG": 89, "HW": 86, "EX": 81}[group]
        start = {"SM": 19, "AR": 22, "SG": 27, "SR": 25, "MG": 21, "HW": 12, "EX": 14}[group]
        upper = {"SM": 34, "AR": 29, "SG": 35, "SR": 28, "MG": 27, "HW": 23, "EX": 24}[group] - n % 4
        body = f'<path fill="white" d="M4 34 {start} 36 {start+4} {upper}H{length}L96 {upper+4}V{upper+9}H{length}L{length-7} 51H53L{48-n%4} {60+n%5}H39L40 48H31L26 59H20L22 46 4 48Z"/>'
        if group == "SR":
            body += f'<path fill="white" d="M{36+n} {upper-11}H{67+n}V{upper-5}H{36+n}ZM43 {upper-5}h5v6h-5zM59 {upper-5}h5v6h-5z"/>'
        if group == "MG" or id == "SM04":
            body += f'<rect x="{50+n}" y="46" width="{11+n*2}" height="13" rx="3" fill="white"/>'
        if group in ("HW", "EX"):
            body += f'<path fill="#55aeff" d="M{53+n} {upper+5}h{19-n}l-4 7h-{18-n}z"/>'
    return svg(body, "0 0 100 80")


def fetch(url):
    with urlopen(url, timeout=15) as reply:
        return reply.read()


def brawn(text):
    return text.replace('stroke-width="2"', 'stroke-width="2.25"')


def replace_white_bg(text):
    return re.sub(r'<path[^>]*fill="#0{3,6}"[^>]*/>', '', text, count=1)


def raster(source):
    result = resvg_py.svg_to_bytes(svg_string=source, width=448, height=448)
    image = Image.open(io.BytesIO(result)).convert("RGBA")
    image.thumbnail((448, 448), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (512, 512))
    canvas.alpha_composite(image, ((512-image.width)//2, (512-image.height)//2))
    return canvas


def main():
    p = argparse.ArgumentParser()
    p.add_argument("brief", type=Path)
    p.add_argument("--offline", action="store_true")
    args = p.parse_args()
    brief = args.brief.read_text(encoding="utf-8-sig")
    wrows = {m[1]: (m[2].strip(), m[3].strip()) for m in re.finditer(
        r"^\| ((?:P|SM|AR|SG|SR|MG|HW|ML|EX)\d\d) \| ([^|]+) \| ([^|]+) \| (?:Ajuste|Adaptação|Original) \|", brief, re.M)}
    actual = {m[1]: (m[2], m[3]) for m in re.finditer(
        r'\{TEXT\("([^"]+)"\), TEXT\("([^"]+)"\), TEXT\("[^"]*"\), TEXT\("([^"]+)"\)',
        (ROOT/"Source/Breach/BreachArsenal.inl").read_text(encoding="utf-8"))}
    irows = {}
    for line in brief.splitlines():
        parts = [p.strip() for p in line.strip("|").split(" | ")]
        if re.fullmatch(r"ITM-\d\d", parts[0]) and len(parts) >= 5:
            irows[parts[0]] = (parts[1], re.findall(r"https?[^)\s]+", parts[2]), parts[3])
    assert set(wrows) == set(actual) and len(actual) == 45 and len(irows) == 24
    for folder in (ART/"SVG", ART/"Mestres", ART/"Licencas", RUNTIME):
        folder.mkdir(parents=True, exist_ok=True)
    uses = [{"id": group+"."+key, "icon": icon, "group": group}
            for group, listing in GROUPS.items() for key, icon in (pair.split(":") for pair in listing.split())]
    uses += [{"id": f"ITM-{i:02}", "icon": icon, "group": "inventory", "enum": kind}
             for i, (kind, icon) in enumerate(ITEMS, 1)]
    uses += [{"id": id, "icon": id, "group": "arsenal"} for id in actual]
    assert len(uses) == len({row["id"] for row in uses}) == 147
    icons = {}
    for key in sorted({row["icon"] for row in uses}):
        if key in actual:
            source, author, license, commit = weapon_silhouette(key), "BREACH", "Original do projeto", None
            provenance = None
        elif key in GAME:
            slug = GAME[key]
            provenance = f"https://raw.githubusercontent.com/game-icons/icons/{GAME_ICONS}/{slug}.svg"
            author, license, commit = slug.split("/")[0], "CC-BY-3.0", GAME_ICONS
            source = None
        else:
            provenance = f"https://raw.githubusercontent.com/lucide-icons/lucide/{LUCIDE}/icons/{key}.svg"
            author, license, commit = "Lucide Contributors", "ISC / aviso Feather MIT", LUCIDE
            source = None
        selected = ART/"SVG"/(key+".svg")
        if source is None and not args.offline and key not in {"necklace","clover-search","bullet-light","bullet-medium","bullet-heavy","shells","magazine"}:
            try:
                source = fetch(provenance).decode()
                source = replace_white_bg(source) if key in GAME else brawn(source).replace("currentColor", "#fff")
            except Exception:
                source = None
        if source is None:
            source, author, license, commit, provenance = original(key), "BREACH", "Original do projeto", None, None
        selected.write_text(source, encoding="utf-8")
        image = raster(source)
        image.save(ART/"Mestres"/(key+".png"))
        image.resize((96,96), Image.Resampling.LANCZOS).save(RUNTIME/(key+".png"))
        icons[key] = dict(author=author, license=license, url=provenance, version=commit,
                          sha256=hashlib.sha256(selected.read_bytes()).hexdigest(),
                          svg=selected.relative_to(ROOT).as_posix(), master=f"Art/BreachAssets/Mestres/{key}.png",
                          unreal=f"BreachVisuals/Icons/{key}.png",
                          modifications="Branco, margem 32 px e PNG RGBA")
    for name, url in {
        "Lucide-LICENSE.txt": f"https://raw.githubusercontent.com/lucide-icons/lucide/{LUCIDE}/LICENSE",
        "GameIcons-LICENSE.txt": f"https://raw.githubusercontent.com/game-icons/icons/{GAME_ICONS}/license.txt",
    }.items():
        if args.offline: continue
        try: (ART/"Licencas"/name).write_bytes(fetch(url))
        except Exception: pass

    models = []
    for id, (name, package) in actual.items():
        approved = wrows[id][1]
        alternatives = re.findall(r"https?[^)\s]+", approved)
        packs = re.findall(r"\b([ABC]) (?=[A-Z])", approved)
        models.append(dict(id=id, name=name, selection=approved, sourceUrls=alternatives+[ID_LINKS[x] for x in packs],
                           sourceAuthors=[PACK_AUTHORS[x] for x in packs], license=None, version=None,
                           modifications=[], unreal=package, status="provisorio", reason="Malha existente; fonte aprovada ainda não importada"))
    for id, (name, urls, proposed) in sorted(irows.items()):
        if id == "ITM-24":
            urls += ["https://sketchfab.com/3d-models/four-leaf-clover-026a8def069842c5be5749675afe53b6"]
        models.append(dict(id=id, name=name, sourceUrls=urls, indicatedLicense=proposed, license=None,
                           version=None, modifications=[], unreal=None, status="provisorio",
                           reason="Representação temporária do projeto; candidato externo ainda não importado"))
    ledger = {"iconUses": uses, "icons": icons, "models": models}
    (ART/"Manifesto.json").write_text(json.dumps(ledger, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")
    board = Image.new("RGB", (1000, ((len(uses)+9)//10)*96), "#161b20")
    draw = ImageDraw.Draw(board)
    for i, row in enumerate(uses):
        x,y = (i%10)*100, (i//10)*96
        image = Image.open(RUNTIME/(row["icon"]+".png")).convert("RGBA").resize((48,48))
        board.paste(image, (x+26,y+10), image)
        draw.text((x+5,y+65), row["id"].split(".")[-1][:15], fill="#e8ebed")
    board.save(ART/"Prancha.png")
    credits = ["# Créditos de assets", "", "Atribuições dos ícones efetivamente usados.", ""]
    for key,payload in sorted(icons.items()):
        if payload["url"]:
            credits.append(f'- {key} — {payload["author"]} · {payload["license"]} · [fonte]({payload["url"]})')
    (ART/"Creditos.md").write_text("\n".join(credits)+"\n",encoding="utf-8")
    assert all((ROOT/data["svg"]).is_file() and (ROOT/data["master"]).is_file() and
               (RUNTIME/(key+".png")).is_file() and data["license"] for key,data in icons.items())
    print(f"{len(uses)} uses, {len(icons)} unique icons, {len(models)} model entries")


if __name__ == "__main__":
    main()
