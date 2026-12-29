"""Acquire the approved free Standard editions through their public download flow."""
from concurrent.futures import ThreadPoolExecutor
import json
from urllib.request import Request, build_opener
import fetch_models as sources

sources.ITCH.update({
    "ENV-01": ("https://quaternius.itch.io/modular-sci-fi-megakit",
               "Modular SciFi MegaKit[Standard].zip", "Quaternius"),
    "ENV-03": ("https://quaternius.itch.io/sci-fi-essentials-kit",
               "Sci-Fi Essentials Kit[Standard].zip", "Quaternius"),
})
with ThreadPoolExecutor(max_workers=2) as pool:
    result = dict(pool.map(sources.fetch, ("ENV-01", "ENV-03")))
try:
    browser = build_opener()
    api = Request("https://api.polyhaven.com/files/concrete_floor_02",
                  headers={"User-Agent": "BREACH environment asset pipeline/1.0"})
    with browser.open(api, timeout=20) as response:
        files = json.load(response)
    textures = {}
    for channel, key in (("diff", "Diffuse"), ("nor_gl", "nor_gl"), ("rough", "Rough")):
        file = files[key]["1k"]["jpg"]
        name = "Concrete_" + channel + ".jpg"
        textures[channel] = {"file": name, "sha256": sources.download(browser, file["url"], sources.CACHE/name)}
    result["ENV-04"] = dict(source="https://polyhaven.com/a/concrete_floor_02", author="Rob Tuytel",
                            license="CC0-1.0", textures=textures)
except (OSError, KeyError) as error:
    print("ENV-04:", error)
(sources.CACHE/"environment.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
