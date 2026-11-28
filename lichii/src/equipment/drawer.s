// Hyrule Armory Drawer - Armory mode for the native quick select (test build).
//
// L / L1 opens the same quick-select screen as R / R1. Each time the screen's list is rebuilt
// (0xA6E0D0, sequence node SeqOneShotSortShortCut), the game asks a filter for every pouch entry
// whether to list it: the call at 0xA6E1E4 to NATIVE_FILTER (0x596AF0). The bridge sends that
// call here:
//   x0 = pouch, x1 = name object (*x1 = char *), w2 = slot, x3 = pouch-table entry,
//   w4 = age flag (1 = child; same byte the item captions use for "Adult only"),
//   returns w0 = list it.
// With L held and R not held on the primary controller, only owned Swords and Shields usable at
// Link's current age are listed (the pouch only holds owned entries). In every other case the
// native filter runs with the untouched arguments, so R / R1 behaves exactly as stock. Selecting
// an entry runs the stock commit (0x33BA470 -> 0xA7ACD0 + "Equipment switch").
// Read-only: the controller and the game strings are only read.
//
// DATA_PAGE: +0x118 lines logged by the drawer.

on_filter:
    stp x29, x30, [sp, #-0x60]!
    mov x29, sp
    stp x0, x1, [sp, #0x10]
    stp x2, x3, [sp, #0x20]
    stp x4, x19, [sp, #0x30]
    stp x20, x21, [sp, #0x40]
    str x8, [sp, #0x50]

    // primary controller: 0x3B25E00(manager, index 0, no custom mapping)
    mload x8, CONTROLLER_CELL
    cbz x8, filter_native
    ldr x0, [x8]
    cbz x0, filter_native
    mov w1, wzr
    mov w2, wzr
    mcall CONTROLLER_GET
    cbz x0, filter_native
    ldr x8, [x0, #MASK_A]
    ldr x9, [x0, #MASK_B]
    orr x8, x8, x9
    tbz x8, #L_BIT, filter_native
    tbnz x8, #R_BIT, filter_native

    // Armory mode: the entry's name against the table, for this age
    ldr x9, [sp, #0x18]
    cbz x9, filter_reject
    ldr x19, [x9]
    cbz x19, filter_reject
    ldr w20, [sp, #0x30]
    and w20, w20, #1                   // 1 = child
    adr x21, armory_table
table_next:
    ldrb w8, [x21]                     // usable mask: bit 0 child, bit 1 adult; 0 = end
    cbz w8, filter_reject
    add x10, x21, #1
    mov x11, x19
table_compare:
    ldrb w12, [x10], #1
    ldrb w13, [x11], #1
    cmp w12, w13
    b.ne table_skip
    cbnz w12, table_compare
    // name matches
    cbz w20, adult_check
    tbz w8, #0, filter_reject
    b filter_accept
adult_check:
    tbz w8, #1, filter_reject
    b filter_accept
table_skip:
    add x21, x21, #32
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
filter_return:
    ldr x8, [sp, #0x50]
    ldp x20, x21, [sp, #0x40]
    ldr x19, [sp, #0x38]
    ldp x29, x30, [sp], #0x60
    ret

filter_native:
    ldp x0, x1, [sp, #0x10]
    ldp x2, x3, [sp, #0x20]
    ldp x4, x19, [sp, #0x30]
    ldp x20, x21, [sp, #0x40]
    ldr x8, [sp, #0x50]
    ldp x29, x30, [sp], #0x60
    mjump NATIVE_FILTER

drawer_listed: .asciz "[armory-drawer] listed "
drawer_child: .asciz " (child)\n"
drawer_adult: .asciz " (adult)\n"
    .balign 4
// 32-byte rows: usable mask (bit 0 child, bit 1 adult), then the actor name.
armory_table:
    ARMORY_ROWS
    .byte 0
    .balign 4
