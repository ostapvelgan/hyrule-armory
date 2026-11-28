// Hyrule Armory Drawer v0.6 - Armory mode on the measured hold mask (test build).
//
// v0.5's in-game capture: the list IS rebuilt when L1 / R1 open the screen, but +0x120 / +0x128
// are not button masks (+0x128 held stick floats). The u32 at controller +0x114 (HOLD_MASK) read
// 0x2000 on both L1 opens and 0x4000 on the R1 open, i.e. L = bit 13, R = bit 14 as the R1
// script's checker expects. v0.6 = v0.5 reading that word; the per-build log stays for this test.
// (v0.5 notes follow.)
//
// v0.4 logged only button-state changes: one line at save load, nothing when L1 / R1 opened
// the screen. v0.5 logs EVERY list build (numbered; a build starts when the builder's entry
// index x22 stops increasing) with the OR mask and the raw qwords at controller +0x100..+0x138,
// to tell 'no rebuild on open' from 'rebuilt, but the mask fields read zero'.
// (v0.4 notes follow.)
//
// v0.2 (no Wallet Color Sync) loaded cleanly but L1 still showed the item list and no entry was
// listed. v0.4 = v0.2 logic plus one log line per list build whenever the button state it sees
// changes: the OR of the masks, both raw masks of the index-0 controller, and which of the three
// controller slots are set. Diagnostic lines share the drawer's log cap.
//
// (v0.2 notes follow.)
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
    mov x10, xzr                       // controller manager (0 = none)
    mload x9, CONTROLLER_CELL
    bl plausible
    cbz x9, masks_done
    ldr x10, [x9]
    mov x9, x10
    bl plausible
    mov x10, x9
    cbz x10, masks_done
    ldr x9, [x10, #0xb0]
    bl add_masks
    ldr x9, [x10, #0xd0]
    bl add_masks
    ldr x9, [x10, #0xd8]
    bl add_masks
masks_done:
    b diag_log                         // diagnostic block; branches back to masks_checked
masks_checked:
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
    ldr w12, [x9, #HOLD_MASK]          // u32 hold mask (v0.5 capture: L = bit 13, R = bit 14)
    orr x8, x8, x12
add_masks_done:
    ret

// One line per list build whenever the OR mask differs from the last one logged (and on the first
// call): "[armory-drawer] build buttons=<or> a=<b0+MASK_A> b=<b0+MASK_B> pads=<b0><d0><d8>".
// Entered by a branch from on_filter (x30 is free: on_filter restores the builder's LR from its
// frame). Uses x8 (mask) and x10 (manager or 0); clobbers x0, x1, x9, x11-x15, x30.
diag_log:
    // A new list build starts when the builder's entry index (x22, untouched by the bridge and by
    // on_filter) does not increase. Log every build, numbered, while under the shared cap.
    adrp x9, DATA_PAGE
    ldr w13, [x9, #0x128]
    ldr x12, [x9, #0x130]
    str x22, [x9, #0x130]
    cbz w13, diag_emit
    cmp x22, x12
    b.hi diag_done
diag_emit:
    mov w13, #1
    str w13, [x9, #0x128]
    ldr w12, [x9, #0x138]
    add w12, w12, #1
    str w12, [x9, #0x138]              // builds seen
    ldr w11, [x9, #0x118]
    cmp w11, #DRAWER_LOG_LIMIT
    b.hs diag_done
    add w11, w11, #1
    str w11, [x9, #0x118]
    sub sp, sp, #0x100
    mov x11, sp
    adr x12, diag_prefix
    bl diag_text
    adrp x9, DATA_PAGE
    ldr w0, [x9, #0x138]
    bl diag_hex
    adr x12, diag_buttons
    bl diag_text
    mov x0, x8
    bl diag_hex
    adr x12, diag_pads
    bl diag_text
    mov x13, #0xb0
    bl diag_pad
    mov x13, #0xd0
    bl diag_pad
    mov x13, #0xd8
    bl diag_pad
    adr x12, diag_raw
    bl diag_text
    mov x9, xzr
    cbz x10, diag_raw_done
    ldr x9, [x10, #0xb0]
    bl plausible
    cbz x9, diag_raw_done
    add x9, x9, #0x100                 // raw qwords at controller +0x100 .. +0x138
    mov w13, #8
diag_raw_next:
    ldr x0, [x9], #8
    bl diag_hex
    mov w14, #0x20
    strb w14, [x11], #1
    subs w13, w13, #1
    b.ne diag_raw_next
diag_raw_done:
    mov w14, #10
    strb w14, [x11], #1
    mov x0, sp
    sub x1, x11, x0
    svc #0x27
    add sp, sp, #0x100
diag_done:
    b masks_checked
diag_text:                             // copy NUL-terminated x12 to x11
    ldrb w14, [x12], #1
    cbz w14, diag_text_done
    strb w14, [x11], #1
    b diag_text
diag_text_done:
    ret
diag_hex:                              // 16 hex digits of x0 to x11
    mov w15, #60
diag_hex_next:
    lsr x14, x0, x15
    and w14, w14, #0xf
    cmp w14, #10
    add w14, w14, #0x30
    b.lo diag_hex_store
    add w14, w14, #0x27
diag_hex_store:
    strb w14, [x11], #1
    subs w15, w15, #4
    b.pl diag_hex_next
    ret
diag_pad:                              // '1' if [manager + x13] is set, else '0'
    mov w14, #0x30
    cbz x10, diag_pad_store
    ldr x15, [x10, x13]
    cbz x15, diag_pad_store
    mov w14, #0x31
diag_pad_store:
    strb w14, [x11], #1
    ret

diag_prefix: .asciz "[armory-drawer] build #"
diag_buttons: .asciz " buttons="
diag_pads: .asciz " pads="
diag_raw: .asciz " pad0+100: "
drawer_listed: .asciz "[armory-drawer] listed "
drawer_child: .asciz " (child)\n"
drawer_adult: .asciz " (adult)\n"
    .balign 4
// 32-byte rows: usable mask (bit 0 child, bit 1 adult), then the actor name.
armory_table:
    ARMORY_ROWS
    .byte 0
    .balign 4
