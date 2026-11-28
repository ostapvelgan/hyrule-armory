// Equipped Sword HUD - Heap Probe (read-only diagnostic, subsdk4).
// Same IPS and slots as the Sword visual add-on. Builds nothing and writes only
// its own module data. It logs the sead heaps the PlayerStatus screen allocates
// from, so the visual add-on can be given a heap with room:
//   [sword-hud] init  <heap line> for x20 (the PlayerStatus init's own heap)
//   [sword-hud] init  <heap line> for screen+0x168 (the layout loader's heap)
//   [sword-hud] hud   <heap line> for screen+0x168, once per HUD generation and
//                     once when the HUD first opens
// <heap line> = "<label> h=<heap> vt=<vtable-main> size=<bytes> free=<bytes>
//                max=<largest block> par=<parent heap>", then the same for the
// parent. ExpHeap (vtable 0x4BF72C8) is asked through its virtuals; FrameHeap
// (0x4BF7400) is read from its fields (free = tail - head, used = head - start).
// Any other heap class is reported by its vtable alone.
//
// Data page: 0x100 main base, 0x108 screen of this generation, 0x110 flags
// (bit0 generation logged, bit1 open logged).

.equ EXP_HEAP_VT, 0x4BF72C8
.equ FRAME_HEAP_VT, 0x4BF7400          // the PlayerStatus screen heap (in-game, 2026-11-14)

module_init:
    need_word HOOK_SWORD_UI_UPDATE_LO, HOOK_SWORD_UI_UPDATE_HI, SIG_SWORD_UI_UPDATE_LO, SIG_SWORD_UI_UPDATE_HI
    need_word HOOK_SWORD_HEAP_LO, HOOK_SWORD_HEAP_HI, SIG_SWORD_HEAP_LO, SIG_SWORD_HEAP_HI
    slot_addr SLOT_SWORD_PROBE_LO, SLOT_SWORD_PROBE_HI
    mov x12, x10
    slot_addr SLOT_SWORD_HEAP_LO, SLOT_SWORD_HEAP_HI
    adr x11, hp_init
    stlr x11, [x10]
    adr x11, hp_update
    stlr x11, [x12]
    adr x0, init_ready_text
    adr x1, init_ready_end
    b init_log

