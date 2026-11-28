/* (hhs) Hyrule HUD Suite on Longshot: Hyrule Armory Sync v1.1, the L / L1 equipment drawer.

   v1.1: only gear Link owns is listed and equipped. The equipment array the drawer lists holds an entry for every sword
   and shield, obtained or not; the game's own list filter (0x596AF0) keeps an entry only when the pouch's owned count
   (0x5963E0) is 1 or more, and v1.0's replacement filter checked the name and Link's age alone, so a Kokiri Sword or Hylian
   Shield not yet found could be listed and equipped. The filter now asks the same count, and the release asks it again
   before the game's equip-by-name. Unequip (the game's clear 0x33A6A40) only empties the equipped slot.

   A port of the Lichii release's subsdk5 module (Hyrule HUD Suite src/equipment/equip_probe.s + drawer_v07.s +
   drawer_v08.s + drawer_v09.s + drawer_sync.s, build key armory-sync, as released: v1.0 starts a row on its first owned
   item). Same 17 hooks (registry mods.armory-sync), native calls, checks, numbers and log lines. Opening the item quick
   select with L held (R not) switches it to the equipment array: Swords and Shields usable at Link's age, in two rows
   (swords above, shields below) with an "Unequip" blank at the start of each, navigated with either stick; on close the
   aimed item is equipped with the game's own equip-by-name (or the category cleared on a blank), so the HUD, the pause
   menu and Hyrule Armory follow. Opened with R, or without Sync, the quick select is the game's own.

   Hooks (main offsets; "call": the bl at that place calls the host instead; "entry": at the function's start):
     equip         entry 0xA7ACD0     logs each native equip-by-name ([equip-probe] lines), then the routine runs
     container     call  0xA6E150     list build: decides Armory mode (L held, R not) and walks the equipment array
     entry         call  0xA6E1B8     list build entry getter: array 1 in Armory mode
     filter        call  0xA6E1E4     per entry: Armory mode lists the owned Swords / Shields usable at Link's age
     sort_read     call  0xA6E174     Armory mode takes the builder's normal type order
     append_blanks call  0xA6E254     the two Unequip blanks inserted before the builder unlocks
     array1..4     call  0x33C8C90 0x33C8F88 0x33C9EB8 0x33CA16C   the screen's array getter: array 1 in Armory mode
     open_assign   call  0x33C8ED4    the open-time item fallback blocked for the Armory screen
     close_assign  call  0x33C9AB4    on close, the aimed equipment equipped (or its category cleared)
     slot_icon     call  0x33CA28C    the slot's icon pair requested by actor name
     grid_update   entry 0x33C9270    the cursor update: two rows, stick navigation (replaces the stock update then)
     grid_position call  0x1503408    the tile positions of the two rows
     sort_toggle   call  0x32EA770    the sort preference write skipped while L opens the drawer
     sort_panes    call  0x33F9590    the outer ShortCut layout noted (its sort window and button guide hidden)
   HOS_HHS_SYNC=0 turns it off (every hook then makes only the game's own call). */
#include "hhs.h"
#include <stdio.h>
#include <string.h>

/* the lifted natives the call sites call */
void f_80a8f730(Ctx *c);   /* 0xA6F730 the item array (container) */
void f_80a8ef20(Ctx *c);   /* 0xA6EF20 entry getter */
void f_80a8f690(Ctx *c);   /* 0xA6F690 the screen's array getter */
void f_805b6af0(Ctx *c);   /* 0x596AF0 the native list filter */
void f_81231c00(Ctx *c);   /* 0x1211C00 the shortcut assignment */
void f_80a95ef0(Ctx *c);   /* 0xA75EF0 the slot setup */
void f_8022a3e0(Ctx *c);   /* 0x20A3E0 SetTranslate */
void f_833cbf80(Ctx *c);   /* 0x33ABF80 the sort preference toggle */
void f_8022fd90(Ctx *c);   /* 0x20FD90 the sort preference read */
void f_851048a0(Ctx *c);   /* the list builder's unlock: the bl at 0xA6E254 goes through the import stub 0x3C42470 to the SDK's
                              nn::os::UnlockMutex, which the lift calls directly */
void f_80228350(Ctx *c);   /* 0x208350 the sort panes' setup */

