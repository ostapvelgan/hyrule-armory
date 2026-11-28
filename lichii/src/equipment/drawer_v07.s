// Hyrule Armory Drawer v0.7 - Armory mode lists the equipment array (test build).
//
// v0.6 detected L1 (hold mask = u32 at controller +0x114, L bit 13, R bit 14) but its list stayed
// empty: the quick select only ever walks pouch array 0 (items); Swords / Shields are in array 1
// (equipment). v0.7 switches the whole quick select to array 1 while it was opened with L1:
//
//   on_container  0xA6E150  list build, container to walk: decides Armory mode for this build
//                           (L held, R not, on any present controller), stores it in DATA_PAGE+0x140,
//                           and returns the equipment array (NATIVE_EQUIP) in that mode, else the item
//                           array (NATIVE_ITEMS). The flag stays until the next list build.
//   on_entry      0xA6E1B8  list build, 0xA6EF20(pouch, 0, i): w1 = 1 in Armory mode.
//   on_array      0x33C8C90 / 0x33C8F88 / 0x33C9EB8 / 0x33CA16C  screen, 0xA6F690(pouch, 0): w1 = 1.
//   on_filter     0xA6E1E4  list build, per-entry filter: in Armory mode only the Swords / Shields
//                           usable at Link's age (table below) are listed; otherwise the native filter.
//
// Outside Armory mode every hook passes the game's own call through with all registers untouched
// (only x16 / x17, the AAPCS veneer scratch pair, are used). on_container, which reads the controller,
// preserves every register it uses. v0.7 leaves the stock item assignment in
// place on close (0x33C9AB4), which is why v0.7 was withdrawn.
//
// DATA_PAGE: +0x118 lines logged by the drawer, +0x140 Armory mode (1) for the current list.
 .ifdef DRAWER_V08
.equ BUILD_GEAR, 0x144                 // equipment rows accepted in the current build
 .endif

