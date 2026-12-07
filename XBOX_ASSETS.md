# Xbox artwork: local inputs and redistribution status

The six Xbox prompt textures are omitted because their provenance and redistribution rights could not be established.
Nintendo/PlayStation art has a generator (`lichii/hhs/armory_textures.py`); it does not generate X/LT/LB artwork.
The Xbox files first appear in a finished earlier package. A historical README claims original creation, but no
creation record or permission grant was found. Different encoding and a lack of byte matches to a referenced
third-party mod do not prove ownership. The repository's MIT/GPL licenses do not cover this omitted artwork.

## Official downloads (manual)

Use the [official Hyrule Armory page](https://gamebanana.com/mods/740938) and its normal download controls:

- Lichii Xbox v1.1: GameBanana file **1897987**, ZIP SHA-256 `5af11e47128d4e8d104ade3a0d5fbae2335302128be6146624667f95a3759528`.
- Longshot/HSML Xbox v1.1: GameBanana file **1899438**, ZIP SHA-256 `1f633a81a190f475180d91a4993215d0ffe7ee83b8567b1191fa2fa6c68baf24`.

These existing published binaries have not been changed. Both packages are deferred from GitHub releases until the
artwork rights are resolved. There is no automated downloader. Obtaining a download does **not** automatically grant
permission to extract, modify, redistribute, or relicense its assets. Check the applicable terms and obtain permission
where required. The instructions below apply only where local extraction/use is permitted.

## Local extraction and paths

Open your manually obtained ZIP in an archive tool. Extract only the six files listed below from:

- Lichii: `0400486024DEC000/Hyrule Armory/romfs/`
- HSML: `Hyrule Armory/romfs/`

Keep the `UI/Tex/...` structure under an external folder, or this repository's ignored `.local-assets/xbox/romfs/`.
Do not commit the assets. The optional legacy HSML input location
`hsml/src/mods/armory/variants/xbox/mods/` is also ignored.

The files are zstd-compressed Switch 2 BNTX containers, RGBA8 sRGB (`0x0B06`), block-linear tiled. The sword/shield
icons and shadows are 64×64; Select and its shadow are 256×48. Compression uses the game's dictionary 1, which must
come from your own game dump. Keep the BNTX texture names matched to the filename (without `.bntx.zs`).

Paths below are relative to your local `romfs/` root. Hashes identify the original compressed files; they are not
a license grant. Original artwork hashes are optional validation; replacement artwork will have different hashes.

| Path | Bytes | SHA-256 |
|---|---:|---|
| `UI/Tex/Icon/Mod_ArmorySelect.bntx.zs` | 2161 | `2a3f4e616b6c71a20f6143d4d7da8a2ec43a5419bab26f8d9d30922e20b7ab80` |
| `UI/Tex/Icon/Mod_ArmoryShield.bntx.zs` | 1237 | `80b5256f4837a1bb2f103e473dedc060ed4d0a583a945da146af614602096769` |
| `UI/Tex/Icon/Mod_ArmorySword.bntx.zs` | 2215 | `763ba2f1ebc2ea733f566b0259931ba3988e858396d6a4a9ce0ea4526ce56328` |
| `UI/Tex/IconSh/Mod_ArmorySelect_Sh.bntx.zs` | 236 | `dc2f6a5374138b6191f7919d6ed024887ac57515a453277d06245479e9140756` |
| `UI/Tex/IconSh/Mod_ArmoryShield_Sh.bntx.zs` | 226 | `40b8f2ca85b4f66bf1f334509d8e2098dc03efd7a3da541c411ca2e81f234f05` |
| `UI/Tex/IconSh/Mod_ArmorySword_Sh.bntx.zs` | 230 | `cf65b32ff39be6e9ae35159b72797733261ee02ccef2d230593ea988e4957c93` |

## Build with locally supplied or replacement artwork

Supply your own original or appropriately licensed replacement textures at the same paths and in the same formats.
You are responsible for documenting their license and credits before distributing a newly assembled package.
The helpers below accept the local folder without copying assets into tracked source.

For Lichii, first build the PlayStation v1.1 ZIP as described in BUILDING.md (the Lichii executable/IPS are shared
between controller editions), then package it with your locally supplied artwork:

```powershell
python tools/package_xbox_local.py --base-zip "build/lichii/Hyrule Armory v1.1 (PlayStation).zip" --assets-root ".local-assets/xbox/romfs" --output "build/local/Hyrule Armory v1.1 (Xbox) - local.zip"
```

For HSML, build the actual Xbox DLL and package only that variant:

```powershell
powershell -ExecutionPolicy Bypass -File hsml/runtime/build.ps1 -Only armory -OnlyVariant xbox -OutRoot build/hsml
powershell -ExecutionPolicy Bypass -File hsml/runtime/tools/make-package.ps1 -Template armory -OnlyVariant xbox -XboxAssetsRoot .local-assets/xbox/romfs -OutRoot build/hsml -OutDir build/local
```

The local HSML path also packs the Xbox `.so` beside the DLL when `build.ps1` has built it.

Missing textures produce an explicit error. `--verify-original` on the Lichii helper additionally checks the historical
hashes; omit it for replacement artwork. Both commands produce a **local rebuild**, not a newly approved official release.
The legacy `lichii/tools/make_armory_xbox_v11.py` remains for exact historical reproduction from v1.0 input ZIPs,
but those older ZIPs are not required by the local-artwork workflow above.
