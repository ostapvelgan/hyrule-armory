# Source status — which source builds which published file

Verified on 2026-11-25 by building this repository's sanitized tree in an isolated temporary copy: Lichii builds with the
owner's own decoded `text.bin`/`PaNumDisplay_00.buil` and Python 3.13 + keystone/unicorn; HSML builds with llvm-mingw
(clang 23.1.5, the version Longshot 3.0.0's launcher installs). Published files = the GameBanana downloads listed in `RELEASES.md`.

| Published file | Source | Build | Result |
|---|---|---|---|
| Lichii `hyrule_armory_v11_nintendo_.zip`, `_playstation_.zip` | `lichii/src/equipment/gear_frames.s` (+ `hhs/armory_textures.py` art) | `lichii/build.py --only armory-release-nin-v101 armory-release-v101` | whole ZIP **byte-identical** (both) |
| Lichii `hyrule_armory_v11_xbox_.zip` | same module; Xbox prompt textures not included (held for provenance review; taken from the released v1.0 Xbox ZIP) | `lichii/tools/make_armory_xbox_v11.py <built dir>`; needs the released **v1.0** PlayStation and Xbox ZIPs in `lichii/dist/` as inputs | whole ZIP **byte-identical** |
| Lichii `hyrule_armory_sync_v11.zip` | `lichii/src/equipment/drawer_v07.s` (key `armory-sync-v101`) | `lichii/build.py --only armory-sync-v101` | whole ZIP **byte-identical** |
| HSML Armory Nintendo/PlayStation/Xbox + Sync (v1.1) | `hsml/src/mods/armory`, `armory-sync`, `hsml/runtime` (release revision) | `build.ps1 -Only armory`, then `-Only sync` | all four DLLs **byte-identical** |

Byte-identical results depend on the same toolchain versions; other compilers will build working but different binaries.
No gameplay test was run as part of this check.

Runtime revision: `hsml/runtime/hhs_rt.c` and `include/hos.h` are the revision released with these DLLs (the same files are in the
published Infinite Magic v1.0 (HSML) Source ZIP). A later revision (in the Hyrule Masquerade repository) adds optional
`hos_mem_region`/`hos_main_build_id` hooks and builds different, untested DLLs for these mods.

Xbox artwork remains excluded. See [XBOX_ASSETS.md](../XBOX_ASSETS.md) for provenance, official downloads, hashes, local inputs and replacement artwork.