enum {
    LOG_LIMIT = 2000, DRAWER_LOG_LIMIT = 300, EXTRA_LOG_LIMIT = 80,
    POUCH_CELL = 0x4C7E0D0, GAME_DATA_CELL = 0x4C7E180, CATEGORY_GETTER = 0x33ABED0, POUCH_WEAPON = 0x838, POUCH_SHIELD = 0x888,
    CONTROLLER_CELL = 0x4C7EF30, HOLD_MASK = 0x114, L_BIT = 13, R_BIT = 14,
    NATIVE_EQUIP = 0xA6F790,
    OPEN_ARRAY_LR = 0x33C8C94, NAME_ARRAY_LR = 0x33C8F8C, NAV_NAME_LR = 0x33C95C4, CLOSE_ASSIGN_LR = 0x33C9AB8,
    NATIVE_EQUIP_NAME = 0xA7ACD0, NATIVE_EQUIP_EVENT = 0x33AC230, NATIVE_ICON_REQUEST = 0xA73920,
    GRID_PAD_CELL = 0x4E982E0, GRID_SLOT_AT = 0x1505A40, GRID_MOVE_HIGHLIGHT = 0x33C9800, GRID_REFRESH_NAME = 0x33C8F50,
    GRID_FIND_PANE = 0x43E1E0, GRID_SET_TRANSLATE = 0x20A3E0, GRID_SET_SCALE = 0xB29B20, GRID_SET_VISIBLE = 0x20AEA0,
    GRID_FIND_STRUCT = 0x9B3EB0, GRID_READ_EQUIPPED = 0xA7A860,
    GRID_WIDTH = 360, GRID_ROW_Y = 176, GRID_CENTER_Y = 80, GRID_PART_LAYOUT = 0x80,
    SYNC_BLANK_SWORD = 9, SYNC_BLANK_SHIELD = 10, SYNC_NAME_DROP = 80, SYNC_NATIVE_CLEAR = 0x33A6A40,
    /* (v1.1) the pouch's owned count of an item by name object: (pouch, &name, 1, 0) -> count. The game's own list filter
       (0x596AF0) and entry getter (0xA6EF20) list an item only when it is 1 or more; the equipment array has an entry for
       every sword and shield, obtained or not */
    OWNED_COUNT = 0x5963E0,
    TEXT_DESC_INIT = 0xA66F70, TEXT_FROM_STRING = 0xA6A950, SET_PANE_TEXT = 0xA67D30,
};
#define PARENT_HASH 0x60890B0ULL
#define SWORD_MEMBER 0xB6F13A1DULL
#define SHIELD_MEMBER 0x820A7EA3ULL
#define GRID_ICON_SCALE hhs_bits_f32(0x3f1fd130u)
#define GRID_ICON_X hhs_bits_f32(0x40d07507u)
#define GRID_ICON_Y hhs_bits_f32(0xc0adb6dbu)

/* the drawer's rows: usable mask (bit 0 child, bit 1 adult), actor name; bit index = row */
static const struct { uint8_t mask; const char *name; } armory_table[8] = {
    {1, "Weapon_Sword_Kokiri"}, {2, "Weapon_Sword_Master"}, {2, "Weapon_Sword_Giant"}, {2, "Weapon_Sword_Biggoron"},
    {2, "Weapon_Sword_BrokenGiant"}, {1, "Weapon_Shield_Deku"}, {3, "Weapon_Shield_Hylian"}, {2, "Weapon_Shield_Mirror"},
};

/* the module's data page (offsets as on Lichii) */
static struct {
    uint64_t last_sig;          /* 0x108 the equip log's last call */
    uint32_t equip_lines;       /* 0x110 */
    uint32_t drawer_lines;      /* 0x118 */
    uint32_t mode;              /* 0x140 Armory mode for the current list */
    uint32_t build_gear;        /* 0x144 equipment rows accepted in the current build */
    uint64_t armory_screen;     /* 0x148 the screen captured at an Armory open, or 0 */
    uint32_t open_gear;         /* 0x150 */
    uint32_t cursor_moved;      /* 0x154 */
    uint32_t extra_log;         /* 0x158 */
    uint32_t build_order;       /* 0x160 the built list's actor nibbles (index + 1; 9, 10 the blanks) */
    uint32_t open_order;        /* 0x168 */
    uint32_t direction;         /* 0x16c */
    uint64_t layout;            /* 0x170 */
    uint32_t equipped;          /* 0x178 */
    uint32_t marker;            /* 0x17c */
    uint32_t notice;            /* 0x180 */
    uint64_t native_list;       /* 0x188 */
    uint32_t place_state;       /* 0x190 0 pending, 1 native placement ran, 2 logged */
    uint32_t last_row;          /* 0x194 */
    uint64_t ui_layout;         /* 0x198 */
    struct { uint64_t pane; uint32_t value; } ui[3];   /* 0x1a0 */
    uint64_t outer_layout;      /* 0x1d0 */
} S;

static struct {
    uint64_t name[8], text_pane, sort_pane, sort_guide, unequip_sword, unequip_shield, cursor_parts[4];
} g;
static const char *const cursor_names[4] = {"N_Cursor_00", "P_CursorSh_00", "N_Arrow_00", "N_Arrow_01"};
static const int cursor_offsets[4][2] = {{0, 64}, {0, 24}, {-220, 64}, {220, 64}};

static int sync_on(void) {
    static int on = -1;
    if (on < 0) {
        on = hhs_env_on("HOS_HHS_SYNC");
        if (on) {
            for (int i = 0; i < 8; i++) g.name[i] = hhs_guest_copy(armory_table[i].name);
            g.text_pane = hhs_guest_copy("T_Text_00");
            g.sort_pane = hhs_guest_copy("Pa_SortWindow_00");
            g.sort_guide = hhs_guest_copy("Pa_Guide_00");
            g.unequip_sword = hhs_guest_copy("Unequip Sword");
            g.unequip_shield = hhs_guest_copy("Unequip Shield");
            for (int i = 0; i < 4; i++) g.cursor_parts[i] = hhs_guest_copy(cursor_names[i]);
            hos_log("[armory-sync] v1.1 ready (Longshot port; owned gear only; HOS_HHS_SYNC)");
        } else {
            hos_log("[armory-sync] off (HOS_HHS_SYNC=0)");
        }
    }
    return on;
}

