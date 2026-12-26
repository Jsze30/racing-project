"""Restore Nightspan's CC0 surface sets from verified ambientCG packs and Poly Haven maps."""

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
    "OldBrick": (
        "Bricks097_1K-JPG",
        "97b5df360161e48bcfed609aef361e8115b680ddc0aea4ad9321d4b00e222ad0",
    ),
    "Brick": (
        "Bricks059_1K-JPG",
        "847dd2e4932563bbb67fdc2bad3cc08db72d74b3e81d242f31b663d8a3ea744b",
    ),
    "PaintedBrick": (
        "Bricks060_1K-JPG",
        "e8dce6fd843fce863bd60aa118ae904d52cef020b4db7d343a2e389fc489ac6f",
    ),
    "Block": (
        "Bricks066_1K-JPG",
        "88d35b7a9cd0e2085918e68a31e79a0a71420749bf1bde07a7ede001f6572cdb",
    ),
    "Stone": (
        "Tiles141_1K-JPG",
        "6ee56eba21592b9c02c6ee78dd93c6b585b62a2558d143d53e19457c82379d52",
    ),
    "Tile": (
        "Tiles133A_1K-JPG",
        "6aeec8cbd589cbed2c08a5ed3fcc51c1a9d5f67e8cce8a2989cc93ea78a5a8e8",
    ),
    "Plaster": (
        "PaintedPlaster017_1K-JPG",
        "bae0380d82b6ccac8943b4980417cb3c9de5c896218339c108056f1dfb8e886c",
    ),
    "Cast": (
        "Concrete031_1K-JPG",
        "3068e551435d3cdae3942017799d8871b940c88ebfaf5c2b87376972ae448fd6",
    ),
    "Sheet": (
        "CorrugatedSteel005_1K-JPG",
        "4198faced790c75c551750d323ef384ea1ab353463b2067f44f8e5f5ff2d1a09",
    ),
    "Setts": (
        "PavingStones046_1K-JPG",
        "a479a3e8db7eea8f3e931850ccd41c0f31b1b6fceee9cbd4ac519c8fef4c0024",
    ),
    "Flags": (
        "PavingStones125A_1K-JPG",
        "7c7d0ec80b40031fc9912ad3b1c70f0cfcab8764d320ad33f1d6b49cf78ae3ae",
    ),
    "Slabs": (
        "PavingStones112_1K-JPG",
        "f0c566477cc4956986b5b0aac571023d84b5cf7928a533a30bf5128922c21fdb",
    ),
    "Pavers": (
        "PavingStones110_1K-JPG",
        "3265d775c7a84ac6fdc5c909baf0ef019cee58613a811af1b561b922277715f9",
    ),
    "Grass": (
        "Grass004_1K-JPG",
        "4b63495f459db8481f4d5144e4e9069345c81cf898cc71f2216f5dd3bb344469",
    ),
}
# Single maps from Poly Haven.
FILES = {
    "Crags_Color.jpg": (
        "aerial_rocks_02/aerial_rocks_02_diff_1k.jpg",
        "708373b2af7fd07ac8de1500556006aaf904c41a99985a849cacc78874f38eac",
    ),
    "Crags_Normal.jpg": (
        "aerial_rocks_02/aerial_rocks_02_nor_dx_1k.jpg",
        "eb3ead4a3334e27aa4222276a6b9f6ace0f4de5cbfc764d10e5bf0522d53ecaf",
    ),
}
MAPS = {"Color": "Color", "Normal": "NormalDX", "Roughness": "Roughness"}
# Height and cavity data are baked into companion material masks by AuthorCity.
HEIGHT_SURFACES = {"Concrete", "FacadeB", "Metal", "Rock"}
AO_SURFACES = {"Asphalt"}
MATTE_SURFACES = {"Grass", "Rock"}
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
    short = cache / f"{asset}.zip"
    if short.exists():
        verify(short, digest)
        return short
    return verified_file(
        cache / f"{stem}.zip",
        f"https://ambientcg.com/get?file={stem}.zip",
        f"https://ambientcg.com/view?id={asset}",
        digest,
    )


def verified_file(path: Path, url: str, page: str, digest: str) -> Path:
    if path.exists():
        verify(path, digest)
        return path

    request = urllib.request.Request(
        url,
        headers={
            "User-Agent": "Nightspan/1.0 (surface preparation)",
            "Referer": page,
        },
    )
    cache = path.parent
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
                if surface == "FacadeA":
                    del channels["Normal"]  # Only the light behind its windows is used.
                if surface in HEIGHT_SURFACES:
                    channels["Height"] = "Displacement"
                if surface in AO_SURFACES:
                    channels["AO"] = "AmbientOcclusion"
                if surface in MATTE_SURFACES:
                    del channels["Roughness"]
                for suffix, channel in channels.items():
                    member = pack.getinfo(f"{stem}_{channel}.jpg")
                    if not 0 < member.file_size < MAX_MAP_BYTES:
                        raise ValueError(f"Invalid size for {member.filename}")
                    target = Path(folder) / f"{surface}_{suffix}.jpg"
                    with pack.open(member) as source, target.open("wb") as out:
                        shutil.copyfileobj(source, out)
            print(f"Verified {stem} for {surface}")
        for name, (source, digest) in FILES.items():
            asset, file = source.split("/")
            path = verified_file(
                cache / file,
                f"https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/{source}",
                f"https://polyhaven.com/a/{asset}",
                digest,
            )
            shutil.copyfile(path, Path(folder) / name)
            print(f"Verified {file}")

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
