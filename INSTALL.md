# Installing Hyrule Armory (no installer needed)

Download from GameBanana (see `RELEASES.md`). Install **one** variant per mod.

## Lichii
1. Close the game. 2. In Lichii right-click *The Legend of Zelda: Ocarina of Time* → **Properties → Add-Ons → Import Mod from ZIP**.
3. Choose the downloaded ZIP (it contains `0400486024DEC000/<mod folder>/exefs/...`). 4. Make sure it is ticked; untick older
versions and mods that use the same `subsdk` slot. 5. Start the game.

**Uninstall:** Properties → Add-Ons → untick or remove the add-on.

## Longshot (HSML)
1. Close Longshot. 2. Install the official HSML loader once — https://gamebanana.com/mods/741559 — by extracting it into the
folder that holds `bin\` and `longshot.exe`. 3. Extract this mod's ZIP and copy its `Hyrule Armory` and `Hyrule Armory Sync` folder into `<Longshot>\mods\`
(→ `mods\Hyrule Armory` and `Hyrule Armory Sync\hsml\*.dll`). 4. Start the game; `hsml.log` lists the mod as loaded.

**Uninstall:** delete `mods\Hyrule Armory` and `Hyrule Armory Sync\` (or rename it to start with `_`). Do **not** remove HSML to uninstall one mod.

## Linux (Triforce, HSML)
1. Close the game. 2. Install HSML's native Linux loader (HSML 2.1 or newer) once, following its own Linux steps (https://github.com/ClaudioSchmidt/hsml):
extract its Linux zip into the port's folder, the one holding `bin/`. 3. Extract the ZIPs of **Hyrule Armory Sync** and of **one** Hyrule Armory variant (Nintendo or PlayStation)
and copy their `Hyrule Armory Sync` and `Hyrule Armory` folders into the game's `mods/` folder (→ `mods/Hyrule Armory/hsml/HyruleArmory.so` and
`mods/Hyrule Armory Sync/hsml/HyruleArmorySync.so`). Armory needs Sync. Each ZIP also holds the Windows DLL; the loader picks the `.so`.
4. Start the game the way HSML's Linux steps say: `sh hsml/hsml-start.sh` (HSML is injected by `LD_PRELOAD` through that script;
the game does not load it by itself). `hsml.log` in the game folder lists both mods as loaded.
In the hold-L drawer the right stick moves the cursor as the left stick does; with Triforce's "Invert camera Y" on, its up and down are swapped there (use the game's own "Invert Vertical Camera" instead).
Until it's fixed in HSML (a fix is pending there), the suite's HUD stacking does not work between a `.so` mod and a suite mod still loaded as a DLL: install the suite's
mods as `.so` builds together where they exist.

**Uninstall:** delete `mods/Hyrule Armory/` and `mods/Hyrule Armory Sync/` (or rename them to start with `_`). Do **not** remove HSML to uninstall one mod.
