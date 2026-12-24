"""Restore Nightspan's CC0 surface sets from verified ambientCG 4K and 2K JPG packs."""

import argparse
import filecmp
import hashlib
import shutil
import tempfile
import urllib.request
import zipfile
from pathlib import Path

OUTPUT = Path(__file__).resolve().parents[2] / "Content" / "SourceArt" / "Surfaces"
CACHE = Path.home() / "Library" / "Caches" / "RacingBuild" / "HD52"
PACKS = {
    "Asphalt": (
        "Asphalt025A_4K-JPG",
        "e441d060d769445d459581757a8b3fa0c8d240085c11bf356faad64107a2150a",
    ),
    "Concrete": (
        "Concrete046_4K-JPG",
        "ca5757af54176e96add5a5440efd9672885d6dee271070ccef496e64c3a9ce93",
    ),
    "FacadeA": (
        "Facade021A_4K-JPG",
        "d2992e3253b240ceafb8b7fd3b55b414335345c31d5093903ea981294d1535f4",
    ),
    "FacadeB": (
        "Facade011_4K-JPG",
        "e636daa9883a4e1099a0b962799a6ce8d1db56044a91b5a1d526b57e34184a74",
    ),
    "Metal": (
        "MetalPlates001_2K-JPG",
        "9e17012c7d2c735ac63d07255c1231a249d72eb13e931ef15d9e335abc39411d",
    ),
    "Marking": (
        "RoadLines004_2K-JPG",
        "eb64e72b75769d1e439fd443fd50ba830100cc3b4f5af909307b82a199727eb8",
    ),
    "Rock": (
        "Rock014_2K-JPG",
        "fffffcec32d6c62ae1a90c4e6acb63a948a3897c3c29ab23c3fb612c28267a3d",
    ),
}
MAPS = {"Color": "Color", "Normal": "NormalDX", "Roughness": "Roughness"}
# Height and cavity data are baked into companion material masks by AuthorCity.
HEIGHT_SURFACES = {"Concrete", "FacadeA", "FacadeB", "Metal", "Rock"}
AO_SURFACES = {"Rock", "FacadeA", "Asphalt"}
MAX_PACK_BYTES = 128 * 1024 * 1024
MAX_MAP_BYTES = 40_000_000


def verify(path: Path, digest: str) -> None:
    sha = hashlib.sha256()
    if path.stat().st_size > MAX_PACK_BYTES:
        raise ValueError(f"{path.name} exceeds the archive size limit")
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    if sha.hexdigest() != digest:
        raise ValueError(f"{path.name} failed SHA-256 verification")


def verified_pack(cache: Path, stem: str, digest: str) -> Path:
    asset = stem.split("_")[0]
    path = cache / f"{stem}.zip"
    for candidate in (path, cache / f"{asset}.zip"):
        if candidate.exists():
            verify(candidate, digest)
            return candidate

    request = urllib.request.Request(
        f"https://ambientcg.com/get?file={path.name}",
        headers={
            "User-Agent": "Nightspan/1.0 (surface preparation)",
            "Referer": f"https://ambientcg.com/view?id={asset}",
        },
    )
    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=cache) as folder:
        temp = Path(folder) / path.name
        with (
            urllib.request.urlopen(request, timeout=120) as source,
            temp.open("wb") as out,
        ):
            for chunk in iter(lambda: source.read(1024 * 1024), b""):
                if out.tell() + len(chunk) > MAX_PACK_BYTES:
                    raise ValueError(f"{path.name} exceeds the archive size limit")
                out.write(chunk)
        verify(temp, digest)
        temp.replace(path)
    return path


def prepare(cache: Path) -> None:
    # Verify the entire selection before replacing any source art.
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT.parent) as folder:
        for surface, (stem, digest) in PACKS.items():
            with zipfile.ZipFile(verified_pack(cache, stem, digest)) as pack:
                channels = MAPS.copy()
                if surface in HEIGHT_SURFACES:
                    channels["Height"] = "Displacement"
                if surface in AO_SURFACES:
                    channels["AO"] = "AmbientOcclusion"
                for suffix, channel in channels.items():
                    member = pack.getinfo(f"{stem}_{channel}.jpg")
                    if not 0 < member.file_size < MAX_MAP_BYTES:
                        raise ValueError(f"Invalid size for {member.filename}")
                    target = Path(folder) / f"{surface}_{suffix}.jpg"
                    with pack.open(member) as source, target.open("wb") as out:
                        shutil.copyfileobj(source, out)
            print(f"Verified {stem} for {surface}")

        OUTPUT.mkdir(exist_ok=True)
        for temp in Path(folder).iterdir():
            target = OUTPUT / temp.name
            if not target.exists() or not filecmp.cmp(target, temp, shallow=False):
                temp.replace(target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--cache",
        type=Path,
        default=CACHE,
        help="ZIP folder (missing packs are downloaded)",
    )
    try:
        prepare(parser.parse_args().cache)
    except (OSError, ValueError, zipfile.BadZipFile, KeyError) as error:
        parser.exit(1, f"Surface preparation failed: {error}\n")