static int plausible(uint64_t p) { return !(p & 7) && p >= 0x10000; }
static void extra_log(const char *text) {
    if (S.extra_log >= EXTRA_LOG_LIMIT) return;
    S.extra_log++;
    hos_log("%s", text);
}
static uint32_t nibble(uint32_t order, uint32_t i) { return order >> (i * 4) & 0xf; }
static uint32_t row_of(uint32_t code) { return code == SYNC_BLANK_SWORD ? 0 : code >= 6; }   /* sync_row */
static void call_native(Ctx *c, uint32_t off) {   /* (a native reached by tail call: its lifted function) */
    A64Fn fn = a64_lookup(HHS_M(off));
    if (fn) fn(c);
    else hos_log("[armory-sync] no lifted function at main+%#x", off);
}

/* the table row of a guest actor name (exact, bounded), -1 when none */
static int gear_row(uint64_t str) {
    if (str < 0x10000) return -1;
    char t[40];
    size_t n = 0;
    for (; n + 1 < sizeof t; n++) {
        t[n] = (char)hhs_u8(str + n);
        if (!t[n]) break;
    }
    t[n] = 0;
    for (int i = 0; i < 8; i++)
        if (!strcmp(t, armory_table[i].name)) return i;
    return -1;
}

/* ---- the equip log ---------------------------------------------------------------------------------------------------- */
static void put_name(char *m, size_t cap, uint64_t s) {
    size_t n = strlen(m);
    if (!s || !hhs_u8(s)) { snprintf(m + n, cap - n, "-"); return; }
    for (int i = 0; i < 48 && n + 1 < cap; i++, n++) {
        const uint8_t ch = hhs_u8(s + i);
        if (!ch) break;
        m[n] = ch < 0x20 || ch > 0x7e ? '.' : (char)ch;
    }
    m[n] = 0;
}
static uint32_t main_off(uint64_t a) { return a ? (uint32_t)(a - HHS_MAIN) : 0; }

void hhs_sync_equip(Ctx *c) {
    if (!sync_on() || S.equip_lines >= LOG_LIMIT) return;
    const uint64_t name_obj = c->x[1], name = name_obj ? hhs_u64(name_obj) : 0, caller = c->x[30];
    uint32_t h = 0x811c9dc5u;
    for (int i = 0; name && i < 64; i++) {
        const uint8_t ch = hhs_u8(name + i);
        if (!ch) break;
        h = (h ^ ch) * 0x01000193u;
    }
    const uint64_t sig = (caller ^ ((uint64_t)h << 32)) ^ (uint32_t)c->x[2];
    if (sig == S.last_sig) return;
    S.last_sig = sig;
    char m[256];
    snprintf(m, sizeof m, "[equip-probe] equip name=");
    put_name(m, 255, name);
    size_t n = strlen(m);
    const uint64_t pouch = hhs_u64(hhs_u64(HHS_M(POUCH_CELL)));
    n += snprintf(m + n, 255 - n, " kind=%08x arg3=%08x obj=%s from=%08x", (uint32_t)c->x[2], (uint32_t)c->x[3],
                  pouch && c->x[0] == pouch ? "pouch" : "other", main_off(caller));
    uint64_t fp = c->x[29];
    const uint64_t lo = c->x[31], hi = lo + 0x40000;
    for (int i = 0; i < 3 && n < 240; i++) {
        uint64_t ret = 0;
        if (!(fp & 0xf) && fp >= lo && fp < hi) ret = hhs_u64(fp + 8), fp = hhs_u64(fp);
        else fp = 0;
        n += snprintf(m + n, 255 - n, " < %08x", main_off(ret));
    }
    n += snprintf(m + n, 255 - n, " cat=");
    if (hhs_u64(hhs_u64(HHS_M(GAME_DATA_CELL))) && pouch)
        n += snprintf(m + n, 255 - n, "%x", (unsigned)(hhs_call(c, CATEGORY_GETTER, pouch, 0) & 0xf));
    else
        n += snprintf(m + n, 255 - n, "-");
    snprintf(m + n, 255 - n, " sword=");
    put_name(m, 255, pouch ? hhs_u64(pouch + POUCH_WEAPON) : 0);
    n = strlen(m);
    snprintf(m + n, 255 - n, " shield=");
    put_name(m, 255, pouch ? hhs_u64(pouch + POUCH_SHIELD) : 0);
    hos_log("%s", m);
    S.equip_lines++;
}

/* ---- the list build -------------------------------------------------------------------------------------------------- */
static uint32_t detect_armory(void) {   /* L held, R not, on any present controller */
    uint64_t masks = 0;
    const uint64_t cell = hhs_u64(HHS_M(CONTROLLER_CELL));
    if (plausible(cell)) {
        const uint64_t ctl = hhs_u64(cell);
        if (plausible(ctl)) {
            static const uint32_t at[3] = {0xb0, 0xd0, 0xd8};
            for (int i = 0; i < 3; i++) {
                const uint64_t p = hhs_u64(ctl + at[i]);
                if (plausible(p)) masks |= hhs_u32(p + HOLD_MASK);
            }
        }
    }
    return (masks >> L_BIT & 1) && !(masks >> R_BIT & 1);
}

void hhs_sync_container(Ctx *c) {
    if (!sync_on()) { f_80a8f730(c); return; }
    S.mode = detect_armory();
    S.build_gear = 0;
    S.build_order = 0;
    if (S.drawer_lines < DRAWER_LOG_LIMIT) {   /* one line per build, under the shared cap */
        S.drawer_lines++;
        hos_log("%s", S.mode ? "[armory-drawer] list build: Armory mode (L1) - equipment array"
                             : "[armory-drawer] list build: items");
    }
    if (S.mode) call_native(c, NATIVE_EQUIP);
    else f_80a8f730(c);
}

