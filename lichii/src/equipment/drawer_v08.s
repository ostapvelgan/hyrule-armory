// The native screen still owns its slots, cursor and close sequence.
// Reuse the v0.7 equipment list and intercept only this screen's assignments
// and its visual slot setup. Scratch data belongs to this module.
.equ ARMORY_SCREEN,  0x148  // screen identity captured at open, or zero for stock
.equ OPEN_GEAR,      0x150  // accepted equipment snapshot for this open
.equ CURSOR_MOVED,   0x154  // native horizontal navigation changed the position
.equ EXTRA_LOG,      0x158  // shared cap for the new diagnostic lines
.equ OPEN_ARRAY_LR,  0x33C8C94
.equ NAME_ARRAY_LR,  0x33C8F8C
.equ NAV_NAME_LR,    0x33C95C4
.equ CLOSE_ASSIGN_LR, 0x33C9AB8
.equ NATIVE_ASSIGN,  0x1211C00
.equ NATIVE_EQUIP_NAME, 0xA7ACD0
.equ NATIVE_EQUIP_EVENT, 0x33AC230
.equ NATIVE_SETUP_SLOT, 0xA75EF0
.equ NATIVE_ICON_REQUEST, 0xA73920

// Offset of a link or saved return address in the original main mapping.
// x16 receives main+offset. Preserve the native arguments.
.macro main_at offset
    adrp x16, DATA_PAGE
    ldr x16, [x16, #0x100]
    movz x17, #(\offset & 0xffff)
    movk x17, #(\offset >> 16), lsl #16
    add x16, x16, x17
.endm

array_v08:
    main_at OPEN_ARRAY_LR
    cmp x30, x16
    b.eq open_array_v08
    main_at NAME_ARRAY_LR
    cmp x30, x16
    b.ne choose_array_v08
    adrp x16, DATA_PAGE
    ldr x17, [x16, #ARMORY_SCREEN]
    cmp x19, x17
    b.ne choose_array_v08
    // 0x33C8F50 preserves its caller's LR at [x29+8]. Only the
    // navigation caller follows a real change of cursor position.
    // Compare the user-space address bits of the signed frame return.
    main_at NAV_NAME_LR
    ldr x17, [x29, #8]
    and x17, x17, #0x0000ffffffffffff
    cmp x16, x17
    b.ne choose_array_v08
    adrp x16, DATA_PAGE
    mov w17, #1
    str w17, [x16, #CURSOR_MOVED]
    b choose_array_v08
open_array_v08:
 .ifdef DRAWER_V09
    b grid_open_array
grid_open_resume:
 .endif
    adrp x16, DATA_PAGE
    str xzr, [x16, #ARMORY_SCREEN]
    str wzr, [x16, #CURSOR_MOVED]
    str wzr, [x16, #OPEN_GEAR]
    ldr w17, [x16, #0x140]
    cbz w17, pass_array_v08
    ldr w17, [x16, #BUILD_GEAR]
    str w17, [x16, #OPEN_GEAR]
    str x19, [x16, #ARMORY_SCREEN]
    b gear_array_v08
choose_array_v08:
    // Callers before open still need the array that matches the built list.
    adrp x16, DATA_PAGE
    ldr w17, [x16, #0x140]
    cbz w17, pass_array_v08
gear_array_v08:
    mov w1, #1
pass_array_v08:
    mjump NATIVE_ARRAY

on_assign:
    adrp x16, DATA_PAGE
    ldr x17, [x16, #ARMORY_SCREEN]
    cmp x19, x17
    b.ne pass_assign_v08
    cbz x17, pass_assign_v08
    main_at CLOSE_ASSIGN_LR
    cmp x16, x30
    b.ne suppress_open_v08
    // The native before-close handler excludes cancels and empty names
    // before this call. Also require a cursor change in this opening.
    adrp x16, DATA_PAGE
    ldr w17, [x16, #CURSOR_MOVED]
    str wzr, [x16, #CURSOR_MOVED]
    cbz w17, suppress_neutral_v08
    stp x29, x30, [sp, #-0x80]!
    mov x29, sp
    stp x20, x21, [sp, #0x10]
    mov x20, x0                        // pouch
    mov w21, w1                        // current age, passed by native handler
    mov x9, x20
    bl plausible
    cbz x9, skip_equip_v08
 .ifdef ARMORY_SYNC
    adrp x16, DATA_PAGE
    ldr w8, [x16, #GRID_OPEN_ORDER]
    ldr w9, [x16, #GRID_BUILD_ORDER]
    cmp w8, w9
    b.ne skip_equip_v08
    ldr x9, [x19, #0x68]
    cbz x9, skip_equip_v08
    ldr w10, [x9, #0x4c]
    cmp w10, #8
    b.hs skip_equip_v08
    lsl w10, w10, #2
    lsr w8, w8, w10
    and w8, w8, #0xf
    cbz w8, skip_equip_v08
    subs w1, w8, #SYNC_BLANK_SWORD
    b.lo sync_equip_owned
    cmp w1, #1
    b.hi skip_equip_v08
    mov x0, x20
    bl sync_clear_equipped
    b equip_end_v08
sync_equip_owned:
 .endif
    ldr x0, [x19, #0x2b0]              // native hovered name, may be stale/empty
    bl gear_row_v08
    cbz x0, skip_equip_v08
    adrp x16, DATA_PAGE
    ldr w17, [x16, #OPEN_GEAR]
    ldr w8, [x16, #BUILD_GEAR]
    and w17, w17, w8
    lsr w17, w17, w1
    tbz w17, #0, skip_equip_v08
    ldrb w8, [x0]
    cmp w21, #1
    b.hi skip_equip_v08
    eor w9, w21, #1                  // bit 0 child, bit 1 adult
    lsr w8, w8, w9
    tbz w8, #0, skip_equip_v08
    // Copy the bounded, validated name into a local 64-byte string object.
    add x9, sp, #0x2c
    str x9, [sp, #0x20]
    mov w10, #0x40
    str w10, [sp, #0x28]
    strb wzr, [sp, #0x6b]
    add x0, x0, #1
equip_name_copy_v08:
    ldrb w10, [x0], #1
    strb w10, [x9], #1
    cbnz w10, equip_name_copy_v08
 .ifdef ARMORY_OWNED
    // (Sync v1.1) owned at release too, or nothing is equipped
    mov x0, x20
    add x1, sp, #0x20
    mov w2, #1
    mov w3, wzr
    mcall OWNED_COUNT
    cmp w0, #1
    b.lt skip_equip_v08
 .endif
    mov x0, x20
    add x1, sp, #0x20
    mov w2, #3
    mov w3, wzr
    mcall NATIVE_EQUIP_NAME
    mov x0, x20
    add x1, sp, #0x20
    mov w2, #1
    mcall NATIVE_EQUIP_EVENT
    b equip_end_v08
skip_equip_v08:
    adr x0, reject_text_v08
    adr x1, reject_end_v08
    bl extra_log_v08
equip_end_v08:
    ldp x20, x21, [sp, #0x10]
    ldp x29, x30, [sp], #0x80
    ret
suppress_open_v08:
    adr x0, open_text_v08
    adr x1, open_end_v08
    b extra_log_v08
suppress_neutral_v08:
    adr x0, neutral_text_v08
    adr x1, neutral_end_v08
    b extra_log_v08
pass_assign_v08:
    mjump NATIVE_ASSIGN

on_slot_icon:
    adrp x16, DATA_PAGE
    ldr w17, [x16, #0x140]
    cbz w17, pass_slot_icon_v08
    stp x29, x30, [sp, #-0x80]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    mov x19, x0                        // shortcut's native slot instance
 .ifdef ARMORY_SYNC
    mov x9, x20                        // visual index object in the native caller
    bl plausible
    mov w22, wzr
    cbz x9, sync_slot_index_ready
    ldr w8, [x9]
    cmp w8, #8
    b.hs sync_slot_index_ready
    adrp x9, DATA_PAGE
    ldr w22, [x9, #GRID_BUILD_ORDER]
    lsl w8, w8, #2
    lsr w22, w22, w8
    and w22, w22, #0xf
sync_slot_index_ready:
 .endif
    mov x20, x1                        // name object from the equipment array
    // Keep the native slot name/highlight setup. -1 skips the item-only
    // texture helper, so it can't queue an item texture for this slot.
    mov w2, #-1
    mcall NATIVE_SETUP_SLOT
 .ifdef ARMORY_SYNC
    cmp w22, #SYNC_BLANK_SWORD
    b.hs slot_icon_done_v08
 .endif
    ldr x0, [x20]
    bl gear_row_v08
    cbz x0, slot_icon_done_v08
    mov x21, x0
 .ifdef DRAWER_V09
    mov x0, x19
    bl grid_style_icon_equipment
 .endif
    ldr x9, [x19, #0x80]               // same slot icon part as native 0xA75EF0
    bl plausible
    cbz x9, slot_icon_done_v08
    mov x22, x9
    ldr x9, [x22, #0x30]               // main picture replacer
    bl plausible
    cbz x9, slot_icon_done_v08
    mov x0, x9
    add x8, x21, #1
    str x8, [sp, #0x30]
    add x1, sp, #0x30
    mov w2, #1                        // hide the previous texture while loading
    mcall NATIVE_ICON_REQUEST
    ldr x9, [x22, #0x38]               // shadow picture replacer
    bl plausible
    cbz x9, slot_icon_done_v08
    mov x22, x9
    add x9, sp, #0x48
    str x9, [sp, #0x38]                // local shadow-name object
    mov w8, #0x38
    str w8, [sp, #0x40]
    add x10, x21, #1
shadow_copy_v08:
    ldrb w8, [x10], #1
    cbz w8, shadow_suffix_v08
    strb w8, [x9], #1
    b shadow_copy_v08
shadow_suffix_v08:
    mov w8, #0x535f                   // "_S"
    movk w8, #0x68, lsl #16          // "h\0"
    str w8, [x9]
    mov x0, x22
    add x1, sp, #0x38
    mov w2, #1
    mcall NATIVE_ICON_REQUEST
    adr x0, icon_text_v08
    adr x1, icon_end_v08
    bl extra_log_v08
slot_icon_done_v08:
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x80
    ret
pass_slot_icon_v08:
 .ifdef DRAWER_V09
    b grid_stock_slot
 .else
    mjump NATIVE_SETUP_SLOT
 .endif

// Exact, bounded actor-name lookup. Return row and zero-based bit index.
gear_row_v08:
    cmp x0, #0x10, lsl #12
    b.lo gear_absent_v08
    mov x8, x0
    adr x0, armory_table
    mov w1, wzr
gear_row_next_v08:
    ldrb w9, [x0]
    cbz w9, gear_absent_v08
    add x10, x0, #1
    mov x11, x8
gear_match_v08:
    ldrb w12, [x10], #1
    ldrb w13, [x11], #1
    cmp w12, w13
    b.ne gear_next_v08
    cbnz w12, gear_match_v08
    ret
gear_next_v08:
    add x0, x0, #32
    add w1, w1, #1
    b gear_row_next_v08
gear_absent_v08:
    mov x0, xzr
    ret

extra_log_v08:
    adrp x9, DATA_PAGE
    ldr w10, [x9, #EXTRA_LOG]
    cmp w10, #80
    b.hs extra_log_done_v08
    add w10, w10, #1
    str w10, [x9, #EXTRA_LOG]
    sub x1, x1, x0
    svc #0x27
extra_log_done_v08:
    ret

open_text_v08: .ascii "[armory-drawer] blocked open assignment\n"
open_end_v08:
neutral_text_v08: .ascii "[armory-drawer] neutral close: no equipment change\n"
neutral_end_v08:
reject_text_v08: .ascii "[armory-drawer] rejected equipment selection\n"
reject_end_v08:
icon_text_v08: .ascii "[armory-drawer] requested icon pair\n"
icon_end_v08:
    .balign 4
