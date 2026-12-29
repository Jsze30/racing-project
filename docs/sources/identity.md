# The Racing Project app and site icons

All seven icons use original 1100 × 1100 screenshots from The Racing Project.
Helix Center is the default Mac icon and the fixed browser tab icon.
Players can choose any of the seven for the app.

| Gallery | Scene | Capture | Original PNG |
| ---: | --- | ---: | --- |
| 53 | Helix Center | 203 | [TheRacingProject.png](../../Content/SourceArt/Identity/TheRacingProject.png) |
| 1 | Crown Gallery | 21 | [1.png](../../Content/SourceArt/Identity/1.png) |
| 21 | Bay Lights | 111 | [21.png](../../Content/SourceArt/Identity/21.png) |
| 29 | Bridge Gold | 103 | [29.png](../../Content/SourceArt/Identity/29.png) |
| 32 | Starting Grid | 115 | [32.png](../../Content/SourceArt/Identity/32.png) |
| 46 | Sounding Bridge | 213 | [46.png](../../Content/SourceArt/Identity/46.png) |
| 54 | Skyport Center | 204 | [54.png](../../Content/SourceArt/Identity/54.png) |

The Mac build runs [the icon generator](../../Tools/Build/prepare_icon.swift) automatically.
`Tools/Build/mac.sh Icon` rebuilds the Xcode catalog, [site icon](../../Site/icon.png) and 1024 px app icons in `Content/AppIcons/` when needed.
Each app icon uses its gallery number as the filename.