void hhs_sync_entry(Ctx *c) {
    if (sync_on() && S.mode) c->x[1] = 1;
    f_80a8ef20(c);
}

void hhs_sync_filter(Ctx *c) {
    if (!sync_on() || !S.mode) { f_805b6af0(c); return; }
    uint64_t result = 0;
    const uint64_t obj = c->x[1];
    const uint64_t str = plausible(obj) ? hhs_u64(obj) : 0;   /* char * (any alignment) */
    const int row = str >= 0x10000 ? gear_row(str) : -1;
    const uint32_t child = (uint32_t)c->x[4] & 1;
    /* (v1.1) owned, as the game's own filter asks it (the same pouch, name object, 1, 0): v1.0 listed every sword and shield
       of the equipment array usable at Link's age, obtained or not, and equipping one gave it to him */
    int owned = 0;
    if (row >= 0 && (armory_table[row].mask >> (child ? 0 : 1) & 1)) {
        owned = (int32_t)(uint32_t)hhs_call5(c, OWNED_COUNT, c->x[0], obj, 1, 0, 0) >= 1;
        if (!owned && S.drawer_lines < DRAWER_LOG_LIMIT) {
            S.drawer_lines++;
            char t[64];
            hhs_text(str, t, 49);
            hos_log("[armory-drawer] not listed %s: not obtained", t);
        }
    }
    if (owned) {
        /* the builder has not appended the accepted entry yet: its current count is the display index */
        const uint32_t count = hhs_u32(c->x[0] + 0x498);
        if (count < 8) S.build_order |= (uint32_t)(row + 1) << (count * 4);
        S.build_gear |= 1u << row;
        if (S.drawer_lines < DRAWER_LOG_LIMIT) {
            S.drawer_lines++;
            char t[64];
            hhs_text(str, t, 49);
            hos_log("[armory-drawer] listed %s%s", t, child ? " (child)" : " (adult)");
        }
        result = 1;
    }
    c->x[0] = result;
}

void hhs_sync_sort_read(Ctx *c) {
    if (sync_on() && S.mode) { c->x[0] = 0; return; }   /* the builder's normal type-order branch */
    f_8022fd90(c);
}

/* Still under the native list-builder lock: two nodes from its free list, a valid display record copied into both so they
   realize as ordinary buttons; their tags live in our own order (9, 10), outside the pouch. */
void hhs_sync_append_blanks(Ctx *c) {
    const uint64_t b = c->x[19];
    if (sync_on() && S.mode && S.build_order) {
        const uint64_t v = b + 0x498;
        const uint32_t count = hhs_u32(v), cap = hhs_u32(v + 4);
        const uint64_t entries = hhs_u64(v + 8), node_a = hhs_u64(v + 0x10);
        const uint64_t node_b = node_a ? hhs_u64(node_a) : 0;
        if (count - 1 <= 5 && cap >= count + 2 && node_a && node_b) {
            const uint64_t next = hhs_u64(node_b), record = hhs_u64(hhs_u64(entries));
            hhs_store64(node_a, record);
            hhs_store64(node_b, record);
            hhs_store64(b + 0x4a8, next);
            for (uint32_t i = count; i > 0; i--) hhs_store64(entries + (i + 1) * 8ULL, hhs_u64(entries + (i - 1) * 8ULL));
            hhs_store64(entries, node_a);
            hhs_store64(entries + 8, node_b);
            hhs_store32(v, count + 2);
            S.build_order = (SYNC_BLANK_SWORD | SYNC_BLANK_SHIELD << 4) | S.build_order << 8;
        }
    }
    f_851048a0(c);
}

/* ---- the shortcut screen ---------------------------------------------------------------------------------------------- */
static void position_cursor(Ctx *c, uint64_t layout, int dx, int dy) {   /* zero offsets: their native single-row places */
    for (int i = 0; i < 4; i++) {
        const uint64_t p = hhs_call(c, GRID_FIND_PANE, layout, g.cursor_parts[i]);
        if (p) hhs_call_xy(c, GRID_SET_TRANSLATE, p, (float)(dx + cursor_offsets[i][0]), (float)(dy + cursor_offsets[i][1]));
    }
}

/* Each record holds a pane and its original Y or visibility; the layout is noted so R1 only restores values on the same
   living layout. adjust: the item name lowered 80, the sort window and button guide hidden. */
static void sync_ui(Ctx *c, uint64_t layout, int adjust) {
    if (adjust) {
        if (S.ui_layout == layout) return;
        S.ui_layout = layout;
    } else {
        if (S.ui_layout != layout) return;
        S.ui_layout = 0;
    }
    for (int i = 0; i < 3; i++) {
        uint64_t p;
        if (adjust) {
            const uint64_t owner = i == 0 ? layout : S.outer_layout;
            p = owner ? hhs_call(c, GRID_FIND_PANE, owner, i == 0 ? g.text_pane : i == 1 ? g.sort_pane : g.sort_guide) : 0;
            S.ui[i].pane = p;
            if (!p) continue;
            if (i) {
                S.ui[i].value = hhs_u32(p + 0xa8) & 1;
                hhs_call(c, GRID_SET_VISIBLE, p, 0);
                continue;
            }
            S.ui[i].value = hhs_u32(p + 0x70);
        } else {
            p = S.ui[i].pane;
            if (!p) continue;
            if (i) {
                hhs_call(c, GRID_SET_VISIBLE, p, S.ui[i].value);
                continue;
            }
        }
        float y = hhs_bits_f32(S.ui[i].value);
        if (adjust) y -= (float)SYNC_NAME_DROP;
        hhs_call_xy(c, GRID_SET_TRANSLATE, p, hhs_bits_f32(hhs_u32(p + 0x6c)), y);
    }
}