on_container:
    stp x29, x30, [sp, #-0xa0]!
    mov x29, sp
    stp x0, x1, [sp, #0x10]
    stp x2, x3, [sp, #0x20]
    stp x4, x5, [sp, #0x30]
    stp x6, x7, [sp, #0x40]
    stp x8, x9, [sp, #0x50]
    stp x10, x11, [sp, #0x60]
    stp x12, x13, [sp, #0x70]
    stp x14, x15, [sp, #0x80]

 .ifdef ARMORY_SYNC
    bl sync_detect_armory
    b mode_store
sync_detect_armory:
    mov x15, x30                       // plausible and add_masks preserve x15
 .endif
    mov x8, xzr                        // OR of the hold masks
    mload x9, CONTROLLER_CELL
    bl plausible
    cbz x9, mode_decided
    ldr x10, [x9]
    mov x9, x10
    bl plausible
    mov x10, x9
    cbz x10, mode_decided
    ldr x9, [x10, #0xb0]
    bl add_masks
    ldr x9, [x10, #0xd0]
    bl add_masks
    ldr x9, [x10, #0xd8]
    bl add_masks
mode_decided:
    mov w11, wzr
 .ifdef ARMORY_SYNC
    tbz x8, #L_BIT, sync_mode_return
    tbnz x8, #R_BIT, sync_mode_return
    mov w11, #1
sync_mode_return:
    ret x15
 .else
    tbz x8, #L_BIT, mode_store
    tbnz x8, #R_BIT, mode_store
    mov w11, #1
 .endif
mode_store:
    adrp x9, DATA_PAGE
    str w11, [x9, #0x140]
 .ifdef DRAWER_V08
    str wzr, [x9, #BUILD_GEAR]
 .endif
 .ifdef DRAWER_V09
    str wzr, [x9, #GRID_BUILD_ORDER]
 .endif

    ldr w12, [x9, #0x118]              // one line per build, under the shared cap
    cmp w12, #DRAWER_LOG_LIMIT
    b.hs container_return
    add w12, w12, #1
    str w12, [x9, #0x118]
    adr x0, text_build_items
    adr x1, text_build_items_end
    cbz w11, container_log
    adr x0, text_build_armory
    adr x1, text_build_armory_end
container_log:
    sub x1, x1, x0
    svc #0x27

container_return:
    adrp x9, DATA_PAGE
    ldr w11, [x9, #0x140]
    ldp x0, x1, [sp, #0x10]
    ldp x2, x3, [sp, #0x20]
    ldp x4, x5, [sp, #0x30]
    ldp x6, x7, [sp, #0x40]
    ldp x12, x13, [sp, #0x70]
    ldp x14, x15, [sp, #0x80]
    cbz w11, container_items
    ldp x8, x9, [sp, #0x50]
    ldp x10, x11, [sp, #0x60]
    ldp x29, x30, [sp], #0xa0
    mjump NATIVE_EQUIP
container_items:
    ldp x8, x9, [sp, #0x50]
    ldp x10, x11, [sp, #0x60]
    ldp x29, x30, [sp], #0xa0
    mjump NATIVE_ITEMS

on_entry:
    adrp x16, DATA_PAGE
    ldr w17, [x16, #0x140]
    cbz w17, entry_native
    mov w1, #1
entry_native:
    mjump NATIVE_ENTRY

on_array:
 .ifdef DRAWER_V08
    b array_v08
 .else
    adrp x16, DATA_PAGE
    ldr w17, [x16, #0x140]
    cbz w17, array_native
    mov w1, #1
array_native:
    mjump NATIVE_ARRAY
 .endif

on_filter:
    adrp x16, DATA_PAGE
    ldr w17, [x16, #0x140]
    cbnz w17, filter_armory
    mjump NATIVE_FILTER
filter_armory:
    stp x29, x30, [sp, #-0xa0]!
    mov x29, sp
    stp x0, x1, [sp, #0x10]
    stp x2, x3, [sp, #0x20]
    stp x4, x5, [sp, #0x30]
    stp x6, x7, [sp, #0x40]
    stp x8, x9, [sp, #0x50]
    stp x10, x11, [sp, #0x60]
    stp x12, x13, [sp, #0x70]
    stp x14, x15, [sp, #0x80]
    stp x19, x20, [sp, #0x90]

    ldr x9, [sp, #0x18]                // name object
    bl plausible
    cbz x9, filter_reject
    ldr x9, [x9]                       // char * (any alignment)
    cmp x9, #0x10, lsl #12
    b.lo filter_reject
    mov x19, x9
    ldr w20, [sp, #0x30]
    and w20, w20, #1                   // 1 = child
    adr x11, armory_table
table_next:
    ldrb w12, [x11]                    // usable mask: bit 0 child, bit 1 adult; 0 = end
    cbz w12, filter_reject
    add x13, x11, #1
    mov x14, x19
table_compare:
    ldrb w15, [x13], #1
    ldrb w9, [x14], #1
    cmp w15, w9
    b.ne table_skip
    cbnz w15, table_compare
    cbz w20, adult_check
    tbz w12, #0, filter_reject
 .ifdef ARMORY_OWNED
    b filter_owned
 .else
    b filter_accept
 .endif
adult_check:
    tbz w12, #1, filter_reject
 .ifdef ARMORY_OWNED
    b filter_owned
 .else
    b filter_accept
 .endif
table_skip:
    add x11, x11, #32
    b table_next

 .ifdef ARMORY_OWNED
// (Sync v1.1) Owned, as the game's own filter (0x596AF0) asks it: the pouch's count of this name,
// 0x5963E0(pouch, &name, 1, 0) >= 1. The equipment array has an entry for every sword and shield,
// obtained or not; v1.0 listed them all by name and age, and equipping one gave it to Link.
.equ OWNED_COUNT, 0x5963E0
filter_owned:
    sub sp, sp, #0x10
    str x11, [sp]                      // the table row, for the accept path
    ldr x0, [sp, #0x20]                // pouch (saved x0)
    ldr x1, [sp, #0x28]                // name object (saved x1)
    mov w2, #1
    mov w3, wzr
    mcall OWNED_COUNT
    ldr x11, [sp]
    add sp, sp, #0x10
    cmp w0, #1
    b.lt filter_reject
    b filter_accept
 .endif

filter_accept:
    adrp x9, DATA_PAGE
 .ifdef DRAWER_V08
    adr x10, armory_table
    sub x10, x11, x10
    lsr w10, w10, #5
 .ifdef DRAWER_V09
    // The builder has not appended the accepted entry yet. Its current
    // count is the display index, even when pouch order interleaves rows.
    ldr x13, [sp, #0x10]
    ldr w14, [x13, #0x498]
    cmp w14, #8
    b.hs grid_order_done
    lsl w14, w14, #2
    add w13, w10, #1                   // zero nibble means absent
    lsl w13, w13, w14
    ldr w15, [x9, #GRID_BUILD_ORDER]
    orr w13, w15, w13
    str w13, [x9, #GRID_BUILD_ORDER]
grid_order_done:
 .endif
    mov w12, #1
    lsl w12, w12, w10
    ldr w10, [x9, #BUILD_GEAR]
    orr w10, w10, w12
    str w10, [x9, #BUILD_GEAR]
 .endif
    ldr w10, [x9, #0x118]
    cmp w10, #DRAWER_LOG_LIMIT
    b.hs accept_done
    add w10, w10, #1
    str w10, [x9, #0x118]
    sub sp, sp, #0x80
    mov x9, sp
    adr x10, drawer_listed
copy_prefix:
    ldrb w11, [x10], #1
    cbz w11, copy_name
    strb w11, [x9], #1
    b copy_prefix
copy_name:
    mov x10, x19
    mov w12, #48
copy_name_next:
    ldrb w11, [x10], #1
    cbz w11, copy_age
    strb w11, [x9], #1
    subs w12, w12, #1
    b.ne copy_name_next
copy_age:
    adr x10, drawer_adult
    cbz w20, copy_suffix
    adr x10, drawer_child
copy_suffix:
    ldrb w11, [x10], #1
    cbz w11, put_line
    strb w11, [x9], #1
    b copy_suffix
put_line:
    mov x0, sp
    sub x1, x9, x0
    svc #0x27
    add sp, sp, #0x80
accept_done:
    mov w0, #1
    b filter_return
filter_reject:
    mov w0, wzr
filter_return:                         // w0 = result; every other register restored
    ldr x1, [sp, #0x18]
    ldp x2, x3, [sp, #0x20]
    ldp x4, x5, [sp, #0x30]
    ldp x6, x7, [sp, #0x40]
    ldp x8, x9, [sp, #0x50]
    ldp x10, x11, [sp, #0x60]
    ldp x12, x13, [sp, #0x70]
    ldp x14, x15, [sp, #0x80]
    ldp x19, x20, [sp, #0x90]
    ldp x29, x30, [sp], #0xa0
    ret

// x9 = x9 if it looks like a real pointer (>= 0x10000 and 8-aligned), else 0. Clobbers nothing else.
plausible:
    tst x9, #7
    b.ne plausible_no
    cmp x9, #0x10, lsl #12
    b.lo plausible_no
    ret
plausible_no:
    mov x9, xzr
    ret

// x8 |= the u32 hold mask of controller x9 (skipped unless plausible). Clobbers x9, x12.
add_masks:
    tst x9, #7
    b.ne add_masks_done
    cmp x9, #0x10, lsl #12
    b.lo add_masks_done
    ldr w12, [x9, #HOLD_MASK]
    orr x8, x8, x12
add_masks_done:
    ret

text_build_armory: .ascii "[armory-drawer] list build: Armory mode (L1) - equipment array\n"
text_build_armory_end:
text_build_items: .ascii "[armory-drawer] list build: items\n"
text_build_items_end:
drawer_listed: .asciz "[armory-drawer] listed "
drawer_child: .asciz " (child)\n"
drawer_adult: .asciz " (adult)\n"
    .balign 4
// 32-byte rows: usable mask (bit 0 child, bit 1 adult), then the actor name.
armory_table:
    ARMORY_ROWS
    .byte 0
    .balign 4