// Hooked BL 0x33F6638 inside the PlayerStatus init: x19 = screen, x20 = heap.
// Arguments of the native call (x0, x1) are preserved; then the native runs.
hp_init:
    stp x29, x30, [sp, #-0x40]!
    mov x29, sp
    stp x0, x1, [sp, #0x10]
    stp x19, x20, [sp, #0x20]
    stp x21, x22, [sp, #0x30]
    adrp x8, DATA_PAGE
    ldr x22, [x8, #0x100]             // main base for heap_line
    mov x0, x20
    adr x1, label_init_heap
    bl heap_line
    ldr x0, [x19, #0x168]
    adr x1, label_init_loader
    bl heap_line
    ldp x0, x1, [sp, #0x10]
    ldp x19, x20, [sp, #0x20]
    ldp x21, x22, [sp, #0x30]
    ldp x29, x30, [sp], #0x40
    mjump NATIVE_HEAP

hp_update:
    stp x29, x30, [sp, #-0x40]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    stp x21, x22, [sp, #0x20]
    mcall NATIVE_UPDATE
    mov x21, x0
    adrp x19, DATA_PAGE
    ldr x22, [x19, #0x100]
    movz w8, #0xe098
    movk w8, #0x4c7, lsl #16
    ldr x8, [x22, x8]
    cbz x8, hu_done
    ldr x0, [x8]
    cbz x0, hu_done
    movz w1, #0x1c3c
    movk w1, #0x5c7f, lsl #16
    mcall 0x837240
    cbz x0, hu_done
    mov x20, x0
    ldr x8, [x20]
    sub x8, x8, x22
    movz w9, #(PS_VTABLE & 0xffff)
    movk w9, #(PS_VTABLE >> 16), lsl #16
    cmp x8, x9
    b.ne hu_done
    ldr x8, [x19, #0x108]
    cmp x8, x20
    b.eq hu_same
    str x20, [x19, #0x108]
    str wzr, [x19, #0x110]
hu_same:
    ldr w8, [x19, #0x110]
    tbnz w8, #0, hu_open
    orr w8, w8, #1
    str w8, [x19, #0x110]
    ldr x0, [x20, #0x168]
    adr x1, label_hud
    bl heap_line
hu_open:
    ldr w8, [x19, #0x110]
    tbnz w8, #1, hu_done
    mov x0, x20
    mcall 0xa687f0
    tbz w0, #0, hu_done
    ldr w8, [x19, #0x110]
    orr w8, w8, #2
    str w8, [x19, #0x110]
    ldr x0, [x20, #0x168]
    adr x1, label_open
    bl heap_line
hu_done:
    mov x0, x21
    ldp x21, x22, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

// heap_line(x0 = heap or 0, x1 = 4-char label), x22 = main base.
// Logs the heap, then its parent once. Uses x19-x21 (saved here).
heap_line:
    stp x29, x30, [sp, #-0x40]!
    mov x29, sp
    stp x19, x20, [sp, #0x10]
    str x21, [sp, #0x20]
    mov x19, x0
    mov x20, x1
    mov w21, #2                       // the heap, then its parent
hl_one:
    sub sp, sp, #0x100
    mov x9, sp
    adr x10, log_prefix
    bl copy_text
    mov x10, x20
    mov w12, #4
hl_label:
    ldrb w11, [x10], #1
    strb w11, [x9], #1
    subs w12, w12, #1
    b.ne hl_label
    cmp w21, #2
    b.eq hl_heap
    adr x10, text_parent
    bl copy_text
hl_heap:
    adr x10, text_h
    bl copy_text
    mov x0, x19
    bl put_hex
    cbz x19, hl_flush
    adr x10, text_vt
    bl copy_text
    ldr x0, [x19]
    sub x0, x0, x22
    bl put_hex
    ldr x8, [x19]
    sub x8, x8, x22
    movz w10, #(FRAME_HEAP_VT & 0xffff)
    movk w10, #(FRAME_HEAP_VT >> 16), lsl #16
    cmp x8, x10
    b.eq hl_frame
    movz w10, #(EXP_HEAP_VT & 0xffff)
    movk w10, #(EXP_HEAP_VT >> 16), lsl #16
    cmp x8, x10
    b.ne hl_flush
    adr x10, text_size
    bl copy_text
    ldr x0, [x19, #0x30]
    bl put_hex
    str x9, [sp, #0xf8]               // callee clobbers x9
    mov x0, x19
    ldr x8, [x19]
    ldr x8, [x8, #0x80]               // getFreeSize
    blr x8
    ldr x9, [sp, #0xf8]
    str x0, [sp, #0xf0]
    adr x10, text_free
    bl copy_text
    ldr x0, [sp, #0xf0]
    bl put_hex
    str x9, [sp, #0xf8]
    mov x0, x19
    mov w1, #8
    ldr x8, [x19]
    ldr x8, [x8, #0x90]               // getMaxAllocatableSize(8)
    blr x8
    ldr x9, [sp, #0xf8]
    str x0, [sp, #0xf0]
    adr x10, text_max
    bl copy_text
    ldr x0, [sp, #0xf0]
    bl put_hex
    b hl_parent
// FrameHeap: plain field reads (its getFreeSize is tail - head, 0x3472400).
hl_frame:
    adr x10, text_size
    bl copy_text
    ldr x0, [x19, #0x30]
    bl put_hex
    adr x10, text_free
    bl copy_text
    ldp x10, x0, [x19, #0xb0]         // head, tail
    sub x0, x0, x10
    bl put_hex
    adr x10, text_head
    bl copy_text
    ldr x0, [x19, #0xb0]
    ldr x8, [x19, #0x28]
    sub x0, x0, x8                    // used from the front
    bl put_hex
hl_parent:
    adr x10, text_par
    bl copy_text
    ldr x0, [x19, #0x38]
    bl put_hex
hl_flush:
    mov w11, #10
    strb w11, [x9], #1
    mov x0, sp
    sub x1, x9, x0
    svc #0x27
    add sp, sp, #0x100
    cbz x19, hl_done
    ldr x8, [x19]
    sub x8, x8, x22
    movz w10, #(FRAME_HEAP_VT & 0xffff)
    movk w10, #(FRAME_HEAP_VT >> 16), lsl #16
    cmp x8, x10
    b.eq hl_next
    movz w10, #(EXP_HEAP_VT & 0xffff)
    movk w10, #(EXP_HEAP_VT >> 16), lsl #16
    cmp x8, x10
    b.ne hl_done
hl_next:
    ldr x19, [x19, #0x38]             // parent heap
    subs w21, w21, #1
    b.eq hl_done
    cbz x19, hl_done
    b hl_one
hl_done:
    ldr x21, [sp, #0x20]
    ldp x19, x20, [sp, #0x10]
    ldp x29, x30, [sp], #0x40
    ret

// copy_text: asciz at x10 -> x9 (advances x9). Clobbers w11.
copy_text:
    ldrb w11, [x10], #1
    cbz w11, ct_done
    strb w11, [x9], #1
    b copy_text
ct_done:
    ret

// put_hex: x0 as 16 hex digits at x9 (advances x9). Clobbers w10-w12.
put_hex:
    mov w12, #60
ph_digit:
    lsr x10, x0, x12
    and w10, w10, #15
    cmp w10, #10
    add w11, w10, #'0'
    add w10, w10, #('a' - 10)
    csel w10, w11, w10, lo
    strb w10, [x9], #1
    subs w12, w12, #4
    b.pl ph_digit
    ret

init_ready_text: .ascii "[sword-hud] heap probe ready (read-only, no HUD changes)\n"
init_ready_end:
init_failed_text: .ascii "[sword-hud] bridge unavailable\n"
init_failed_end:
log_prefix: .asciz "[sword-hud] "
label_init_heap: .ascii "INIT"
label_init_loader: .ascii "LOAD"
label_hud: .ascii "HUD "
label_open: .ascii "OPEN"
text_parent: .asciz " parent"
text_h: .asciz " h="
text_vt: .asciz " vt="
text_size: .asciz " size="
text_free: .asciz " free="
text_max: .asciz " max="
text_par: .asciz " par="
text_head: .asciz " used="
    .balign 4
