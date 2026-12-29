"""Record imported models, replace provisional thumbnails, and validate delivery."""
import hashlib
import io
import json
from pathlib import Path

from PIL import Image, ImageDraw
import resvg_py

root = Path.cwd()
art = root/"Art/BreachAssets"
runtime = root/"Content/BreachVisuals/Icons"
stage = root/"Saved/BreachAssetStage"
ledger = json.loads((art/"Manifesto.json").read_text(encoding="utf-8"))
imports = {r["id"]: r for r in json.loads((stage/"imported.json").read_text(encoding="utf-8"))}
sources = json.loads((root/"Saved/BreachAssetSources/downloads.json").read_text(encoding="utf-8"))


def exists_in_ue(ref):
    return ref and ref.startswith("/Game/") and (root/"Content"/(ref[6:].split(".")[0]+".uasset")).is_file()


credits = ["# Créditos de assets", "", "## Ícones", ""]
for key,row in ledger["icons"].items():
    if row["url"]:
        credits.append(f'- {key} — {row["author"]} · {row["license"]} · [fonte]({row["url"]})')
credits.extend(["", "## Modelos", ""])
for r in ledger["models"]:
    id = r["id"]
    candidate = imports.get(id)
    if id == "ITM-24":
        r["labels"] = {"pt-BR":"Cordão da Sorte","en":"Lucky Necklace"}
        r["descriptions"] = {"pt-BR":"Pesquise dois itens de uma vez.","en":"Search for two items at once."}
    if not candidate or not exists_in_ue(candidate["unreal"]):
        if id == "SM02":
            r.update(status="existente", reason="Vector personalizada preservada por decisão de arte",
                     license="Asset local preexistente; distribuição não reavaliada")
        else:
            r.update(status="provisorio", reason="Fonte congelada sem download ou licença confirmada; malha local preservada",
                     license="Asset local preexistente; distribuição não reavaliada")
        continue
    key = candidate["sourceKey"]
    provenance = sources.get(key) if key else None
    r.update(unreal=candidate["unreal"], modifications=candidate["modifications"])
    if provenance:
        r.update(status="integrado_sem_teste", reason=None, license=provenance["license"],
                 author=provenance["author"], version=provenance["sha256"], source=provenance["source"])
        credits.append(f'- {id} {r["name"]} — {provenance["author"]} · {provenance["license"]} · [fonte]({provenance["source"]})')
    else:
        r.update(status="provisorio", reason="Modelo original provisório. O candidato externo ainda está pendente.",
                 license="Original do projeto", author="BREACH", version=None)
    preview = stage/(id+".svg")
    if preview.is_file() and id in ledger["icons"]:
        vector = preview.read_bytes()
        (art/"SVG"/preview.name).write_bytes(vector)
        image = Image.open(io.BytesIO(resvg_py.svg_to_bytes(svg_string=vector.decode()))).convert("RGBA")
        image.save(art/"Mestres"/(id+".png"))
        image.resize((96,96), Image.Resampling.LANCZOS).save(runtime/(id+".png"))
        ledger["icons"][id].update(author=r["author"], license=r["license"], url=r.get("source"),
            version=r.get("version"), sha256=hashlib.sha256(vector).hexdigest(),
            modifications="Projeção ortográfica da malha importada; plano transparente")

active = {"hud.health","hud.armor","hud.ammo","hud.reserve","hud.reload","hud.level","hud.xp","hud.round","hud.luck",
          "interaction.search","interaction.double-search","interaction.searched","interaction.collect",
          "interaction.open","interaction.locked","interaction.mechanism","interaction.full","combat.hit",
          "combat.critical","combat.insufficient","combat.empty","combat.incompatible"}
for u in ledger["iconUses"]:
    if u["id"] in active or u["group"] in ("inventory","arsenal"):
        icon = ledger["icons"][u["icon"]]
        if u["group"] == "arsenal" and icon["url"] is None:
            u["status"] = "provisorio"
        else:
            u["status"] = "integrado_sem_teste"
    else:
        u["status"] = "catalogado_inativo"

assert len(ledger["iconUses"]) == len({row["id"] for row in ledger["iconUses"]}) == 147
assert len(ledger["models"]) == 69
assert len([r for r in ledger["models"] if r["id"].startswith("ITM-")]) == 24
for key,icon in ledger["icons"].items():
    assert icon["license"] and (root/icon["svg"]).is_file()
    with Image.open(root/icon["master"]) as image:
        assert image.size == (512,512) and image.mode == "RGBA"
        for size in (24,32,48):
            alpha = image.resize((size,size), Image.Resampling.LANCZOS).getchannel("A")
            assert alpha.getbbox() and alpha.getextrema()[0] == 0, key
    assert (runtime/(key+".png")).is_file()
assert all(exists_in_ue(r["unreal"]) for r in ledger["models"]), "Referência UE de modelo ausente"
board = Image.new("RGB", (1000, ((len(ledger["iconUses"])+9)//10)*96), "#161b20")
draw = ImageDraw.Draw(board)
for i,row in enumerate(ledger["iconUses"]):
    x,y = (i%10)*100,(i//10)*96
    image = Image.open(runtime/(row["icon"]+".png")).convert("RGBA").resize((48,48))
    board.paste(image,(x+26,y+10),image)
    draw.text((x+5,y+65),row["id"].split(".")[-1][:15],fill="#e8ebed")
board.save(art/"Prancha.png")
(art/"Creditos.md").write_text("\n".join(credits)+"\n",encoding="utf-8")
(art/"Manifesto.json").write_text(json.dumps(ledger,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
print(f'{len(ledger["iconUses"])} usos, {len(ledger["icons"])} imagens, ' +
      f'{sum(r["status"]=="integrado_sem_teste" for r in ledger["models"])} modelos licenciados e integrados')
