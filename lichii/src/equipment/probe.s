// Development diagnostic. Build once for each independent ExeFS module.
// Poll the current GameData on the UI thread. Keep only a classified ID in
// private module data. The game's transient string pointer is never retained.

module_init:
    need_word HOOK_PROBE_ID_UI_UPDATE_LO, HOOK_PROBE_ID_UI_UPDATE_HI, SIG_PROBE_ID_UI_UPDATE_LO, SIG_PROBE_ID_UI_UPDATE_HI
    slot_addr SLOT_PROBE_ID_LO, SLOT_PROBE_ID_HI
    adr x11, probe_update
    stlr x11, [x10]
    adr x0, init_ready_text
    adr x1, init_ready_end
    b init_log

probe_update:
    stp x29, x30, [sp, #-0x60]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    str x21, [sp, #0x20]
    mcall NATIVE_UPDATE
    mov x21, x0
    adr x19, inactive
    mload x8, 0x4C7E098              // UI screen manager singleton cell
    cbz x8, report_sample
    ldr x0, [x8]
    cbz x0, report_sample
    movz w1, #0x1C3C
    movk w1, #0x5C7F, lsl #16       // PlayerStatus_00
    mcall 0x837240
    cbz x0, report_sample
    mcall 0xA687F0                   // native screen-open gate
    tbz w0, #0, report_sample

    adr x19, unavailable
    mload x8, GAME_DATA
    cbz x8, report_sample
    ldr x20, [x8]
    cbz x20, report_sample
    stp xzr, xzr, [sp, #0x30]        // native Struct handle
    mov x0, x20
    add x1, sp, #0x30
    movz w2, #(PARENT_HASH & 0xffff)
    movk w2, #(PARENT_HASH >> 16), lsl #16
    mcall FIND_STRUCT
    tbz w0, #0, report_sample
    str xzr, [sp, #0x40]             // String64 output (borrowed pointer)
    mov x0, x20
    add x1, sp, #0x40
    add x2, sp, #0x30
    movz w3, #(MEMBER_HASH & 0xffff)
    movk w3, #(MEMBER_HASH >> 16), lsl #16
    mcall READ_MEMBER
    tbz w0, #0, report_sample
    ldr x0, [sp, #0x40]
    cbz x0, report_sample
    adr x19, none_equipped
    ldrb w8, [x0]
    cbz w8, report_sample
    adr x19, item_names

find_item:
    mov x9, x0
    mov x10, x19
    ldrb w8, [x19]
    cbz w8, unknown_item
compare_item:
    ldrb w8, [x10], #1
    ldrb w11, [x9], #1
    cmp w8, w11
    b.ne next_item
    cbnz w8, compare_item
    b report_sample
next_item:
    add x19, x19, #32
    b find_item
unknown_item:
    adr x19, unrecognized

report_sample:
    adrp x8, DATA_PAGE
    ldr x9, [x8, #0x108]
    cmp x9, x19
    b.eq update_done
    str x19, [x8, #0x108]          // points only into this module's immutable table
    adr x8, sample_prefix
    ldr q0, [x8]
    str q0, [sp, #0x30]
    add x8, sp, #(0x30 + PREFIX_LENGTH)
    mov x9, x19
copy_sample:
    ldrb w10, [x9], #1
    cbz w10, finish_sample
    strb w10, [x8], #1
    b copy_sample
finish_sample:
    mov w10, #10
    strb w10, [x8], #1
    add x0, sp, #0x30
    sub x1, x8, x0
    svc #0x27
update_done:
    mov x0, x21
    ldr x21, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x60
    ret

init_ready_text: .ascii "[PROBE_NAME-hud] probe ready\n"
init_ready_end:
init_failed_text: .ascii "[PROBE_NAME-hud] bridge unavailable\n"
init_failed_end:
sample_prefix: .ascii "[PROBE_NAME-hud] "
inactive: .asciz "inactive"
unavailable: .asciz "unavailable"
none_equipped: .asciz "none"
unrecognized: .asciz "unrecognized"
    .balign 4
item_names:
    EQUIPMENT_NAMES
    .byte 0
