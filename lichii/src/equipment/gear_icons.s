// Equipped Sword and Shield HUD (v0.7+): one module, two icons. Each icon is a clone
// of the stock fishing icon's PaReplaceIcon_00 leaf with its own picture replacer,
// exactly as in src/equipment/sword_icon.s (Codex's renderer, verified in game for
// v0.4-v0.6). That file stays frozen so those test builds rebuild byte for byte.
//
// Layout, right to left: Sword (fixed), Item (moved one slot inward while the Sword
// shows), Shield (one slot left of the Item's live position). One module places all
// three in the same frame, so the spacing is always equal.
//
// Data page: +0x100 main base, +0x108 screen, +0x110 root layout (shared).
// Icon blocks at +0x40 (Sword) and +0x80 (Shield) hold STATE_CHILD..STATE_POLLS at the
// single-icon offsets. x28 = the block a routine works on; bits 6-7 select the kind.

.equ STATE_SCREEN,  0x108
.equ STATE_LAYOUT,  0x110
.equ STATE_CHILD,   0x118
.equ STATE_PANE,    0x120
.equ STATE_REPLACER,0x128
.equ STATE_ACTOR,   0x130
.equ STATE_HASH,    0x134
.equ STATE_PHASE,   0x138    // 0 hidden, 1 pending, 2 bound, 3 failed
.equ STATE_POLLS,   0x13c
.equ SWORD_BLOCK,   0x40
.equ SHIELD_BLOCK,  0x80
.equ FRAME_HEAP_VT, 0x4bf7400
.equ EXP_HEAP_VT,   0x4bf72c8
.equ MIN_HEAP_ROOM, 0x100000
.equ PANE_STRIDE,   0xb0
.equ SCALER_INDEX,  11
.equ ITEM_INDEX,    18
.equ SHORTCUT_INDEX, 12

.macro main_address reg, address
    movz w\reg, #(\address & 0xffff)
    movk w\reg, #(\address >> 16), lsl #16
    add x\reg, x19, x\reg
.endm

.macro native address
    main_address 16, \address
    blr x16
.endm

.macro fconst sreg, value
    movz w8, #(\value & 0xffff)
    movk w8, #(\value >> 16), lsl #16
    fmov \sreg, w8
.endm

module_init:
    need_word HOOK_SWORD_UI_UPDATE_LO, HOOK_SWORD_UI_UPDATE_HI, SIG_SWORD_UI_UPDATE_LO, SIG_SWORD_UI_UPDATE_HI
    need_word HOOK_SWORD_HEAP_LO, HOOK_SWORD_HEAP_HI, SIG_SWORD_HEAP_LO, SIG_SWORD_HEAP_HI
    slot_addr SLOT_SWORD_PROBE_LO, SLOT_SWORD_PROBE_HI
    mov x12, x10
    slot_addr SLOT_SWORD_HEAP_LO, SLOT_SWORD_HEAP_HI
    adr x11, player_status_init
    stlr x11, [x10]
    adr x11, ui_update
    stlr x11, [x12]
    adr x0, init_ready_text
    adr x1, init_ready_end
    b init_log

