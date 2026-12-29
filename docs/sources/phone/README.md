# Phone controller notices for The Racing Project

The Mac app includes [third-party notices](../../../Content/Notices/Phone.txt), the Rust standard library copyright index and its linked licenses.
They are loose files so a player can read them without an Unreal archive tool.
The checked-in set is for the locked ARM64 build and its Rust toolchain.

Run `python3 Tools/Build/phone_notices.py` after building the Mac phone library to audit the release inputs offline.
The release audit needs Python 3.11 or later and the Rust documentation component.
Use `--output` with a fresh directory to prepare a new set for review before replacing `Content/Notices`.
Review the selected packages, file exceptions and digests in the script when changing the lockfile or building a release with a different Rust version.

These files supply missing notices from the exact revisions in the published crates.
The originals are [asn1-rs-impl](https://github.com/rusticata/asn1-rs/blob/a20e5f7319c896737ad0f2557037817b91ad854f/LICENSE-MIT), [httlib-huffman](https://github.com/xpepermint/httlib-rs/blob/b7e958aa0f7e0a9a10d8b31f1a782863e85542f8/LICENSE) and [wtransport and wtransport-proto](https://github.com/BiagioFesta/wtransport/blob/d022a6ad5f6260cb526e06d8ca42d09516ce6440/LICENSE-MIT).
For the room they are [iroh](https://github.com/n0-computer/iroh/blob/21eba9a79aacee3542db5ca2e820c8414e36f26f/LICENSE-MIT), [iroh-mdns-address-lookup](https://github.com/n0-computer/iroh-address-lookups/blob/0f5f547cc65514e4537d4e66f776319ea8e30a2e/LICENSE-MIT), [iroh-metrics-derive](https://github.com/n0-computer/iroh-metrics/blob/a9afb7cd49bb3804fffefec61647993851f9b8c8/LICENSE-MIT), [n0-error-macros](https://github.com/n0-computer/n0-error/blob/43c4be4c27ad4601b722ad2b97dc85b768756ac9/LICENSE-MIT) and [netwatch](https://github.com/n0-computer/net-tools/blob/900a2e64d244f21bbf0dfd610506d511fae5a45a/LICENSE-MIT).
The objc2 crates only shipped [an overview](https://github.com/madsmtm/objc2/blob/7b1abfd750a2cacaea71d6a56ecfb83cb7de560b/LICENSE.md), so [the MIT text their author added later](https://github.com/madsmtm/objc2/blob/ee9a7ada2131f5944b8750428e265c15632f2a19/LICENSE-MIT.txt) follows it.
The authors of acto and enum-assoc declare the MIT license in the manifest and publish no license file, so those two hold the standard text.
