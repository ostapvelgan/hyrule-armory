// Equipped Sword / Shield HUD (visual), one source for both modules.
// build.py replaces KIND (SWORD / SHIELD) and kind (sword / shield) and supplies
// every constant; native addresses come from registry "equipment_visual_evidence".
//
// What it does, all on the UI thread inside the registered UI-update hook, after
// the original call has run:
//   1. find the live PlayerStatus_00 screen (class 0x4BEB710) and its root layout;
//   2. inside the PlayerStatus screen init (heap hook), build ONE PaEquipmentBtn_00 layout through the
//      screen's own layout loader (vtable+0x2C8) with a fresh build context,
//      flagged as a runtime clone for teardown, then attach it to N_ScaleR_00;
//   3. give it the native icon component (as button init 0x43E9D0 does), the
//      native GuideKey glyph (Y / ZL through the active font) and, when the
//      equipped item changes, the menu's ItemPattern frame and icon textures.
// The screen's own destructor finalises the layout (clone flag) and unlinks the
// icon component; this module never frees anything. It detects that the game
// has finalised its layout (object+0x80 becomes 0) or that the parent changed
// and then forgets every pointer of the old generation without touching it.
//
// Module data page (DATA_PAGE): see the ST_* offsets below.

.equ ST_LAST,    0x108   // last status string logged (pointer into this module)
.equ ST_SCREEN,  0x110   // generation key: PlayerStatus screen ...
.equ ST_RPS,     0x118   // ... and its root runtime layout
.equ FRAME_HEAP_VT, 0x4BF7400   // sead FrameHeap (the PlayerStatus heap, in game)
.equ EXP_HEAP_VT,   0x4BF72C8   // sead ExpHeap
.equ MIN_HEAP_ROOM, 0x100000    // 1 MiB; the PlayerStatus init had 14.1 MiB free
.equ ST_HEAP,    0x120   // heap recorded by the heap hook ...
.equ ST_HEAPSCR, 0x128   // ... and the screen it belongs to
.equ ST_FLAGS,   0x130   // bit0 built, bit1 failed, bit2 icon ready, bit3 class logged
.equ ST_SHOWN,   0x134   // ItemPattern frame shown (-1 none)
.equ ST_ANIM,    0x138   // ItemPattern animation handle
.equ ST_CHILD,   0x140   // our child runtime layout
.equ ST_TGUIDE,  0x148   // T_Guide_00 pane (label next to the glyph, kept hidden)
.equ ST_SLOT,    0x150   // index of the object slot in use
.equ ST_OBJ,     0x158   // that slot's layout object
// Object slots, process lifetime, never freed: +0 the 0x98-byte layout object,
// +OBJ_ICON the 0x40-byte icon component. A slot is reused only when it was
// never built or the game's own teardown has finalised it (object+0x80 == 0);
// otherwise the next slot is taken, so nothing the game may still link to is
// ever re-initialised.
.equ OBJ_BASE,   0x200
.equ OBJ_ICON,   0xA0
.equ SLOTS,      4
.equ NAME_HOLD,  0x600   // char* handed to the icon setter
.equ FILE_HOLD,  0x608   // char* handed to the layout loader
.equ TEXT_DESC,  0x620   // 0x18-byte native text descriptor for the glyph

// Child pane indices in PaEquipmentBtn_00 (23 panes, checked after the build).
.equ P_ATTENTION, 9      // N_Attention_00: cursor, glow and selection effects
.equ P_ICONNODE, 17      // N_ReplaceIcon_00: icon group, hidden in the file
.equ P_GUIDE,    20      // N_Guide_00: holds the PaGuideKey_00 glyph part
.equ P_PAGUIDE,  22      // Pa_Guide_00
// PlayerStatus_00 pane indices (the blank-slot prototype's verified indices).
.equ PS_SCALER,  11
.equ PS_SHORTCUT, 12
.equ PS_ITEM,    18

.macro ncall address
    movz w16, #(\address & 0xffff)
    movk w16, #(\address >> 16), lsl #16
    add x16, x19, x16
    blr x16
.endm

// x\reg = main + address (x19 = main base)
.macro maddr reg, address
    movz w\reg, #(\address & 0xffff)
    movk w\reg, #(\address >> 16), lsl #16
    add x\reg, x19, x\reg
.endm

.macro fconst sreg, wtmp, bits
    movz \wtmp, #(\bits & 0xffff)
    movk \wtmp, #(\bits >> 16), lsl #16
    fmov \sreg, \wtmp
.endm

