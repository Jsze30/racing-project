"""Restore Nightspan's CC0 surface sets from verified ambientCG 1K JPG packs."""

import argparse
import hashlib
import io
import tempfile
import urllib.request
import zipfile
from pathlib import Path

OUTPUT = Path(__file__).resolve().parents[2] / "Content" / "SourceArt" / "Surfaces"
CACHE = Path.home() / "Library" / "Caches" / "RacingBuild" / "sources"
PACKS = {
    "Asphalt": ("Asphalt025A", "a007d81975030430efdfbb404cb66d211b946f5eccd1c5d08dcfe1b50511ba82"),
    "Concrete": ("Concrete046", "72bf4321acbb39ddbc3b786f5996813b2a3cede12efefb47955e97ea9668985b"),
    "FacadeA": ("Facade021A", "a428846f4f2716b46d9ebce7ddf5273d3a9729ddb1950daff55523f924efb4d7"),
    "FacadeB": ("Facade011", "9570707240c6229452b615d00f66b887996aae82ac2f783568d77eb8097bcd3a"),
    "Metal": ("MetalPlates001", "12b65ca3471b8c9695cf3363ea9a857e6ef1f402eece567b9cc89abbb5d48d89"),
    "Marking": ("RoadLines004", "c184693ed11f99040096be118e76f148a71b7a1fd16c5f4d46bd82197646e79a"),
    "Rock": ("Rock014", "998615eb214f7f43a7e9d47c32a4aa003b79ac66607af293426b3ae08a78e6b6"),
}
MAPS = {"Color": "Color", "Normal": "NormalDX", "Roughness": "Roughness"}
MAX_BYTES = 10 * 1024 * 1024


def verified_pack(cache: Path, asset: str, digest: str) -> bytes:
    filename = f"{asset}_1K-JPG.zip"
    path = cache / f"{asset}.zip"
    if not path.exists():
        path = cache / filename

    download = not path.exists()
    if download:
        request = urllib.request.Request(
            f"https://ambientcg.com/get?file={filename}",
            headers={
                "User-Agent": "Nightspan/1.0 (surface preparation)",
                "Referer": f"https://ambientcg.com/view?id={asset}",
            },
        )
        try:
            source = urllib.request.urlopen(request, timeout=60)
        except OSError as error:
            raise OSError(f"Could not download {filename}: {error}") from error
    else:
        source = path.open("rb")

    with source:
        data = source.read(MAX_BYTES + 1)
    if len(data) > MAX_BYTES or hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"{path.name} failed SHA-256 verification")

    if download:
        cache.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=cache) as folder:
            temp = Path(folder) / filename
            temp.write_bytes(data)
            temp.replace(path)
    return data


def prepare(cache: Path) -> None:
    # Verify the entire selection before replacing any source art.
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT.parent) as folder:
        for surface, (asset, digest) in PACKS.items():
            data = verified_pack(cache, asset, digest)
            with zipfile.ZipFile(io.BytesIO(data)) as pack:
                for suffix, channel in MAPS.items():
                    member = f"{asset}_1K-JPG_{channel}.jpg"
                    target = Path(folder) / f"{surface}_{suffix}.jpg"
                    target.write_bytes(pack.read(member))
            print(f"Verified {asset} for {surface}")

        OUTPUT.mkdir(exist_ok=True)
        for temp in Path(folder).iterdir():
            target = OUTPUT / temp.name
            if not target.exists() or target.read_bytes() != temp.read_bytes():
                temp.replace(target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--cache", type=Path, default=CACHE, help="ZIP folder (missing packs are downloaded)"
    )
    try:
        prepare(parser.parse_args().cache)
    except (OSError, ValueError, zipfile.BadZipFile, KeyError) as error:
        parser.exit(1, f"Surface preparation failed: {error}\n")
