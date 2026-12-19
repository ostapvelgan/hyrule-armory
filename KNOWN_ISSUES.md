# Known issues — Hyrule Armory

- Lichii v1.1 / HSML v1.1 list and equip only owned gear (v1.0 could equip unowned gear; saves keep it until changed).
- HSML: Nintendo + Sync played; PlayStation and Xbox editions not yet played.
- The published HSML Armory packages do not declare Sync as a dependency in `hhs-package.json`, while the GameBanana page marks Sync "Required". Harmless for manual install.
- The Xbox prompt textures are not included in this repository pending a provenance review (no generator script exists for them). The published Xbox packages are unaffected.

## Lichii edition
Version 1.3's fix for Sync's equipment drawer is in the HSML edition; these five issues are still in the Lichii edition (not changed by it).
- The Unequip tiles read "MsgNotFound" in the caption.
- The Unequip tiles flash the Biggoron Sword icon when the drawer opens.
- Y ("Sort") throws the cursor to the sword Unequip tile.
- The swords are listed Biggoron before Master.
- The drawer opens on the first owned sword instead of the worn one, so a plain open and release cannot reach what is under the cursor.

## Sync's equipment drawer (HSML edition, version 1.4): known limits
- A in the drawer is taken out of the pad's words by an input hook while the drawer is open, so anything else that reads A there sees nothing. A still works in the pause menu's Equipment and Items screens.
- Not played: the 1.4 edge cases (the drawer forced open only for Sync's own build, the close state reset at each open) were changed after the play test and were not played.
- Sync's A sounds, the choose animation and the bounce were played on the Linux `.so` only, on one save (File 3), adult and young Link.
- The PlayStation and Xbox Armory variants of 1.4 were not played.

## Sync's equipment drawer (HSML edition, version 1.3): known limit
- Triforce's Controls option "Invert camera Y" swaps the right stick's up and down for the whole game before the game reads them, so in the drawer the right stick's up and down are swapped too while it is on. The game's own "Invert Vertical Camera" inverts the camera without that.

Xbox artwork remains excluded. See [XBOX_ASSETS.md](XBOX_ASSETS.md) for provenance, official downloads, hashes, local inputs and replacement artwork.
