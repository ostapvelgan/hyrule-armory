# Hooks — Hyrule Armory

Where the mod attaches to the game. Addresses are offsets into the game's `main` executable
(title 0400486024DEC000, update v131072, Build ID E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348).
On the PC recompilations a main offset `X` is the guest function `f_<0x80020000 + X>` (e.g. 0x340A498 → `f_8342A498`).

## Lichii edition — IPS records of the published packages

Every record the published IPS writes. Hook sites get a branch into a bridge in main's code cave; the bridge jumps
through a pointer slot that the mod's `subsdk` module fills at start-up (so the patch is inert without the module).

### `hyrule_armory_v11_nintendo_.zip`

| Main offset | Bytes | Registry note |
|---|---|---|
| 0x33F6738 | 4 |  |
| 0x340A5AC | 4 |  |
| 0x3C46898 | 24 |  |
| 0x3C468C8 | 24 |  |

### `hyrule_armory_v11_playstation_.zip`

| Main offset | Bytes | Registry note |
|---|---|---|
| 0x33F6738 | 4 |  |
| 0x340A5AC | 4 |  |
| 0x3C46898 | 24 |  |
| 0x3C468C8 | 24 |  |

### `hyrule_armory_v11_xbox_.zip`

| Main offset | Bytes | Registry note |
|---|---|---|
| 0x33F6738 | 4 |  |
| 0x340A5AC | 4 |  |
| 0x3C46898 | 24 |  |
| 0x3C468C8 | 24 |  |

### `hyrule_armory_sync_v11.zip`

| Main offset | Bytes | Registry note |
|---|---|---|
| 0xA6E250 | 4 |  |
| 0xA6E274 | 4 |  |
| 0xA6E2B8 | 4 |  |
| 0xA6E2E4 | 4 |  |
| 0xA6E354 | 4 |  |
| 0xA7ADD0 | 4 |  |
| 0x1503508 | 4 |  |
| 0x32EA870 | 4 |  |
| 0x33C8D90 | 4 |  |
| 0x33C8FD4 | 4 |  |
| 0x33C9088 | 4 |  |
| 0x33C9370 | 4 |  |
| 0x33C9BB4 | 4 |  |
| 0x33C9FB8 | 4 |  |
| 0x33CA26C | 4 |  |
| 0x33CA38C | 4 |  |
| 0x33F9690 | 4 |  |
| 0x3C46720 | 28 |  |
| 0x3C4673C | 24 |  |
| 0x3C46754 | 24 |  |
| 0x3C4676C | 24 |  |
| 0x3C46784 | 24 |  |
| 0x3C4679C | 24 |  |
| 0x3C467B4 | 24 |  |
| 0x3C467CC | 28 |  |
| 0x3C46B70 | 24 |  |
| 0x3C46B88 | 24 |  |
| 0x3C46BA0 | 24 |  |
| 0x3C46BB8 | 24 |  |
| 0x3C46BD0 | 24 |  |

## HSML edition — hook sites (compiled into the DLL)

Kinds: `call` = the call instruction at `at` (to `target`) is redirected to the host function;
`entry` = a hook on a function's first instruction; `guard`/`callee` see the site file's `about`.

### `armory.json` — Hyrule Armory

> Lichii registry mods.sword (Hyrule Armory v1.0, build key armory-release): the UI update 0x340A4AC (bl 0x4E5420, the native call first, then the Sword and Shield frames) and PlayerStatus init 0x33F6638 (bl 0xA37320, x19 = the screen: the native call first, then the two clones of the Item button).

| id | kind | at | target | host function |
|---|---|---|---|---|
| ui-update | call | 0x340A4AC | 0x4E5420 | `hhs_armory_ui` |
| heap | call | 0x33F6638 | 0xA37320 | `hhs_armory_init` |

### `armory-sync.json` — Hyrule Armory Sync

> Lichii registry mods.armory-sync (Hyrule Armory Sync v1.0): its hooks at the same places, except that 1.3 removed sort_toggle (Y's sort preference write) and added sort_method and sort_node (Y does nothing in the equipment drawer): 18 hooks at 24 sites (1.4 adds the pad_update input hook that hides A in the L drawer, open_check, which opens the drawer for a single listed tile, and close_state and close_play, which keep the cursor tile neutral and skip the choose animation on a close that puts nothing on) (tile_setup and tile_close share the State setter 0x33BCE60). Call sites keep the game's return address in x30, as the Lichii bridges' bl did (the array and assign hooks tell their callers apart by it).

| id | kind | at | target | host function |
|---|---|---|---|---|
| equip | entry |  |  | `hhs_sync_equip` |
| open_check | entry (replace) | 0x32FEFA0 |  | `hhs_sync_open_check` (the game's Quick Select open check: runs the original; in Sync's L drawer with exactly one listed tile it opens through the open setter 0x834960 anyway) |
| container | call | 0xA6E150 | 0xA6F730 | `hhs_sync_container` |
| sort_read | call | 0xA6E174 | 0x20FD90 | `hhs_sync_sort_read` |
| entry | call | 0xA6E1B8 | 0xA6EF20 | `hhs_sync_entry` |
| filter | call | 0xA6E1E4 | 0x596AF0 | `hhs_sync_filter` |
| append_blanks | call | 0xA6E254 | 0x3C42470 | `hhs_sync_append_blanks` |
| pad_update | call | 0x36A1D4 | 0x36A220 | `hhs_sync_input` (the controller update per pad: runs the game's update, then takes A out of the pad's words while Sync's L drawer is open and notes the press edge; passes through otherwise) |
| array1 | call | 0x33C8C90 | 0xA6F690 | `hhs_sync_array` |
| array2 | call | 0x33C8F88 | 0xA6F690 | `hhs_sync_array` |
| array3 | call | 0x33C9EB8 | 0xA6F690 | `hhs_sync_array` |
| array4 | call | 0x33CA16C | 0xA6F690 | `hhs_sync_array` |
| open_assign | call | 0x33C8ED4 | 0x1211C00 | `hhs_sync_assign` |
| close_assign | call | 0x33C9AB4 | 0x1211C00 | `hhs_sync_assign` |
| slot_icon | call | 0x33CA28C | 0xA75EF0 | `hhs_sync_slot_icon` |
| tile_setup | call | 0x33CA504 | 0x33BCE60 | `hhs_sync_tile_setup` |
| tile_close | call | 0x33C9AD4 | 0x33BCE60 | `hhs_sync_tile_close` |
| close_state | call | 0x33C9B9C | 0x33BCE60 | `hhs_sync_close_state` (the close function's State call on the cursor tile: keeps it neutral when the release puts nothing on) |
| close_play | call | 0x33C9BA4 | 0x33BCF90 | `hhs_sync_close_play` (the close function's Assign (choose) animation on the cursor tile: skipped when the release puts nothing on) |
| grid_update | entry |  |  | `hhs_sync_grid` |
| grid_position | call | 0x1503408 | 0x20A3E0 | `hhs_sync_grid_position` |
| sort_panes | call | 0x33F9590 | 0x208350 | `hhs_sync_sort_panes` |
| sort_method | entry |  |  | `hhs_sync_sort_method` |
| sort_node | entry |  |  | `hhs_sync_sort_node` |
