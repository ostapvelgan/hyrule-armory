// Hyrule Armory - Equipment Change Probe (read-only development diagnostic).
//
// One hook: the entry of the game's equip-by-name routine (EQUIP_ROUTINE, 0xA7ACD0), which
// the pause equipment menu (0xA70CF4), the shortcut screen's equip commit (0x33BA7B8) and
// 19 other native callers use. The bridge in main branches here instead of executing the
// routine's first instruction (pacibsp). This handler only reads memory and logs one line,
// then restores every register, executes pacibsp itself and resumes the native routine at
// EQUIP_ROUTINE + 4. It never writes game memory; its own state lives in DATA_PAGE.
//
// Log line (Lichii log/eden_log.txt):
//   [equip-probe] equip name=<item> kind=<x2 low 32> arg3=<w3> obj=<pouch|other>
//     from=<caller> < <caller's caller> < <...> < <...> cat=<0 item|1 head|2 boot|->
//     sword=<pouch EquipWeapon> shield=<pouch EquipShield>
// Return addresses are main offsets (00000000 = frame chain ended or left the stack).
// Identical consecutive calls (same name, kind and caller) are logged once; at most
// LOG_LIMIT lines per boot.
//
// DATA_PAGE: +0x100 main base, +0x108 last call signature, +0x110 lines logged.

