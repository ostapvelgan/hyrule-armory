// Equipped Sword and Shield HUD v0.8+: each icon now sits in its own clone of the
// stock Item button (PaItemBtn_00, the HUD's Pa_SelectItem_00 part): the Item's own
// frame, its own button-label pane (Y / ZL glyph through the active font) and its
// own PaReplaceIcon_00 icon part with a picture replacer, as in src/equipment/
// gear_icons.s (v0.7, frozen). The game clones templates with sub-parts the same
// way (0x771F70, e.g. MessageLog's Pa_Choices_00 at 0x33EA618). The template is
// the Item button this screen has just built; both of its descriptors must be the
// ones the loader will find by name, and only its one known sub-part is allowed.
//
// The placement-only build anchors Shield to the left of Item and Sword to the
// left of Shield (or Item when Shield is hidden). The historical builds use
// Shield, Item, Sword and move the Item inward while Sword shows.
//
// Data page: +0x100 main base, +0x108 screen, +0x110 root layout (shared).
// Icon blocks at +0x40 (Sword) and +0x80 (Shield) hold STATE_CHILD..STATE_POLLS at the
// single-icon offsets; STATE_PANE is the clone's root pane. x28 = the block a routine
// works on; bits 6-7 select the kind.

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
.equ BUTTON_PANES,  23       // PaItemBtn_00
.equ ICON_PART_PANE, 19      // PaItemBtn_00 Pa_ReplaceIcon_00
.equ LABEL_PANE,    14       // PaItemBtn_00 T_Assign_00
.equ TEXT_BUILD,    0x1c0   // constructing clone object and scoped descriptor pointer
// v1.2 picture prompt: pane 15 of each button clone gets its own picture replacer.
// request_icon runs on x28 + GLYPH_STATE, so its hash and phase land in the glyph fields.
.equ GLYPH_PANE,    15       // PaItemBtn_00 P_MiniGameSubIcon_00 (96 x 96, unused by the HUD)
.equ GLYPH_STATE,   0x18
.equ GLYPH_REP,     0x140
.equ GLYPH_HASH,    STATE_HASH + GLYPH_STATE      // 0x14C
.equ GLYPH_PHASE,   STATE_PHASE + GLYPH_STATE     // 0x150: 0 none, 1 pending, 2 shown, 3 failed
// v1.3.1: the PlayerStatus init hook and the per-frame hook can run on different threads.
// HUD_LOCK makes them exclusive; HUD_SEEN holds bit 31 once FIND_SCREEN has returned the
// built screen, otherwise the count of frames it has not (yet) been the live screen.
.equ HUD_LOCK,      0x1f8
// v1.4 quick-select marker: the Sword button's pane 20 with its own replacer; its state sits in
// the shared page at the GLYPH_* offsets (page + 0x140 / 0x14C / 0x150).
.equ MARKER_PANE,   20       // PaItemBtn_00 P_AmiiboIcon_00 (288 x 288, unused by the HUD)
.equ HUD_SEEN,      0x1fc

.macro main_address reg, address
    movz w\reg, #(\address & 0xffff)
    movk w\reg, #(\address >> 16), lsl #16
    add x\reg, x19, x\reg
.endm

.macro native address
 .if (GLYPH_FIX >= 2 || SEED_GLYPHS || PICTURE_GLYPH) && \address == SET_VISIBLE
    bl set_visible
 .elseif (GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH) && \address == SET_TRANSLATE
    bl set_translate
 .elseif (GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH) && \address == FIND_PANE
    bl find_pane
 .elseif (GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH) && \address == FIND_PART
    bl find_part
 .elseif (GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH) && \address == PICTURE_ACCESSOR
    bl picture_accessor
 .elseif (GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH) && \address == SET_ALPHA
    bl set_alpha
 .elseif (GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH) && \address == SET_SCALE
    bl set_scale
 .else
    main_address 16, \address
    blr x16
 .endif
.endm

.macro fconst sreg, value
 .if (GLYPH_FIX >= 2 || SEED_GLYPHS || PICTURE_GLYPH) && (\value & 0xffff) == 0
    movz w8, #(\value >> 16), lsl #16
 .else
    movz w8, #(\value & 0xffff)
    movk w8, #(\value >> 16), lsl #16
 .endif
    fmov \sreg, w8
.endm

