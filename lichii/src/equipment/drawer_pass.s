// Hyrule Armory Drawer - pass-through diagnostic.
//
// Same hooks as the Armory Drawer, but the list-filter handler does nothing: it jumps straight to
// the native filter with every register untouched (only x16 / x17, the veneer scratch pair, are
// used for the jump). If the game hangs with this build too, the hook placement itself is at fault,
// not the drawer's logic. The equip log (verified with the Equipment Change Probe) stays active.

on_filter:
    mjump NATIVE_FILTER