void hhs_sync_array(Ctx *c) {
    if (!sync_on()) { f_80a8f690(c); return; }
    const uint64_t lr = c->x[30], screen = c->x[19];
    if (lr == HHS_M(OPEN_ARRAY_LR)) {   /* grid_open_array */
        S.open_order = S.build_order;
        S.direction = S.marker = S.notice = 0;
        S.native_list = 0;
        S.place_state = 0;
        if (S.mode) {
            const uint64_t slide = hhs_u64(screen + 0x68);
            if (slide) S.native_list = hhs_u64(slide + 0x30);
        } else if (S.layout) {
            const uint64_t was = S.layout;
            S.layout = 0;
            if (hhs_u64(screen + 0x20) == was) {   /* back on the layout an Armory opening arranged: native places again */
                sync_ui(c, was, 0);
                position_cursor(c, hhs_u64(screen + 0x20), 0, 0);
            }
        }
        S.armory_screen = 0, S.cursor_moved = 0, S.open_gear = 0;   /* grid_open_resume */
        if (S.mode) {
            S.open_gear = S.build_gear;
            S.armory_screen = screen;
            c->x[1] = 1;
        }
        f_80a8f690(c);
        return;
    }
    /* 0x33C8F50 keeps its caller's LR at [x29 + 8]: only the navigation caller follows a real change of cursor position */
    if (lr == HHS_M(NAME_ARRAY_LR) && screen == S.armory_screen &&
        (hhs_u64(c->x[29] + 8) & 0x0000ffffffffffffULL) == HHS_M(NAV_NAME_LR))
        S.cursor_moved = 1;
    if (S.mode) c->x[1] = 1;   /* callers before open still need the array that matches the built list */
    f_80a8f690(c);
}

/* the native clear used by 0x33A780C, on the actually equipped actor (read again at release) of kind 0 sword / 1 shield */
static void clear_equipped(Ctx *c, uint64_t s, uint64_t pouch, uint32_t kind) {
    const uint64_t cell = hhs_u64(HHS_M(GAME_DATA_CELL));
    if (!plausible(cell)) return;
    const uint64_t gd = hhs_u64(cell);
    if (!plausible(gd)) return;
    hhs_store64(s + 0x20, 0);
    if (!(hhs_call5(c, GRID_READ_EQUIPPED, gd, s + 0x20, pouch + 0x3bc0, kind ? SHIELD_MEMBER : SWORD_MEMBER, 0) & 1)) return;
    const int row = gear_row(hhs_u64(s + 0x20));
    if (row < 0 || (uint32_t)(row >= 5) != kind) return;
    hhs_store64(s + 0x20, g.name[row]);
    hhs_call5(c, SYNC_NATIVE_CLEAR, pouch, s + 0x20, 0, 0, 0);
    extra_log("[armory-sync] native unequip requested");
}

void hhs_sync_assign(Ctx *c) {
    const uint64_t screen = c->x[19];
    if (!sync_on() || screen != S.armory_screen || !S.armory_screen) { f_81231c00(c); return; }
    if (c->x[30] != HHS_M(CLOSE_ASSIGN_LR)) { extra_log("[armory-drawer] blocked open assignment"); return; }
    /* the native before-close handler excludes cancels and empty names before this call; a cursor change is required too */
    const uint32_t moved = S.cursor_moved;
    S.cursor_moved = 0;
    if (!moved) { extra_log("[armory-drawer] neutral close: no equipment change"); return; }
    const uint64_t pouch = c->x[0];
    const uint32_t age = (uint32_t)c->x[1];   /* current age, passed by the native handler */
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x80);
    int done = 0;
    if (s && plausible(pouch) && S.open_order == S.build_order) {
        const uint64_t slide = hhs_u64(screen + 0x68);
        const uint32_t sel = slide ? hhs_u32(slide + 0x4c) : 8;
        const uint32_t code = sel < 8 ? nibble(S.open_order, sel) : 0;
        if (code >= SYNC_BLANK_SWORD) {
            if (code - SYNC_BLANK_SWORD <= 1) {
                clear_equipped(c, s, pouch, code - SYNC_BLANK_SWORD);
                done = 1;
            }
        } else if (code) {
            const int row = gear_row(hhs_u64(screen + 0x2b0));   /* the native hovered name, may be stale or empty */
            if (row >= 0 && ((S.open_gear & S.build_gear) >> row & 1) && age <= 1 && (armory_table[row].mask >> (age ^ 1) & 1)) {
                /* the bounded, validated name in a local 64-byte string object */
                hhs_store64(s + 0x20, s + 0x2c);
                hhs_store32(s + 0x28, 0x40);
                hhs_store8(s + 0x6b, 0);
                const char *nm = armory_table[row].name;
                for (size_t i = 0; i <= strlen(nm); i++) hhs_store8(s + 0x2c + i, (uint8_t)nm[i]);
                /* (v1.1) owned at release too, or nothing is equipped: the native equip-by-name is not relied on for it */
                if ((int32_t)(uint32_t)hhs_call5(c, OWNED_COUNT, pouch, s + 0x20, 1, 0, 0) >= 1) {
                    hhs_call5(c, NATIVE_EQUIP_NAME, pouch, s + 0x20, 3, 0, 0);
                    hhs_call5(c, NATIVE_EQUIP_EVENT, pouch, s + 0x20, 1, 0, 0);
                    done = 1;
                } else {
                    extra_log("[armory-drawer] not equipped: not obtained");
                    done = 2;
                }
            }
        }
    }
    if (!done) extra_log("[armory-drawer] rejected equipment selection");
    hhs_scratch_end(c, sp0);
}