module_init:
 .ifdef ARMORY_SYNC
    need_word HOOK_ARMORY_SYNC_SORT_TOGGLE_LO, HOOK_ARMORY_SYNC_SORT_TOGGLE_HI, SIG_ARMORY_SYNC_SORT_TOGGLE_LO, SIG_ARMORY_SYNC_SORT_TOGGLE_HI
    need_word HOOK_ARMORY_SYNC_SORT_READ_LO, HOOK_ARMORY_SYNC_SORT_READ_HI, SIG_ARMORY_SYNC_SORT_READ_LO, SIG_ARMORY_SYNC_SORT_READ_HI
    need_word HOOK_ARMORY_SYNC_APPEND_BLANKS_LO, HOOK_ARMORY_SYNC_APPEND_BLANKS_HI, SIG_ARMORY_SYNC_APPEND_BLANKS_LO, SIG_ARMORY_SYNC_APPEND_BLANKS_HI
    need_word HOOK_ARMORY_SYNC_SORT_PANES_LO, HOOK_ARMORY_SYNC_SORT_PANES_HI, SIG_ARMORY_SYNC_SORT_PANES_LO, SIG_ARMORY_SYNC_SORT_PANES_HI
 .endif
 .ifdef DRAWER_V092
    need_word HOOK_ARMORY_DRAWER_V092_GRID_POSITION_LO, HOOK_ARMORY_DRAWER_V092_GRID_POSITION_HI, SIG_ARMORY_DRAWER_V092_GRID_POSITION_LO, SIG_ARMORY_DRAWER_V092_GRID_POSITION_HI
    slot_addr SLOT_DRAWER_GRID_POSITION_LO, SLOT_DRAWER_GRID_POSITION_HI
    mov x4, x10
 .endif
 .ifdef DRAWER_V09
    need_word HOOK_ARMORY_DRAWER_V09_GRID_UPDATE_LO, HOOK_ARMORY_DRAWER_V09_GRID_UPDATE_HI, SIG_ARMORY_DRAWER_V09_GRID_UPDATE_LO, SIG_ARMORY_DRAWER_V09_GRID_UPDATE_HI
    need_word CODE_33C9274_LO, CODE_33C9274_HI, ORIG_33C9274_LO, ORIG_33C9274_HI
    slot_addr SLOT_DRAWER_GRID_LO, SLOT_DRAWER_GRID_HI
    mov x5, x10
 .endif
 .ifdef DRAWER_V08
    need_word HOOK_ARMORY_DRAWER_V08_OPEN_ASSIGN_LO, HOOK_ARMORY_DRAWER_V08_OPEN_ASSIGN_HI, SIG_ARMORY_DRAWER_V08_OPEN_ASSIGN_LO, SIG_ARMORY_DRAWER_V08_OPEN_ASSIGN_HI
    need_word HOOK_ARMORY_DRAWER_V08_CLOSE_ASSIGN_LO, HOOK_ARMORY_DRAWER_V08_CLOSE_ASSIGN_HI, SIG_ARMORY_DRAWER_V08_CLOSE_ASSIGN_LO, SIG_ARMORY_DRAWER_V08_CLOSE_ASSIGN_HI
    need_word HOOK_ARMORY_DRAWER_V08_SLOT_ICON_LO, HOOK_ARMORY_DRAWER_V08_SLOT_ICON_HI, SIG_ARMORY_DRAWER_V08_SLOT_ICON_LO, SIG_ARMORY_DRAWER_V08_SLOT_ICON_HI
    slot_addr SLOT_DRAWER_ASSIGN_LO, SLOT_DRAWER_ASSIGN_HI
    mov x6, x10
    slot_addr SLOT_DRAWER_ICON_LO, SLOT_DRAWER_ICON_HI
    mov x7, x10
 .endif
    need_word HOOK_EQUIP_PROBE_EQUIP_LO, HOOK_EQUIP_PROBE_EQUIP_HI, SIG_EQUIP_PROBE_EQUIP_LO, SIG_EQUIP_PROBE_EQUIP_HI
    need_word CODE_A7ACD4_LO, CODE_A7ACD4_HI, ORIG_A7ACD4_LO, ORIG_A7ACD4_HI
 .if DRAWER
    need_word HOOK_ARMORY_DRAWER_FILTER_LO, HOOK_ARMORY_DRAWER_FILTER_HI, SIG_ARMORY_DRAWER_FILTER_LO, SIG_ARMORY_DRAWER_FILTER_HI
    slot_addr SLOT_DRAWER_FILTER_LO, SLOT_DRAWER_FILTER_HI
    mov x12, x10
 .endif
 .if DRAWER_V07
    need_word HOOK_ARMORY_DRAWER_V07_CONTAINER_LO, HOOK_ARMORY_DRAWER_V07_CONTAINER_HI, SIG_ARMORY_DRAWER_V07_CONTAINER_LO, SIG_ARMORY_DRAWER_V07_CONTAINER_HI
    need_word HOOK_ARMORY_DRAWER_V07_ENTRY_LO, HOOK_ARMORY_DRAWER_V07_ENTRY_HI, SIG_ARMORY_DRAWER_V07_ENTRY_LO, SIG_ARMORY_DRAWER_V07_ENTRY_HI
    need_word HOOK_ARMORY_DRAWER_V07_ARRAY1_LO, HOOK_ARMORY_DRAWER_V07_ARRAY1_HI, SIG_ARMORY_DRAWER_V07_ARRAY1_LO, SIG_ARMORY_DRAWER_V07_ARRAY1_HI
    need_word HOOK_ARMORY_DRAWER_V07_ARRAY2_LO, HOOK_ARMORY_DRAWER_V07_ARRAY2_HI, SIG_ARMORY_DRAWER_V07_ARRAY2_LO, SIG_ARMORY_DRAWER_V07_ARRAY2_HI
    need_word HOOK_ARMORY_DRAWER_V07_ARRAY3_LO, HOOK_ARMORY_DRAWER_V07_ARRAY3_HI, SIG_ARMORY_DRAWER_V07_ARRAY3_LO, SIG_ARMORY_DRAWER_V07_ARRAY3_HI
    need_word HOOK_ARMORY_DRAWER_V07_ARRAY4_LO, HOOK_ARMORY_DRAWER_V07_ARRAY4_HI, SIG_ARMORY_DRAWER_V07_ARRAY4_LO, SIG_ARMORY_DRAWER_V07_ARRAY4_HI
    slot_addr SLOT_DRAWER_CONTAINER_LO, SLOT_DRAWER_CONTAINER_HI
    mov x13, x10
    slot_addr SLOT_DRAWER_ENTRY_LO, SLOT_DRAWER_ENTRY_HI
    mov x14, x10
    slot_addr SLOT_DRAWER_ARRAY_LO, SLOT_DRAWER_ARRAY_HI
    mov x15, x10
 .endif
 .ifdef ARMORY_SYNC
    slot_addr SLOT_DRAWER_SORT_TOGGLE_LO, SLOT_DRAWER_SORT_TOGGLE_HI
    adr x11, sync_sort_toggle
    stlr x11, [x10]
    slot_addr SLOT_DRAWER_SORT_READ_LO, SLOT_DRAWER_SORT_READ_HI
    adr x11, sync_sort_read
    stlr x11, [x10]
    slot_addr SLOT_DRAWER_APPEND_BLANKS_LO, SLOT_DRAWER_APPEND_BLANKS_HI
    adr x11, sync_append_blanks
    stlr x11, [x10]
    slot_addr SLOT_DRAWER_SORT_PANES_LO, SLOT_DRAWER_SORT_PANES_HI
    adr x11, sync_open_sort_panes
    stlr x11, [x10]
 .endif
    slot_addr SLOT_EQUIP_PROBE_LO, SLOT_EQUIP_PROBE_HI
 .ifdef DRAWER_V092
    adr x11, on_grid_position
    stlr x11, [x4]
 .endif
 .ifdef DRAWER_V09
    adr x11, on_grid_update
    stlr x11, [x5]
 .endif
 .ifdef DRAWER_V08
    adr x11, on_assign
    stlr x11, [x6]
    adr x11, on_slot_icon
    stlr x11, [x7]
 .endif
    adr x11, on_equip
    stlr x11, [x10]
 .if DRAWER
    adr x11, on_filter
    stlr x11, [x12]
 .endif
 .if DRAWER_V07
    adr x11, on_container
    stlr x11, [x13]
    adr x11, on_entry
    stlr x11, [x14]
    adr x11, on_array
    stlr x11, [x15]
 .endif
    adr x0, ready_text
    adr x1, ready_end
    b init_log

