// Arrange the native shortcut's already-realized slots into two rows.
// This hook is scoped to the screen captured on an Armory opening.
.equ STOCK_UPDATE_RESUME, 0x33C9274
.equ GRID_PAD_CELL,       0x4E982E0
.equ GRID_SLOT_AT,        0x1505A40
.equ GRID_MOVE_HIGHLIGHT, 0x33C9800
.equ GRID_REFRESH_NAME,   0x33C8F50
.equ GRID_FIND_PANE,      0x43E1E0
.equ GRID_SET_TRANSLATE,  0x20A3E0
.equ GRID_SET_SCALE,      0xB29B20
.equ GRID_SET_VISIBLE,    0x20AEA0
.equ GRID_FIND_STRUCT,    0x9B3EB0
.equ GRID_READ_EQUIPPED,  0xA7A860
.equ GRID_WIDTH,          360
.equ GRID_ROW_Y,          176
 .ifdef ARMORY_SYNC
.equ SYNC_LAST_ROW,       0x194
.macro sync_row result, code
    cmp \code, #6
    cset \result, hs
    cmp \code, #SYNC_BLANK_SWORD
    csel \result, wzr, \result, eq
.endm
 .endif
 .ifdef DRAWER_V092
.equ GRID_NATIVE_LIST,    0x188
.equ GRID_PLACE_STATE,    0x190      // 0 pending, 1 native placement ran, 2 logged
.equ GRID_CENTER_Y,       80         // lower both rows in the centered layout
 .endif

 .ifdef DRAWER_V091
.equ GRID_FRAME_SIZE,     0xf0
.equ GRID_NOTICE,         0x180
.equ GRID_PART_LAYOUT,    0x80       // &part[0x40] passed to 0x43C040, which reads +0x40
 .else
.equ GRID_FRAME_SIZE,     0xb0
.equ GRID_PART_LAYOUT,    0x40       // original v0.9 assumption, kept for reproducibility
 .endif

.macro grid_float freg, bits
    movz w8, #(\bits & 0xffff)
    movk w8, #(\bits >> 16), lsl #16
    fmov \freg, w8
.endm