/* the slot's icon part as an equipment frame (Armory) or put back as the stock item slot */
static void style_icon(Ctx *c, uint64_t slot, int equipment) {
    const uint64_t a = hhs_u64(slot + 0x20);
    if (!plausible(a)) return;
    const uint64_t lay = hhs_u64(a + GRID_PART_LAYOUT);
    if (!plausible(lay) || hhs_u16(lay + 0x13c) != 23) return;
    const uint64_t root = hhs_u64(lay + 0x100);
    if (!root) return;
    hhs_call(c, GRID_SET_VISIBLE, root + 0xd10, 1);   /* a stock slot can reuse a button that drew an Armory blank */
    const float sc = equipment ? GRID_ICON_SCALE : 1.0f;
    hhs_call_xy(c, GRID_SET_SCALE, root + 0xd10, sc, sc);   /* Pa_ReplaceIcon_00, 19 * 0xb0 */
    hhs_call_xy(c, GRID_SET_TRANSLATE, root + 0xd10, equipment ? GRID_ICON_X : 0.0f, equipment ? GRID_ICON_Y : 0.0f);
    if (!equipment) hhs_call(c, GRID_SET_VISIBLE, root + 0x630, 0);
}

void hhs_sync_slot_icon(Ctx *c) {
    const uint64_t slot = c->x[0];
    if (!sync_on() || !S.mode) {   /* stock slot setup first, so its binding and animations stay native */
        f_80a95ef0(c);
        style_icon(c, slot, 0);
        return;
    }
    const uint64_t index_obj = c->x[20], name_obj = c->x[1];   /* the caller's visual index object; the name object */
    uint32_t code = 0;
    if (plausible(index_obj)) {
        const uint32_t i = hhs_u32(index_obj);
        if (i < 8) code = nibble(S.build_order, i);
    }
    c->x[2] = 0xffffffffu;   /* -1 skips the item-only texture helper: no item texture is queued for this slot */
    f_80a95ef0(c);
    if (code >= SYNC_BLANK_SWORD) return;
    const int row = gear_row(hhs_u64(name_obj));
    if (row < 0) return;
    style_icon(c, slot, 1);
    const uint64_t part = hhs_u64(slot + 0x80);   /* the same slot icon part as native 0xA75EF0 */
    if (!plausible(part)) return;
    const uint64_t main_rep = hhs_u64(part + 0x30);   /* the main picture replacer */
    if (!plausible(main_rep)) return;
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x80);
    if (s) {
        hhs_store64(s + 0x30, g.name[row]);
        hhs_call5(c, NATIVE_ICON_REQUEST, main_rep, s + 0x30, 1, 0, 0);   /* 1: the previous texture hidden while loading */
        const uint64_t shadow_rep = hhs_u64(part + 0x38);   /* the shadow picture replacer */
        if (plausible(shadow_rep)) {
            hhs_store64(s + 0x38, s + 0x48);   /* a local shadow-name object */
            hhs_store32(s + 0x40, 0x38);
            char sh[40];
            snprintf(sh, sizeof sh, "%s_Sh", armory_table[row].name);
            for (size_t i = 0; i <= strlen(sh); i++) hhs_store8(s + 0x48 + i, (uint8_t)sh[i]);
            hhs_call5(c, NATIVE_ICON_REQUEST, shadow_rep, s + 0x38, 1, 0, 0);
            extra_log("[armory-drawer] requested icon pair");
        }
    }
    hhs_scratch_end(c, sp0);
}

/* ---- the two rows ----------------------------------------------------------------------------------------------------- */
typedef struct { uint32_t row, col, width, actor; } Tile;
static Tile grid_tile(uint32_t order, uint32_t count, uint32_t index) {   /* index's row, column, row width, actor */
    Tile t;
    t.actor = nibble(order, index) - 1;
    t.row = row_of(t.actor + 1);
    t.col = t.width = 0;
    for (uint32_t k = 0; k < count; k++, order >>= 4)
        if (row_of(order & 0xf) == t.row) {
            t.width++;
            if (k < index) t.col++;
        }
    return t;
}
static void grid_coordinates(const Tile *t, int *x, int *y) {   /* both the tile and its cursor, from the slide-list origin */
    *x = (int)t->col * GRID_WIDTH - ((int)t->width - 1) * (GRID_WIDTH / 2);
    *y = (t->row ? -GRID_ROW_Y : GRID_ROW_Y) - GRID_CENTER_Y;
}
static uint32_t direction_from_axes(float x, float y) {   /* 1 / 2 left / right, 3 / 4 up / down, 0 neutral */
    const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ax != ax || ay != ay) return 0;
    if (ax < ay) return ay < 0.5f ? 0 : y < 0.0f ? 4 : 3;
    return ax < 0.5f ? 0 : x >= 0.0f ? 2 : 1;
}
/* a direction to a native slot index, filtered by row; crossing rows keeps the column, clamped to a short row's last tile */
static uint32_t grid_neighbor(uint32_t order, uint32_t count, uint32_t current, uint32_t dir) {
    const Tile t = grid_tile(order, count, current);
    uint32_t row = t.row, col = t.col;
    if (dir > 2) {
        if (dir - 3 == t.row) return current;
        row = dir - 3;
    } else if (dir == 1) {
        if (!col) return current;
        col--;
    } else {
        if (++col >= t.width) return current;
    }
    uint32_t found = current;
    for (uint32_t k = 0; k < count; k++, order >>= 4)
        if (row_of(order & 0xf) == row) {
            found = k;
            if (!col) return found;
            col--;
        }
    return found;
}

