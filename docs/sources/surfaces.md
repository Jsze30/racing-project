# Nightspan surface textures

[ambientCG](https://docs.ambientcg.com/license/) releases these maps under [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/).
[Poly Haven](https://polyhaven.com/license) releases Crags under the same license.
Each of the 33 [surface JPEGs](../../Content/SourceArt/Surfaces/) is an unchanged file from the linked pack or page.
Use sRGB for `Color`, DirectX tangent space for `Normal` (the original `NormalDX`), and linear grayscale for `Roughness`, `Height` and `AO`.
The height and occlusion maps retain the source displacement and ambient occlusion channels.
The material build locates window apertures separately for each facade, so the room lighting stays inside the frames.
The rock material lays Grass over the ground wherever its tint is green, and Crags over cliffs that are far away.
The road material adds wetness to Asphalt 025 A at runtime.
[RoadWear.h](../../Source/NightspanEditor/RoadWear.h) draws the tar, cracks, repairs and stains of the road from fixed numbers, so they need no source file.

| Surface | Source | ZIP | Width x height |
| --- | --- | --- | --- |
| Asphalt | [Asphalt 025 A](https://ambientcg.com/view?id=Asphalt025A) | [4K JPG](https://ambientcg.com/get?file=Asphalt025A_4K-JPG.zip) | 4096 x 4096 |
| Concrete | [Concrete 046](https://ambientcg.com/view?id=Concrete046) | [4K JPG](https://ambientcg.com/get?file=Concrete046_4K-JPG.zip) | 4096 x 4096 |
| FacadeA | [Facade 021 A](https://ambientcg.com/view?id=Facade021A) | [4K JPG](https://ambientcg.com/get?file=Facade021A_4K-JPG.zip) | 4096 x 4096 |
| FacadeB | [Facade 011](https://ambientcg.com/view?id=Facade011) | [4K JPG](https://ambientcg.com/get?file=Facade011_4K-JPG.zip) | 4096 x 4096 |
| Metal | [Metal Plates 001](https://ambientcg.com/view?id=MetalPlates001) | [2K JPG](https://ambientcg.com/get?file=MetalPlates001_2K-JPG.zip) | 2048 x 2048 |
| Marking | [Road Lines 004](https://ambientcg.com/view?id=RoadLines004) | [2K JPG](https://ambientcg.com/get?file=RoadLines004_2K-JPG.zip) | 512 x 2048 |
| Rock | [Rock 014](https://ambientcg.com/view?id=Rock014) | [2K JPG](https://ambientcg.com/get?file=Rock014_2K-JPG.zip) | 2048 x 2048 |
| Grass | [Grass 004](https://ambientcg.com/view?id=Grass004) | [1K JPG](https://ambientcg.com/get?file=Grass004_1K-JPG.zip) | 1024 x 1024 |
| Crags | [Aerial Rocks 02](https://polyhaven.com/a/aerial_rocks_02) by Rob Tuytel | [Color](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/aerial_rocks_02/aerial_rocks_02_diff_1k.jpg), [normal](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/aerial_rocks_02/aerial_rocks_02_nor_dx_1k.jpg) | 1024 x 1024 |
| Reference only | [Asphalt 025 C](https://ambientcg.com/view?id=Asphalt025C) | [1K JPG](https://ambientcg.com/get?file=Asphalt025C_1K-JPG.zip) | 1024 x 1024 |

## Reproduction

Run `python3 Tools/Build/prepare_surfaces.py` from the repository root to restore all 33 maps.
The default cache is `~/Library/Caches/RacingBuild/HD52`.
Use `--cache DIRECTORY` for another folder containing the linked packs under their original names or short names such as `Asphalt025A.zip`.
The [script](../../Tools/Build/prepare_surfaces.py) downloads missing files and verifies each pinned SHA-256 value before replacing any textures.
The reference ZIP has SHA-256 `5a21213be4892b152c544ac20d2ee376fd6d332257ab4572920a459b9c4042e0` and is excluded from the build.

## JPEG SHA-256

```text
c54c039573e1afde9b489ce633eb61ea628aecae2e7f9845b40e79339f317468  Asphalt_AO.jpg
22c4516bab7d976c7cb4e02787183246abf27fc93f84da9e2d4f9b118be6dde5  Asphalt_Color.jpg
c544ec2ddda6b4f0f83b152f3ff12b7a2033e4ea7ca0f2ab743430efcfdab49a  Asphalt_Normal.jpg
78a0e4964d40bb53660d496680320836532f18a2181b46972ec4bb47d527dacb  Asphalt_Roughness.jpg
80ac114d8011ece4d5220c16405470509b69a8699c760ef8edd3e61948fde859  Concrete_Color.jpg
f25d3abbb1ab6860064a5bf1799ce7205e9e4b10f6c50be52cb0ccb1bbd3b046  Concrete_Height.jpg
6c6cec3f4f8cc9493df935b9a9b3f4e9a5ba0f0ef5d59266249f005b6b76f221  Concrete_Normal.jpg
b3a9f4a7220aeeee331b5db75570814db206cf048fb13144ae557f94cbd9b3ce  Concrete_Roughness.jpg
708373b2af7fd07ac8de1500556006aaf904c41a99985a849cacc78874f38eac  Crags_Color.jpg
eb3ead4a3334e27aa4222276a6b9f6ace0f4de5cbfc764d10e5bf0522d53ecaf  Crags_Normal.jpg
1354f40297850fafb2f4d57a882a956a083ccdcb85830b0b04ac7627a92dbc1b  FacadeA_AO.jpg
eedba05089be322f2264a420eb828694f0b38dd7e2a34f1937586eddb6187171  FacadeA_Color.jpg
1e68f874be1034f8495587e2b1bd668f3a46e0d1415e3667b185124baf4429ed  FacadeA_Height.jpg
2876e43ab61fb8ad16bba6cb41b992239312edb61ad40675a3bdca854e19d5c3  FacadeA_Normal.jpg
4b0b3c9517dde6278b018149828e26ae9dc93a7d894d2ec371c3304f70dbed54  FacadeA_Roughness.jpg
49dd1b1cf3878b91cf13aa9157072c7010e2ceeb5b28f0755db85dfbddd82f9d  FacadeB_Color.jpg
f2baf392c6b5b437743615a1e67406bc8adb12cfb0969a87e8bdfa0ef2810767  FacadeB_Height.jpg
8c52f099edbac6295c906de4c549450d6c1299b3785f42e41cf3e89df9e0184a  FacadeB_Normal.jpg
3ff026b3dc4e5a2891996025e340ab3704d91b0dc469e1089a963a99470b076f  FacadeB_Roughness.jpg
9e1c60da44b34a9738b1256ba827541f097dc583521b1d281e61b5f4b4217bc5  Grass_Color.jpg
c375ab178faa4df0b0e0b13dabc5594ab8e8e8220a9d40e8815ff8e602ec058c  Grass_Normal.jpg
b50aa604358a143a501dbbde9ba1dc6ad55337891b470bdff70277cfaee866a1  Marking_Color.jpg
3bdebbffe383263c0ce47c435456045537b7a743ce91ca34ac1c4d64a30b6adc  Marking_Normal.jpg
ca2212e8bff0225db4f0c67f5731a79a91e41ffac610076fad4698c34b15cc8f  Marking_Roughness.jpg
325fdcc47a50a2c4f343998bdee71ac78b7a1b3e0fd897075bb6b09ddd9d7a6b  Metal_Color.jpg
9ea3c7a61bcea751b174e9f547304b5e7625acc21df4f6a2a21fec11be7550af  Metal_Height.jpg
38963cf071882bd9ab2f364f0a581de546c5ea00565d4e879b93a88a64ebcd50  Metal_Normal.jpg
65993da123843a92e4b9b593d563511d280ed5df48f060d9f90d5080155e25c9  Metal_Roughness.jpg
b574150ceffb1f16cfe8233e2360ae68da1399e5588f65da04ad870cde69b774  Rock_AO.jpg
6074c9f2407113be3c47f75bf18d1eff3e827aa07f0de4e62719ddca8aa7d125  Rock_Color.jpg
eba2e93087f5090de919fd6e5f9ec4505f4e3cfe60133a204ff1a7393126c264  Rock_Height.jpg
db36054624871adf69f01b6b5563cd7b8107661c736e9efe0fc9f863c09a67bc  Rock_Normal.jpg
ff16892446a7924c673c89f9fd0d39a121dc7c27a48eaf2dbab2164e5c5a2149  Rock_Roughness.jpg
```
