# Port Sable foliage

The [foliage sheet](../../Content/SourceArt/Surfaces/Foliage.png) holds 16 pictures of plants in four rows of four, and [a second sheet](../../Content/SourceArt/Surfaces/Foliage_Normal.png) holds their relief as a DirectX normal map.
Both are drawn from the plant models below, which [Poly Haven](https://polyhaven.com/license) releases under [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/).
The blossom is modelled by the [script](../../Tools/Build/foliage_sheet.py) itself.
`Picture` in [NSMesh.h](../../Source/Nightspan/Drive/NSMesh.h) names the pictures for the game, which bends them over crowns, hedges and fir limbs with a two-sided masked material.

| Row | Pictures | Model |
| --- | --- | --- |
| 1 | Leafy branches A, B and the airy D | [Tree Small 02](https://polyhaven.com/a/tree_small_02) by Rico Cilliers |
| 1 | Leafy branch C with small leaves | [Island Tree 02](https://polyhaven.com/a/island_tree_02) by Rob Tuytel and Rico Cilliers |
| 2 | Blossom A and B | Leaves of Tree Small 02 |
| 2 | Fir limbs A and B from above | [Fir Sapling Medium](https://polyhaven.com/a/fir_sapling_medium) by Rob Tuytel and Rico Cilliers |
| 3 | Bushes A and B | [Shrub 04](https://polyhaven.com/a/shrub_04) by Rico Cilliers |
| 3 | Grass and flowering weeds | [Grass Medium 01](https://polyhaven.com/a/grass_medium_01) by Rob Tuytel and Rico Cilliers |
| 4 | Whole crowns A and B | Tree Small 02 and Island Tree 02 |
| 4 | Whole firs A and B | Fir Sapling Medium |

## Reproduction

Download the 2K Blender version of the five models, each into a folder with its name and with its `textures` folder beside the `.blend` file.
Then draw the 16 pictures and put them together with Blender 4 or newer:

```text
blender -b -Y --python Tools/Build/foliage_sheet.py -- MODELS OUT leafA leafB leafC leafD bloomA bloomB firA firB shrubA shrubB grass weeds crownA crownB spruceA spruceB
blender -b -Y --python Tools/Build/foliage_sheet.py -- MODELS OUT sheet
```

## SHA-256

```text
c8a6482dc86ad0d9c37d53334ffa29c59214b79d4d3b35a85fc3649dcf447890  island_tree_02.blend
3c28e4ebded582d6539afeac7e5ccce6cb950830a94f1fe38135a45264145de5  tree_small_02.blend
37066f18c0d2e8d801e9441f6dad3182a03a32b039eae46ac5df32049c92d17b  fir_sapling_medium.blend
89469bce9d46beabcadcd41a6296ab38f79be864d8328ded0384e14de70d297c  shrub_04.blend
c5ec75dd54a425d39d9e26fbeeee4c6428bd5f60c4e24006425321be43bf055f  grass_medium_01.blend
0051e96142fc47bf8b50e5c920b73d4ebe11c7acd59e5ec97c5062dce85a07d7  Foliage.png
b740dd773cc3f83483c57af997c58ec3df36143e4673a7e6a70a65dbef0802b0  Foliage_Normal.png
```