// Entered from the bridge with the routine's arguments in x0-x7 and the caller's
// x29 / x30 / sp, exactly as at EQUIP_ROUTINE.
on_equip:
    stp x29, x30, [sp, #-0x180]!
    mov x29, sp
    stp x0, x1, [sp, #0x10]
    stp x2, x3, [sp, #0x20]
    stp x4, x5, [sp, #0x30]
    stp x6, x7, [sp, #0x40]
    stp x8, x19, [sp, #0x50]
    stp x20, x21, [sp, #0x60]
    stp x22, x23, [sp, #0x70]
    adrp x20, DATA_PAGE
    ldr w8, [x20, #0x110]
    cmp w8, #LOG_LIMIT
    b.hs equip_done

    // name = *(char **)x1 (a FixedSafeString-style object), may be absent
    mov x22, xzr
    ldr x9, [sp, #0x18]
    cbz x9, name_read
    ldr x22, [x9]
name_read:
    // signature = FNV-1a(name) << 32 ^ caller ^ kind (deduplicates repeated calls)
    movz w21, #0x9dc5
    movk w21, #0x811c, lsl #16
    movz w13, #0x0193
    movk w13, #0x0100, lsl #16
    cbz x22, hashed
    mov x10, x22
    mov w11, #64
hash_next:
    ldrb w12, [x10], #1
    cbz w12, hashed
    eor w21, w21, w12
    mul w21, w21, w13
    subs w11, w11, #1
    b.ne hash_next
hashed:
    ldr x9, [sp, #0x08]                // caller's return address
    eor x9, x9, x21, lsl #32
    ldr w10, [sp, #0x20]               // kind (low 32 bits of x2)
    eor x9, x9, x10
    ldr x10, [x20, #0x108]
    cmp x9, x10
    b.eq equip_done
    str x9, [x20, #0x108]

    add x19, sp, #0x80                 // message cursor
    add x23, sp, #0x17f                // last byte, kept for the newline
    adr x0, text_prefix
    bl put_text
    mov x0, x22
    bl put_name
    adr x0, text_kind
    bl put_text
    ldr w0, [sp, #0x20]
    bl put_hex
    adr x0, text_arg3
    bl put_text
    ldr w0, [sp, #0x28]
    bl put_hex

    // the pouch system object [[main + POUCH_CELL]]
    mov x21, xzr
    mload x9, POUCH_CELL
    cbz x9, have_pouch
    ldr x21, [x9]
have_pouch:
    adr x0, text_obj_other
    ldr x9, [sp, #0x10]
    cbz x21, put_obj
    cmp x9, x21
    b.ne put_obj
    adr x0, text_obj_pouch
put_obj:
    bl put_text

    // caller and up to three earlier return addresses from the frame-pointer chain
    adr x0, text_from
    bl put_text
    ldr x0, [sp, #0x08]
    bl put_main_offset
    ldr x9, [sp]                       // the caller's frame record
    add x10, sp, #0x180                // caller's sp: frame records lie above it
    add x11, x10, #0x40, lsl #12       // and within 256 KiB
    mov w12, #3
walk_frame:
    adr x0, text_back
    bl put_text
    mov x0, xzr
    tst x9, #0xf
    b.ne walk_stop
    cmp x9, x10
    b.lo walk_stop
    cmp x9, x11
    b.hs walk_stop
    ldr x0, [x9, #8]
    ldr x9, [x9]
    b walk_put
walk_stop:
    mov x9, xzr
walk_put:
    bl put_main_offset                 // clobbers x0, x14, x15 only
    subs w12, w12, #1
    b.ne walk_frame

    // open shortcut category (native getter; GameData must exist)
    adr x0, text_cat
    bl put_text
    mload x9, GAME_DATA_CELL
    cbz x9, no_category
    ldr x9, [x9]
    cbz x9, no_category
    cbz x21, no_category
    mov x0, x21
    mcall CATEGORY_GETTER
    and w0, w0, #0xf
    bl put_digit
    b category_done
no_category:
    adr x0, text_dash
    bl put_text
category_done:

    // the pouch's current (pre-call) Sword and Shield
    adr x0, text_sword
    bl put_text
    mov x0, xzr
    cbz x21, put_sword
    ldr x0, [x21, #POUCH_WEAPON]
put_sword:
    bl put_name
    adr x0, text_shield
    bl put_text
    mov x0, xzr
    cbz x21, put_shield
    ldr x0, [x21, #POUCH_SHIELD]
put_shield:
    bl put_name

    mov w9, #10
    strb w9, [x19], #1
    add x0, sp, #0x80
    sub x1, x19, x0
    svc #0x27                          // OutputDebugString
    ldr w8, [x20, #0x110]
    add w8, w8, #1
    str w8, [x20, #0x110]

equip_done:
    ldp x0, x1, [sp, #0x10]
    ldp x2, x3, [sp, #0x20]
    ldp x4, x5, [sp, #0x30]
    ldp x6, x7, [sp, #0x40]
    ldp x8, x19, [sp, #0x50]
    ldp x20, x21, [sp, #0x60]
    ldp x22, x23, [sp, #0x70]
    ldp x29, x30, [sp], #0x180
    hint #27                           // pacibsp: the instruction the hook replaced
    mjump EQUIP_RESUME

// ---- message helpers: x19 = cursor, x23 = limit; clobber x0, x9-x15 as noted ----

// put_text(x0 = NUL-terminated text). Clobbers x0, x14.
put_text:
    ldrb w14, [x0], #1
    cbz w14, put_text_done
    cmp x19, x23
    b.hs put_text_done
    strb w14, [x19], #1
    b put_text
put_text_done:
    ret

// put_name(x0 = game string or 0): at most 48 printable bytes, "-" when absent or empty.
// Clobbers x0, x14, x15.
put_name:
    cbz x0, put_name_dash
    ldrb w14, [x0]
    cbz w14, put_name_dash
    mov w15, #48
put_name_next:
    ldrb w14, [x0], #1
    cbz w14, put_name_done
    cmp x19, x23
    b.hs put_name_done
    cmp w14, #0x20
    b.lo put_name_dot
    cmp w14, #0x7e
    b.ls put_name_store
put_name_dot:
    mov w14, #0x2e
put_name_store:
    strb w14, [x19], #1
    subs w15, w15, #1
    b.ne put_name_next
put_name_done:
    ret
put_name_dash:
    adr x0, text_dash
    b put_text

// put_hex(w0): eight hex digits. Clobbers x0, x14, x15.
put_hex:
    mov w15, #28
put_hex_next:
    lsr w14, w0, w15
    and w14, w14, #0xf
    cmp w14, #10
    add w14, w14, #0x30
    b.lo put_hex_store
    add w14, w14, #0x27
put_hex_store:
    cmp x19, x23
    b.hs put_hex_skip
    strb w14, [x19], #1
put_hex_skip:
    subs w15, w15, #4
    b.pl put_hex_next
    ret

// put_main_offset(x0 = address or 0): x0 - main base as eight hex digits (00000000 for 0).
put_main_offset:
    cbz x0, put_hex
    ldr x14, [x20, #0x100]
    sub x0, x0, x14
    b put_hex

// put_digit(w0 = 0-15): one hex digit. Clobbers x14.
put_digit:
    cmp w0, #10
    add w14, w0, #0x30
    b.lo put_digit_store
    add w14, w14, #0x27
put_digit_store:
    cmp x19, x23
    b.hs put_digit_done
    strb w14, [x19], #1
put_digit_done:
    ret

 .if DRAWER
ready_text: .ascii "[armory-drawer] ready: L / L1 opens Armory mode (test build)\n"
ready_end:
init_failed_text: .ascii "[armory-drawer] bridge unavailable\n"
init_failed_end:
 .else
ready_text: .ascii "[equip-probe] ready: logging native equip calls (read-only)\n"
ready_end:
init_failed_text: .ascii "[equip-probe] bridge unavailable\n"
init_failed_end:
 .endif
text_prefix: .asciz "[equip-probe] equip name="
text_kind: .asciz " kind="
text_arg3: .asciz " arg3="
text_obj_pouch: .asciz " obj=pouch"
text_obj_other: .asciz " obj=other"
text_from: .asciz " from="
text_back: .asciz " < "
text_cat: .asciz " cat="
text_sword: .asciz " sword="
text_shield: .asciz " shield="
text_dash: .asciz "-"
    .balign 4
