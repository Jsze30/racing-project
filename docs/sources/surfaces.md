# Nightspan surface textures

[ambientCG](https://docs.ambientcg.com/license/) releases these maps under [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/).
[Poly Haven](https://polyhaven.com/license) releases Crags under the same license.
Each of the 67 [surface JPEGs](../../Content/SourceArt/Surfaces/) is an unchanged file from the linked pack or page.
Use sRGB for `Color`, DirectX tangent space for `Normal` (the original `NormalDX`), and linear grayscale for `Roughness`, `Height` and `AO`.
The height and occlusion maps retain the source displacement and ambient occlusion channels.
The material build locates window apertures separately for each facade, so the room lighting stays inside the frames.
The shade and roughness of this rock hardly vary, so its material takes the shade from the height map and needs neither source map.
It lays Grass over the ground wherever its tint is green, and Crags over cliffs that are far away.
The road material adds wetness to Asphalt 025 A at runtime.
The last thirteen surfaces are nine walls and four pavings.
The material build divides each by its mean color and stacks them in one texture array, in the order of `Cover` in `NSMesh.h`.
Of Facade 021 A only the light behind its windows is used, the piers between them show one of the walls.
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
| OldBrick | [Bricks 097](https://ambientcg.com/view?id=Bricks097) | [1K JPG](https://ambientcg.com/get?file=Bricks097_1K-JPG.zip) | 1024 x 1024 |
| Brick | [Bricks 059](https://ambientcg.com/view?id=Bricks059) | [1K JPG](https://ambientcg.com/get?file=Bricks059_1K-JPG.zip) | 1024 x 1024 |
| PaintedBrick | [Bricks 060](https://ambientcg.com/view?id=Bricks060) | [1K JPG](https://ambientcg.com/get?file=Bricks060_1K-JPG.zip) | 1024 x 1024 |
| Block | [Bricks 066](https://ambientcg.com/view?id=Bricks066) | [1K JPG](https://ambientcg.com/get?file=Bricks066_1K-JPG.zip) | 1024 x 1024 |
| Stone | [Tiles 141](https://ambientcg.com/view?id=Tiles141) | [1K JPG](https://ambientcg.com/get?file=Tiles141_1K-JPG.zip) | 1024 x 1024 |
| Tile | [Tiles 133 A](https://ambientcg.com/view?id=Tiles133A) | [1K JPG](https://ambientcg.com/get?file=Tiles133A_1K-JPG.zip) | 1024 x 1024 |
| Plaster | [Painted Plaster 017](https://ambientcg.com/view?id=PaintedPlaster017) | [1K JPG](https://ambientcg.com/get?file=PaintedPlaster017_1K-JPG.zip) | 1024 x 1024 |
| Cast | [Concrete 031](https://ambientcg.com/view?id=Concrete031) | [1K JPG](https://ambientcg.com/get?file=Concrete031_1K-JPG.zip) | 1024 x 1024 |
| Sheet | [Corrugated Steel 005](https://ambientcg.com/view?id=CorrugatedSteel005) | [1K JPG](https://ambientcg.com/get?file=CorrugatedSteel005_1K-JPG.zip) | 1024 x 1024 |
| Setts | [Paving Stones 046](https://ambientcg.com/view?id=PavingStones046) | [1K JPG](https://ambientcg.com/get?file=PavingStones046_1K-JPG.zip) | 1024 x 1024 |
| Flags | [Paving Stones 125 A](https://ambientcg.com/view?id=PavingStones125A) | [1K JPG](https://ambientcg.com/get?file=PavingStones125A_1K-JPG.zip) | 1024 x 1024 |
| Slabs | [Paving Stones 112](https://ambientcg.com/view?id=PavingStones112) | [1K JPG](https://ambientcg.com/get?file=PavingStones112_1K-JPG.zip) | 1024 x 1024 |
| Pavers | [Paving Stones 110](https://ambientcg.com/view?id=PavingStones110) | [1K JPG](https://ambientcg.com/get?file=PavingStones110_1K-JPG.zip) | 1024 x 512 |
| Reference only | [Asphalt 025 C](https://ambientcg.com/view?id=Asphalt025C) | [1K JPG](https://ambientcg.com/get?file=Asphalt025C_1K-JPG.zip) | 1024 x 1024 |

## Reproduction

Run `python3 Tools/Build/prepare_surfaces.py` from the repository root to restore all 67 maps.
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
3a5b51dce8b672cbe022537d51c3cabf7af116d8e2e258e5da45b734fe02eca9  Block_Color.jpg
8058adb92d0648e0c091636e7a13837b6ed2a230dd31545e55db23097ea0e2a6  Block_Normal.jpg
aba34eacf347961cb3a606f80a52260c5b978b27451df8df6d99a57f6787be50  Block_Roughness.jpg
22b53ec9143b348ae26ed958cdfaa8977195c8daf534dc219f72dd10f2728e7a  Brick_Color.jpg
66025dcb4580b58af7ac4c920f58921b8b0679ac76781902cb839f238fb145e7  Brick_Normal.jpg
58b905709e5d42451ab5aede42b386ceb442a21f979bb308eff77336db712b84  Brick_Roughness.jpg
d374e274b7a000304e8530ad7171d534e7eb6b766c7a0038bfe8bd7e086d717e  Cast_Color.jpg
e0f949588512f56363a1c51926f13c219ceee95283e37423d15528b6090a563a  Cast_Normal.jpg
5abac59dab9370de6f80f659031e4d2478bffdaedc59696d37a84bcd12311ac2  Cast_Roughness.jpg
80ac114d8011ece4d5220c16405470509b69a8699c760ef8edd3e61948fde859  Concrete_Color.jpg
f25d3abbb1ab6860064a5bf1799ce7205e9e4b10f6c50be52cb0ccb1bbd3b046  Concrete_Height.jpg
6c6cec3f4f8cc9493df935b9a9b3f4e9a5ba0f0ef5d59266249f005b6b76f221  Concrete_Normal.jpg
b3a9f4a7220aeeee331b5db75570814db206cf048fb13144ae557f94cbd9b3ce  Concrete_Roughness.jpg
708373b2af7fd07ac8de1500556006aaf904c41a99985a849cacc78874f38eac  Crags_Color.jpg
eb3ead4a3334e27aa4222276a6b9f6ace0f4de5cbfc764d10e5bf0522d53ecaf  Crags_Normal.jpg
eedba05089be322f2264a420eb828694f0b38dd7e2a34f1937586eddb6187171  FacadeA_Color.jpg
4b0b3c9517dde6278b018149828e26ae9dc93a7d894d2ec371c3304f70dbed54  FacadeA_Roughness.jpg
49dd1b1cf3878b91cf13aa9157072c7010e2ceeb5b28f0755db85dfbddd82f9d  FacadeB_Color.jpg
f2baf392c6b5b437743615a1e67406bc8adb12cfb0969a87e8bdfa0ef2810767  FacadeB_Height.jpg
8c52f099edbac6295c906de4c549450d6c1299b3785f42e41cf3e89df9e0184a  FacadeB_Normal.jpg
3ff026b3dc4e5a2891996025e340ab3704d91b0dc469e1089a963a99470b076f  FacadeB_Roughness.jpg
7728af31f799e883743519e49d9e3d8d6ddac86162ec0d471643f6b2c5676b8c  Flags_Color.jpg
0388c689435c269c73b909d00047a25635eddae17bac8065ff8b42e11cfd1a45  Flags_Normal.jpg
4c00565971b0b13934f4fc7ba7cb470c89d88109fb08be17ff6d268efe36a9e6  Flags_Roughness.jpg
9e1c60da44b34a9738b1256ba827541f097dc583521b1d281e61b5f4b4217bc5  Grass_Color.jpg
c375ab178faa4df0b0e0b13dabc5594ab8e8e8220a9d40e8815ff8e602ec058c  Grass_Normal.jpg
b50aa604358a143a501dbbde9ba1dc6ad55337891b470bdff70277cfaee866a1  Marking_Color.jpg
3bdebbffe383263c0ce47c435456045537b7a743ce91ca34ac1c4d64a30b6adc  Marking_Normal.jpg
ca2212e8bff0225db4f0c67f5731a79a91e41ffac610076fad4698c34b15cc8f  Marking_Roughness.jpg
325fdcc47a50a2c4f343998bdee71ac78b7a1b3e0fd897075bb6b09ddd9d7a6b  Metal_Color.jpg
9ea3c7a61bcea751b174e9f547304b5e7625acc21df4f6a2a21fec11be7550af  Metal_Height.jpg
38963cf071882bd9ab2f364f0a581de546c5ea00565d4e879b93a88a64ebcd50  Metal_Normal.jpg
65993da123843a92e4b9b593d563511d280ed5df48f060d9f90d5080155e25c9  Metal_Roughness.jpg
218f7343091f1c0d9044fd642247d23dd322087271df1b45c8f51fdff91042dd  OldBrick_Color.jpg
18fce615c116cf0292a2cdf93d89352d341ffc99b2df6982c4e4ac6a55ef49bf  OldBrick_Normal.jpg
a629784339b79cff67079a34f313ec5de18b8b6eb478455ac9b8df09c615b37d  OldBrick_Roughness.jpg
d56a6900be43dc9d37c0725257a04ee4e0d3840efd53ad9bab82cc6897de8435  PaintedBrick_Color.jpg
bda612959bbe2396b5b0a2f2ab1a1c61720d6663934fc41117cc9017403b71a2  PaintedBrick_Normal.jpg
143f9c13813031150016ffdf6f771deb6f9c0852a4a28a143b8b8b575f00d22f  PaintedBrick_Roughness.jpg
ef5724b7637c149167d9d00222f7e2e3df17ebb65a54cbae553adde7971f7e2b  Pavers_Color.jpg
1747eba3fc58f92cee7ea830179b4710dea8c29178ea202646be83e0884519d7  Pavers_Normal.jpg
63f6b57210c5938c292c165aabb71ffdcd10fe961fbac796d9523ee980a6d92c  Pavers_Roughness.jpg
ed8a69a6437de9d41d2cf380f7e6a216232fc4754f256c3405985c857547ffef  Plaster_Color.jpg
d94a1d7db9bbd8f63e47a8379301c06c6e359d952d8ba9c538487b58fc6a9d5d  Plaster_Normal.jpg
a83ecc2ba5b9d80bb9a27381f3389ccdb20c77ef6358b92f3d11455403d651d8  Plaster_Roughness.jpg
6074c9f2407113be3c47f75bf18d1eff3e827aa07f0de4e62719ddca8aa7d125  Rock_Color.jpg
eba2e93087f5090de919fd6e5f9ec4505f4e3cfe60133a204ff1a7393126c264  Rock_Height.jpg
db36054624871adf69f01b6b5563cd7b8107661c736e9efe0fc9f863c09a67bc  Rock_Normal.jpg
342a049071ba62dc2d1792868752fc19f88cdb45f5858206da933034bba571c4  Setts_Color.jpg
fba1d7e295ee5906919c12195054c4ff2f6d128d76cfaf2ac8e4d05c4052bea9  Setts_Normal.jpg
c24eda1eb09198a23ab29a79ce4c1e335d9bb1eb8145ed368639ac78036e9365  Setts_Roughness.jpg
82d50f2081aa71ad6bbfe5733e94eeac228e9e9ddc8df1a9e3c801fa30342ca2  Sheet_Color.jpg
96e9bf9cc6fedfc757fd2977685e857c2f3d6556b5ce5978bdbe08f7ff8d387f  Sheet_Normal.jpg
35de527844a28ed21ece7888bed83ceb0592743e15897e68995af9b465bb12a9  Sheet_Roughness.jpg
e246deec461385baa047874cbe20b810d75e2d68e93684801af23cc9d0ec7bb8  Slabs_Color.jpg
f04d1e3a11057e2259c9cdf62e3c911832f2a2da41334b4a084703b878f568d3  Slabs_Normal.jpg
74b1647d9dfdb91d02f109df56a27d2f958b32e309339dea573a8e89d2648d0e  Slabs_Roughness.jpg
5ad047e2b23efe633ed4654d7dc5856988e7d643ca66a7b1e7aaa97093dc3294  Stone_Color.jpg
3412457e922c5434797968d8ca2ed727f947c1c6a5963320c430d28e14654880  Stone_Normal.jpg
174765746f9bc49f03d5989efdde4da1d490479e162a423bd0cb723d0682c624  Stone_Roughness.jpg
ad3012a58cb2ce65e488083003b4af8edbb9f1b2e21fefca883f8439841dc129  Tile_Color.jpg
76976971adfb0938785c239607c7d8c4142f28dc3a62c510585f1a1dee65cf7a  Tile_Normal.jpg
f66dac417d3c64c7084d92f9498fb6a23e1fcbac593c010c8cee39f14eb15c4d  Tile_Roughness.jpg
```
