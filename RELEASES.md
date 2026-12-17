# Releases — Hyrule Armory

Published on GameBanana: https://gamebanana.com/mods/740938 (the authoritative download page).

| Platform | Label | Description | GameBanana file | Bytes | SHA-256 |
|---|---|---|---|---|---|
| Lichii | v1.1ps | For Playstation Controller (Lichii) | [`hyrule_armory_v11_playstation_.zip`](https://gamebanana.com/dl/1897986) | 12324 | `0b983dd51286bd7c055707323fe38ed32aab16aae55b539a393802f1d21086f8` |
| Longshot (HSML) | v1.1ps,re | For Playstation Controller (Recomp) | [`hyrule_armory_v11_playstation_hsml_.zip`](https://gamebanana.com/dl/1899437) | 42273 | `587417957ebe5c4a28e137730ce88b1bac5f48cd1a6f143e31b736898698b106` |
| Lichii | v1.1sw,li | For Switch Controller (Lichii) | [`hyrule_armory_v11_nintendo_.zip`](https://gamebanana.com/dl/1897985) | 12349 | `d97be03b433542a3a82a1f503b995324b5e1c034581f8ae25dd182e336fb854b` |
| Longshot (HSML) | v1.1sw,re | For Switch Controller (Recomp) | [`hyrule_armory_v11_nintendo_hsml__a4297.zip`](https://gamebanana.com/dl/1899436) | 42495 | `566a87feb31523b739179d8d71ec92180b97fbf2b5d914213769fc12f2a95d4d` |
| Lichii | v1.1xb,li | For Xbox Controller (Lichii) | [`hyrule_armory_v11_xbox_.zip`](https://gamebanana.com/dl/1897987) | 13720 | `5af11e47128d4e8d104ade3a0d5fbae2335302128be6146624667f95a3759528` |
| Longshot (HSML) | v1.1xb,re | For Xbox Controller (Recomp) | [`hyrule_armory_v11_xbox_hsml_.zip`](https://gamebanana.com/dl/1899438) | 42729 | `1f633a81a190f475180d91a4993215d0ffe7ee83b8567b1191fa2fa6c68baf24` |
| Lichii | v1.1,li | Required (Lichii) | [`hyrule_armory_sync_v11.zip`](https://gamebanana.com/dl/1897984) | 7137 | `a4824e66958f7212208aabd8f3a20be670208dba9e4a366fe8e4d81bf91cdcad` |
| Longshot (HSML) | v1.1,re | Required (Recomp) | [`hyrule_armory_sync_v11_hsml__9a75a.zip`](https://gamebanana.com/dl/1899435) | 37239 | `d532f595384d66d0914fc9ef5eb5729d91f172609031da2d9ad9b5c43f6be61a` |

Version 1.2 (not yet published): Hyrule Armory and Hyrule Armory Sync add a native Linux `.so` beside the Windows DLL in each HSML package, built and packaged by CI (`.github/workflows/build.yml`); the table above lists the files once they are on GameBanana.

Version 1.3 (not yet published): both mods move to 1.3; Hyrule Armory is unchanged. Hyrule Armory Sync's hold-L equipment drawer is fixed: the Unequip tiles read the game's own "Unequip" with no icon, the swords follow the Equipment screen's order, the drawer opens on the row you last moved to, on the worn item in it, Y does nothing in the drawer (it threw the cursor to the sword Unequip tile), the drawer uses the game's tile spacing with the scroll arrows in the gaps beside the cursor, moving the cursor plays the game's cursor sound, the "Sort" prompt is hidden, the "Select" prompt shows the right stick, there is no scroll bar, and the worn sword and shield (or the row's Unequip tile when nothing in it is worn) carry the game's light brown tile look, as the R drawer marks assigned items, instead of the dark HUD frame (see `KNOWN_ISSUES.md` for the limits).

Source correspondence and reproducibility: see `docs/SOURCE_STATUS.md`.

## GitHub preservation releases

Downloads: https://github.com/pixel-sage-mods/hyrule-armory/releases

Tags identify the actual platform-specific package version. GameBanana variant labels remain in the release inventory.
See `RELEASE_LICENSES.md` for the current license grant and historical notices, and `MAINTENANCE.md` for maintenance status.
