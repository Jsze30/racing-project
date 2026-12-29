#!/usr/bin/env python3
"""Collect Phone notices offline from the repository root with Python 3.11+.

Run after the locked Mac build, with the same Cargo, rustc and default features.
Supply --output DIR to publish a fresh directory, or omit it for an audit.
The supplements directory holds the reviewed UTF-8 documents below and
SHA256SUMS in shasum -a 256 format, with plain filenames. One document may
contain multiple notices, and crates of one project can share a document.
Review the selected packages, header exceptions and pins on dependency updates.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import tarfile
import tempfile
import tomllib
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

MANIFEST = Path("Source/Phone/Cargo.toml")
TARGET = "aarch64-apple-darwin"
REGISTRY = "registry+https://github.com/rust-lang/crates.io-index"
LOCK_HASH = "746bd5a1f97e757ff62ea37e60d869240b88f1750b95571edac5a34c32533152"
INVENTORY_HASH = "bb311bb409a8ce56cb022b013ea82bc7fd0a797c3ecfd710c75bf6593b0203f0"
RUST_COMMIT = "58cf8f9c35b355199727627d07ae34a4e2846d67"
RUST_DOCS_HASH = "086590fb484d41b2bdc89294ddd06a9be920422ac469c48368293dea166cc90a"
WTRANSPORT = ("wtransport-0.7.2.txt", "d022a6ad5f6260cb526e06d8ca42d09516ce6440")
IROH = ("iroh-1.7.0.txt", "21eba9a79aacee3542db5ca2e820c8414e36f26f")
EXTERNAL = {
    "wtransport-0.7.2": WTRANSPORT,
    "wtransport-proto-0.7.2": WTRANSPORT,
    "httlib-huffman-0.3.4": ("httlib-huffman-0.3.4.txt", "b7e958aa0f7e0a9a10d8b31f1a782863e85542f8"),
    "asn1-rs-impl-0.2.0": ("asn1-rs-impl-0.2.0.txt", "a20e5f7319c896737ad0f2557037817b91ad854f"),
    "acto-0.8.2": ("acto-0.8.2.txt", "bfe9c1411ac70998521b4eac52dae96b78c485e5"),
    "enum-assoc-1.5.0": ("enum-assoc-1.5.0.txt", "495d2f25a34ae94f866e91a5538871915d97e82c"),
    "iroh-base-1.7.0": IROH,
    "iroh-dns-1.7.0": IROH,
    "iroh-mdns-address-lookup-0.6.1": (
        "iroh-mdns-address-lookup-0.6.1.txt",
        "0f5f547cc65514e4537d4e66f776319ea8e30a2e",
    ),
    "iroh-metrics-derive-1.0.1": (
        "iroh-metrics-derive-1.0.1.txt",
        "a9afb7cd49bb3804fffefec61647993851f9b8c8",
    ),
    "n0-error-macros-1.0.3": ("n0-error-macros-1.0.3.txt", "43c4be4c27ad4601b722ad2b97dc85b768756ac9"),
    "netwatch-0.20.3": ("netwatch-0.20.3.txt", "900a2e64d244f21bbf0dfd610506d511fae5a45a"),
    "block2-0.6.2": ("objc2.txt", "b4167b582b2f75f9a1be75495c41b765344fd03c"),
    "dispatch2-0.3.1": ("objc2.txt", "8852b424193ca41602281b3d7540d7c8ed51e49a"),
    "objc2-0.6.5": ("objc2.txt", "d7d2fa23ceaa5e6096c923b081040e5d81b3b9df"),
    "objc2-core-foundation-0.3.2": ("objc2.txt", "7b1abfd750a2cacaea71d6a56ecfb83cb7de560b"),
    "objc2-encode-4.1.0": ("objc2.txt", "8d214f5477365ffcbcbb7de058c86ed9a518efb7"),
    "objc2-system-configuration-0.3.2": ("objc2.txt", "7b1abfd750a2cacaea71d6a56ecfb83cb7de560b"),
}
NOTICE = re.compile(
    r"(?:LICEN[CS]E|COPYING|COPYRIGHT|NOTICES?|UNLICENSE|THIRD_PARTY)(?:[._-].*)?", re.IGNORECASE
)
MARKER = re.compile(
    rb"\bcopyright\b|permission (?:is hereby|to use)|SPDX-License-Identifier", re.IGNORECASE
)
COMMENT = re.compile(rb"\s*(?://(?![!/])|[#@](?=\s|$))")
SOURCES = {".rs", ".c", ".h", ".inl", ".pl", ".S", ".sh", ".toml", ".orig", ".txt"}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def run(*args):
    return subprocess.check_output(args, text=True, env={**os.environ, "RUSTUP_AUTO_INSTALL": "0"})


def packages():
    lock = MANIFEST.with_suffix(".lock").read_bytes()
    require(sha256(lock).hexdigest() == LOCK_HASH, "Cargo.lock changed. Review Phone notices.")
    checksums = {
        (p["name"], p["version"]): p["checksum"]
        for p in tomllib.loads(lock.decode())["package"]
        if p.get("source") == REGISTRY
    }
    flags = ("--manifest-path", MANIFEST, "--frozen")
    metadata = json.loads(
        run("cargo", "metadata", *flags, "--format-version", "1", "--filter-platform", TARGET)
    )
    # Filtered metadata can include inactive optional dependencies.
    tree = run(
        "cargo",
        "tree",
        *flags,
        "--target",
        TARGET,
        "--edges",
        "normal,build",
        "--prefix",
        "none",
        "--format",
        "{p}",
        "--no-dedupe",
    ).splitlines()
    root = metadata["resolve"]["root"]
    local = next(p for p in metadata["packages"] if p["id"] == root)
    require(tree[0].startswith(f"{local['name']} v{local['version']} ("), "Unexpected Cargo root")
    selected = {label.removesuffix(" (proc-macro)") for label in tree[1:]}
    result = {}
    for pkg in metadata["packages"]:
        name, version = pkg["name"], pkg["version"]
        label = f"{name} v{version}"
        if label in selected:
            require(pkg["source"] == REGISTRY and label not in result, f"Ambiguous source for {label}")
            require(pkg["license"], f"Missing license declaration for {label}")
            result[label] = (pkg, checksums[name, version])
    require(result.keys() == selected and len(selected) == 282, "Review changed Mac dependency tree")
    return [result[label] for label in sorted(result)]


def headers(crate, path, data):
    # Preserve original comment markers, whitespace and complete attribution blocks.
    if not MARKER.search(data):
        return
    lines = data.splitlines(keepends=True)
    if crate == "qrcodegen-1.8.0" and path == "src/lib.rs":
        yield 1, 22, b"".join(lines[:22])
        return
    if crate == "minimal-lexical-0.2.1" and path == "src/libm.rs":
        for start, end in [(10, 23), (372, 385)]:
            yield start, end, b"".join(lines[start - 1 : end])
        return
    if data.startswith(b"/* Copyright"):
        end = next(i + 1 for i, line in enumerate(lines) if b"*/" in line)
        yield 1, end, b"".join(lines[:end])
        return
    i = 0
    while i < len(lines):
        if not COMMENT.match(lines[i]):
            i += 1
            continue
        start = i
        while i < len(lines) and COMMENT.match(lines[i]):
            i += 1
        block = b"".join(lines[start:i])
        if block.startswith(b"# Copyright") and b"# file name:" in block:
            # ICU test data repeats the same two-line notice before generator metadata.
            yield start + 1, start + 2, b"".join(lines[start : start + 2])
        elif MARKER.search(block):
            yield start + 1, i, block


def crate_notices(pkg, checksum):
    crate = f"{pkg['name']}-{pkg['version']}"
    src = Path(pkg["manifest_path"]).parent
    cache = src.parents[2] / "cache" / src.parent.name / f"{crate}.crate"
    notices = {}
    revision = None
    with cache.open("rb") as stream:
        require(sha256(stream.read()).hexdigest() == checksum, f"Archive checksum mismatch for {crate}")
        stream.seek(0)
        with tarfile.open(fileobj=stream, mode="r:gz") as archive:
            for entry in archive:
                if not entry.isfile():
                    continue
                path = Path(entry.name).relative_to(crate).as_posix()
                full = bool(NOTICE.fullmatch(Path(path).name)) or path == pkg["license_file"]
                if not full and Path(path).suffix not in SOURCES and path != ".cargo_vcs_info.json":
                    continue
                data = archive.extractfile(entry).read()
                if path == ".cargo_vcs_info.json":
                    revision = json.loads(data)["git"]["sha1"]
                elif full:
                    notices[path] = data
                else:
                    for start, end, text in headers(crate, path, data):
                        notices[f"{path}:{start}-{end}"] = text
                if full or path in (".cargo_vcs_info.json", "Cargo.toml") or MARKER.search(data):
                    require((src / path).read_bytes() == data, f"Unpacked notice differs in {crate}/{path}")
    if crate in EXTERNAL:
        require(revision == EXTERNAL[crate][1] and not notices, f"Review exception for {crate}")
    else:
        require(
            any(":" not in p for p in notices) or "src/lib.rs:1-22" in notices,
            f"No full notice for {crate}",
        )
    return notices


def supplements(folder):
    expected = {filename for filename, revision in EXTERNAL.values()}
    sums = folder / "SHA256SUMS"
    missing = sorted(name for name in expected | {sums.name} if not (folder / name).is_file())
    if missing:
        return {}, missing
    hashes = {}
    for line in sums.read_text(encoding="utf-8").splitlines():
        digest, name = line.split()
        require(name in expected and name not in hashes, f"Unexpected supplement entry {name}")
        hashes[name] = digest
    require(hashes.keys() == expected, "Incomplete supplement SHA256SUMS")
    result = {}
    for name, digest in hashes.items():
        text = (folder / name).read_bytes()
        require(sha256(text).hexdigest() == digest, f"Review changed supplement {name}")
        words = b" ".join(text.lower().split())
        mit = all(
            part in words
            for part in (
                b"permission is hereby granted",
                b"copyright",
                b"substantial portions",
                b"in no event",
            )
        )
        apache = all(
            part in words for part in (b"apache license", b"version 2.0", b"end of terms and conditions")
        )
        require(
            mit or (apache and not name.startswith("httlib-huffman-")), f"Check full license text in {name}"
        )
        result[name] = text
    return result, []


def rust_documents():
    compiler = os.environ.get("RUSTC") or "rustc"
    version = run(compiler, "-vV").splitlines()
    require(
        f"host: {TARGET}" in version and f"commit-hash: {RUST_COMMIT}" in version,
        "Review notices for changed Rust toolchain",
    )
    docs = Path(run(compiler, "--print", "sysroot").strip()) / "share/doc/rust"
    paths = [docs / "COPYRIGHT-library.html", *sorted((docs / "licenses").glob("*.txt"))]
    files = {path.relative_to(docs).as_posix(): path.read_bytes() for path in paths}
    digest = sha256()
    for name, data in files.items():
        digest.update(name.encode() + b"\0" + sha256(data).digest())
    require(digest.hexdigest() == RUST_DOCS_HASH, "Rust library documentation changed or incomplete")
    return files


def collect(folder):
    extra, missing = supplements(folder)
    documents = rust_documents()
    index = [
        "The Racing Project Phone | Third-party notices",
        "",
        f"Cargo dependencies for {TARGET}, including build tools and procedural macros.",
        "Rust standard library notices are in COPYRIGHT-library.html and licenses/.",
        "",
    ]
    texts = defaultdict(lambda: defaultdict(list))
    ids = {}
    inventory = sha256()
    seen = set()
    count = 0
    for pkg, checksum in packages():
        crate = f"{pkg['name']}-{pkg['version']}"
        notices = crate_notices(pkg, checksum)
        inventory.update(f"{crate}\t{checksum}\t{pkg['license']}\n".encode())
        for source, data in sorted(notices.items()):
            inventory.update(source.encode() + b"\0" + sha256(data).digest())
        if crate in EXTERNAL:
            seen.add(crate)
            filename, revision = EXTERNAL[crate]
            if filename in extra:
                notices[f"{pkg['repository']} @ {revision} ({filename})"] = extra[filename]
        refs = set()
        for source, text in sorted(notices.items()):
            require(text.strip(), f"Empty notice for {crate}/{source}")
            refs.add(ids.setdefault(text, len(ids) + 1))
            texts[text][crate].append(source)
        count += len(notices)
        numbers = ", ".join(f"[{n}]" for n in sorted(refs)) or "[missing]"
        index.append(f"{crate} | {pkg['license']} | {numbers}")
    require(seen == EXTERNAL.keys(), "Stale supplement list")
    require(
        inventory.hexdigest() == INVENTORY_HASH, f"Review changed notice inventory {inventory.hexdigest()}"
    )
    for text, owners in texts.items():
        index.extend(["", "=" * 72, f"[{ids[text]}]"])
        for crate, sources in owners.items():
            index.append(f"{crate} | {', '.join(sources)}")
        index.extend(["", text.decode("utf-8")])
    documents["Phone.txt"] = ("\n".join(index) + "\n").encode()
    for name, data in documents.items():
        data.decode("utf-8")
        require(
            not re.search(rb"/Users/|/home/|/private/|/Volumes/|/var/folders/|file://|\x00", data),
            f"Unexpected local reference or binary content in {name}",
        )
    print(
        f"{count} notice references, {len(texts)} distinct texts, {len(documents) - 1} Rust documents",
        flush=True,
    )
    require(not missing, "Missing reviewed inputs: " + ", ".join(missing))
    return documents


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--supplements", type=Path, default=Path("docs/sources/phone"))
    parser.add_argument("--output", type=Path, help="Fresh release directory. Omit for audit only.")
    args = parser.parse_args()
    documents = collect(args.supplements)
    if args.output and args.output.exists() and any(args.output.iterdir()):
        existing = {p.relative_to(args.output).as_posix() for p in args.output.rglob("*") if p.is_file()}
        require(
            existing == documents.keys()
            and all((args.output / n).read_bytes() == data for n, data in documents.items()),
            "Output differs. Supply a fresh directory.",
        )
    elif args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
            for name, data in documents.items():
                path = Path(temp) / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            Path(temp).chmod(0o755)
            Path(temp).rename(args.output)
    else:
        folder = Path("Content/Notices")
        actual = {p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()}
        require(actual == documents.keys(), "Release notice list is stale")
        for name, data in documents.items():
            require((folder / name).read_bytes() == data, f"Release notice differs: {name}")
    for name, data in documents.items():
        print(f"{sha256(data).hexdigest()}  {name}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, tarfile.TarError, subprocess.CalledProcessError) as error:
        sys.exit(f"Phone notices: {error}")
