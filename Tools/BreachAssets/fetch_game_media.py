"""Fetch selected Poly Haven PBR maps and individual licensed Sonniss effects."""
import io
import audioop
import json
from pathlib import Path
import shutil
from urllib.request import Request, urlopen
import zipfile
import wave

DEST = Path("Saved/BreachFreeAssets")
DEST.mkdir(parents=True, exist_ok=True)


def request(url, **headers):
    return urlopen(Request(url, headers={"User-Agent": "BREACH asset pipeline/1.0", **headers}), timeout=35)


class RemoteZip(io.RawIOBase):
    def __init__(self, url):
        self.url = url
        self.pos = 0
        with request(url, Range="bytes=0-0") as response:
            if response.status != 206:
                raise OSError("O servidor não oferece download parcial.")
            self.size = int(response.headers["Content-Range"].split("/")[-1])

    def tell(self):
        return self.pos

    def seek(self, offset, whence=0):
        self.pos = (0, self.pos, self.size)[whence] + offset
        return self.pos

    def read(self, length=-1):
        end = min(self.size, self.pos + length) if length >= 0 else self.size
        if end <= self.pos:
            return b""
        with request(self.url, Range=f"bytes={self.pos}-{end-1}") as response:
            if response.status != 206:
                raise OSError("O servidor ignorou o intervalo solicitado.")
            chunk = response.read()
        self.pos += len(chunk)
        return chunk


for slug, label in (("metal_plate_02", "RustSteel"), ("metal_plate", "TreadSteel")):
    if all((DEST / f"T_{label}_{channel}.jpg").exists() for channel in ("Color", "Normal", "Roughness")):
        continue
    with request(f"https://api.polyhaven.com/files/{slug}") as response:
        maps = {k.lower(): v for k, v in json.load(response).items()}
    for channel, aliases in {"Color": ("diff", "diffuse"), "Normal": ("nor_dx",), "Roughness": ("rough",)}.items():
        options = next(maps[key] for key in aliases if key in maps)["1k"]
        file = DEST / f"T_{label}_{channel}.jpg"
        if not file.exists():
            with request(options["jpg"]["url"]) as src, file.open("wb") as output:
                shutil.copyfileobj(src, output)

def cue(source, out, duration):
    with wave.open(str(source), "rb") as src:
        width, channels, rate = src.getsampwidth(), src.getnchannels(), src.getframerate()
        pcm = src.readframes(src.getnframes())
    if channels == 2:
        pcm = audioop.tomono(pcm, width, .5, .5)
    elif channels != 1:
        raise ValueError("Efeito com formato de canais não suportado")
    pcm = audioop.lin2lin(pcm, width, 2)
    pcm, _ = audioop.ratecv(pcm, 2, 1, rate, 48000, None)
    frame = 960 * 2
    peak = audioop.max(pcm, 2)
    start = next((i for i in range(0, len(pcm), frame)
                  if audioop.max(pcm[i:i+frame], 2) >= max(150, peak * .08)), 0)
    start = max(0, start - frame)
    pcm = pcm[start:start + int(48000 * duration) * 2]
    limit = max(1, audioop.max(pcm, 2))
    pcm = audioop.mul(pcm, 2, min(3.0, 24000 / limit))
    samples = pcm[-1920:]
    pcm = pcm[:-len(samples)] + b"".join(
        audioop.mul(samples[i:i+2], 2, 1 - i / len(samples)) for i in range(0, len(samples), 2))
    with wave.open(str(out), "wb") as dest:
        dest.setparams((1, 2, 48000, 0, "NONE", "not compressed"))
        dest.writeframes(pcm)


effects = (
    ("S_DoorSlide", "Sonniss.com-GDC2023-GameAudioBundle3of14.zip",
     "DOORMetl_Big Metal Gate Open Close 03_JSE_MM_Mono.wav"),
    ("S_CrateLatch", "Sonniss.com%20-%20GDC%202020%20-%20Game%20Audio%20Bundle%20Part1of14.zip",
     "Exterior Metal Door Gate Bolt Latch 7.wav"),
)
for name, filename, track in effects:
    try:
        original = DEST / f"{name}_Source.wav"
        if not original.exists():
            with zipfile.ZipFile(RemoteZip("https://downloads.sonniss.com/" + filename)) as archive:
                member = next(item for item in archive.namelist() if item.endswith("/" + track))
                original.write_bytes(archive.read(member))
        cue(original, DEST/f"{name}.wav", .80 if name == "S_DoorSlide" else .60)
        print(name, track, flush=True)
    except (OSError, ValueError, wave.Error, zipfile.BadZipFile, StopIteration) as error:
        print(name, error, flush=True)
