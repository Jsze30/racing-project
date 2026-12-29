# Lettering for The Racing Project

[Nightspan.ttf](../../Content/SourceArt/Type/Nightspan.ttf) is Jeremy Tribby's Barlow Semi Condensed SemiBold, upright weight 600.
Only the filename changed from [BarlowSemiCondensed-SemiBold.ttf](https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf) in [Google Fonts](https://github.com/google/fonts/tree/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/barlowsemicondensed).
Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow).
Include [OFL.txt](../../Content/SourceArt/Type/OFL.txt) with each distribution of the font and atlas to carry the copyright notice and SIL Open Font License 1.1.

The navigation arrows adapt the bold Arrow Up, Arrow Up Right, Arrow Bend Up Right and Arrow U Left Down, and the garage mark adapts the fill Garage, from [Phosphor Icons 2.1.1](https://www.npmjs.com/package/@phosphor-icons/core/v/2.1.1).
The game draws the centerlines of the arrows with the HUD canvas and mirrors the turn and fork for left turns.
The [MIT license](../../Content/SourceArt/Type/Phosphor-LICENSE.txt) accompanies the packaged game.

## Interface type

The instrument numerals and display face use [Space Grotesk](https://github.com/google/fonts/tree/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/spacegrotesk).
Labels and emphasized controls use [Manrope](https://github.com/google/fonts/tree/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/manrope).
Their [Space Grotesk license](../../Content/SourceArt/Type/SpaceGrotesk-OFL.txt) and [Manrope license](../../Content/SourceArt/Type/Manrope-OFL.txt) accompany the game and site.

Run `uv run Tools/Build/prepare_type.py` to check the pinned variable fonts and rebuild the static game faces, text advances and WOFF2 subsets.
The [type generator](../../Tools/Build/prepare_type.py) checks each input digest before creating any derived files.

## Rebuild

Run `uv run Tools/Build/letter_atlas.py` at the repository root.
The [generator](../../Tools/Build/letter_atlas.py) uses Pillow 12.2.0 with FreeType 2.14.3 and the bundled font.
It renders one glyph at a time at eight times the target resolution and averages coverage into [Letters.png](../../Content/SourceArt/Type/Letters.png), a 1024 x 768 RGB mask.
Read any channel as linear coverage, with white for ink and black for empty space.

[`Geo::text`](../../Source/Nightspan/Drive/NSMesh.cpp) addresses ASCII codes 0 through 127 in a 16 by 8 grid starting at the top left.
Controls, space and DEL are blank.
Each 64 x 96 cell has a baseline 74 pixels below the top and at least four clear pixels on every side.
A flat capital such as H spans 61 of the 96 pixels, so a sign needing 0.80 m capitals needs a quad about 1.26 m tall.

## SHA-256

| File | Digest |
| --- | --- |
| Nightspan.ttf | `bd299f4bc5b44d30be8d42e9bad3a5df7d66af1cd55d0ed72a8b8916360a1424` |
| OFL.txt | `186d750eb496a4c17a76385f82be6aea2ac1cf2de074a811d63786cf374ea73f` |
| Letters.png | `630424b9c58379ad3852885c4c899075d5734d71d6e90cae64f763645882a360` |
