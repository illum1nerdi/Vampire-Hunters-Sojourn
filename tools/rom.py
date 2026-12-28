"""Reads the player's own ROM file, by itself or in a zip file, and says which release it is."""
import hashlib
import pathlib
import zipfile
from dataclasses import dataclass

# SHA-1 of everything after the 16-byte header
RELEASES = {
    "2447d6133573f7ed2cc49dc95b3130427bd4dc35": "usa",
    "d3f455a15a5b21ea663a1e48af352e55818fe89d": "europe",
}


@dataclass
class Rom:
    release: str
    prg: bytes
    chr: bytes


def parse(data):
    if data[:4] != b"NES\x1a":
        return None
    release = RELEASES.get(hashlib.sha1(data[16:]).hexdigest())
    if not release:
        return None
    split = 16 + data[4] * 0x4000
    return Rom(release, data[16:split], data[split:])


def images(path):
    path = pathlib.Path(path)
    if path.suffix.lower() == ".zip":
        with zipfile.ZipFile(path) as z:
            yield from (z.read(n) for n in z.namelist() if n.lower().endswith(".nes"))
    elif path.suffix.lower() == ".nes":
        yield path.read_bytes()


def load(path):
    for image in images(path):
        rom = parse(image)
        if rom:
            return rom
    raise SystemExit(f"{path}: not an unmodified USA or European release")


def find(folder):
    """Every release in a folder, by name."""
    found = {}
    for path in sorted(pathlib.Path(folder).iterdir()):
        for image in images(path):
            rom = parse(image)
            if rom:
                found.setdefault(rom.release, rom)
    return found