module_init:
    need_word HOOK_KIND_UI_UPDATE_LO, HOOK_KIND_UI_UPDATE_HI, SIG_KIND_UI_UPDATE_LO, SIG_KIND_UI_UPDATE_HI
    need_word HOOK_KIND_HEAP_LO, HOOK_KIND_HEAP_HI, SIG_KIND_HEAP_LO, SIG_KIND_HEAP_HI
    slot_addr SLOT_KIND_PROBE_LO, SLOT_KIND_PROBE_HI
    mov x12, x10
    slot_addr SLOT_KIND_HEAP_LO, SLOT_KIND_HEAP_HI
    adr x11, heap_capture
    stlr x11, [x10]
    adr x11, visual_update
    stlr x11, [x12]
    adr x0, init_ready_text
    adr x1, init_ready_end
    b init_log

// Hooked BL inside the PlayerStatus screen init (0x33F5D20): x19 = screen,
// x20 = the screen's FrameHeap. In game (2026-11-14) that heap had 14.1 MB free
// here and was trimmed to exactly its used size before the first HUD frame, so
// this is the only point where the frame can be built. The game's own call runs
// first with its original arguments; its result is returned unchanged.
heap_capture:
    stp x29, x30, [sp, #-0xa0]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    stp x23, x24, [sp, #0x30]
    stp x25, x26, [sp, #0x40]
    stp x27, x28, [sp, #0x50]
    stp x0, x1, [sp, #0x60]
    str x2, [sp, #0x70]
    adrp x28, DATA_PAGE
    stp x20, x19, [x28, #ST_HEAP]     // heap, screen
    mov x20, x19                      // screen (x19 becomes the main base below)
    mcall NATIVE_HEAP                 // x0-x2 still hold the game's arguments
    str x0, [sp, #0x78]
    ldr x19, [x28, #0x100]
    ldr x8, [x20]
    sub x8, x8, x19
    movz w9, #(PS_VTABLE & 0xffff)
    movk w9, #(PS_VTABLE >> 16), lsl #16
    cmp x8, x9
    b.ne hc_done
    ldr x22, [x20, #0x28]
    cbz x22, hc_done
    ldr x23, [x22, #0x80]
    cbz x23, hc_done
    ldrh w8, [x23, #0x13c]
    cmp w8, #33
    b.lo hc_done
    cmp w8, #0x80
    b.hi hc_done
    ldr x24, [x23, #0x100]
    cbz x24, hc_done
    stp x20, x23, [x28, #ST_SCREEN]   // this HUD generation; the old one is never touched
    str wzr, [x28, #ST_FLAGS]
    mov w8, #-1
    str w8, [x28, #ST_SHOWN]
    stp xzr, xzr, [x28, #ST_ANIM]
    str xzr, [x28, #ST_TGUIDE]
    adr x0, msg_generation
    bl log_line
    bl build_child
hc_done:
    ldr x0, [sp, #0x78]
    ldp x27, x28, [sp, #0x50]
    ldp x25, x26, [sp, #0x40]
    ldp x23, x24, [sp, #0x30]
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0xa0
    ret

visual_update:
    stp x29, x30, [sp, #-0xa0]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    stp x23, x24, [sp, #0x30]
    stp x25, x26, [sp, #0x40]
    stp x27, x28, [sp, #0x50]
    mcall NATIVE_UPDATE
    mov x21, x0
    adrp x28, DATA_PAGE
    ldr x19, [x28, #0x100]

    movz w8, #0xe098
    movk w8, #0x4c7, lsl #16          // UI screen manager cell
    ldr x8, [x19, x8]
    cbz x8, vu_done
    ldr x0, [x8]
    cbz x0, vu_done
    movz w1, #0x1c3c
    movk w1, #0x5c7f, lsl #16         // PlayerStatus_00
    ncall 0x837240
    cbz x0, vu_done
    mov x20, x0
    ldr x8, [x20]
    sub x8, x8, x19
    movz w9, #(PS_VTABLE & 0xffff)
    movk w9, #(PS_VTABLE >> 16), lsl #16
    cmp x8, x9
    b.ne vu_badclass
    ldr x22, [x20, #0x28]             // root layout object
    cbz x22, vu_done
    ldr x23, [x22, #0x80]             // root runtime layout
    cbz x23, vu_done

    ldp x8, x9, [x28, #ST_SCREEN]
    cmp x8, x20
    ccmp x9, x23, #0, eq
    b.eq vu_same_generation
    stp x20, x23, [x28, #ST_SCREEN]   // a HUD the init hook did not see: never build
    mov w8, #2                        // here (its heap is already trimmed); forget,
    str w8, [x28, #ST_FLAGS]          // never touch, the old generation
    mov w8, #-1
    str w8, [x28, #ST_SHOWN]
    stp xzr, xzr, [x28, #ST_ANIM]
    str xzr, [x28, #ST_TGUIDE]
    adr x0, msg_no_init
    bl log_line
vu_same_generation:
    ldrh w8, [x23, #0x13c]
    cmp w8, #33
    b.lo vu_done
    cmp w8, #0x80
    b.hi vu_done
    ldr x24, [x23, #0x100]            // PlayerStatus pane array
    cbz x24, vu_done

    ldr w8, [x28, #ST_FLAGS]
    tbz w8, #0, vu_gate
    ldr x9, [x28, #ST_OBJ]
    ldr x25, [x9, #0x80]              // zeroed by the game's teardown
    ldr x10, [x28, #ST_CHILD]
    cbz x25, vu_lost
    cmp x25, x10
    b.ne vu_lost
    add x11, x23, #0x128              // still in the live parent's child list?
    ldr x12, [x23, #0x130]
    mov w13, #64
vu_walk:
    cmp x12, x11
    b.eq vu_lost
    cmp x12, x25
    b.eq vu_gate
    ldr x12, [x12, #8]
    subs w13, w13, #1
    b.ne vu_walk
vu_lost:
    mov w8, #2                        // rebuilt only at the next HUD creation
    str w8, [x28, #ST_FLAGS]
    mov w8, #-1
    str w8, [x28, #ST_SHOWN]
    stp xzr, xzr, [x28, #ST_ANIM]
    str xzr, [x28, #ST_TGUIDE]
    adr x0, msg_lost
    bl log_line

vu_gate:
    mov x0, x20
    ncall 0xa687f0                    // native screen-open gate
    tbz w0, #0, vu_closed
    ldr w8, [x28, #ST_FLAGS]          // never allocates here: built at init only
    tbz w8, #0, vu_closed
    ldr x25, [x28, #ST_CHILD]
    bl sample_equipment               // w26 = ItemPattern frame or -1
    bl apply_frame
    b vu_done

vu_closed:
 .if IS_SWORD
    mov w26, #-1
    bl place_item                     // stock Item position while not shown
 .endif
    b vu_done

vu_badclass:
    ldr w8, [x28, #ST_FLAGS]
    tbnz w8, #3, vu_done
    orr w8, w8, #8
    str w8, [x28, #ST_FLAGS]
    adr x0, msg_badclass
    bl log_line

vu_done:
    mov x0, x21
    ldp x27, x28, [sp, #0x50]
    ldp x25, x26, [sp, #0x40]
    ldp x23, x24, [sp, #0x30]
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0xa0
    ret

// ---- build (x19 main, x20 screen, x22 root object, x23 root layout, x24 panes)
build_child:
    stp x29, x30, [sp, #-0x20]!
    mov x29, sp
    str x27, [sp, #0x10]
    ldr w8, [x28, #ST_FLAGS]
    orr w8, w8, #2                    // one attempt per generation
    str w8, [x28, #ST_FLAGS]
    ldr x8, [x20]
    ldr x8, [x8, #0x2c8]
    sub x8, x8, x19
    movz w9, #(LOAD_LAYOUT & 0xffff)
    movk w9, #(LOAD_LAYOUT >> 16), lsl #16
    adr x0, msg_fail_loader
    cmp x8, x9
    b.ne bc_fail
    mov x0, x22
    adr x1, name_scaler
    ncall 0x43e1e0
    mov w9, #0xb0
    mov w10, #PS_SCALER
    madd x10, x9, x10, x24
    cmp x0, x10
    adr x0, msg_fail_anchor
    b.ne bc_fail
    ldr x8, [x10, #0x18]
    cmp x8, x23
    b.ne bc_fail
    mov x27, x10                      // N_ScaleR_00

    // Never call the loader unless its heap can hold the layout: the game's
    // builder does not check its allocations (v0.1 froze the game that way).
    ldr x0, [x20, #0x168]
    adr x8, msg_fail_heap
    cbz x0, bc_fail_x8
    ldr x9, [x0]
    sub x9, x9, x19
    movz w10, #(FRAME_HEAP_VT & 0xffff)
    movk w10, #(FRAME_HEAP_VT >> 16), lsl #16
    cmp x9, x10
    movz w10, #(EXP_HEAP_VT & 0xffff)
    movk w10, #(EXP_HEAP_VT >> 16), lsl #16
    ccmp x9, x10, #4, ne
    b.ne bc_fail_x8
    mov w1, #8
    ldr x8, [x0]
    ldr x8, [x8, #0x90]               // sead::Heap::getMaxAllocatableSize(8)
    blr x8
    movz w9, #(MIN_HEAP_ROOM & 0xffff)
    movk w9, #(MIN_HEAP_ROOM >> 16), lsl #16
    cmp x0, x9
    adr x8, msg_fail_room
    b.lo bc_fail_x8

    bl check_layout_files
    cbnz x0, bc_fail

    ldr w9, [x28, #ST_SLOT]
bc_slot:
    cmp w9, #SLOTS
    adr x0, msg_fail_slots
    b.hs bc_fail
    add x26, x28, #OBJ_BASE
    add x26, x26, x9, lsl #8          // slot * 0x100
    ldr x8, [x26]
    cbz x8, bc_slot_ok                // never used
    ldr x8, [x26, #0x80]
    cbz x8, bc_slot_ok                // finalised by the game
    add w9, w9, #1                    // may still be linked: leave it alone
    str w9, [x28, #ST_SLOT]
    b bc_slot
bc_slot_ok:
    str x26, [x28, #ST_OBJ]
    mov x8, x26                       // layout object as 0x771F70 prepares it
    mov w9, #0x98 / 8
bc_clear:
    str xzr, [x8], #8
    subs w9, w9, #1
    b.ne bc_clear
    maddr 8, LAYOUT_VTABLE
    str x8, [x26]
    ldr x8, [x22, #0x28]
    str x8, [x26, #0x28]              // owning screen
    ldr x8, [x22, #0x30]
    str x8, [x26, #0x30]
    ldrh w8, [x22, #0x38]
    strh w8, [x26, #0x38]
    mov w8, #2
    strb w8, [x26, #0x3a]
    add x8, x26, #0x40
    stp x8, x8, [x26, #0x40]
    add x8, x26, #0x50
    stp x8, x8, [x26, #0x50]
    adr x8, file_name
    str x8, [x28, #FILE_HOLD]
    adr x0, msg_loading
    bl log_line
    mov x0, x20
    mov x1, x26
    add x2, x28, #FILE_HOLD
    ldr x3, [x20, #0x168]             // screen heap
    mov x4, x22                      // retain the owning layout and its group
    adr x5, instance_name
    mov x6, xzr                      // no template; 0x439830 puts x6 in builder+0xA0
    ldr x8, [x20]
    ldr x8, [x8, #0x2c8]              // Screen layout loader (0x439830, checked above)
    blr x8
    add x0, x26, #0x40
    ncall 0x43a540                    // built?
    adr x8, msg_fail_load
    tbz w0, #0, bc_fail_x8
    ldr x25, [x26, #0x80]
    cbz x25, bc_fail_x8
    ldrh w8, [x25, #0x13c]
    cmp w8, #23
    adr x8, msg_fail_layout
    b.ne bc_fail_x8

    ldr x9, [x25, #0x100]             // root pane: same host link 0x771F70 copies
    ldr x8, [x24, #0x10]
    str x8, [x9, #0x10]
    add x0, x26, #0x40
    mov w1, #1
    ncall 0x154a820                   // runtime clone: the screen finalises it
    ldr x10, [x26, #0x68]             // layout group the loader linked to
    cbz x10, bc_attach
    add x10, x10, #8                  // insert as 0x772100 does
    add x9, x26, #0x40
    ldr x8, [x9]
    ldr x11, [x10]
    str x11, [x9]
    str x10, [x8, #8]
    ldr x11, [x10]
    str x9, [x11, #8]
    str x8, [x10]
bc_attach:
    mov x0, x23
    mov x1, x25
    mov x2, x27
    ncall 0x215dc0                    // child of N_ScaleR_00
    str x25, [x28, #ST_CHILD]

    ldr x9, [x25, #0x100]
    movz w8, #(F_ROOT_SCALE & 0xffff)
    movk w8, #(F_ROOT_SCALE >> 16), lsl #16
    stp w8, w8, [x9, #0x60]
    add x0, x9, #P_GUIDE * 0xb0
    movz w8, #(F_GUIDE_SCALE & 0xffff)
    movk w8, #(F_GUIDE_SCALE >> 16), lsl #16
    stp w8, w8, [x0, #0x60]

    mov x0, x26                       // icon component (button init 0x43EA98)
    adr x1, name_icon_part
    ncall 0x43c3e0
    cbz x0, bc_glyph
    mov x9, x0
    add x0, x26, #OBJ_ICON
    stp xzr, xzr, [x0]
    stp xzr, xzr, [x0, #0x10]
    stp xzr, xzr, [x0, #0x20]
    stp xzr, xzr, [x0, #0x30]
    movz w8, #(CONTROLLER_GOT & 0xffff)
    movk w8, #(CONTROLLER_GOT >> 16), lsl #16
    ldr x8, [x19, x8]
    add x8, x8, #0x10
    stp x8, xzr, [x0]
    ldr x8, [x9, #0x28]               // screen
    mov w10, #0x100
    strh w10, [x0, #0x28]
    stp x8, x9, [x0, #0x18]
    ldrb w9, [x9, #0x3a]
    cmp w9, #0
    cset w10, ne
    strb w10, [x0, #0x2a]
    mov w10, #0x150
    mov w11, #0x138
    csel x10, x11, x10, ne
    mov w11, #0x164
    mov w12, #0x14c
    csel x11, x12, x11, ne
    add x12, x8, x10                  // screen controller list
    ldrsw x10, [x8, x11]
    ldr x11, [x12]
    add x10, x10, x0
    str x10, [x12]
    stp x11, x12, [x10]
    cbz x11, bc_linked
    str x10, [x11, #8]
bc_linked:
    cmp w9, #0
    mov w9, #0x160
    mov w10, #0x148
    csel x9, x10, x9, ne
    ldr w10, [x8, x9]
    add w10, w10, #1
    str w10, [x8, x9]
    maddr 8, ICON_VTABLE
    str x8, [x0]
    ldp x8, x9, [x28, #ST_HEAP]       // the PlayerStatus init's own icon heap
    cmp x9, x20
    csel x1, x8, xzr, eq
    ncall 0xa37320
    add x9, x26, #OBJ_ICON
    ldp x8, x9, [x9, #0x30]
    cbz x8, bc_glyph
    cbz x9, bc_glyph
    ldr w8, [x28, #ST_FLAGS]
    orr w8, w8, #4
    str w8, [x28, #ST_FLAGS]

bc_glyph:
    mov x0, x26                       // the PaGuideKey_00 part, as 0xA67CA0 uses it
    adr x1, name_guide_part
    ncall 0x43c3e0
    mov x27, x0
    cbz x27, bc_pattern
    add x0, x28, #TEXT_DESC
    ncall 0xa66f70
    add x0, x28, #TEXT_DESC
    mov w1, #GUIDE_KEY
    ncall 0xa6ae50
    mov x0, x27
    adr x1, name_icon_text
    add x2, x28, #TEXT_DESC
    mov w3, #1
    mov x4, xzr
    ncall 0xa67d30                    // T_Icon_00 <- GuideKeyIcon (active font)
    mov x0, x27
    adr x1, name_guide_text
    ncall 0x43e1e0
    str x0, [x28, #ST_TGUIDE]
bc_pattern:
    mov x0, x26
    adr x1, name_item_pattern
    ncall 0x43c7a0
    str x0, [x28, #ST_ANIM]
    ldr w8, [x28, #ST_FLAGS]
    orr w8, w8, #1
    str w8, [x28, #ST_FLAGS]
    adr x0, msg_built
    ldr w8, [x28, #ST_FLAGS]
    tbnz w8, #2, bc_log
    adr x0, msg_built_noicon
bc_log:
    bl log_line
    ldr x27, [sp, #0x10]
    ldp x29, x30, [sp], #0x20
    ret
bc_fail_x8:
    mov x0, x8
bc_fail:
    bl log_line
    ldr x27, [sp, #0x10]
    ldp x29, x30, [sp], #0x20
    ret

// Mirror 0x43A13C–0x43A294 using the game's archive selector, SARC initializer
// and file lookup. Require the verified UIL part list and both leaf descriptors
// before a fresh build can recurse into them. Returns a failure message or zero.
check_layout_files:
    sub sp, sp, #0xa0
    stp x29, x30, [sp, #0x90]
    stp x25, x26, [sp, #0x80]
    ldr x8, [x20, #SCREEN_RESOURCE]
    cbz x8, clf_archive_missing
    ldr x26, [x8, #ARCHIVE_SELECTOR]
    cbz x26, clf_archive_missing
    ldrb w8, [x26, #SELECTOR_MODE]
    cmp w8, #1
    b.ne clf_select_file

    // 0x377BA60 has the same mode-1 scan as the loader, bounded by its count.
    mov x0, x20
    ncall SELECT_SCREEN_ARCHIVE
    cbz x0, clf_archive_missing
    b clf_select
clf_select_file:
    adr x0, file_name
clf_select:
    bl select_layout_archive
    cbz x0, clf_archive_missing
    mov x25, x0
    ldrb w8, [x26, #SELECTOR_MODE]
    cmp w8, #1
    b.eq clf_open
    // In name-based mode parts repeat the selector call with their own name.
    adr x0, replace_icon_layout
    bl select_layout_archive
    cmp x0, x25
    b.ne clf_icon_missing
    adr x0, guide_key_layout
    bl select_layout_archive
    cmp x0, x25
    b.ne clf_guide_missing
clf_open:
    mov x0, x25
    ldr x1, [x0, #ARCHIVE_DATA]
    cbz x1, clf_archive_missing
    maddr 8, SARC_VTABLE_GOT
    ldr x8, [x8]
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
    ncall SARC_INIT
    tbz w0, #0, clf_archive_missing
    strb w0, [sp, #0x1c]             // native SARC accessor's ready flag

    adr x1, equipment_buil
    mov w2, #23
    mov w3, #2
    bl lookup_layout_file
    cbz x0, clf_equipment_missing
    // The constructor reads the part-resource name at [UIL+0xC8][index][0].
    // Require relocated pointers within the file returned by the archive.
    ldr x10, [x0, #0xc8]
    subs x11, x10, x1
    sub x12, x2, #0x10
    ccmp x11, x12, #2, hs
    b.hi clf_equipment_missing
    ldp x8, x9, [x10]
    sub x12, x2, #8
    sub x10, x8, x1
    sub x11, x9, x1
    cmp x10, x12
    ccmp x11, x12, #2, ls
    b.hi clf_equipment_missing
    ldr x0, [x8]
    ldr x26, [x9]
    sub x8, x0, x1
    sub x9, x26, x1
    sub x10, x2, #17
    sub x11, x2, #14
    cmp x8, x10
    ccmp x9, x11, #2, ls
    b.hi clf_equipment_missing
    adr x1, replace_icon_layout
    mov w2, #17                     // compare part name through its terminator
    ncall 0x3c41f00
    cbnz w0, clf_equipment_missing
    mov x0, x26
    adr x1, guide_key_layout
    mov w2, #14
    ncall 0x3c41f00
    cbnz w0, clf_equipment_missing

    adr x1, replace_icon_buil
    mov w2, #7
    mov w3, wzr
    bl lookup_layout_file
    cbz x0, clf_icon_missing
    adr x1, guide_key_buil
    mov w2, #4
    mov w3, wzr
    bl lookup_layout_file
    cbz x0, clf_guide_missing
    mov x0, xzr
    b clf_done
clf_archive_missing:
    adr x0, msg_fail_archive
    b clf_done
clf_equipment_missing:
    adr x0, msg_fail_equipment
    b clf_done
clf_icon_missing:
    adr x0, msg_fail_icon
    b clf_done
clf_guide_missing:
    adr x0, msg_fail_guide
clf_done:
    ldp x25, x26, [sp, #0x80]
    ldp x29, x30, [sp, #0x90]
    add sp, sp, #0xa0
    ret

select_layout_archive:
    str x0, [sp, #0x58]
    mov x0, x26
    add x1, sp, #0x58
    ldr x8, [x26]
    ldr x8, [x8, #SELECT_ARCHIVE_VSLOT]
    br x8

// x1 = name.buil, w2/w3 = expected pane and part counts. The caller owns
// the SARC object at SP. Return descriptor, file base and size in x0-x2.
lookup_layout_file:
    mov x0, sp
    stp w2, w3, [sp, #0x68]
    str x30, [sp, #0x60]
    str x1, [sp, #0x58]
    str xzr, [sp, #0x70]
    add x1, sp, #0x58
    add x2, sp, #0x70
    ldr x8, [sp]
    ldr x8, [x8, #SARC_LOOKUP_VSLOT]
    blr x8
    ldr x30, [sp, #0x60]
    cbz x0, llf_missing
    ldr w8, [sp, #0x74]              // size written by 0x32ACC0
    subs x8, x8, #0x218             // enough to read the loader's UIL header
    b.lo llf_missing
    ldr w9, [x0]
    movz w10, #0x4642
    movk w10, #0x4846, lsl #16       // BFFH
    cmp w9, w10
    b.ne llf_missing
    ldr x9, [x0, #0x20]
    cmp x9, #0x28
    b.lo llf_missing
    cmp x9, x8
    b.hi llf_missing
    mov x1, x0
    add x0, x0, x9
    ldr w8, [x0]
    mov w9, #0x4955
    movk w9, #0x4c, lsl #16          // UIL\0
    cmp w8, w9
    b.ne llf_missing
    ldp w2, w3, [sp, #0x68]
    ldr w8, [x0, #0x38]
    cmp w8, w2
    ldr w8, [x0, #0xd8]
    ccmp w8, w3, #0, eq
    b.ne llf_missing
    ldr w2, [sp, #0x74]
    // Native archive initialization relocates the pane table before use.
    ldr x8, [x0, #0x28]
    ldr w9, [x0, #0x38]
    sub x8, x8, x1
    subs x10, x2, x9, lsl #3
    b.lo llf_missing
    cmp x8, x10
    b.hi llf_missing
    ret
llf_missing:
    mov x0, xzr
    ret

// ---- equipped item -> w26 = ItemPattern frame, or -1 (none / unknown / no data)
// Same GameData path as the in-game-verified probe. The borrowed String64 is
// compared during this call only.
sample_equipment:
    stp x29, x30, [sp, #-0x40]!
    mov x29, sp
    str x27, [sp, #0x10]
    mov w26, #-1
    mload x8, GAME_DATA
    cbz x8, se_done
    ldr x27, [x8]
    cbz x27, se_done
    stp xzr, xzr, [sp, #0x20]
    mov x0, x27
    add x1, sp, #0x20
    movz w2, #(PARENT_HASH & 0xffff)
    movk w2, #(PARENT_HASH >> 16), lsl #16
    mcall FIND_STRUCT
    tbz w0, #0, se_done
    str xzr, [sp, #0x30]
    mov x0, x27
    add x1, sp, #0x30
    add x2, sp, #0x20
    movz w3, #(MEMBER_HASH & 0xffff)
    movk w3, #(MEMBER_HASH >> 16), lsl #16
    mcall READ_MEMBER
    tbz w0, #0, se_done
    ldr x0, [sp, #0x30]
    cbz x0, se_done
    adr x10, item_names
    mov w11, #FRAME_BASE
se_item:
    ldrb w8, [x10]
    cbz w8, se_done
    mov x9, x0
    mov x12, x10
se_cmp:
    ldrb w8, [x12], #1
    ldrb w13, [x9], #1
    cmp w8, w13
    b.ne se_next
    cbnz w8, se_cmp
    mov w26, w11
    b se_done
se_next:
    add x10, x10, #32
    add w11, w11, #1
    b se_item
se_done:
    ldr x27, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

// ---- per frame (x25 child layout, w26 frame or -1, x24 PlayerStatus panes)
apply_frame:
    stp x29, x30, [sp, #-0x30]!
    mov x29, sp
    stp x22, x27, [sp, #0x10]
    ldr x22, [x25, #0x100]            // child panes; [0] is the root
    tbz w26, #31, af_show
    mov x0, x22
    mov w1, wzr
    ncall 0x20aea0
    mov w8, #-1
    str w8, [x28, #ST_SHOWN]          // re-apply and log when something is equipped again
    adr x0, msg_none
    bl log_status
 .if IS_SWORD
    bl place_item
 .endif
    b af_done
af_show:
 .if IS_SWORD
    bl place_item
    fconst s0, w8, F_SWORD_X
 .else
    add x8, x24, #PS_ITEM * 0xb0
    ldr s0, [x8, #0x6c]               // follow the live Item slot
    fconst s1, w8, F_PITCH
    fsub s0, s0, s1
 .endif
    fconst s1, w8, F_SLOT_Y
    mov x0, x22
    ncall 0x20a3e0
    mov x0, x22
    mov w1, #1
    ncall 0x20aea0
    add x0, x22, #P_ATTENTION * 0xb0
    mov w1, wzr
    ncall 0x20aea0
    add x0, x22, #P_ICONNODE * 0xb0
    mov w1, #1
    ncall 0x20aea0
    add x0, x22, #P_GUIDE * 0xb0
    mov w1, #1
    ncall 0x20aea0
    add x0, x22, #P_GUIDE * 0xb0
    movi d0, #0
    fconst s1, w8, F_GUIDE_Y
    ncall 0x20a3e0
    add x0, x22, #P_PAGUIDE * 0xb0
    movi d0, #0
    fconst s1, w8, F_PAGUIDE_Y
    ncall 0x20a3e0
    ldr x0, [x28, #ST_TGUIDE]
    cbz x0, af_pattern
    mov w1, wzr
    ncall 0x20aea0
af_pattern:
    ldr w8, [x28, #ST_SHOWN]
    cmp w8, w26
    b.eq af_done
    str w26, [x28, #ST_SHOWN]
    ldr x0, [x28, #ST_ANIM]
    cbz x0, af_icon
    scvtf s0, w26
    ncall 0x2d2d90                    // menu ItemPattern frame (0xA70E80)
af_icon:
    adr x8, item_names
    sub w9, w26, #FRAME_BASE
    add x8, x8, x9, lsl #5
    mov x27, x8
    ldr w9, [x28, #ST_FLAGS]
    tbz w9, #2, af_log
    str x8, [x28, #NAME_HOLD]
    ldr x0, [x28, #ST_OBJ]
    add x0, x0, #OBJ_ICON
    add x1, x28, #NAME_HOLD
    mov w2, wzr
    mov w3, wzr
    ncall 0xa737e0                    // icon + "%s_Sh" shadow, native async load
af_log:
    mov x0, x27
    bl log_status
af_done:
    ldp x22, x27, [sp, #0x10]
    ldp x29, x30, [sp], #0x30
    ret

 .if IS_SWORD
// Item and its shortcut label: one pitch inward while the Sword is shown, stock
// otherwise. Only panes at one of the two known positions are moved, so an
// animation or another mod that owns them is left alone. w26 < 0 = stock.
place_item:
    stp x29, x30, [sp, #-0x40]!
    mov x29, sp
    stp x22, x23, [sp, #0x10]
    stp d8, d9, [sp, #0x20]           // callee-saved: the game's caller relies on them
    str d10, [sp, #0x30]
    fconst s8, w8, F_ITEM_HOME
    fconst s9, w8, F_ITEM_MOVED
    fmov s10, s8
    tbnz w26, #31, pi_target
    fmov s10, s9
pi_target:
    mov w23, #PS_ITEM
pi_pane:
    mov w8, #0xb0
    umaddl x22, w23, w8, x24
    ldp s0, s1, [x22, #0x6c]
    fcmp s0, s10
    b.eq pi_next
    fcmp s0, s8
    b.eq pi_move
    fcmp s0, s9
    b.ne pi_next
pi_move:
    fmov s0, s10
    mov x0, x22
    ncall 0x20a3e0
pi_next:
    cmp w23, #PS_SHORTCUT
    mov w23, #PS_SHORTCUT
    b.ne pi_pane
    ldr d10, [sp, #0x30]
    ldp d8, d9, [sp, #0x20]
    ldp x22, x23, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret
 .endif

// ---- logging: "[kind-hud] <text>\n". log_status prints only on change.
log_status:
    ldr x8, [x28, #ST_LAST]
    cmp x8, x0
    b.eq ls_same
    str x0, [x28, #ST_LAST]
    b log_line
ls_same:
    ret

log_line:
    sub sp, sp, #0x60
    mov x9, sp
    adr x10, log_prefix
lp_prefix:
    ldrb w11, [x10], #1
    cbz w11, lp_text
    strb w11, [x9], #1
    b lp_prefix
lp_text:
    mov w12, #64
lp_copy:
    ldrb w11, [x0], #1
    cbz w11, lp_end
    strb w11, [x9], #1
    subs w12, w12, #1
    b.ne lp_copy
lp_end:
    mov w11, #10
    strb w11, [x9], #1
    mov x0, sp
    sub x1, x9, x0
    svc #0x27
    add sp, sp, #0x60
    ret

visual_text_end:
    .org VISUAL_RODATA
    .word visual_text_end - 0
init_ready_text: .ascii "[kind-hud] visual add-on ready\n"
init_ready_end:
init_failed_text: .ascii "[kind-hud] bridge unavailable\n"
init_failed_end:
log_prefix: .asciz "[kind-hud] "
msg_generation: .asciz "PlayerStatus HUD created"
msg_lost: .asciz "frame released by the game; rebuilt at next HUD creation"
msg_no_init: .asciz "HUD created without the init hook; no frame for this HUD"
msg_fail_heap: .asciz "build skipped: unknown HUD heap"
msg_fail_room: .asciz "build skipped: not enough room in the HUD heap"
msg_badclass: .asciz "unexpected PlayerStatus screen class; inactive"
msg_fail_loader: .asciz "build skipped: unexpected layout loader"
msg_fail_anchor: .asciz "build skipped: N_ScaleR_00 not found"
msg_fail_archive: .asciz "build skipped: layout archive unavailable"
msg_fail_equipment: .asciz "build skipped: unresolved or unexpected PaEquipmentBtn_00"
msg_fail_icon: .asciz "build skipped: unresolved or unexpected PaReplaceIcon_00"
msg_fail_guide: .asciz "build skipped: unresolved or unexpected PaGuideKey_00"
msg_fail_slots: .asciz "build skipped: all frame slots still owned by the game"
msg_loading: .asciz "building PaEquipmentBtn_00"
msg_fail_load: .asciz "build failed: PaEquipmentBtn_00 not built"
msg_fail_layout: .asciz "build failed: unexpected PaEquipmentBtn_00"
msg_built: .asciz "frame attached (icon, glyph)"
msg_built_noicon: .asciz "frame attached (glyph; icon component unavailable)"
msg_none: .asciz "none equipped"
file_name: .asciz "PaEquipmentBtn_00"
equipment_buil: .asciz "PaEquipmentBtn_00.buil"
replace_icon_buil: .asciz "PaReplaceIcon_00.buil"
guide_key_buil: .asciz "PaGuideKey_00.buil"
replace_icon_layout: .asciz "PaReplaceIcon_00"
guide_key_layout: .asciz "PaGuideKey_00"
instance_name: .asciz "Pa_HyruleKIND_00"
name_scaler: .asciz "N_ScaleR_00"
name_icon_part: .asciz "Pa_ReplaceIcon_00"
name_guide_part: .asciz "Pa_Guide_00"
name_icon_text: .asciz "T_Icon_00"
name_guide_text: .asciz "T_Guide_00"
name_item_pattern: .asciz "ItemPattern"
    .balign 4
item_names:
    EQUIPMENT_NAMES
    .byte 0