grid_open_array:
    adrp x16, DATA_PAGE
    ldr w17, [x16, #GRID_BUILD_ORDER]
    str w17, [x16, #GRID_OPEN_ORDER]
    str wzr, [x16, #GRID_DIRECTION]
    str wzr, [x16, #GRID_MARKER]
 .ifdef DRAWER_V091
    str wzr, [x16, #GRID_NOTICE]
 .endif
 .ifdef DRAWER_V092
    str xzr, [x16, #GRID_NATIVE_LIST]
    str wzr, [x16, #GRID_PLACE_STATE]
 .endif
    ldr w17, [x16, #0x140]
 .ifdef DRAWER_V092
    cbz w17, grid_open_stock
    ldr x17, [x19, #0x68]
    cbz x17, grid_open_resume
    ldr x17, [x17, #0x30]
    str x17, [x16, #GRID_NATIVE_LIST]
    b grid_open_resume
grid_open_stock:
 .else
    cbnz w17, grid_open_resume
 .endif
    ldr x17, [x16, #GRID_LAYOUT]
    cbz x17, grid_open_resume
    str xzr, [x16, #GRID_LAYOUT]
    ldr x16, [x19, #0x20]
    cmp x16, x17
    b.ne grid_open_resume
    stp x29, x30, [sp, #-0x50]!
    stp x0, x1, [sp, #0x10]
    stp x2, x3, [sp, #0x20]
    stp x4, x5, [sp, #0x30]
    stp x6, x7, [sp, #0x40]
    mov x0, x16
 .ifdef ARMORY_SYNC
    bl sync_restore_ui
    ldr x0, [x19, #0x20]
 .endif
    mov w1, wzr
    mov w2, wzr
    bl grid_position_cursor
    ldp x0, x1, [sp, #0x10]
    ldp x2, x3, [sp, #0x20]
    ldp x4, x5, [sp, #0x30]
    ldp x6, x7, [sp, #0x40]
    ldp x29, x30, [sp], #0x50
    b grid_open_resume

on_grid_update:
    adrp x16, DATA_PAGE
    ldr x17, [x16, #ARMORY_SCREEN]
    cmp x0, x17
    b.ne grid_stock_update
    cbz x17, grid_stock_update
    ldr w17, [x16, #0x140]
    cbz w17, grid_stock_update
    ldr w17, [x16, #GRID_OPEN_ORDER]
    cbz w17, grid_stock_update
    // These are the stock cursor update's ready/open checks.
    ldr x17, [x0, #0x60]
    cbz x17, grid_stock_update
    ldr w17, [x17, #0x10]
    cbnz w17, grid_stock_update
    ldr x17, [x0, #0x20]
    cbz x17, grid_stock_update
    ldrb w17, [x17, #0x3a]
    cmp w17, #2
    b.ne grid_stock_update
    ldr x17, [x0, #0x18]
    cbz x17, grid_stock_update
    ldrb w16, [x17, #0x1a5]
    tbnz w16, #7, grid_stock_update
    ldrb w17, [x17, #0x1a6]
    cmp w17, #2
    b.ne grid_stock_update
    ldrb w17, [x0, #0x29c]
    tbnz w17, #0, grid_stock_update

    stp x29, x30, [sp, #-GRID_FRAME_SIZE]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    stp x23, x24, [sp, #0x30]
    stp x25, x26, [sp, #0x40]
    mov x19, x0                        // shortcut part
    ldr x20, [x19, #0x68]               // slide controller
    cbz x20, grid_fallback
    ldr x21, [x20, #0x30]               // native slide list
    cbz x21, grid_fallback
    ldr w22, [x21, #0x124]              // 0x1504870: logical slot count
    subs w8, w22, #1
    cmp w8, #7
    b.hi grid_fallback
    ldr w23, [x20, #0x4c]               // current stock selection
    cmp w23, w22
    b.hs grid_fallback
    adrp x24, DATA_PAGE
    ldr w25, [x24, #GRID_OPEN_ORDER]
    ldr w8, [x24, #GRID_BUILD_ORDER]
    cmp w8, w25
    b.ne grid_done                     // don't commit through a changed list

    // Resolve all slots before changing any pane. A recycled or only partly
    // materialized list is left to the stock update until it's complete.
    mov w26, wzr
grid_resolve_slot:
    lsl w8, w26, #2
    lsr w8, w25, w8
    and w8, w8, #0xf
    cbz w8, grid_fallback
    mov x0, x21
    mov w1, w26
    mcall GRID_SLOT_AT
    cbz x0, grid_fallback
 .ifdef DRAWER_V091
 .ifndef DRAWER_V092
    // GRID_SLOT_AT ends in 0x43B1E0 (layout + 0x10). The root of that
    // wrapper is what stock 0x1504F10 positions. Its child holds the
    // actual PaItemBtn panes used for the equipped marker and icon.
    ldr x11, [x0, #0xf0]              // (wrapper - 0x10) + 0x100
    cbz x11, grid_fallback
 .endif
 .endif
    ldr x9, [x0, #0xa0]                // same part passed to 0x377BEB0
    bl plausible
    cbz x9, grid_fallback
    ldr x10, [x9, #GRID_PART_LAYOUT]
    cbz x10, grid_fallback
    ldrh w8, [x10, #0x13c]
    cmp w8, #23                       // PaItemBtn_00
    b.ne grid_fallback
    ldr x8, [x10, #0x100]              // 0x43B1F0(index 0): runtime root pane
    cbz x8, grid_fallback
 .ifdef DRAWER_V091
    add x10, sp, #0xa0
    str x8, [x10, w26, uxtw #3]
 .ifndef DRAWER_V092
    mov x8, x11
 .endif
 .endif
 .ifndef DRAWER_V092
    add x10, sp, #0x60
    str x8, [x10, w26, uxtw #3]
 .endif
    add w26, w26, #1
    cmp w26, w22
    b.lo grid_resolve_slot

    ldr w8, [x24, #GRID_MARKER]
    cbnz w8, grid_read_stick
    bl grid_read_current_equipment
    str w0, [x24, #GRID_EQUIPPED]
    mov w8, #1
    str w8, [x24, #GRID_MARKER]
 .ifdef ARMORY_SYNC
    ldr x0, [x19, #0x20]
    bl sync_adjust_ui
    bl sync_restore_row
 .endif
    adr x0, grid_ready_message
    adr x1, grid_ready_end
    bl extra_log_v08

grid_read_stick:
 .ifdef DRAWER_V092
    ldr w8, [x24, #GRID_PLACE_STATE]
    cmp w8, #1
    b.ne grid_read_axes
    mov w8, #2
    str w8, [x24, #GRID_PLACE_STATE]
    adr x0, grid_native_message
    adr x1, grid_native_end
    bl extra_log_v08
grid_read_axes:
 .endif
    // This is the same navigation controller used by the stock cursor's
    // diagonal rejection at 0x33C9408 (left Y) and 0x33C962C (right Y).
    mload x9, GRID_PAD_CELL
    bl plausible
    cbz x9, grid_draw
    ldr x9, [x9, #0xc0]
    bl plausible
    cbz x9, grid_draw
    ldr s0, [x9, #0x120]
    ldr s1, [x9, #0x124]
    bl grid_direction_from_axes
 .ifdef ARMORY_SYNC
    cbnz w0, grid_direction_ready
    ldr s0, [x9, #0x128]
    ldr s1, [x9, #0x12c]
    bl grid_direction_from_axes
grid_direction_ready:
 .endif
    ldr w8, [x24, #GRID_DIRECTION]
    str w0, [x24, #GRID_DIRECTION]
    cbz w0, grid_draw
    cmp w8, w0
    b.eq grid_draw
    mov w3, w0
    mov w0, w25
    mov w1, w22
    mov w2, w23
    bl grid_neighbor
    cmp w0, w23
    b.eq grid_draw
    mov w26, w0
 .ifdef ARMORY_SYNC
    bl sync_select_slot
    mov w0, w25
    mov w1, w22
    mov w2, w23
    bl grid_tile
    str w0, [x24, #SYNC_LAST_ROW]
 .else
    str w26, [x20, #0x4c]              // same selected index stored by 0x3774350
    mov x0, x19
    mov w1, w23
    mov w2, w26
    mcall GRID_MOVE_HIGHLIGHT           // don't scroll the list behind the rows
    mov w23, w26
    mov x0, x19
    mov w1, w23
    mcall GRID_REFRESH_NAME
 .endif
    mov w8, #1
    str w8, [x24, #CURSOR_MOVED]
    adr x0, grid_cursor_message
    adr x1, grid_cursor_end
    bl extra_log_v08

grid_draw:
    mov w26, wzr
grid_draw_slot:
    mov w0, w25
    mov w1, w22
    mov w2, w26
    bl grid_tile
 .ifdef DRAWER_V092
    bl grid_coordinates
 .else
    mov w9, #GRID_WIDTH
    madd w1, w1, w9, wzr
    sub w2, w2, #1
    mov w9, #(GRID_WIDTH / 2)
    msub w1, w2, w9, w1
    mov w9, #GRID_ROW_Y
    cmp w0, #0
    cneg w9, w9, ne
 .endif
    cmp w26, w23
    b.ne grid_slot_unselected
    stp w1, w9, [sp, #0x58]
grid_slot_unselected:
    ldr w10, [x24, #GRID_EQUIPPED]
    lsr w10, w10, w3
    and w10, w10, #1
 .ifdef ARMORY_SYNC
    // Blanks use the stock frame and have no equipped marker or icon.
    cmp w3, #(SYNC_BLANK_SWORD - 1)
    csel w10, w10, wzr, lo
 .endif
    str w10, [sp, #0x50]
 .ifndef DRAWER_V092
    scvtf s0, w1
    scvtf s1, w9
    movi d2, #0
    add x8, sp, #0x60
    ldr x0, [x8, w26, uxtw #3]
    mcall GRID_SET_TRANSLATE
 .endif
    // PaItemBtn_00 pane 9 is the HUD frame group. Show it for equipped
    // gear underneath the stock cursor, which marks the hovered tile.
 .ifdef DRAWER_V091
    add x8, sp, #0xa0
 .else
    add x8, sp, #0x60
 .endif
    ldr x0, [x8, w26, uxtw #3]
 .ifdef ARMORY_SYNC
    str x0, [sp, #0x60]
    cmp w3, #(SYNC_BLANK_SWORD - 1)
    cset w1, lo
    add x0, x0, #0xd10
    mcall GRID_SET_VISIBLE
    ldr x0, [sp, #0x60]
 .endif
    add x0, x0, #0x630                 // 9 * 0xb0
    ldr w1, [sp, #0x50]
    mcall GRID_SET_VISIBLE
    add w26, w26, #1
    cmp w26, w22
    b.lo grid_draw_slot
    ldr x0, [x19, #0x20]
    str x0, [x24, #GRID_LAYOUT]
    ldp w1, w2, [sp, #0x58]
    bl grid_position_cursor
grid_done:
    mov w16, wzr
    b grid_restore_frame
grid_fallback:
 .ifdef DRAWER_V091
    adrp x9, DATA_PAGE
    ldr w8, [x9, #GRID_NOTICE]
    cbnz w8, grid_fallback_resume
    mov w8, #1
    str w8, [x9, #GRID_NOTICE]
    adr x0, grid_unready_message
    adr x1, grid_unready_end
    bl extra_log_v08
grid_fallback_resume:
 .endif
    mov x0, x19
    mov w16, #1
grid_restore_frame:
    ldp x19, x20, [sp, #0x10]
    ldp x21, x22, [sp, #0x20]
    ldp x23, x24, [sp, #0x30]
    ldp x25, x26, [sp, #0x40]
    ldp x29, x30, [sp], #GRID_FRAME_SIZE
    cbnz w16, grid_stock_update
    ret
grid_stock_update:
    hint #27
    mjump STOCK_UPDATE_RESUME

 .ifdef DRAWER_V092
// The stock layout pass at 0x1503408 positions the real tile after the
// cursor update. x19 is the list and x22 its item metadata. Decode the
// index exactly like 0x150342C--0x150343C, then call the original setter.
on_grid_position:
    adrp x16, DATA_PAGE
    ldr x17, [x16, #GRID_NATIVE_LIST]
    cbz x17, grid_position_native
    cmp x17, x19
    b.ne grid_position_native
    // x0 is the setter's pane and must be saved before taking arguments
    // for our coordinate helpers.
    b grid_position_body
grid_position_native:
    mjump GRID_SET_TRANSLATE

grid_position_body:
    stp x0, x30, [sp, #-0x10]!
    ldr w0, [x16, #0x140]
    cbz w0, grid_position_restore
    ldr w0, [x16, #GRID_OPEN_ORDER]
    ldr w8, [x16, #GRID_BUILD_ORDER]
    cmp w0, w8
    b.ne grid_position_restore
    ldr w1, [x19, #0x124]
    sub w8, w1, #1
    cmp w8, #7
    b.hi grid_position_restore
    ldr w8, [x22, #0x38]
    cmp w8, #2
    b.eq grid_position_recycled
    ldr w2, [x22, #0x2c]
    b grid_position_index
grid_position_recycled:
    ldr w2, [x22, #0x34]
grid_position_index:
    cmp w2, w1
    b.hs grid_position_restore
    lsl w8, w2, #2
    lsr w8, w0, w8
    tst w8, #0xf
    b.eq grid_position_restore
    bl grid_tile
    bl grid_coordinates
    scvtf s0, w1
    scvtf s1, w9
    adrp x16, DATA_PAGE
    ldr w8, [x16, #GRID_PLACE_STATE]
    cbnz w8, grid_position_restore
    mov w8, #1
    str w8, [x16, #GRID_PLACE_STATE]
grid_position_restore:
    ldp x0, x30, [sp], #0x10
    b grid_position_native

// Both the tile and its cursor use these offsets from the slide-list origin.
grid_coordinates:
    mov w9, #GRID_WIDTH
    mul w1, w1, w9
    sub w2, w2, #1
    mov w9, #(GRID_WIDTH / 2)
    msub w1, w2, w9, w1
    mov w9, #GRID_ROW_Y
    cmp w0, #0
    cneg w9, w9, ne
    sub w9, w9, #GRID_CENTER_Y
    ret
 .endif

// w0 = ordered actor nibble list, w1 = count, w2 = native slot index.
// Returns row, column, width of that row, and the zero-based actor index.
grid_tile:
    lsl w8, w2, #2
    lsr w3, w0, w8
    and w3, w3, #0xf
    sub w3, w3, #1
 .ifdef ARMORY_SYNC
    add w14, w3, #1
    sync_row w8, w14
 .else
    cmp w3, #5
    cset w8, hs
 .endif
    mov w9, wzr
    mov w10, wzr
    mov w11, wzr
grid_tile_peer:
    and w12, w0, #0xf
 .ifdef ARMORY_SYNC
    sync_row w13, w12
 .else
    cmp w12, #6
    cset w13, hs
 .endif
    cmp w13, w8
    b.ne grid_tile_next
    add w10, w10, #1
    cmp w11, w2
    cinc w9, w9, lo
grid_tile_next:
    lsr w0, w0, #4
    add w11, w11, #1
    cmp w11, w1
    b.lo grid_tile_peer
    mov w0, w8
    mov w1, w9
    mov w2, w10
    ret

// Direction 1/2 = left/right, 3/4 = up/down. Neutral is zero.
grid_direction_from_axes:
    fabs s2, s0
    fabs s3, s1
    fmov s4, #0.5
    fcmp s2, s3
    b.vs grid_no_direction
    b.lt grid_vertical_direction
    fcmp s2, s4
    b.lt grid_no_direction
    fcmp s0, #0.0
    mov w0, #1
    cinc w0, w0, ge
    ret
grid_vertical_direction:
    fcmp s3, s4
    b.lt grid_no_direction
    fcmp s1, #0.0
    mov w0, #3
    cinc w0, w0, lt
    ret
grid_no_direction:
    mov w0, wzr
    ret

// Map a direction to a native slot index while filtering by row.
// Crossing rows keeps the column, clamped to the last tile in a short row.
grid_neighbor:
    stp x29, x30, [sp, #-0x20]!
    stp w0, w1, [sp, #0x10]
    stp w2, w3, [sp, #0x18]
    bl grid_tile
    ldp w11, w12, [sp, #0x18]
    cmp w12, #2
    b.hi grid_neighbor_vertical
    cmp w12, #1
    b.ne grid_neighbor_right
    cbz w1, grid_neighbor_same
    sub w1, w1, #1
    b grid_neighbor_scan
grid_neighbor_right:
    add w1, w1, #1
    cmp w1, w2
    b.hs grid_neighbor_same
    b grid_neighbor_scan
grid_neighbor_vertical:
    sub w12, w12, #3
    cmp w12, w0
    b.eq grid_neighbor_same
    mov w0, w12
grid_neighbor_scan:
    ldp w8, w9, [sp, #0x10]
    mov w10, wzr
grid_neighbor_peer:
    and w12, w8, #0xf
 .ifdef ARMORY_SYNC
    sync_row w13, w12
 .else
    cmp w12, #6
    cset w13, hs
 .endif
    cmp w13, w0
    b.ne grid_neighbor_next
    mov w11, w10
    cbz w1, grid_neighbor_same
    sub w1, w1, #1
grid_neighbor_next:
    lsr w8, w8, #4
    add w10, w10, #1
    cmp w10, w9
    b.lo grid_neighbor_peer
grid_neighbor_same:
    mov w0, w11
    ldp x29, x30, [sp], #0x20
    ret

// Set the stock cursor, its shadow and arrows around the highlighted slot.
// Passing zero offsets restores their native single-row positions.
grid_position_cursor:
    stp x29, x30, [sp, #-0x40]!
    stp x19, x20, [sp, #0x10]
    str x21, [sp, #0x20]
    stp w1, w2, [sp, #0x28]
    mov x19, x0
    adr x20, grid_cursor_parts
    mov w21, #4
grid_cursor_part:
    ldrsw x1, [x20]
    adr x8, grid_cursor_parts
    add x1, x1, x8
    mov x0, x19
    mcall GRID_FIND_PANE
    cbz x0, grid_cursor_part_done
    ldp w8, w9, [sp, #0x28]
    ldp w10, w11, [x20, #4]
    add w8, w8, w10
    add w9, w9, w11
    scvtf s0, w8
    scvtf s1, w9
    movi d2, #0
    mcall GRID_SET_TRANSLATE
grid_cursor_part_done:
    add x20, x20, #12
    subs w21, w21, #1
    b.ne grid_cursor_part
    ldr x21, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

grid_stock_slot:
    // Stock slot setup runs first so its binding and animations stay native.
    stp x29, x30, [sp, #-0x20]!
    stp x19, x20, [sp, #0x10]
    mov x19, x0
    mcall NATIVE_SETUP_SLOT
    mov x0, x19
    mov w1, wzr
    bl grid_style_icon
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x20
    ret
grid_style_icon_equipment:
    mov w1, #1
grid_style_icon:
    stp x29, x30, [sp, #-0x30]!
    stp x19, x20, [sp, #0x10]
    mov w20, w1
    ldr x9, [x0, #0x20]
    bl plausible
    cbz x9, grid_style_done
    ldr x9, [x9, #GRID_PART_LAYOUT]
    bl plausible
    cbz x9, grid_style_done
    ldrh w8, [x9, #0x13c]
    cmp w8, #23
    b.ne grid_style_done
    ldr x19, [x9, #0x100]
    cbz x19, grid_style_done
 .ifdef ARMORY_SYNC
    // A stock slot can reuse a button that drew an Armory blank.
    add x0, x19, #0xd10
    mov w1, #1
    mcall GRID_SET_VISIBLE
 .endif
    add x0, x19, #0xd10                // Pa_ReplaceIcon_00, 19 * 0xb0
    fmov s0, #1.0
    cbz w20, grid_apply_icon_scale
    grid_float s0, GRID_ICON_SCALE
grid_apply_icon_scale:
    fmov s1, s0
    mcall GRID_SET_SCALE
    add x0, x19, #0xd10
    movi d0, #0
    movi d1, #0
    movi d2, #0
    cbz w20, grid_apply_icon_offset
    grid_float s0, GRID_ICON_X
    grid_float s1, GRID_ICON_Y
grid_apply_icon_offset:
    mcall GRID_SET_TRANSLATE
    cbnz w20, grid_style_done
    add x0, x19, #0x630
    mov w1, wzr
    mcall GRID_SET_VISIBLE
grid_style_done:
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x30
    ret

// Read the same two PlayerStatus string members as the standalone HUD.
grid_read_current_equipment:
    stp x29, x30, [sp, #-0x50]!
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    mov w21, wzr
    mload x9, GAME_DATA_CELL
    bl plausible
    cbz x9, grid_equip_read_done
    ldr x9, [x9]
    bl plausible
    cbz x9, grid_equip_read_done
    mov x19, x9
    stp xzr, xzr, [sp, #0x30]
    mov x0, x19
    add x1, sp, #0x30
    movz w2, #0x90b0
    movk w2, #0x0608, lsl #16
    mcall GRID_FIND_STRUCT
    tbz w0, #0, grid_equip_read_done
    mov w22, #2
grid_equip_read_member:
    str xzr, [sp, #0x40]
    mov x0, x19
    add x1, sp, #0x40
    add x2, sp, #0x30
    movz w3, #0x3a1d
    movk w3, #0xb6f1, lsl #16
    cmp w22, #2
    b.eq grid_equip_read_call
    movz w3, #0x7ea3
    movk w3, #0x820a, lsl #16
grid_equip_read_call:
    mcall GRID_READ_EQUIPPED
    tbz w0, #0, grid_equip_read_next
    ldr x0, [sp, #0x40]
    bl gear_row_v08
    cbz x0, grid_equip_read_next
    mov w8, #1
    lsl w8, w8, w1
    orr w21, w21, w8
grid_equip_read_next:
    subs w22, w22, #1
    b.ne grid_equip_read_member
grid_equip_read_done:
    mov w0, w21
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x50
    ret

grid_cursor_parts:
    .word grid_cursor_name - grid_cursor_parts, 0, 64
    .word grid_shadow_name - grid_cursor_parts, 0, 24
    .word grid_left_name - grid_cursor_parts, -220, 64
    .word grid_right_name - grid_cursor_parts, 220, 64
grid_cursor_name: .asciz "N_Cursor_00"
grid_shadow_name: .asciz "P_CursorSh_00"
grid_left_name: .asciz "N_Arrow_00"
grid_right_name: .asciz "N_Arrow_01"
 .ifdef DRAWER_V092
grid_ready_message: .ascii "[armory-drawer] grid cursor ready\n"
 .else
grid_ready_message: .ascii "[armory-drawer] two rows placed\n"
 .endif
grid_ready_end:
grid_cursor_message: .ascii "[armory-drawer] grid selection moved\n"
grid_cursor_end:
 .ifdef DRAWER_V091
grid_unready_message: .ascii "[armory-drawer] waiting for native grid slots\n"
grid_unready_end:
 .endif
 .ifdef DRAWER_V092
grid_native_message: .ascii "[armory-drawer] native tile positions applied\n"
grid_native_end:
 .endif
    .balign 4
