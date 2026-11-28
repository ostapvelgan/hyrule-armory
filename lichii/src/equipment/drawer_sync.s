// V1.0 input and presentation for the shared shortcut screen.
.equ SYNC_UI_LAYOUT,      0x198
.equ SYNC_UI_PANES,       0x1a0
.equ SYNC_OUTER_LAYOUT,   0x1d0
.equ SYNC_NAME_DROP,      80
.equ SYNC_NATIVE_CLEAR,   0x33A6A40

sync_sort_toggle:
    stp x0, x30, [sp, #-0x10]!
    bl sync_detect_armory
    ldp x0, x30, [sp], #0x10
    cbnz w11, sync_sort_done
    mjump 0x33ABF80
sync_sort_done:
    ret

sync_sort_read:
    adrp x16, DATA_PAGE
    ldr w17, [x16, #0x140]
    cbz w17, sync_stock_sort_read
    mov w0, wzr                       // the builder's normal type-order branch
    ret
sync_stock_sort_read:
    mjump 0x20FD90

// The enclosing UIShortCutScreen owns the sort window and button guide.
// The slide-list layout owns the item name, cursor and equipment tiles.
sync_open_sort_panes:
    adrp x16, DATA_PAGE
    ldr x17, [x19, #0x28]
    str x17, [x16, #SYNC_OUTER_LAYOUT]
    mjump 0x208350

// Still under the native list-builder lock. Consume two nodes from its
// free list and copy a valid display record so both cells realize as ordinary
// buttons. The two tags live in our own order snapshot, outside the pouch.
sync_append_blanks:
    adrp x16, DATA_PAGE
    ldr w8, [x16, #0x140]
    cbz w8, sync_unlock_list
    ldr w8, [x16, #GRID_BUILD_ORDER]
    cbz w8, sync_unlock_list
    add x17, x19, #0x498
    ldp w9, w10, [x17]                // current count, capacity
    sub w11, w9, #1
    cmp w11, #5
    b.hi sync_unlock_list
    add w11, w9, #2
    cmp w10, w11
    b.lt sync_unlock_list
    ldp x12, x13, [x17, #8]           // entry vector, free-list head
    cbz x13, sync_unlock_list
    ldr x14, [x13]
    cbz x14, sync_unlock_list
    ldr x15, [x14]
    ldr x17, [x12]
    ldr x17, [x17]
    str x17, [x13]
    str x17, [x14]
    str x15, [x19, #0x4a8]
sync_shift_entry:
    sub w9, w9, #1
    ldr x10, [x12, w9, uxtw #3]
    add w15, w9, #2
    str x10, [x12, w15, uxtw #3]
    cbnz w9, sync_shift_entry
    stp x13, x14, [x12]
    str w11, [x19, #0x498]
    mov w9, #(SYNC_BLANK_SWORD | (SYNC_BLANK_SHIELD << 4))
    orr w8, w9, w8, lsl #8
    str w8, [x16, #GRID_BUILD_ORDER]
sync_unlock_list:
    mjump 0x3C42470

// Restore the remembered row. Start an unequipped category on its blank
// so a single rightward move can re-equip even the only owned item.
sync_restore_row:
    str x30, [sp, #-0x10]!
    ldr w1, [x24, #SYNC_LAST_ROW]
 .ifdef SYNC_START_BLANK
    // (written 3 minutes after the v1.0 release ZIP, never shipped: an unequipped category starts on its blank)
    mov w2, #0x1f
    mov w3, #0xe0
    cmp w1, #0
    csel w2, w2, w3, eq
    ldr w3, [x24, #GRID_EQUIPPED]
    and w2, w2, w3
 .endif
    mov w8, w25
    mov w9, wzr
    mov w26, w23
sync_find_row_slot:
    and w10, w8, #0xf
    sync_row w11, w10
    cmp w11, w1
    b.ne sync_find_row_next
    mov w26, w9
 .ifdef SYNC_START_BLANK
    cbz w2, sync_row_slot_found
 .endif
    cmp w10, #SYNC_BLANK_SWORD
    b.lo sync_row_slot_found
sync_find_row_next:
    lsr w8, w8, #4
    add w9, w9, #1
    cmp w9, w22
    b.lo sync_find_row_slot
sync_row_slot_found:
    cmp w26, w23
    b.eq sync_row_slot_unchanged
    bl sync_select_slot
    b sync_row_slot_restored
sync_row_slot_unchanged:
    bl sync_label_blank
sync_row_slot_restored:
    ldr x30, [sp], #0x10
    ret

// Called with the grid update's persistent screen, slide, and index registers.
sync_select_slot:
    str x30, [sp, #-0x10]!
    str w26, [x20, #0x4c]
    mov x0, x19
    mov w1, w23
    mov w2, w26
    mcall GRID_MOVE_HIGHLIGHT
    mov w23, w26
    mov x0, x19
    mov w1, w23
    mcall GRID_REFRESH_NAME
    ldr x30, [sp], #0x10
    b sync_label_blank

sync_label_blank:
    lsl w8, w23, #2
    lsr w8, w25, w8
    and w8, w8, #0xf
    cmp w8, #SYNC_BLANK_SWORD
    b.lo sync_label_done
    stp x29, x30, [sp, #-0x70]!
    adr x9, sync_unequip_shield
    adr x10, sync_unequip_sword
    csel x9, x10, x9, eq
    str x9, [sp, #0x10]
    add x0, sp, #0x18
    mcall 0xA66F70                    // initialize native text descriptor
    add x0, sp, #0x18
    add x1, sp, #0x10
    mcall 0xA6A950                    // set plain text from SafeString
    ldr x0, [x19, #0x20]
    adr x1, sync_name_pane
    add x2, sp, #0x18
    mov w3, #1
    mov x4, xzr
    mcall 0xA67D30
    ldp x29, x30, [sp], #0x70
sync_label_done:
    ret

// Use the native clear used by 0x33A780C. Resolve the actual equipped
// actor again at release; the blank's display record is never the target.
sync_clear_equipped:
    stp x29, x30, [sp, #-0x40]!
    stp x19, x20, [sp, #0x10]
    mov x19, x0
    mov w20, w1
    mload x9, GAME_DATA_CELL
    bl plausible
    cbz x9, sync_clear_done
    ldr x9, [x9]
    bl plausible
    cbz x9, sync_clear_done
    mov x0, x9
    str xzr, [sp, #0x20]
    add x1, sp, #0x20
    mov w8, #0x3bc0
    add x2, x19, x8
    movz w3, #0x3a1d
    movk w3, #0xb6f1, lsl #16
    cbz w20, sync_read_for_clear
    movz w3, #0x7ea3
    movk w3, #0x820a, lsl #16
sync_read_for_clear:
    mcall GRID_READ_EQUIPPED
    tbz w0, #0, sync_clear_done
    ldr x0, [sp, #0x20]
    bl gear_row_v08
    cbz x0, sync_clear_done
    cmp w1, #5
    cset w8, hs
    cmp w8, w20
    b.ne sync_clear_done
    add x8, x0, #1
    str x8, [sp, #0x20]
    mov x0, x19
    add x1, sp, #0x20
    mov w2, wzr
    mcall SYNC_NATIVE_CLEAR
    adr x0, sync_clear_message
    adr x1, sync_clear_message_end
    bl extra_log_v08
sync_clear_done:
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

// Each record holds a pane and its original Y or visibility. Store the
// layout identity so R1 only restores values on the same living layout.
sync_adjust_ui:
    mov w1, #1
    b sync_ui
sync_restore_ui:
    mov w1, wzr
sync_ui:
    stp x29, x30, [sp, #-0x40]!
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    mov x19, x0
    mov w22, w1
    adrp x20, DATA_PAGE
    ldr x8, [x20, #SYNC_UI_LAYOUT]
    cmp x8, x19
    cbz w22, sync_ui_restore
    b.eq sync_ui_done
    str x19, [x20, #SYNC_UI_LAYOUT]
    b sync_ui_begin
sync_ui_restore:
    b.ne sync_ui_done
    str xzr, [x20, #SYNC_UI_LAYOUT]
sync_ui_begin:
    add x20, x20, #SYNC_UI_PANES
    mov w21, wzr
sync_ui_pane:
    cbz w22, sync_ui_load
    mov x0, x19
    adr x1, sync_name_pane
    cbz w21, sync_ui_find
    adrp x16, DATA_PAGE
    ldr x0, [x16, #SYNC_OUTER_LAYOUT]
    adr x1, sync_sort_pane
    cmp w21, #1
    b.eq sync_ui_find
    adr x1, sync_sort_guide
sync_ui_find:
    cbz x0, sync_ui_save
    mcall GRID_FIND_PANE
sync_ui_save:
    str x0, [x20]
    cbz x0, sync_ui_next
    cbz w21, sync_ui_name_save
    ldr w8, [x0, #0xa8]
    and w8, w8, #1
    str w8, [x20, #8]
    mov w1, wzr
    b sync_ui_visible
sync_ui_name_save:
    ldr w8, [x0, #0x70]
    str w8, [x20, #8]
    b sync_ui_translate
sync_ui_load:
    ldr x0, [x20]
    cbz x0, sync_ui_next
    cbz w21, sync_ui_translate
    ldr w1, [x20, #8]
sync_ui_visible:
    mcall GRID_SET_VISIBLE
    b sync_ui_next
sync_ui_translate:
    ldr s0, [x0, #0x6c]
    ldr s1, [x20, #8]
    cbz w22, sync_ui_apply_y
    mov w8, #SYNC_NAME_DROP
    scvtf s2, w8
    fsub s1, s1, s2
sync_ui_apply_y:
    mcall GRID_SET_TRANSLATE
sync_ui_next:
    add x20, x20, #16
    add w21, w21, #1
    cmp w21, #3
    b.lo sync_ui_pane
sync_ui_done:
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

sync_name_pane: .asciz "T_Text_00"
sync_sort_pane: .asciz "Pa_SortWindow_00"
sync_sort_guide: .asciz "Pa_Guide_00"
sync_unequip_sword: .asciz "Unequip Sword"
sync_unequip_shield: .asciz "Unequip Shield"
sync_clear_message: .ascii "[armory-sync] native unequip requested\n"
sync_clear_message_end:
    .balign 4