.macro attach_frame
    mov x0, x22
    mov x1, x23
    ldr x8, [x22, #0x100]
    add x2, x8, #SCALER_INDEX * PANE_STRIDE
    native ATTACH_CHILD
.endm

module_init:
    need_word HOOK_SWORD_UI_UPDATE_LO, HOOK_SWORD_UI_UPDATE_HI, SIG_SWORD_UI_UPDATE_LO, SIG_SWORD_UI_UPDATE_HI
    need_word HOOK_SWORD_HEAP_LO, HOOK_SWORD_HEAP_HI, SIG_SWORD_HEAP_LO, SIG_SWORD_HEAP_HI
 .if SEED_GLYPHS
    need_word HOOK_SWORD_GLYPH_CONSTRUCT_TEXT_LO, HOOK_SWORD_GLYPH_CONSTRUCT_TEXT_HI, SIG_SWORD_GLYPH_CONSTRUCT_TEXT_LO, SIG_SWORD_GLYPH_CONSTRUCT_TEXT_HI
    slot_addr SLOT_ARMORY_TEXT_LO, SLOT_ARMORY_TEXT_HI
    mov x13, x10
 .endif
    slot_addr SLOT_SWORD_PROBE_LO, SLOT_SWORD_PROBE_HI
    mov x12, x10
    slot_addr SLOT_SWORD_HEAP_LO, SLOT_SWORD_HEAP_HI
 .if SEED_GLYPHS
    adr x11, construct_text
    stlr x11, [x13]
 .endif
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
 .if INIT_LOCK
    // Wait briefly for a per-frame update in progress; never build without the lock.
    add x9, x28, #HUD_LOCK
    mov w10, #1
    movz w12, #(INIT_SPIN >> 16), lsl #16
init_lock:
    ldaxr w8, [x9]
    cbnz w8, init_lock_busy
    stxr w11, w10, [x9]
    cbnz w11, init_lock
    b init_locked
init_lock_busy:
    clrex
    subs w12, w12, #1
    b.ne init_lock
    adr x0, msg_busy
    bl log_line
    b init_unlocked
init_locked:
 .endif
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
 .if INIT_LOCK
    str wzr, [x28, #HUD_SEEN]         // not yet seen as the live screen
 .endif
    stp x20, x22, [x28, #STATE_SCREEN]
    adr x0, msg_hud
    bl log_line
    bl find_template
    cbz x0, init_exit
    str x0, [sp, #0x68]
    add x28, x28, #SWORD_BLOCK
    bl build_frame
    ldr x0, [sp, #0x68]
    adrp x28, DATA_PAGE
    add x28, x28, #SHIELD_BLOCK
    bl build_frame
init_exit:
 .if INIT_LOCK
    adrp x9, DATA_PAGE
    add x9, x9, #HUD_LOCK
    stlr wzr, [x9]
init_unlocked:
 .endif
    ldr x0, [sp, #0x60]
    ldp x27, x28, [sp, #0x50]
    ldp x25, x26, [sp, #0x40]
    ldp x23, x24, [sp, #0x30]
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x70
    ret

// x20 screen, x21 root object, x22 root runtime. Returns x0 = the stock Item button
// object (0 after logging why not). Clobbers x23, x24, x26.
find_template:
    stp x29, x30, [sp, #-0x20]!
    mov x29, sp
    ldr x8, [x20]
    ldr x8, [x8, #LOAD_LAYOUT_VSLOT]
    main_address 9, LOAD_LAYOUT
    cmp x8, x9
    adr x0, msg_loader
    b.ne ft_fail
    ldrh w8, [x22, #0x13c]
    adr x0, msg_target
    cmp w8, #33
    b.lo ft_fail
    cmp w8, #128
    b.hi ft_fail
    ldr x8, [x22, #0x100]
    cbz x8, ft_fail
    add x24, x8, #SCALER_INDEX * PANE_STRIDE
    mov x0, x21
    adr x1, name_scaler
    native FIND_PANE
    cmp x0, x24
    adr x0, msg_target
    b.ne ft_fail
    ldr x8, [x24, #0x18]
    cmp x8, x22
    b.ne ft_fail
    ldr x8, [x21, #0x68]
    cbz x8, ft_fail
    // The Item button part, owned by this screen's root object.
    mov x0, x21
    adr x1, name_item
    native FIND_PART
    mov x23, x0
    adr x0, msg_target
    cbz x23, ft_fail
    ldr x8, [x23, #0x28]
    cmp x8, x20
    b.ne ft_fail
    ldr x8, [x23, #0x30]
    cmp x8, x21
    b.ne ft_fail
    ldr x8, [x23, #0x80]
    cbz x8, ft_fail
    ldrh w9, [x8, #0x13c]
    cmp w9, #BUTTON_PANES
    b.ne ft_fail
    ldr x9, [x8, #0xf8]
    cbz x9, ft_fail
    ldr w10, [x9, #0xd8]              // exactly one sub-part: the icon
    cmp w10, #1
    b.ne ft_fail
    str x9, [sp, #0x10]
    // Its icon part: a 7-pane leaf.
    mov x0, x23
    adr x1, name_icon_part
    native FIND_PART
    mov x26, x0
    adr x0, msg_target
    cbz x26, ft_fail
    ldr x8, [x26, #0x80]
    cbz x8, ft_fail
    ldrh w9, [x8, #0x13c]
    cmp w9, #7
    b.ne ft_fail
    ldr x9, [x8, #0xf8]
    cbz x9, ft_fail
    ldr w10, [x9, #0xd8]
    cbnz w10, ft_fail
    str x9, [sp, #0x18]
    adr x0, name_item_file
    adr x1, name_item_buil
    ldr x2, [sp, #0x10]
    bl check_file
    cbz w0, ft_bad_file
    adr x0, name_file
    adr x1, name_buil
    ldr x2, [sp, #0x18]
    bl check_file
    cbz w0, ft_bad_file
    mov x0, x23
    b ft_done
ft_bad_file:
    adr x0, msg_file
ft_fail:
    bl log_line
    mov x0, xzr
ft_done:
    ldp x29, x30, [sp], #0x20
    ret

// x0 = Item button template, x28 icon block, x20 screen, x22 root runtime.
// x23 clone runtime, x24 clone's icon part, x25 heap, x26 clone object, x27 clone root pane.
build_frame:
    stp x29, x30, [sp, #-0x60]!
    mov x29, sp
    str x0, [sp, #0x28]
    ldr x25, [x20, #0x168]
    adr x0, msg_heap
    cbz x25, bf_done
    ldr x8, [x25]
    main_address 9, FRAME_HEAP_VT
    main_address 10, EXP_HEAP_VT
    cmp x8, x9
    ccmp x8, x10, #4, ne
    b.ne bf_done
    mov x0, x25
    mov w1, #8
    ldr x8, [x8, #0x90]
    blr x8
    cmp x0, #MIN_HEAP_ROOM
    adr x0, msg_heap
    b.lo bf_done
    mov x0, x25
    mov w1, #0x98
    bl heap_allocate
    mov x26, x0
    cbz x0, bf_bad_heap
    mov x0, x25
    mov w1, #0x58
    bl heap_allocate
    str x0, [sp, #0x10]
    cbz x0, bf_bad_heap
 .if SEED_GLYPHS
    add x24, sp, #0x40
    mov x0, x24
    native TEXT_DESC_INIT
    mov x0, x24
    mov w1, #SWORD_KEY
    mov w8, #SHIELD_KEY
    tst x28, #SHIELD_BLOCK
    csel w1, w8, w1, ne
    native GUIDE_KEY
    cbz w0, bf_no_seed
    ldr w8, [x24, #8]
    cmp w8, #3
    b.ne bf_no_seed
    ldr x8, [x24]
    cbz x8, bf_no_seed
    ldr w8, [x8]                     // verified UTF-8 plus NUL from GuideKeyIcon
    adr x9, glyph_seed_words
    ubfx x10, x28, #7, #1
    ldr w9, [x9, x10, lsl #2]
    cmp w8, w9
    b.ne bf_no_seed
    adrp x8, DATA_PAGE
    add x8, x8, #TEXT_BUILD
    str x24, [x8, #8]
    stlr x26, [x8]
bf_no_seed:
 .endif
    mov x0, x26
    ldr x1, [sp, #0x28]
    adr x2, name_sword
    adr x8, name_shield
    tst x28, #SHIELD_BLOCK
    csel x2, x8, x2, ne
    mov x3, xzr
    mov w4, wzr
    native CLONE_PART
 .if SEED_GLYPHS
    adrp x8, DATA_PAGE
    add x8, x8, #TEXT_BUILD
    stlr xzr, [x8]
    str xzr, [x8, #8]
 .endif
    add x0, x26, #0x40
    native IS_BUILT
    tbz w0, #0, bf_bad_clone
    ldr x23, [x26, #0x80]
    cbz x23, bf_bad_clone
    ldr x27, [x23, #0x100]
    cbz x27, bf_bad_clone
    mov x0, x27
    mov w1, wzr
    native SET_VISIBLE                // the whole button stays hidden until its icon is bound
    ldrh w8, [x23, #0x13c]
    cmp w8, #BUTTON_PANES
    b.ne bf_bad_clone

    // Item-slot look: HUD frame, label and icon; no shortcut-menu frame, count,
    // minigame or amiibo marks.
    adr x8, pane_states
bf_pane:
    str x8, [sp, #0x30]
    ldrb w9, [x8]
    cbz w9, bf_place
    ldrb w1, [x8, #1]
    mov w10, #PANE_STRIDE
    umaddl x0, w9, w10, x27
    native SET_VISIBLE
    ldr x8, [sp, #0x30]
    add x8, x8, #2
    b bf_pane
bf_place:
    mov x0, x27
    fconst s0, FRAME_SCALE
    fmov s1, s0
    native SET_SCALE
    fconst s0, SWORD_X
 .if !SEED_GLYPHS
    fconst s1, SHIELD_X
    tst x28, #SHIELD_BLOCK
    fcsel s0, s1, s0, ne
 .endif
    fconst s1, ICON_Y
    mov x0, x27
    native SET_TRANSLATE
    // The equipment icon at its Equipment-menu size and offset relative to the frame.
    add x0, x27, #ICON_PART_PANE * PANE_STRIDE
    fconst s0, ICON_SCALE
    fmov s1, s0
    native SET_SCALE
    add x0, x27, #ICON_PART_PANE * PANE_STRIDE
    fconst s0, ICON_OFF_X
    fconst s1, ICON_OFF_Y
    native SET_TRANSLATE

    mov x0, x26
    adr x1, name_icon_part
    native FIND_PART
    mov x24, x0
    cbz x24, bf_bad_clone
    adr x1, name_picture
    native FIND_PANE
    ldr x8, [x24, #0x80]
    cbz x8, bf_bad_clone
    ldrh w9, [x8, #0x13c]
    cmp w9, #7
    b.ne bf_bad_clone
    ldr x9, [x8, #0x100]
    cbz x9, bf_bad_clone
    str x9, [sp, #0x38]
    add x8, x9, #6 * PANE_STRIDE
    cmp x0, x8
    b.ne bf_bad_clone
    str x0, [sp, #0x20]
    native PICTURE_ACCESSOR
    cbz x0, bf_bad_clone
    ldr x8, [x0, #0x20]
    cbz x8, bf_bad_clone
    ldr x8, [sp, #0x38]
    add x0, x8, #4 * PANE_STRIDE      // icon shadow: not bound by the replacer
    mov w1, wzr
    native SET_VISIBLE
    ldr x0, [sp, #0x20]
    fmov s0, #1.0
    native SET_ALPHA
    adr x8, name_picture
    str x8, [sp, #0x18]
    ldr x0, [sp, #0x10]
    mov x1, x24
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
    b.ne bf_bad_clone
    ldr x8, [x9, #0x18]
    ldr x10, [sp, #0x20]
    cmp x8, x10
    b.ne bf_bad_clone
    ldr x8, [x9, #0x20]
    cbz x8, bf_bad_clone
    ldr x8, [x9, #0x28]
    ldr x10, [x20, #0x280]
    cbz x8, bf_bad_clone
    cmp x8, x10
    b.ne bf_bad_clone

 .if REORDERED
    attach_frame
 .if SELECT_MARKER
    stp x25, x26, [sp, #0x40]
 .endif
 .if PICTURE_GLYPH
 .if PICTURE_GLYPH == 1
    tst x28, #SHIELD_BLOCK            // Milestone A: Sword prompt only
    b.ne bf_glyph_done
 .endif
    mov x0, x25
    mov w1, #0x58
    bl heap_allocate
    mov x24, x0
    adr x0, msg_glyph_skipped
    cbz x24, bf_glyph_log
    // Under the frame, where the Item's own label sits (T_Assign_00 at 0, -192).
    add x0, x27, #GLYPH_PANE * PANE_STRIDE
    fmov s0, wzr
    fconst s1, GLYPH_Y
    native SET_TRANSLATE
    add x0, x27, #GLYPH_PANE * PANE_STRIDE
    fmov s0, #1.0
    native SET_ALPHA                  // local alpha before the replacer records it
    adr x8, name_glyph_pane
    str x8, [sp, #0x18]
    mov x0, x24
    mov x1, x26
    add x2, sp, #0x18
    mov x3, x25
    mov w4, wzr
    mov w5, wzr
    mov w6, #0x40
    mov w7, #2
    native INIT_REPLACER
    adr x0, msg_glyph_skipped
    ldr x8, [x24]
    main_address 10, REPLACER_VTABLE
    cmp x8, x10
    b.ne bf_glyph_log
    ldr x8, [x24, #0x18]
    add x10, x27, #GLYPH_PANE * PANE_STRIDE
    cmp x8, x10
    b.ne bf_glyph_log
    ldr x8, [x24, #0x20]
    cbz x8, bf_glyph_log
    ldr x8, [x24, #0x28]
    ldr x10, [x20, #0x280]
    cmp x8, x10
    b.ne bf_glyph_log
    str x24, [x28, #GLYPH_REP]
    mov x25, x24
    adr x26, name_glyph_sword
 .if PICTURE_GLYPH >= 2
    adr x8, name_glyph_shield
    tst x28, #SHIELD_BLOCK
    csel x26, x8, x26, ne
 .endif
    add x28, x28, #GLYPH_STATE
    bl request_icon                   // as the stock init does with its own replacer (0x33F66B0)
    sub x28, x28, #GLYPH_STATE
    b bf_glyph_done
bf_glyph_log:
    bl log_line
bf_glyph_done:
 .endif
 .if SELECT_MARKER
    tst x28, #SHIELD_BLOCK            // one marker, on the Sword button
    b.ne bf_marker_done
    ldp x25, x26, [sp, #0x40]
    mov x0, x25
    mov w1, #0x58
    bl heap_allocate
    mov x24, x0
    adr x0, msg_marker_skipped
    cbz x24, bf_marker_log
    add x0, x27, #MARKER_PANE * PANE_STRIDE
    fconst s0, MARKER_SX
    fconst s1, MARKER_SY
    native SET_SCALE
    add x0, x27, #MARKER_PANE * PANE_STRIDE
    fmov s0, wzr
    fconst s1, MARKER_Y
    native SET_TRANSLATE
    add x0, x27, #MARKER_PANE * PANE_STRIDE
    fmov s0, #1.0
    native SET_ALPHA
    adr x8, name_marker_pane
    str x8, [sp, #0x18]
    mov x0, x24
    mov x1, x26
    add x2, sp, #0x18
    mov x3, x25
    mov w4, wzr
    mov w5, wzr
    mov w6, #0x40
    mov w7, #2
    native INIT_REPLACER
    adr x0, msg_marker_skipped
    ldr x8, [x24]
    main_address 10, REPLACER_VTABLE
    cmp x8, x10
    b.ne bf_marker_log
    ldr x8, [x24, #0x18]
    add x10, x27, #MARKER_PANE * PANE_STRIDE
    cmp x8, x10
    b.ne bf_marker_log
    ldr x8, [x24, #0x20]
    cbz x8, bf_marker_log
    ldr x8, [x24, #0x28]
    ldr x10, [x20, #0x280]
    cmp x8, x10
    b.ne bf_marker_log
    adrp x8, DATA_PAGE
    str x24, [x8, #GLYPH_REP]         // shared-page marker state
    mov x25, x24
    adr x26, name_marker_tex
    str x28, [sp, #0x50]
    adrp x28, DATA_PAGE
    add x28, x28, #GLYPH_STATE
    bl request_icon
    ldr x28, [sp, #0x50]
    b bf_marker_done
bf_marker_log:
    bl log_line
bf_marker_done:
 .endif
 .if SEED_GLYPHS
    // Confirm the initial text and bindings before exposing this clone label.
    adr x0, msg_seed_missing
    add x24, x27, #LABEL_PANE * PANE_STRIDE
    ldr w8, [x24, #0xa8]
    and w8, w8, #0x3c00000
    cmp w8, #0x800000
    b.ne bf_seed_log
    ldr x9, [x24, #8]
    cbz x9, bf_seed_log
    ldr x8, [x9, #8]
    cbz x8, bf_seed_log
    ldr x10, [x8, #0xf0]
    ldr x11, [sp, #0x40]
    ldr w12, [x8, #0x124]
    cmp x10, x11
    ccmp w12, #3, #0, eq
    b.ne bf_seed_log
    adr x0, msg_seed_unbound
    ldr x10, [x8, #0xe8]
    cbz x10, bf_seed_log
    ldr x10, [x8, #0x100]
    cbz x10, bf_seed_log
    ldr x10, [x9, #0x30]
    cbz x10, bf_seed_log
    mov x0, x24
    fmov s0, #1.0
    native SET_ALPHA
    mov x0, x24
    mov w1, #1
    native SET_VISIBLE
    adr x0, msg_seed_ready
bf_seed_log:
    bl log_line
 .endif
 .else
 .if GLYPH_FIX >= 2
    attach_frame                       // TextBox writes can use the attached layout's screen
 .endif
    // Resolve Y or ZL through the same native message lookup as the Item button.
    add x0, sp, #0x40
    native TEXT_DESC_INIT
    add x0, sp, #0x40
    mov w1, #SWORD_KEY
    mov w8, #SHIELD_KEY
    tst x28, #SHIELD_BLOCK
    csel w1, w8, w1, ne
    native GUIDE_KEY
 .if GLYPH_FIX >= 2
    adr x24, msg_label_key
    cbz w0, bf_label_log
 .if GLYPH_FIX >= 3
    adr x24, msg_label_encoding
    ldp x8, x9, [sp, #0x40]           // UTF-8 pointer and byte count
    cbz x8, bf_label_log
    cmp w9, #3
    b.ne bf_label_log
    ldrh w9, [x8]
    mov w10, #0x81ee
    cmp w9, w10
    b.ne bf_label_log
    ldrb w9, [x8, #2]
    mov w10, #0x83                    // U+E043
    mov w11, #0x86                    // U+E046
    tst x28, #SHIELD_BLOCK
    csel w10, w11, w10, ne
    cmp w9, w10
    b.ne bf_label_log
 .endif
    // Use the actual pane name. The Item-label walk returned zero matches on both clones.
    mov x0, x26
    adr x1, name_assign
    native FIND_PANE
    add x8, x27, #LABEL_PANE * PANE_STRIDE
    cmp x0, x8
    adr x24, msg_label_missing
    b.ne bf_label_log
    ldr w8, [x0, #0xa8]
    and w8, w8, #0x3c00000
    cmp w8, #0x800000
    b.ne bf_label_log
    ldr x8, [x0, #8]                   // pane's wrapper, native TextBox, then its draw object
    cbz x8, bf_label_log
    ldr x8, [x8, #8]
    cbz x8, bf_label_log
 .if GLYPH_FIX >= 3
    mov x25, x8                       // native TextBox, preserved across writer
 .endif
    ldr x8, [x8, #0x100]
    cbz x8, bf_label_log
    ldr x8, [x0, #0x18]
    cmp x8, x23
    b.ne bf_label_log
    add x1, sp, #0x40
    mov x2, xzr
    native WRITE_TEXT_BOX              // same direct writer as stock 0x33E8AA8
 .if GLYPH_FIX >= 3
    ldr x8, [x25, #0xf0]              // pointer and byte count stored by 0x439680
    ldr w9, [x25, #0x124]
    ldr x10, [sp, #0x40]
    cmp x8, x10
    ccmp w9, #3, #0, eq
    adr x24, msg_label_write
    b.ne bf_label_log
 .endif
    add x0, x27, #LABEL_PANE * PANE_STRIDE
    fmov s0, #1.0                      // keep the v0.9 label alpha on the verified pane
    native SET_ALPHA
    adr x24, msg_label_set
bf_label_log:
    mov x0, x24
    bl log_line
 .else
    mov x0, x26
    adr x1, name_assign
    add x2, sp, #0x40
    mov w3, #1
    mov x4, xzr
    native SET_PANE_TEXT
 .if GLYPH_FIX
    // v0.9: 0x43B970's count of label panes written, then the label's own alpha:
    // the Item's label is faded in by its animation, which the clone never plays.
    cmp w0, #0
    adr x8, msg_label_set
    adr x0, msg_label_missing
    csel x0, x8, x0, ne
    bl log_line
    add x0, x27, #LABEL_PANE * PANE_STRIDE
    fmov s0, #1.0
    native SET_ALPHA
 .endif
    attach_frame
 .endif
 .endif
    ldr x9, [sp, #0x10]
    stp x23, x27, [x28, #STATE_CHILD]
    str x9, [x28, #STATE_REPLACER]
    adr x0, msg_resolved
    b bf_done
bf_bad_heap:
    adr x0, msg_heap
    b bf_done
bf_bad_clone:
    adr x0, msg_clone
bf_done:
    bl log_line
    ldp x29, x30, [sp], #0x60
    ret

heap_allocate:
    mov x0, x25
    mov w2, #8
    ldr x8, [x0]
    ldr x8, [x8, #0x30]
    br x8

// w0 = 1 if <x1 = "name.buil"> in the archive the loader selects (by x0 = name in
// name mode) is the descriptor x2 the game already built from.
check_file:
    sub sp, sp, #0x90
    stp x29, x30, [sp, #0x80]
    stp x0, x1, [sp, #0x70]
    str x2, [sp, #0x68]
    ldr x8, [x20, #SCREEN_RESOURCE]
    cbz x8, file_missing
    ldr x0, [x8, #ARCHIVE_SELECTOR]
    cbz x0, file_missing
    ldrb w9, [x0, #SELECTOR_MODE]
    cmp w9, #1
    b.ne file_select
    mov x0, x20
    native SELECT_SCREEN_ARCHIVE
    cbz x0, file_missing
    ldr x8, [x20, #SCREEN_RESOURCE]
    ldr x8, [x8, #ARCHIVE_SELECTOR]
    mov x9, x0
    mov x0, x8
    b file_lookup_archive
file_select:
    ldr x9, [sp, #0x70]
file_lookup_archive:
    str x9, [sp, #0x58]
    add x1, sp, #0x58
    ldr x8, [x0]
    ldr x8, [x8, #SELECT_ARCHIVE_VSLOT]
    blr x8
    cbz x0, file_missing
    ldr x1, [x0, #ARCHIVE_DATA]
    cbz x1, file_missing
    main_address 8, SARC_VTABLE_GOT
    ldr x8, [x8]
    cbz x8, file_missing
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
    tbz w0, #0, file_missing
    strb w0, [sp, #0x1c]
    ldr x8, [sp, #0x78]
    stp x8, xzr, [sp, #0x58]
    mov x0, sp
    add x1, sp, #0x58
    add x2, sp, #0x60
    ldr x8, [sp]
    ldr x8, [x8, #SARC_LOOKUP_VSLOT]
    blr x8
    cbz x0, file_missing
    ldr w8, [sp, #0x64]
    subs x8, x8, #0xf0
    b.lo file_missing
    ldr w9, [x0]
    movz w10, #0x4642
    movk w10, #0x4846, lsl #16
    cmp w9, w10
    b.ne file_missing
    ldr x9, [x0, #0x20]
    cmp x9, #0x28
    b.lo file_missing
    cmp x9, x8
    b.hi file_missing
    add x9, x0, x9
    ldr x10, [sp, #0x68]
    cmp x9, x10
    cset w0, eq
    b file_done
file_missing:
    mov w0, wzr
file_done:
    ldp x29, x30, [sp, #0x80]
    add sp, sp, #0x90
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
 .if INIT_LOCK
    add x9, x28, #HUD_LOCK
    mov w10, #1
update_lock:
    ldaxr w8, [x9]
    cbnz w8, update_busy              // the HUD is being built: skip this frame
    stxr w11, w10, [x9]
    cbnz w11, update_lock
 .endif
    ldr x20, [x28, #STATE_SCREEN]
    cbz x20, update_done
    mload x0, MANAGER_CELL
 .if INIT_LOCK
    cbz x0, update_unseen
    ldr x0, [x0]
    cbz x0, update_unseen
 .else
    cbz x0, update_lost
    ldr x0, [x0]
    cbz x0, update_lost
 .endif
    movz w1, #(PLAYER_STATUS_HASH & 0xffff)
    movk w1, #(PLAYER_STATUS_HASH >> 16), lsl #16
    native FIND_SCREEN
    cmp x0, x20
 .if INIT_LOCK
    b.ne update_unseen
 .else
    b.ne update_lost
 .endif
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
 .if INIT_LOCK
    movz w8, #0x8000, lsl #16         // live: from now on a mismatch means it is gone
    str w8, [x28, #HUD_SEEN]
 .endif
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
 .if !REORDERED
    mov w21, w0                       // Item target: 0 stock, 1 one slot inward
 .endif
    ldr w0, [sp, #0x68]
    adrp x28, DATA_PAGE
    add x28, x28, #SHIELD_BLOCK
    bl update_icon
    cmp w0, #2
    b.eq update_lost
 .if REORDERED
    bl place_equipment
 .if SELECT_MARKER
    bl update_marker
 .endif
 .else
    bl place_item
    bl place_shield
 .endif
    b update_done
 .if INIT_LOCK
update_busy:
    clrex
    b update_unlocked
// Built but not the live PlayerStatus: before it has ever been live this is the window
// before the game registers it, so wait (nothing is dereferenced); after, it is gone.
update_unseen:
    ldr w8, [x28, #HUD_SEEN]
    tbnz w8, #31, update_lost
    add w8, w8, #1
    str w8, [x28, #HUD_SEEN]
    cmp w8, #UNSEEN_LIMIT
    b.lo update_done
 .endif
update_lost:
    bl forget_screen
update_done:
 .if INIT_LOCK
    adrp x9, DATA_PAGE
    add x9, x9, #HUD_LOCK
    stlr wzr, [x9]
update_unlocked:
 .endif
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
 .if PICTURE_GLYPH
    ldr w8, [x28, #GLYPH_PHASE]
    cmp w8, #1
    b.ne icon_glyph_done
    ldr x25, [x28, #GLYPH_REP]
    ldr x8, [x25, #0x28]
    cmp x8, x9
    b.ne icon_lost
    ldr w12, [x28, #GLYPH_HASH]
    bl check_binding
    mov w8, #2
    cbz w0, icon_glyph_pending
    adr x0, msg_glyph_shown
    b icon_glyph_state
icon_glyph_pending:
    ldr w8, [x25, #0x48]
    cmp w8, #4                        // native failed state
    b.ne icon_glyph_reload
    adr x0, msg_glyph_failed
    mov w8, #3
icon_glyph_state:
    str w8, [x28, #GLYPH_PHASE]
    cmp w8, #2
    b.ne icon_glyph_log
    str x0, [sp, #0x18]
    add x0, x24, #GLYPH_PANE * PANE_STRIDE
    mov w1, #1
    native SET_VISIBLE                // the button root still shows and hides it with the HUD
    ldr x0, [sp, #0x18]
icon_glyph_log:
    bl log_line
icon_glyph_reload:
    ldr x25, [x28, #STATE_REPLACER]
icon_glyph_done:
 .endif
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
 .if PICTURE_GLYPH
    ldr w12, [x28, #STATE_HASH]
 .endif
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
 .if PICTURE_GLYPH
    stp xzr, xzr, [x9, #GLYPH_REP]
    str xzr, [x9, #GLYPH_PHASE]
 .endif
    add x9, x9, #SHIELD_BLOCK - SWORD_BLOCK
    subs w10, w10, #1
    b.ne forget_block
 .if SELECT_MARKER
    stp xzr, xzr, [x28, #GLYPH_REP]   // the shared-page marker state
    str xzr, [x28, #GLYPH_PHASE]
 .endif
    cbz x8, forget_done
    adr x0, msg_cleanup
    b log_line
forget_done:
    ret

 .if SELECT_MARKER
// The quick-select marker: shown once its own texture is bound (it then rides on the Sword
// button root), and kept centred over the Sword-Shield gap while the Shield frame shows, else
// over the Sword. Called after this frame's validation and placement; x20 screen, x19 main.
update_marker:
    stp x29, x30, [sp, #-0x20]!
    mov x29, sp
    adrp x28, DATA_PAGE
    ldr x25, [x28, #GLYPH_REP]
    cbz x25, marker_done
    ldr x24, [x28, #SWORD_BLOCK + STATE_PANE]
    cbz x24, marker_done
    ldr x8, [x25, #0x28]
    ldr x9, [x20, #0x280]
    cmp x8, x9
    b.ne marker_done
    ldr w8, [x28, #GLYPH_PHASE]
    cmp w8, #1
    b.ne marker_place
    ldr w12, [x28, #GLYPH_HASH]
    bl check_binding
    cbz w0, marker_place
    mov w8, #2
    str w8, [x28, #GLYPH_PHASE]
    add x0, x24, #MARKER_PANE * PANE_STRIDE
    mov w1, #1
    native SET_VISIBLE
    adr x0, msg_marker_shown
    bl log_line
marker_place:
    fmov s0, wzr
    ldr x9, [x28, #SHIELD_BLOCK + STATE_PANE]
    cbz x9, marker_x
    ldr w8, [x9, #0xa8]
    tbz w8, #0, marker_x
    fconst s0, MARKER_X
marker_x:
    add x0, x24, #MARKER_PANE * PANE_STRIDE
    ldr s2, [x0, #0x6c]
    fcmp s0, s2
    b.eq marker_done
    fconst s1, MARKER_Y
    native SET_TRANSLATE
marker_done:
    ldp x29, x30, [sp], #0x20
    ret
 .endif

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

 .if REORDERED
// Position the two validated clones relative to the live Item X. When Shield
// is visible, a second slot is needed for Sword. Only the clones are moved.
place_equipment:
    stp x29, x30, [sp, #-0x20]!
    ldr x8, [x22, #0x100]
    ldr s0, [x8, #ITEM_INDEX * PANE_STRIDE + 0x6c]
    fconst s1, ITEM_PITCH
    fsub s0, s0, s1
    str s0, [sp, #0x18]
    adrp x8, DATA_PAGE
    ldr x0, [x8, #SWORD_BLOCK + STATE_PANE]
    ldr x9, [x8, #SHIELD_BLOCK + STATE_PANE]
    str x9, [sp, #0x10]
    cbz x9, place_sword
    ldr w8, [x9, #0xa8]
    tbz w8, #0, place_sword
    fsub s0, s0, s1
place_sword:
    bl place_equipment_frame
    ldr x0, [sp, #0x10]
    ldr s0, [sp, #0x18]
    ldp x29, x30, [sp], #0x20
place_equipment_frame:
    cbz x0, equipment_frame_done
    ldr w8, [x0, #0xa8]
    tbz w8, #0, equipment_frame_done
    ldr s2, [x0, #0x6c]
    fcmp s0, s2
    b.eq equipment_frame_done
    ldr s1, [x0, #0x70]
 .if SEED_GLYPHS
    b set_translate
 .else
    main_address 16, SET_TRANSLATE
    br x16
 .endif
equipment_frame_done:
    ret
 .else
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
 .if GLYPH_FIX >= 3
    b set_translate
 .else
    main_address 16, SET_TRANSLATE
    br x16
 .endif
shield_done:
    ret
 .endif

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
 .if OWNED_HUD
    // (v1.1) and owned (the pouch's count, as the game's own lists ask it): a save Sync v1.0 gave unowned
    // gear keeps it equipped, but its frame stays empty. x26 / x27 survive the native call.
    bl sample_owned
    cmp w0, #1
    csel x26, x26, xzr, ge
 .endif
    b sample_done
sample_next:
    add x10, x10, #32
    add w27, w27, #1
    b sample_actor
sample_done:
    ldr x25, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

 .if OWNED_HUD
// w0 = the pouch's owned count of the name at x26: 0x5963E0(pouch, &name, 1, 0), with a local 64-byte name
// object as the game's (pointer, capacity 0x40, text). 0 when there is no pouch.
sample_owned:
    stp x29, x30, [sp, #-0x60]!
    add x9, sp, #0x1c
    str x9, [sp, #0x10]
    mov w10, #0x40
    str w10, [sp, #0x18]
    strb wzr, [sp, #0x5b]
    mov x11, x26
owned_copy:
    ldrb w10, [x11], #1
    strb w10, [x9], #1
    cbnz w10, owned_copy
    mov w0, wzr
    mload x8, POUCH_CELL
    cbz x8, owned_done
    ldr x0, [x8]
    cbz x0, owned_done
    add x1, sp, #0x10
    mov w2, #1
    mov w3, wzr
    native OWNED_COUNT
owned_done:
    ldp x29, x30, [sp], #0x60
    ret
 .endif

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
 .if PICTURE_GLYPH
    cmp w9, w12                       // the caller's request hash (icon or prompt)
 .else
    ldr w10, [x28, #STATE_HASH]
    cmp w9, w10
 .endif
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

 .if SEED_GLYPHS
// BL 0x3780D58. x20 is the layout owner (0x3780D18), x22 the pane, and
// x8 the native result buffer. Every unrelated lookup keeps the original ABI.
construct_text:
    adrp x9, DATA_PAGE
    add x9, x9, #TEXT_BUILD
    ldar x10, [x9]
    cbz x10, original_layout_msg
    cmp x10, x20
    b.ne original_layout_msg
    ldr x10, [x22, #0x18]
    ldr x10, [x10, #0x100]
    add x10, x10, #LABEL_PANE * PANE_STRIDE
    cmp x22, x10
    b.ne original_layout_msg
    ldr x9, [x9, #8]
    ldp x10, x11, [x9]
    str x10, [x8]
    str w11, [x8, #8]
    ldr x10, [x9, #0x10]
    str x10, [x8, #0x10]
    ret
original_layout_msg:
    mjump NATIVE_LAYOUT_MSG

 .endif

// Shared native call stubs keep the glyph paths in the registered page.
 .if GLYPH_FIX >= 2 || SEED_GLYPHS || PICTURE_GLYPH
set_visible:
    main_address 16, SET_VISIBLE
    br x16
 .endif
 .if GLYPH_FIX >= 3 || SEED_GLYPHS || PICTURE_GLYPH
set_translate:
    main_address 16, SET_TRANSLATE
    br x16
find_pane:
    main_address 16, FIND_PANE
    br x16
find_part:
    main_address 16, FIND_PART
    br x16
picture_accessor:
    main_address 16, PICTURE_ACCESSOR
    br x16
set_alpha:
    main_address 16, SET_ALPHA
    br x16
set_scale:
    main_address 16, SET_SCALE
    br x16
 .endif

icon_text_end:
    .org VISUAL_RODATA
    .word icon_text_end - 0
init_ready_text:  .ascii "[gear-hud] v0.0 ready
"
init_ready_end:
init_failed_text: .ascii "[gear-hud] bridge unavailable
"
init_failed_end:
log_prefixes:
    .asciz "[gear-hud] "
    .org log_prefixes + 32
    .asciz "[gear-hud] sword: "
    .org log_prefixes + 64
    .asciz "[gear-hud] shield: "
    .org log_prefixes + 96
// PaItemBtn_00 pane index, visible: N_ShortCut, N_HUD, T_Assign_00,
// P_MiniGameSubIcon_00, N_Item_00, P_AmiiboIcon_00, N_Num_00. Ends at index 0.
pane_states:
    .byte 3, 0, 9, 1, 14, 1 - REORDERED, 15, 0, 16, 1, 20, 0, 21, 0, 0
msg_hud:        .asciz "PlayerStatus initialized"
msg_loader:     .asciz "skipped: unexpected screen loader"
msg_target:     .asciz "skipped: unexpected anchor or Item button template"
msg_heap:       .asciz "skipped: HUD heap unavailable or too small"
msg_file:       .asciz "skipped: Item button files did not resolve"
msg_clone:      .asciz "skipped: cloned button did not validate"
msg_resolved:   .asciz "frame resolved and attached, initially hidden"
msg_cleanup:    .asciz "cleanup: discarded cached HUD references"
msg_changed:    .asciz "equipment changed"
msg_none:       .asciz "nothing supported equipped"
msg_request:    .asciz "icon resource requested"
msg_bound:      .asciz "requested texture bound to picture"
msg_shown:      .asciz "icon pane marked visible"
msg_failed:     .asciz "icon resource failed or timed out; pane hidden"
name_scaler:    .asciz "N_ScaleR_00"
name_item:      .asciz "Pa_SelectItem_00"
name_icon_part: .asciz "Pa_ReplaceIcon_00"
name_item_file: .asciz "PaItemBtn_00"
name_item_buil: .asciz "PaItemBtn_00.buil"
name_file:      .asciz "PaReplaceIcon_00"
name_buil:      .asciz "PaReplaceIcon_00.buil"
name_sword:     .asciz "HyruleSwordButton"
name_shield:    .asciz "HyruleShieldButton"
name_picture:   .asciz "P_ReplaceIcon_00"
 .if !REORDERED
name_assign:    .asciz "T_Assign_00"
 .endif
 .if INIT_LOCK
msg_busy:          .asciz "skipped: HUD update busy"
 .endif
 .if SELECT_MARKER
name_marker_pane:  .asciz "P_AmiiboIcon_00"
name_marker_tex:   .asciz "Mod_ArmorySelect"
msg_marker_shown:  .asciz "quick-select marker bound and shown"
msg_marker_skipped:.asciz "quick-select marker skipped"
 .endif
 .if PICTURE_GLYPH
name_glyph_pane:   .asciz "P_MiniGameSubIcon_00"
name_glyph_sword:  .asciz "Mod_ArmorySword"
name_glyph_shield: .asciz "Mod_ArmoryShield"
msg_glyph_shown:   .asciz "prompt picture bound and shown"
msg_glyph_failed:  .asciz "prompt texture failed; prompt hidden"
msg_glyph_skipped: .asciz "prompt picture skipped"
 .endif
 .if SEED_GLYPHS
    .balign 4
glyph_seed_words: .word 0x008381ee, 0x008681ee
msg_seed_missing: .asciz "glyph seed missing"
msg_seed_unbound: .asciz "glyph seeded; font or draw binding missing"
msg_seed_ready:   .asciz "glyph seeded; font and draw bindings present"
 .elseif GLYPH_FIX >= 3
msg_label_set:     .asciz "glyph verified in TextBox"
msg_label_missing: .asciz "label TextBox unavailable"
msg_label_key:     .asciz "label guide key unavailable"
msg_label_encoding:.asciz "label guide key has unexpected UTF-8"
msg_label_write:   .asciz "label TextBox readback mismatch"
 .elseif GLYPH_FIX == 2
msg_label_set:     .asciz "label assigned to TextBox"
msg_label_missing: .asciz "label TextBox unavailable"
msg_label_key:     .asciz "label guide key unavailable"
 .elseif GLYPH_FIX
msg_label_set:     .asciz "label set"
msg_label_missing: .asciz "label pane not found"
 .endif
sword_actors:
    SWORD_NAMES
    .byte 0
shield_actors:
    SHIELD_NAMES
    .byte 0
