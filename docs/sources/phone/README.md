# Nightspan Phone notices

The Mac app includes [third-party notices](../../../Content/Notices/Phone.txt), the Rust standard library copyright index and its linked licenses.
They are loose files so a player can read them without an Unreal archive tool.
The checked-in set is for the locked ARM64 build and its Rust toolchain.

Run `python3 Tools/Build/phone_notices.py` after building the Mac phone library to audit the release inputs offline.
The release audit needs Python 3.11 or later and the Rust documentation component.
Use `--output` with a fresh directory to prepare a new set for review before replacing `Content/Notices`.
Review the selected packages, file exceptions and digests in the script when changing the lockfile or building a release with a different Rust version.

These files supply missing notices from the exact revisions in the published crates.
The originals are [asn1-rs-impl](https://github.com/rusticata/asn1-rs/blob/a20e5f7319c896737ad0f2557037817b91ad854f/LICENSE-MIT), [httlib-huffman](https://github.com/xpepermint/httlib-rs/blob/b7e958aa0f7e0a9a10d8b31f1a782863e85542f8/LICENSE) and [wtransport and wtransport-proto](https://github.com/BiagioFesta/wtransport/blob/d022a6ad5f6260cb526e06d8ca42d09516ce6440/LICENSE-MIT).