static uint32_t read_current_equipment(Ctx *c, uint64_t s) {   /* the two PlayerStatus members the HUD reads, as row bits */
    uint32_t bits = 0;
    const uint64_t cell = hhs_u64(HHS_M(GAME_DATA_CELL));
    if (!plausible(cell)) return 0;
    const uint64_t gd = hhs_u64(cell);
    if (!plausible(gd)) return 0;
    hhs_store64(s + 0x30, 0), hhs_store64(s + 0x38, 0);
    if (!(hhs_call5(c, GRID_FIND_STRUCT, gd, s + 0x30, PARENT_HASH, 0, 0) & 1)) return 0;
    for (int k = 2; k > 0; k--) {
        hhs_store64(s + 0x40, 0);
        if (!(hhs_call5(c, GRID_READ_EQUIPPED, gd, s + 0x40, s + 0x30, k == 2 ? SWORD_MEMBER : SHIELD_MEMBER, 0) & 1)) continue;
        const int row = gear_row(hhs_u64(s + 0x40));
        if (row >= 0) bits |= 1u << row;
    }
    return bits;
}

typedef struct { uint64_t part, slide; uint32_t count, sel, order; } Grid;

static void label_blank(Ctx *c, uint64_t s, const Grid *gr) {   /* the item name on a blank: Unequip Sword / Shield */
    const uint32_t code = nibble(gr->order, gr->sel);
    if (code < SYNC_BLANK_SWORD) return;
    hhs_store64(s + 0x10, code == SYNC_BLANK_SWORD ? g.unequip_sword : g.unequip_shield);
    hhs_call(c, TEXT_DESC_INIT, s + 0x18, 0);   /* the native text descriptor */
    hhs_call(c, TEXT_FROM_STRING, s + 0x18, s + 0x10);
    hhs_call5(c, SET_PANE_TEXT, hhs_u64(gr->part + 0x20), g.text_pane, s + 0x18, 1, 0);
}
static void select_slot(Ctx *c, uint64_t s, Grid *gr, uint32_t target) {
    hhs_store32(gr->slide + 0x4c, target);
    hhs_call5(c, GRID_MOVE_HIGHLIGHT, gr->part, gr->sel, target, 0, 0);
    gr->sel = target;
    hhs_call(c, GRID_REFRESH_NAME, gr->part, gr->sel);
    label_blank(c, s, gr);
}
/* the remembered row, on its first owned item (its blank when it has none) */
static void restore_row(Ctx *c, uint64_t s, Grid *gr) {
    uint32_t target = gr->sel, order = gr->order;
    for (uint32_t k = 0; k < gr->count; k++, order >>= 4) {
        const uint32_t code = order & 0xf;
        if (row_of(code) != S.last_row) continue;
        target = k;
        if (code < SYNC_BLANK_SWORD) break;
    }
    if (target != gr->sel) select_slot(c, s, gr, target);
    else label_blank(c, s, gr);
}

/* Entry hook, the native shortcut part cursor update (x0 = the part): on the Armory screen the two equipment rows are placed
   and navigated here and 1 is returned (the stock update does not run); 0: the stock update runs as it was. */
