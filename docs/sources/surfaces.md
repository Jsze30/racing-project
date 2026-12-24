# Nightspan surface textures

[ambientCG](https://docs.ambientcg.com/license/) releases these maps under [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/).
Each file in [Surfaces](../../Content/SourceArt/Surfaces/) is an unchanged JPEG from the linked 1K pack.
Use sRGB for `Color`, DirectX tangent space for `Normal` (the original `NormalDX`), and linear grayscale for `Roughness`.
The road material adds wetness at runtime, so Asphalt 025 C serves only as a reference.

| Surface | Source | ZIP | Width x height |
| --- | --- | --- | --- |
| Asphalt | [Asphalt 025 A](https://ambientcg.com/view?id=Asphalt025A) | [1K JPG](https://ambientcg.com/get?file=Asphalt025A_1K-JPG.zip) | 1024 x 1024 |
| Concrete | [Concrete 046](https://ambientcg.com/view?id=Concrete046) | [1K JPG](https://ambientcg.com/get?file=Concrete046_1K-JPG.zip) | 1024 x 1024 |
| FacadeA | [Facade 021 A](https://ambientcg.com/view?id=Facade021A) | [1K JPG](https://ambientcg.com/get?file=Facade021A_1K-JPG.zip) | 1024 x 1024 |
| FacadeB | [Facade 011](https://ambientcg.com/view?id=Facade011) | [1K JPG](https://ambientcg.com/get?file=Facade011_1K-JPG.zip) | 1024 x 1024 |
| Metal | [Metal Plates 001](https://ambientcg.com/view?id=MetalPlates001) | [1K JPG](https://ambientcg.com/get?file=MetalPlates001_1K-JPG.zip) | 1024 x 1024 |
| Marking | [Road Lines 004](https://ambientcg.com/view?id=RoadLines004) | [1K JPG](https://ambientcg.com/get?file=RoadLines004_1K-JPG.zip) | 256 x 1024 |
| Rock | [Rock 014](https://ambientcg.com/view?id=Rock014) | [1K JPG](https://ambientcg.com/get?file=Rock014_1K-JPG.zip) | 1024 x 1024 |
| Reference only | [Asphalt 025 C](https://ambientcg.com/view?id=Asphalt025C) | [1K JPG](https://ambientcg.com/get?file=Asphalt025C_1K-JPG.zip) | 1024 x 1024 |

## Reproduction

Run `python3 Tools/Build/prepare_surfaces.py` from the repository root to restore all 18 maps.
Pass `--cache DIRECTORY` to use a folder containing the original archive names or short names such as `Asphalt025A.zip`.
The [script](../../Tools/Build/prepare_surfaces.py) downloads missing packs and verifies each pinned ZIP SHA-256 value before replacing any textures.
The reference ZIP has SHA-256 `5a21213be4892b152c544ac20d2ee376fd6d332257ab4572920a459b9c4042e0` and is excluded from the build.

## JPEG SHA-256

```text
937906797e5ba8b550b4997fe37b20e517d208c15a93972f073aa4452e11e80c  Asphalt_Color.jpg
fe274ce8fb3f8e1a23ec61c1eadb099b891ddbd90566989a08bb1130eaff50a5  Asphalt_Normal.jpg
b935bb6fea9735303deeafb9b51d5fa6686b87aba6da40a7b7d895aa960f3c1c  Asphalt_Roughness.jpg
2f155b85c2656305815e94a0efcc0b0087c141e52e98395cc03eb906252150af  Concrete_Color.jpg
dea95cc867439cfbd026e36b3e83c4bc402c44eb84cf5c710ec70a372fb5a6fb  Concrete_Normal.jpg
ee79cf1139197522ac6ed6dad2d9c0429626cd8f2e107aaaf9daa1f4f30e7d7d  Concrete_Roughness.jpg
709cc0177b55cfe9766f8904790ff2c7b031e5423a19132fc727176ec33e73ff  FacadeA_Color.jpg
e638fd309ecaab49cb2862da7f65ebfa22ac2a5e77a57832cd73b709474b2cb7  FacadeA_Normal.jpg
1e45eaa3880d3a2ef64c8eb2586588df5ebfcdc2e2137a3bfb5ebaf6b5a01d92  FacadeA_Roughness.jpg
6261ebb2cdb0511ed6c0c0ba0374a1b018931ea2e289537c374f9b08c2e0c731  FacadeB_Color.jpg
9fd9425ee9358ee4cd8342c842a86821a982bd855e81a5c66359cca864bf50fc  FacadeB_Normal.jpg
4785010ce41b6b3f271fa266624cbae20cfe1e7197813402840af9bc9eb5e835  FacadeB_Roughness.jpg
65f2a1fde90b6e8398d4f58d8c54205a656e51fb0c22c039dc5d300203a0281e  Marking_Color.jpg
2f6e75616a1967aa276345b2efa3abf9d60bdc658f7d17c3cc3b1d65b6216af8  Marking_Normal.jpg
c4d63d09c9792616429a14b49a638dd37a5c3afe156e80a764ad49c39ad88053  Marking_Roughness.jpg
6532fc4e7598c85302611fe5e07c4a2d21ae5f74383d8420f153f2a0c778ed72  Metal_Color.jpg
80d583d1e044d9dcf0d14456ce4a75b06a01f9bfc0b799c46ae6205caf9da3e3  Metal_Normal.jpg
627e805fde93f8a6bc3e1caa6b621197ce70799e0da6316d72f320684fc6eb6b  Metal_Roughness.jpg
6bf32218c2e1ce9476fc157a30904e626b96692b43b6bc254b25bf2a90dcef84  Rock_Color.jpg
d43c3a3944416df570c5e7fc9c39cfeb873137cb2a5351b85ae97f88848a6179  Rock_Normal.jpg
cdbe3e6efbbe77a8babd4e0ec7e767b2a73d6c50cd8045176cd8fb670e21b6df  Rock_Roughness.jpg
```
