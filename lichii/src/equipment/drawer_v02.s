// Hyrule Armory Drawer v0.2 - Armory mode for the native quick select (test build).
//
// v0.1 hung the game while loading (low-address read loop) before L / L1 was pressed, i.e. on the
// stock path. The stock path then (a) called the controller getter 0x3B25E00, which calls the
// controller's vtable without a null check when [manager+0x15C] bit 13 is set, and (b) clobbered
// scratch registers before tail-calling the native filter. v0.2 calls no game code on the stock
// path and preserves every register except x16 / x17 (the AAPCS veneer scratch pair).
//
// The bridge at the list builder's filter call (0xA6E1E4) sends the call here:
//   x0 = pouch, x1 = name object (*x1 = char *), w2 = slot, x3 = pouch-table entry,
//   w4 = age flag (1 = child), returns w0 = list it.
// L / R are read straight from the controller manager [[main + CONTROLLER_CELL]]: the controllers
// the getter can return live at manager+0xB0 (index 0) and manager+0xD0 / +0xD8 (the bit-13
// alternatives); each one present contributes its two button masks (+0x120, +0x128). A pointer is
// used only if it looks like a heap / code address (>= 0x10000 and 8-aligned), so nothing is read
// near address zero while the game is still starting up.
// With L held and R not held, only owned Swords / Shields usable at Link's age are listed;
// otherwise the native filter runs with every register exactly as the builder set it.
//
// DATA_PAGE: +0x118 lines logged by the drawer.

on_filter:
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

    mov x8, xzr                        // OR of the button masks
    mload x9, CONTROLLER_CELL
    bl plausible
    cbz x9, filter_native
    ldr x10, [x9]                      // controller manager
    mov x9, x10
    bl plausible
    cbz x9, filter_native
    mov x10, x9
    ldr x9, [x10, #0xb0]
    bl add_masks
    ldr x9, [x10, #0xd0]
    bl add_masks
    ldr x9, [x10, #0xd8]
    bl add_masks
    tbz x8, #L_BIT, filter_native
    tbnz x8, #R_BIT, filter_native

    // Armory mode: the entry's name against the table, for this age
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
    b filter_accept
adult_check:
    tbz w12, #1, filter_reject
    b filter_accept
table_skip:
    add x11, x11, #32
    b table_next

filter_accept:
    adrp x9, DATA_PAGE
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

filter_native:                         // the builder's registers, untouched, into the native filter
    ldp x0, x1, [sp, #0x10]
    ldp x2, x3, [sp, #0x20]
    ldp x4, x5, [sp, #0x30]
    ldp x6, x7, [sp, #0x40]
    ldp x8, x9, [sp, #0x50]
    ldp x10, x11, [sp, #0x60]
    ldp x12, x13, [sp, #0x70]
    ldp x14, x15, [sp, #0x80]
    ldp x19, x20, [sp, #0x90]
    ldp x29, x30, [sp], #0xa0
    mjump NATIVE_FILTER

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

// x8 |= both button masks of controller x9 (skipped unless plausible). Clobbers x9, x12.
add_masks:
    tst x9, #7
    b.ne add_masks_done
    cmp x9, #0x10, lsl #12
    b.lo add_masks_done
    ldr x12, [x9, #MASK_A]
    orr x8, x8, x12
    ldr x12, [x9, #MASK_B]
    orr x8, x8, x12
add_masks_done:
    ret

drawer_listed: .asciz "[armory-drawer] listed "
drawer_child: .asciz " (child)\n"
drawer_adult: .asciz " (adult)\n"
    .balign 4
// 32-byte rows: usable mask (bit 0 child, bit 1 adult), then the actor name.
armory_table:
    ARMORY_ROWS
    .byte 0
    .balign 4