int hhs_sync_grid(Ctx *c) {
    if (!sync_on()) return 0;
    const uint64_t part = c->x[0];
    if (part != S.armory_screen || !S.armory_screen || !S.mode || !S.open_order) return 0;
    /* the stock cursor update's ready / open checks */
    const uint64_t a = hhs_u64(part + 0x60), b = hhs_u64(part + 0x20), d = hhs_u64(part + 0x18);
    if (!a || hhs_u32(a + 0x10) || !b || hhs_u8(b + 0x3a) != 2 || !d || (hhs_u8(d + 0x1a5) >> 7 & 1) || hhs_u8(d + 0x1a6) != 2 ||
        (hhs_u8(part + 0x29c) & 1))
        return 0;
    Grid gr = {part, hhs_u64(part + 0x68), 0, 0, S.open_order};
    uint64_t roots[8];
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x80);
    int handled = 1;
    const uint64_t list = gr.slide ? hhs_u64(gr.slide + 0x30) : 0;
    if (!s || !list) goto fallback;
    gr.count = hhs_u32(list + 0x124);   /* 0x1504870: the logical slot count */
    if (gr.count - 1 > 7) goto fallback;
    gr.sel = hhs_u32(gr.slide + 0x4c);
    if (gr.sel >= gr.count) goto fallback;
    if (S.build_order != gr.order) goto out;   /* never commit through a changed list */
    /* every slot resolved before any pane changes: a recycled or partly made list is left to the stock update */
    for (uint32_t k = 0; k < gr.count; k++) {
        if (!nibble(gr.order, k)) goto fallback;
        const uint64_t slot = hhs_call(c, GRID_SLOT_AT, list, k);
        if (!slot) goto fallback;
        const uint64_t p = hhs_u64(slot + 0xa0);   /* the same part passed to 0x377BEB0 */
        if (!plausible(p)) goto fallback;
        const uint64_t lay = hhs_u64(p + GRID_PART_LAYOUT);
        if (!lay || hhs_u16(lay + 0x13c) != 23) goto fallback;   /* PaItemBtn_00 */
        roots[k] = hhs_u64(lay + 0x100);
        if (!roots[k]) goto fallback;
    }
    if (!S.marker) {
        S.equipped = read_current_equipment(c, s);
        S.marker = 1;
        sync_ui(c, hhs_u64(part + 0x20), 1);
        restore_row(c, s, &gr);
        extra_log("[armory-drawer] grid cursor ready");
    }
    if (S.place_state == 1) {
        S.place_state = 2;
        extra_log("[armory-drawer] native tile positions applied");
    }
    /* the navigation controller the stock cursor's diagonal rejection reads (0x33C9408 left Y, 0x33C962C right Y) */
    const uint64_t pad_cell = hhs_u64(HHS_M(GRID_PAD_CELL));
    const uint64_t pad = plausible(pad_cell) ? hhs_u64(pad_cell + 0xc0) : 0;
    if (plausible(pad)) {
        uint32_t dir = direction_from_axes(hhs_bits_f32(hhs_u32(pad + 0x120)), hhs_bits_f32(hhs_u32(pad + 0x124)));
        if (!dir) dir = direction_from_axes(hhs_bits_f32(hhs_u32(pad + 0x128)), hhs_bits_f32(hhs_u32(pad + 0x12c)));
        const uint32_t last = S.direction;
        S.direction = dir;
        if (dir && dir != last) {
            const uint32_t to = grid_neighbor(gr.order, gr.count, gr.sel, dir);
            if (to != gr.sel) {
                select_slot(c, s, &gr, to);
                S.last_row = grid_tile(gr.order, gr.count, gr.sel).row;
                S.cursor_moved = 1;
                extra_log("[armory-drawer] grid selection moved");
            }
        }
    }
    int cx = 0, cy = 0;
    for (uint32_t k = 0; k < gr.count; k++) {
        const Tile t = grid_tile(gr.order, gr.count, k);
        int x, y;
        grid_coordinates(&t, &x, &y);
        if (k == gr.sel) cx = x, cy = y;
        /* blanks use the stock frame and have no equipped marker or icon; pane 9 (the HUD frame group) marks equipped gear
           under the stock cursor, which marks the hovered tile */
        const int blank = t.actor >= SYNC_BLANK_SWORD - 1;
        const uint32_t equipped = blank ? 0 : (S.equipped >> t.actor & 1);
        hhs_call(c, GRID_SET_VISIBLE, roots[k] + 0xd10, !blank);
        hhs_call(c, GRID_SET_VISIBLE, roots[k] + 0x630, equipped);
    }
    S.layout = hhs_u64(part + 0x20);
    position_cursor(c, S.layout, cx, cy);
    goto out;
fallback:
    if (!S.notice) {
        S.notice = 1;
        extra_log("[armory-drawer] waiting for native grid slots");
    }
    handled = 0;
out:
    hhs_scratch_end(c, sp0);
    return handled;
}

/* The stock layout pass at 0x1503408 places the real tile after the cursor update (x19 the list, x22 its item metadata):
   the index decoded as 0x150342C..0x150343C does, then the original setter with the tile's place. */
void hhs_sync_grid_position(Ctx *c) {
    if (sync_on() && S.native_list && S.native_list == c->x[19] && S.mode && S.open_order == S.build_order) {
        const uint64_t list = c->x[19], meta = c->x[22];
        const uint32_t count = hhs_u32(list + 0x124);
        const uint32_t index = hhs_u32(meta + 0x38) == 2 ? hhs_u32(meta + 0x34) : hhs_u32(meta + 0x2c);
        if (count - 1 <= 7 && index < count && nibble(S.open_order, index)) {
            const Tile t = grid_tile(S.open_order, count, index);
            int x, y;
            grid_coordinates(&t, &x, &y);
            c->vreg[0][0] = hhs_f32_bits((float)x), c->vreg[0][1] = 0;   /* s0, s1 (scvtf: the rest of q0, q1 zero) */
            c->vreg[1][0] = hhs_f32_bits((float)y), c->vreg[1][1] = 0;
            if (!S.place_state) S.place_state = 1;
        }
    }
    f_8022a3e0(c);
}

void hhs_sync_sort_toggle(Ctx *c) {   /* the shortcut sort preference write skipped while L opens Armory */
    if (sync_on() && detect_armory()) return;
    f_833cbf80(c);
}

void hhs_sync_sort_panes(Ctx *c) {   /* the enclosing UIShortCutScreen owns the sort window and button guide */
    if (sync_on()) S.outer_layout = hhs_u64(c->x[19] + 0x28);
    f_80228350(c);
}
