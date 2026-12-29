"""Fetch only explicitly selected, public assets into the ignored source cache."""
import concurrent.futures
import hashlib
import http.cookiejar
import json
import re
import shutil
from pathlib import Path
from urllib.parse import urlencode
from urllib.request import Request, build_opener, HTTPCookieProcessor

CACHE = Path("Saved/BreachAssetSources")
CACHE.mkdir(parents=True, exist_ok=True)
ITCH = {
    "A": ("https://polyyai.itch.io/3d-low-poly-guns-pack", "3D_low_poly_guns_pack_low.zip", "Polyy.AI"),
    "B": ("https://chilly-durango.itch.io/low-poly-firearms", "Guns.blend", "Chilly Durango"),
    "C": ("https://drxwat.itch.io/melee-weapon-pack", "all_weapon.zip", "Frontend Pashtet"),
}
GRAB = {
    "ITM-01": "props/first-aid-kit", "ITM-07": "props/jerry-can", "ITM-09": "electronics/cpu",
    "ITM-13": "tools/flashlight", "ITM-20": "electronics/walkie-talkie",
    "ITM-21": "city/construction-barrier", "ITM-23": "electronics/multimeter",
    "ML03": "tools/sledgehammer", "ML07": "tools/circular-saw", "ML10": "tools/bolt-cutter",
}


def csrf(page):
    return re.search(r'name="csrf_token" value="([^"]+)', page)[1]


def post(browser, url, page, referer):
    request = Request(url, data=urlencode({"csrf_token": csrf(page)}).encode(),
                      headers={"Referer": referer, "X-Requested-With": "XMLHttpRequest"})
    with browser.open(request, timeout=25) as response:
        return json.load(response)


def download(browser, url, path):
    if not path.exists():
        partial = path.with_suffix(path.suffix+".partial")
        with browser.open(url, timeout=120) as response, partial.open("wb") as target:
            shutil.copyfileobj(response, target)
        partial.replace(path)
    with path.open("rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


def fetch(key):
    browser = build_opener(HTTPCookieProcessor(http.cookiejar.CookieJar()))
    try:
        if key in ITCH:
            url, wanted, author = ITCH[key]
            page = browser.open(url, timeout=20).read().decode()
            if not re.search(r"CC0|Creative Commons Zero", page, re.I):
                raise ValueError("CC0 não encontrada na página oficial")
            landing = post(browser, url+"/download_url", page, url)["url"]
            page = browser.open(landing, timeout=20).read().decode()
            uploads = re.findall(r'data-upload_id="(\d+)"[^>]*>.*?<strong class="name" title="([^"]+)"', page, re.S)
            upload = next(id for id,name in uploads if name.lower() == wanted.lower() or
                          (key == "A" and "low-poly lod" in name.lower()))
            info = post(browser, url+"/file/"+upload+"?source=view_game&as_props=1", page, landing)
            if info.get("errors") or info.get("lightbox") or not info.get("url"):
                raise ValueError("Download requer ação no site")
            target = CACHE / wanted
            digest = download(browser, info["url"], target)
        else:
            url = "https://grab3d.com/models/" + GRAB[key] + "/"
            author = "Grab3D"
            page = browser.open(url, timeout=20).read().decode()
            if not re.search(r"CC0|creativecommons.org/publicdomain/zero", page, re.I):
                raise ValueError("CC0 não encontrada na página oficial")
            direct = re.search(r'https://grab3d\.com/dl/[^"\s<>]+\.glb', page)[0]
            target = CACHE / (key+".glb")
            digest = download(browser, direct, target)
        result = dict(source=url, author=author, license="CC0-1.0", archive=target.name, sha256=digest)
    except Exception as error:
        result = {"blocked": f"{type(error).__name__}: arquivo/licença indisponível pelo fluxo público"}
    print(key, result, flush=True)
    return key, result


if __name__ == "__main__":
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        results = dict(pool.map(fetch, [*ITCH, *GRAB]))
    (CACHE/"downloads.json").write_text(json.dumps(results, ensure_ascii=False, indent=2), encoding="utf-8")