// Original BL 0x33F6638. Only this hook can construct the clones.
player_status_init:
    stp x29, x30, [sp, #-0x70]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    stp x23, x24, [sp, #0x30]
    stp x25, x26, [sp, #0x40]
    stp x27, x28, [sp, #0x50]
    mcall NATIVE_HEAP
    str x0, [sp, #0x60]
    mov x20, x19
    adrp x28, DATA_PAGE
    ldr x19, [x28, #0x100]
    main_address 8, PLAYER_STATUS_VTABLE
    ldr x9, [x20]
    cmp x8, x9
    b.ne init_exit
    ldr x21, [x20, #0x28]
    cbz x21, init_exit
    ldr x22, [x21, #0x80]
    cbz x22, init_exit
    ldp x8, x9, [x28, #STATE_SCREEN]
    cmp x20, x8
    ccmp x22, x9, #0, eq
    b.eq init_exit
    bl forget_screen                  // also resets x28 to the shared page
    stp x20, x22, [x28, #STATE_SCREEN]
    adr x0, msg_hud
    bl log_line
    add x28, x28, #SWORD_BLOCK
    bl build_icon
    adrp x28, DATA_PAGE
    add x28, x28, #SHIELD_BLOCK
    bl build_icon
init_exit:
    ldr x0, [sp, #0x60]
    ldp x27, x28, [sp, #0x50]
    ldp x25, x26, [sp, #0x40]
    ldp x23, x24, [sp, #0x30]
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x70
    ret

// x28 icon block, x20 screen, x21 root object, x22 root runtime. x23 donor, x24 anchor,
// x25 heap, x26 clone object, x27 clone root pane. Every check runs again for the
// second icon, against the live state the first one left.
build_icon:
    stp x29, x30, [sp, #-0x30]!
    mov x29, sp
    ldr x8, [x20]
    ldr x8, [x8, #LOAD_LAYOUT_VSLOT]
    main_address 9, LOAD_LAYOUT
    cmp x8, x9
    adr x0, msg_loader
    b.ne build_done

    ldrh w8, [x22, #0x13c]
    adr x0, msg_target
    cmp w8, #33
    b.lo build_done
    cmp w8, #128
    b.hi build_done
    ldr x8, [x22, #0x100]
    cbz x8, build_done
    add x24, x8, #SCALER_INDEX * PANE_STRIDE
    mov x0, x21
    adr x1, name_scaler
    native FIND_PANE
    cmp x0, x24
    adr x0, msg_target
    b.ne build_done
    ldr x8, [x24, #0x18]
    cmp x8, x22
    b.ne build_done

    // Native init at this site has just initialized a controller for the
    // stock Pa_ReplaceSubItem_00 part. Verify its owner and identity by name.
    ldr x8, [x20, #0x340]
    cbz x8, build_done
    ldr x23, [x8, #0x20]
    cbz x23, build_done
    mov x0, x21
    adr x1, name_donor
    native FIND_PART
    cmp x0, x23
    adr x0, msg_target
    b.ne build_done
    ldr x8, [x23, #0x28]
    cmp x8, x20
    b.ne build_done
    ldr x8, [x23, #0x30]
    cbz x8, build_done
    cmp x8, x21
    b.ne build_done
    ldr x8, [x21, #0x68]
    cbz x8, build_done
    ldr x8, [x23, #0x80]
    cbz x8, build_done
    ldrh w9, [x8, #0x13c]
    cmp w9, #7
    b.ne build_done
    ldr x9, [x8, #0xf8]
    cbz x9, build_done
    ldr w10, [x9, #0xd8]               // leaf; no subordinate layout requests
    cbnz w10, build_done
    ldr x0, [x9, #0x18]
    cbz x0, build_bad_target
    adr x1, name_file
    mov w2, #17
    native 0x3c41f00
    cbnz w0, build_bad_target

    ldr x25, [x20, #0x168]
    adr x0, msg_heap
    cbz x25, build_done
    ldr x8, [x25]
    main_address 9, FRAME_HEAP_VT
    main_address 10, EXP_HEAP_VT
    cmp x8, x9
    ccmp x8, x10, #4, ne
    b.ne build_done
    mov x0, x25
    mov w1, #8
    ldr x8, [x8, #0x90]
    blr x8
    cmp x0, #MIN_HEAP_ROOM
    adr x0, msg_heap
    b.lo build_done
    bl check_leaf_file
    cbz w0, build_bad_file

    mov x0, x25
    mov w1, #0x98
    bl heap_allocate
    mov x26, x0
    cbz x0, build_bad_heap
    mov x0, x25
    mov w1, #0x58
    bl heap_allocate
    str x0, [sp, #0x10]
    cbz x0, build_bad_heap
    mov x0, x26
    mov x1, x23
    adr x2, name_sword
    adr x8, name_shield
    tst x28, #SHIELD_BLOCK
    csel x2, x8, x2, ne
    mov x3, xzr
    mov w4, wzr
    native CLONE_PART
    add x0, x26, #0x40
    native IS_BUILT
    tbz w0, #0, build_bad_clone
    ldr x23, [x26, #0x80]
    ldr x27, [x23, #0x100]
    cbz x27, build_bad_clone
    mov x0, x27
    mov w1, wzr
    native SET_VISIBLE
    ldrh w8, [x23, #0x13c]
    cmp w8, #7
    b.ne build_bad_clone
    mov x0, x26
    adr x1, name_picture
    native FIND_PANE
    add x8, x27, #6 * PANE_STRIDE
    cmp x0, x8
    b.ne build_bad_clone
    str x0, [sp, #0x20]
    native PICTURE_ACCESSOR
    cbz x0, build_bad_clone
    ldr x8, [x0, #0x20]
    cbz x8, build_bad_clone

    // Shadow picture hidden before the clone joins the render tree. Both icons use
    // the Item icon's size; the Shield's x is corrected every frame (place_shield).
    add x0, x27, #4 * PANE_STRIDE
    mov w1, wzr
    native SET_VISIBLE
    mov x0, x27
    fconst s0, ICON_SCALE
    fmov s1, s0
    native SET_SCALE
    fconst s0, SWORD_X
    fconst s1, SHIELD_X
    tst x28, #SHIELD_BLOCK
    fcsel s0, s1, s0, ne
    fconst s1, ICON_Y
    mov x0, x27
    native SET_TRANSLATE
    ldr x0, [sp, #0x20]
    fmov s0, #1.0
    native SET_ALPHA
    adr x8, name_picture
    str x8, [sp, #0x18]
    ldr x0, [sp, #0x10]
    mov x1, x26
    add x2, sp, #0x18
    mov x3, x25
    mov w4, wzr
    mov w5, wzr
    mov w6, #0x40
    mov w7, #2
    native INIT_REPLACER
    ldr x9, [sp, #0x10]
    ldr x8, [x9]
    main_address 10, REPLACER_VTABLE
    cmp x8, x10
    b.ne build_bad_clone
    ldr x8, [x9, #0x18]
    ldr x10, [sp, #0x20]
    cmp x8, x10
    b.ne build_bad_clone
    ldr x8, [x9, #0x20]
    cbz x8, build_bad_clone
    ldr x8, [x9, #0x28]
    ldr x10, [x20, #0x280]
    cbz x8, build_bad_clone
    cmp x8, x10
    b.ne build_bad_clone
    mov x0, x22
    mov x1, x23
    mov x2, x24
    native ATTACH_CHILD
    ldr x9, [sp, #0x10]
    stp x23, x27, [x28, #STATE_CHILD]
    str x9, [x28, #STATE_REPLACER]
    adr x0, msg_resolved
    b build_done
build_bad_target:
    adr x0, msg_target
    b build_done
build_bad_file:
    adr x0, msg_file
    b build_done
build_bad_heap:
    adr x0, msg_heap
    b build_done
build_bad_clone:
    adr x0, msg_clone
build_done:
    bl log_line
    ldp x29, x30, [sp], #0x30
    ret

heap_allocate:
    mov x0, x25
    mov w2, #8
    ldr x8, [x0]
    ldr x8, [x8, #0x30]
    br x8

// Match the loader's archive selection. Require the archive's leaf descriptor
// to be the same one the game already used to build the donor.
check_leaf_file:
    sub sp, sp, #0x80
    stp x29, x30, [sp, #0x70]
    ldr x8, [x20, #SCREEN_RESOURCE]
    cbz x8, leaf_missing
    ldr x0, [x8, #ARCHIVE_SELECTOR]
    cbz x0, leaf_missing
    ldrb w9, [x0, #SELECTOR_MODE]
    cmp w9, #1
    b.ne leaf_select
    mov x0, x20
    native SELECT_SCREEN_ARCHIVE
    cbz x0, leaf_missing
    ldr x8, [x20, #SCREEN_RESOURCE]
    ldr x8, [x8, #ARCHIVE_SELECTOR]
    mov x9, x0
    mov x0, x8
    b leaf_lookup_archive
leaf_select:
    adr x9, name_file
leaf_lookup_archive:
    str x9, [sp, #0x58]
    add x1, sp, #0x58
    ldr x8, [x0]
    ldr x8, [x8, #SELECT_ARCHIVE_VSLOT]
    blr x8
    cbz x0, leaf_missing
    ldr x1, [x0, #ARCHIVE_DATA]
    cbz x1, leaf_missing
    main_address 8, SARC_VTABLE_GOT
    ldr x8, [x8]
    cbz x8, leaf_missing
    add x8, x8, #0x10
    ldr w9, [x1, #8]
    stp x8, x1, [sp]
    stp w9, w9, [sp, #0x10]
    stp xzr, xzr, [sp, #0x18]
    stp xzr, xzr, [sp, #0x28]
    stp xzr, xzr, [sp, #0x38]
    str xzr, [sp, #0x48]
    mov w8, #1
    str w8, [sp, #0x50]
    mov x0, sp
    native SARC_INIT
    tbz w0, #0, leaf_missing
    strb w0, [sp, #0x1c]
    adr x8, name_buil
    stp x8, xzr, [sp, #0x58]
    mov x0, sp
    add x1, sp, #0x58
    add x2, sp, #0x60
    ldr x8, [sp]
    ldr x8, [x8, #SARC_LOOKUP_VSLOT]
    blr x8
    cbz x0, leaf_missing
    ldr w8, [sp, #0x64]
    subs x8, x8, #0xf0
    b.lo leaf_missing
    ldr w9, [x0]
    movz w10, #0x4642
    movk w10, #0x4846, lsl #16
    cmp w9, w10
    b.ne leaf_missing
    ldr x9, [x0, #0x20]
    cmp x9, #0x28
    b.lo leaf_missing
    cmp x9, x8
    b.hi leaf_missing
    add x9, x0, x9
    ldr x10, [x23, #0x80]
    ldr x10, [x10, #0xf8]
    cmp x9, x10
    cset w0, eq
    b leaf_done
leaf_missing:
    mov w0, wzr
leaf_done:
    ldp x29, x30, [sp, #0x70]
    add sp, sp, #0x80
    ret

ui_update:
    stp x29, x30, [sp, #-0x70]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    stp x23, x24, [sp, #0x30]
    stp x25, x26, [sp, #0x40]
    stp x27, x28, [sp, #0x50]
    mcall NATIVE_UPDATE
    str x0, [sp, #0x60]
    adrp x28, DATA_PAGE
    ldr x19, [x28, #0x100]
    ldr x20, [x28, #STATE_SCREEN]
    cbz x20, update_done
    mload x0, MANAGER_CELL
    cbz x0, update_lost
    ldr x0, [x0]
    cbz x0, update_lost
    movz w1, #(PLAYER_STATUS_HASH & 0xffff)
    movk w1, #(PLAYER_STATUS_HASH >> 16), lsl #16
    native FIND_SCREEN
    cmp x0, x20
    b.ne update_lost
    main_address 8, PLAYER_STATUS_VTABLE
    ldr x9, [x20]
    cmp x8, x9
    b.ne update_lost
    ldr x22, [x20, #0x28]
    cbz x22, update_lost
    ldr x22, [x22, #0x80]
    ldr x8, [x28, #STATE_LAYOUT]
    cmp x22, x8
    b.ne update_lost
    ldr x8, [x22, #0x100]
    cbz x8, update_lost
    // Shown only while the game shows its HUD (HUD of Time's gate) and the Item slot.
    bl hud_visible
    ldr x8, [x22, #0x100]
    ldr w8, [x8, #ITEM_INDEX * PANE_STRIDE + 0xa8]
    and w0, w0, w8
    and w0, w0, #1
    str w0, [sp, #0x68]
    add x28, x28, #SWORD_BLOCK
    bl update_icon
    cmp w0, #2
    b.eq update_lost
    mov w21, w0                       // Item target: 0 stock, 1 one slot inward
    ldr w0, [sp, #0x68]
    adrp x28, DATA_PAGE
    add x28, x28, #SHIELD_BLOCK
    bl update_icon
    cmp w0, #2
    b.eq update_lost
    bl place_item
    bl place_shield
    b update_done
update_lost:
    bl forget_screen
update_done:
    ldr x0, [sp, #0x60]
    ldp x27, x28, [sp, #0x50]
    ldp x25, x26, [sp, #0x40]
    ldp x23, x24, [sp, #0x30]
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x70
    ret

// One icon, after the shared screen/layout checks. x28 icon block, w0 bit 0 = HUD shown.
// Returns w0: 0 hidden or nothing equipped, 1 equipped (pending or shown), 2 lost.
update_icon:
    stp x29, x30, [sp, #-0x20]!
    mov x29, sp
    stp w0, wzr, [sp, #0x10]          // gate, result
    ldp x23, x24, [x28, #STATE_CHILD]
    cbz x23, icon_out                 // this icon was never built
    // Check live list membership before dereferencing any cached child data.
    add x8, x22, #0x128
    ldr x9, [x22, #0x130]
    mov w10, #64
icon_walk:
    cmp x9, x23
    b.eq icon_child
    cmp x9, x8
    b.eq icon_lost
    cbz x9, icon_lost
    ldr x9, [x9, #8]
    subs w10, w10, #1
    b.ne icon_walk
icon_lost:
    mov w0, #2
    b icon_ret
icon_child:
    ldr x25, [x28, #STATE_REPLACER]
    ldr x8, [x25, #0x28]
    ldr x9, [x20, #0x280]
    cmp x8, x9
    b.ne icon_lost
    ldr w8, [sp, #0x10]
    tbz w8, #0, icon_hide
    bl sample_equipment
    cbz x26, icon_none
    mov w8, #1
    str w8, [sp, #0x14]
    ldr w8, [x28, #STATE_ACTOR]
    cmp w8, w27
    b.eq icon_poll
    mov x0, x24
    mov w1, wzr
    native SET_VISIBLE
    ldr w8, [x28, #STATE_ACTOR]
    str w27, [x28, #STATE_ACTOR]
    str xzr, [x28, #STATE_PHASE]
    cbz w8, icon_obtained
    adr x0, msg_changed
    bl log_line
icon_obtained:
    mov x0, x26
    bl log_line
    bl request_icon
    b icon_out
icon_poll:
    ldr w8, [x28, #STATE_PHASE]
    cmp w8, #2
    b.eq icon_show
    cmp w8, #3
    b.eq icon_gone                    // failed: give the Item its place back
    cmp w8, #1
    b.ne icon_out
    bl check_binding
    cbnz w0, icon_bound
    ldr w8, [x25, #0x48]
    cmp w8, #4                        // native failed state
    b.eq icon_failed
    ldr w8, [x28, #STATE_POLLS]
    add w8, w8, #1
    str w8, [x28, #STATE_POLLS]
    cmp w8, #300
    b.lo icon_out
icon_failed:
    mov w8, #3
    str w8, [x28, #STATE_PHASE]
    adr x0, msg_failed
    bl log_line
icon_gone:
    str wzr, [sp, #0x14]
    b icon_out
icon_bound:
    mov w8, #2
    str w8, [x28, #STATE_PHASE]
    adr x0, msg_bound
    bl log_line
icon_show:
    ldr w8, [x24, #0xa8]
    tbnz w8, #0, icon_out
    mov x0, x24
    mov w1, #1
    native SET_VISIBLE
    adr x0, msg_shown
    bl log_line
    b icon_out
icon_none:
    ldr w8, [x28, #STATE_ACTOR]
    cbz w8, icon_hide
    str wzr, [x28, #STATE_ACTOR]
    str xzr, [x28, #STATE_PHASE]
    adr x0, msg_none
    bl log_line
icon_hide:
    ldr w8, [x24, #0xa8]
    tbz w8, #0, icon_out
    mov x0, x24
    mov w1, wzr
    native SET_VISIBLE
icon_out:
    ldr w0, [sp, #0x14]
icon_ret:
    ldp x29, x30, [sp], #0x20
    ret

forget_screen:
    adrp x28, DATA_PAGE
    ldr x8, [x28, #STATE_SCREEN]
    stp xzr, xzr, [x28, #STATE_SCREEN]
    add x9, x28, #SWORD_BLOCK
    mov w10, #2
forget_block:
    stp xzr, xzr, [x9, #STATE_CHILD]
    stp xzr, xzr, [x9, #STATE_REPLACER]
    str xzr, [x9, #STATE_PHASE]
    add x9, x9, #SHIELD_BLOCK - SWORD_BLOCK
    subs w10, w10, #1
    b.ne forget_block
    cbz x8, forget_done
    adr x0, msg_cleanup
    b log_line
forget_done:
    ret

// w0 bit 0 = the gameplay HUD is really shown. Same checks, in the same order, as HUD of
// Time's hud_gate (src/time/probe.s), verified in game for the clock and Always-On Rupee:
// no event/cutscene flag, no event running, PlayerStatus visible, PlayerStatus open.
hud_visible:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    mload x8, EVENT_CELL
    cbz x8, hv_hidden
    ldr x0, [x8]
    cbz x0, hv_hidden
    ldr w8, [x0, #0xb8]
    tbnz w8, #14, hv_hidden
    mov w1, wzr
    native EVENT_BUSY
    tbnz w0, #0, hv_hidden
    ldrb w8, [x20, #0x1a8]
    tbz w8, #0, hv_hidden
    mov x0, x20
    native OPEN_GATE
    and w0, w0, #1
    b hv_done
hv_hidden:
    mov w0, wzr
hv_done:
    ldp x29, x30, [sp], #16
    ret

// Pa_SelectItem_00 (18) and N_Shortcut_00 (12): stock x ITEM_HOME, or one slot
// inward (ITEM_MOVED) while w21 is set. A pane is moved only from one of those
// two positions (the blank-slot prototype's in-game rule), so an animation or
// another mod that owns it is left alone. Y is kept. x22 = live root layout.
place_item:
    stp x29, x30, [sp, #-0x40]!
    mov x29, sp
    stp x23, x24, [sp, #0x10]
    stp d8, d9, [sp, #0x20]           // callee-saved for the game's caller
    str d10, [sp, #0x30]
    fconst s8, ITEM_HOME
    fconst s9, ITEM_MOVED
    fmov s10, s8
    cbz w21, place_target
    fmov s10, s9
place_target:
    mov w24, #ITEM_INDEX
place_pane:
    ldr x8, [x22, #0x100]
    cbz x8, place_done
    mov w9, #PANE_STRIDE
    umaddl x23, w24, w9, x8
    ldp s0, s1, [x23, #0x6c]
    fcmp s0, s10
    b.eq place_next
    fcmp s0, s8
    b.eq place_move
    fcmp s0, s9
    b.ne place_next
place_move:
    fmov s0, s10
    mov x0, x23
    native SET_TRANSLATE
place_next:
    cmp w24, #SHORTCUT_INDEX
    mov w24, #SHORTCUT_INDEX
    b.ne place_pane
place_done:
    ldr d10, [sp, #0x30]
    ldp d8, d9, [sp, #0x20]
    ldp x23, x24, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

// Shield root: one slot left of wherever the Item is now (after place_item), on the
// slot row. Only reached after this frame's validation; written only when it differs.
place_shield:
    adrp x8, DATA_PAGE
    ldr x0, [x8, #SHIELD_BLOCK + STATE_PANE]
    cbz x0, shield_done
    ldr x8, [x22, #0x100]
    cbz x8, shield_done
    ldr s0, [x8, #ITEM_INDEX * PANE_STRIDE + 0x6c]
    fconst s1, ITEM_PITCH
    fsub s0, s0, s1
    ldr s2, [x0, #0x6c]
    fcmp s0, s2
    b.eq shield_done
    fconst s1, ICON_Y
    main_address 16, SET_TRANSLATE
    br x16
shield_done:
    ret

// Reuse the verified GameData reads and canonical names. x26 returns the
// module's own string, w27 its 1-based ID. No game string survives this call.
sample_equipment:
    stp x29, x30, [sp, #-0x40]!
    str x25, [sp, #0x10]
    mov x26, xzr
    mload x8, GAME_DATA
    cbz x8, sample_done
    ldr x25, [x8]
    cbz x25, sample_done
    stp xzr, xzr, [sp, #0x20]
    mov x0, x25
    add x1, sp, #0x20
    movz w2, #(PARENT_HASH & 0xffff)
    movk w2, #(PARENT_HASH >> 16), lsl #16
    native FIND_STRUCT
    tbz w0, #0, sample_done
    str xzr, [sp, #0x30]
    mov x0, x25
    add x1, sp, #0x30
    add x2, sp, #0x20
    movz w3, #(SWORD_MEMBER & 0xffff)
    movk w3, #(SWORD_MEMBER >> 16), lsl #16
    movz w8, #(SHIELD_MEMBER & 0xffff)
    movk w8, #(SHIELD_MEMBER >> 16), lsl #16
    tst x28, #SHIELD_BLOCK
    csel w3, w8, w3, ne
    native READ_MEMBER
    tbz w0, #0, sample_done
    ldr x0, [sp, #0x30]
    cbz x0, sample_done
    adr x10, sword_actors
    adr x11, shield_actors
    tst x28, #SHIELD_BLOCK
    csel x10, x11, x10, ne
    mov w27, #1
sample_actor:
    ldrb w8, [x10]
    cbz w8, sample_done
    mov x9, x0
    mov x12, x10
sample_compare:
    ldrb w8, [x12], #1
    ldrb w13, [x9], #1
    cmp w8, w13
    b.ne sample_next
    cbnz w8, sample_compare
    mov x26, x10
    b sample_done
sample_next:
    add x10, x10, #32
    add w27, w27, #1
    b sample_actor
sample_done:
    ldr x25, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

// Request from the same native API as Classic. Hash the path with the
// game's own formatter/hasher so readiness is tied to this exact request.
request_icon:
    sub sp, sp, #0x130
    stp x29, x30, [sp, #0x120]
    str x26, [sp, #0x110]
    mov x0, x25
    add x1, sp, #0x110
    mov w2, wzr
    native REQUEST_TEXTURE
    add x8, sp, #0x1c
    str x8, [sp, #0x10]
    mov w9, #0x100
    str w9, [sp, #0x18]
    strb wzr, [sp, #0x1c]
    strb wzr, [sp, #0x11b]
    strb wzr, [sp, #8]
    mov x0, x25
    add x1, sp, #0x10
    add x2, sp, #8
    native RESOLVE_TEXTURE_PATH
    ldr x0, [sp, #0x10]
    mov w1, wzr
    native HASH_TEXTURE_PATH
    str w0, [x28, #STATE_HASH]
    mov w8, #1
    str w8, [x28, #STATE_PHASE]
    adr x0, msg_request
    bl log_line
    ldp x29, x30, [sp, #0x120]
    add sp, sp, #0x130
    ret

// State 3 alone can also mean the binder skipped an invalid texture. Require
// the selected request hash, the successful bind flag and the actual material
// image handle to agree with the current loaded resource.
check_binding:
    stp x29, x30, [sp, #-0x20]!
    ldr w8, [x25, #0x48]
    cmp w8, #3
    b.ne binding_pending
    ldrb w8, [x25, #0x4f]
    cbnz w8, binding_pending
    ldr x8, [x25, #0x20]
    ldrb w9, [x8, #0xe0]
    tbz w9, #0, binding_pending
    ldr w9, [x8, #0x14]
    ldr w10, [x8, #0x10]
    cmp w9, w10
    b.ne binding_pending
    ldr w10, [x8]
    cmp w9, w10
    b.hs binding_pending
    ldr x10, [x8, #8]
    mov w11, #0x30
    umaddl x9, w9, w11, x10
    ldr w9, [x9, #0x28]
    ldr w10, [x28, #STATE_HASH]
    cmp w9, w10
    b.ne binding_pending
    ldr x8, [x8, #0x18]
    cbz x8, binding_pending
    ldr x8, [x8, #8]
    cbz x8, binding_pending
    cmn x8, #1
    b.eq binding_pending
    str x8, [sp, #0x10]
    ldr x0, [x25, #0x18]
    native PICTURE_ACCESSOR
    cbz x0, binding_pending
    ldr x8, [x0, #0x20]
    cbz x8, binding_pending
    ldr x8, [x8, #0x30]
    cbz x8, binding_pending
    ldr x8, [x8, #0x48]               // material texture index 0, 0x14EA300
    ldr x9, [sp, #0x10]
    cmp x8, x9
    cset w0, eq
    b binding_done
binding_pending:
    mov w0, wzr
binding_done:
    ldp x29, x30, [sp], #0x20
    ret

// Prefix by x28: the shared page, the Sword block or the Shield block.
log_line:
    sub sp, sp, #0x60
    mov x9, sp
    ubfx x10, x28, #6, #2
    adr x11, log_prefixes
    add x10, x11, x10, lsl #5
log_prefix_copy:
    ldrb w11, [x10], #1
    cbz w11, log_text_copy
    strb w11, [x9], #1
    b log_prefix_copy
log_text_copy:
    ldrb w11, [x0], #1
    cbz w11, log_flush
    strb w11, [x9], #1
    b log_text_copy
log_flush:
    mov w11, #10
    strb w11, [x9], #1
    mov x0, sp
    sub x1, x9, x0
    svc #0x27
    add sp, sp, #0x60
    ret

icon_text_end:
    .org VISUAL_RODATA
    .word icon_text_end - 0
init_ready_text:  .ascii "[gear-hud] v0.0 ready\n"
init_ready_end:
init_failed_text: .ascii "[gear-hud] bridge unavailable\n"
init_failed_end:
log_prefixes:
    .asciz "[gear-hud] "
    .space 20
    .asciz "[gear-hud] sword: "
    .space 13
    .asciz "[gear-hud] shield: "
    .space 12
msg_hud:        .asciz "PlayerStatus initialized"
msg_loader:     .asciz "skipped: unexpected screen loader"
msg_target:     .asciz "skipped: unexpected anchor or stock icon template"
msg_heap:       .asciz "skipped: HUD heap unavailable or too small"
msg_file:       .asciz "skipped: stock icon leaf did not resolve"
msg_clone:      .asciz "skipped: cloned icon target did not validate"
msg_resolved:   .asciz "target resolved and attached, initially hidden"
msg_cleanup:    .asciz "cleanup: discarded cached HUD references"
msg_changed:    .asciz "equipment changed"
msg_none:       .asciz "nothing supported equipped"
msg_request:    .asciz "icon resource requested"
msg_bound:      .asciz "requested texture bound to picture"
msg_shown:      .asciz "icon pane marked visible"
msg_failed:     .asciz "icon resource failed or timed out; pane hidden"
name_scaler:    .asciz "N_ScaleR_00"
name_donor:     .asciz "Pa_ReplaceSubItem_00"
name_file:      .asciz "PaReplaceIcon_00"
name_buil:      .asciz "PaReplaceIcon_00.buil"
name_sword:     .asciz "HyruleSwordIcon"
name_shield:    .asciz "HyruleShieldIcon"
name_picture:   .asciz "P_ReplaceIcon_00"
sword_actors:
    SWORD_NAMES
    .byte 0
shield_actors:
    SHIELD_NAMES
    .byte 0
