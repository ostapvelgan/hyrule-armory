/* (hhs) Hyrule HUD Suite on Longshot: Hyrule Armory Sync v1.1, the L / L1 equipment drawer.

   v1.1: only gear Link owns is listed and equipped. The equipment array the drawer lists holds an entry for every sword
   and shield, obtained or not; the game's own list filter (0x596AF0) keeps an entry only when the pouch's owned count
   (0x5963E0) is 1 or more, and v1.0's replacement filter checked the name and Link's age alone, so a Kokiri Sword or Hylian
   Shield not yet found could be listed and equipped. The filter now asks the same count, and the release asks it again
   before the game's equip-by-name. Unequip (the game's clear 0x33A6A40) only empties the equipped slot.

   A port of the Lichii release's subsdk5 module (Hyrule HUD Suite src/equipment/equip_probe.s + drawer_v07.s +
   drawer_v08.s + drawer_v09.s + drawer_sync.s, build key armory-sync, as released: v1.0 starts a row on its first owned
   item). Same hooks (registry mods.armory-sync), native calls, checks, numbers and log lines. Opening the item quick
   select with L held (R not) switches it to the equipment array: Swords and Shields usable at Link's age, in two rows
   (swords above, shields below), navigated with either stick; on close the
   aimed item is equipped with the game's own equip-by-name, so the HUD, the pause
   menu and Hyrule Armory follow. Opened with R, or without Sync, the quick select is the game's own.

   Hooks (main offsets; "call": the bl at that place calls the host instead; "entry": at the function's start):
     equip         entry 0xA7ACD0     logs each native equip-by-name ([equip-probe] lines), then the routine runs
     container     call  0xA6E150     list build: decides Armory mode (L held, R not) and walks the equipment array
     entry         call  0xA6E1B8     list build entry getter: array 1 in Armory mode
     filter        call  0xA6E1E4     per entry: Armory mode lists the owned Swords / Shields usable at Link's age
     sort_read     call  0xA6E174     Armory mode takes the builder's normal type order
     append_blanks call  0xA6E254     the (no longer inserted) blanks hook, a pass-through before the builder unlocks
     array1..4     call  0x33C8C90 0x33C8F88 0x33C9EB8 0x33CA16C   the screen's array getter: array 1 in Armory mode
     open_assign   call  0x33C8ED4    the open-time item fallback blocked for the Armory screen
     close_assign  call  0x33C9AB4    on close, the aimed equipment equipped (or its category cleared); the close function's compare local
                                      ([x29+0x1c]) set so the item-change sound plays only when the worn gear really changes
     slot_icon     call  0x33CA28C    the slot's icon pair requested by actor name; the icon's size, offset and turn per item (sync_icon), the pooled
                                      button's panes 1, 2 and 18 reset first, pane 20 (the amiibo mark) hidden
     tile_setup    call  0x33CA504    the game's State call (0x33BCE60) of each tile's setup: the tile's light brown look from the first frame
     tile_close    call  0x33C9AD4    the same State call in the close's reset loop: the final looks (cursor row: the cursor tile; other row: its worn tile)
     close_play    call  0x33C9BA4    the close function's Assign animation (0x33BCF90) on the cursor tile: skipped when the release puts nothing on
                                      (neutral release, close after an A), so the tiles keep their looks
     grid_update   entry 0x33C9270    the cursor update: two rows, stick navigation (replaces the stock update then)
     grid_position call  0x1503408    the tile positions of the two rows (three with a tunic row: pitch 392, the list 235% tall, the caption dropped 113)
     sort_panes    call  0x33F9590    the outer ShortCut layout noted (its sort window and Sort guide part hidden, the Select icon set)
     sort_method   entry 0x33F9420    the shortcut screen's sort method: not run in the L drawer when its gate byte [x0+0x12c] has bit 0x10
     sort_node     entry 0x32EA730    the sort node handler: not run in the L drawer, only its final flag write ([x0+0x18]) done
                   (with these two Y does nothing in Sync's equipment drawer: no sound, no redraw, the cursor stays; the R item drawer sorts as in the game)
   HOS_HHS_SYNC=0 turns it off (every hook then makes only the game's own call). */
#include "hhs.h"
#include "hhs_sync_logic.h"
#include <stdio.h>
#include <string.h>

/* the lifted natives the call sites call */
void f_8038a220(Ctx *c);   /* 0x36A220 the controller update */
void f_80a8f730(Ctx *c);   /* 0xA6F730 the item array (container) */
void f_80a8ef20(Ctx *c);   /* 0xA6EF20 entry getter */
void f_80a8f690(Ctx *c);   /* 0xA6F690 the screen's array getter */
void f_805b6af0(Ctx *c);   /* 0x596AF0 the native list filter */
void f_81231c00(Ctx *c);   /* 0x1211C00 the shortcut assignment */
void f_80a95ef0(Ctx *c);   /* 0xA75EF0 the slot setup */
void f_833dcf90(Ctx *c);   /* 0x33BCF90 the tile Assign animation */
void f_833dce60(Ctx *c);   /* 0x33BCE60 the tile State setter (x0 the tile, w1 0 normal / 1 light brown) */
void f_8022a3e0(Ctx *c);   /* 0x20A3E0 SetTranslate */
void f_8022fd90(Ctx *c);   /* 0x20FD90 the sort preference read */
void f_851048a0(Ctx *c);   /* the list builder's unlock: the bl at 0xA6E254 goes through the import stub 0x3C42470 to the SDK's
                              nn::os::UnlockMutex, which the lift calls directly */
void f_80228350(Ctx *c);   /* 0x208350 the sort panes' setup */

enum {
    LOG_LIMIT = 2000, DRAWER_LOG_LIMIT = 300, EXTRA_LOG_LIMIT = 80,
    POUCH_CELL = 0x4C7E0D0, GAME_DATA_CELL = 0x4C7E180, CATEGORY_GETTER = 0x33ABED0, POUCH_WEAPON = 0x838, POUCH_SHIELD = 0x888,
    CONTROLLER_CELL = 0x4C7EF30, HOLD_MASK = 0x114, L_BIT = 13, R_BIT = 14,
    NATIVE_EQUIP = 0xA6F790, NATIVE_OPEN_CHECK = 0x32FEFA0, OPEN_SETTER = 0x834960, LIST_COUNT = 0x498,
    OPEN_ARRAY_LR = 0x33C8C94, NAME_ARRAY_LR = 0x33C8F8C, NAV_NAME_LR = 0x33C95C4, CLOSE_ASSIGN_LR = 0x33C9AB8,
    NATIVE_EQUIP_NAME = 0xA7ACD0, NATIVE_EQUIP_EVENT = 0x33AC230, EMITTER_POST = 0xAA65D0, NATIVE_ICON_REQUEST = 0xA73920,
    GRID_PAD_CELL = 0x4E982E0, GRID_SLOT_AT = 0x1505A40, GRID_MOVE_HIGHLIGHT = 0x33C9800, GRID_REFRESH_NAME = 0x33C8F50,
    GRID_FIND_PANE = 0x43E1E0, GRID_SET_TRANSLATE = 0x20A3E0, GRID_SET_SCALE = 0xB29B20, GRID_SET_VISIBLE = 0x20AEA0,
    GRID_FIND_STRUCT = 0x9B3EB0, TILE_AT = 0x377BEB0, TILE_STATE_SET = 0x33BCE60, TILE_ASSIGN_PLAY = 0x33BCF90, GRID_READ_EQUIPPED = 0xA7A860,
    GRID_PART_LAYOUT = 0x80,
    SYNC_NATIVE_CLEAR = 0x33A6A40,
    /* (v1.1) the pouch's owned count of an item by name object: (pouch, &name, 1, 0) -> count. The game's own list filter
       (0x596AF0) and entry getter (0xA6EF20) list an item only when it is 1 or more; the equipment array has an entry for
       every sword and shield, obtained or not */
    OWNED_COUNT = 0x5963E0,
    TEXT_DESC_INIT = 0xA66F70, SET_PANE_TEXT = 0xA67D30,
    /* the game's per-pane text setter (pane record, text descriptor, flag): the loop inside SET_PANE_TEXT calls it on each text pane it matches, and
       the pane record is what GRID_FIND_PANE returns for a text pane. It keeps the descriptor's text pointer in the pane's text box. */
    PANE_SET_TEXT = 0x439520,
    /* the game's message lookup by file and label: (message manager, descriptor out, &file name, &{label, 0}) -> 0 when found.
       The string lookup 0xA6A950 builds "<name>_Name" in ActorMsg/PouchContent, so it can't name a layout message. */
    TEXT_FROM_LABEL = 0xA6B060, TEXT_MANAGER_CELL = 0x4E982E0,
};
#define PARENT_HASH 0x60890B0ULL
#define SWORD_MEMBER 0xB6F13A1DULL
#define SHIELD_MEMBER 0x820A7EA3ULL
#define ARMOR_MEMBER 0xB5F9AAC7ULL   /* PlayerStatus EquipArmor: the worn tunic, read through the same call as the sword and the shield */
#define GRID_ICON_SCALE hhs_bits_f32(0x3f1fd130u)
#define GRID_ICON_X hhs_bits_f32(0x40d07507u)
#define GRID_ICON_Y hhs_bits_f32(0xc0adb6dbu)

/* the drawer's rows: usable mask (bit 0 child, bit 1 adult), actor name; bit index = row (0-4 swords, 5-7 shields, 8-10 the adult tunics) */
enum { ARMORY_ROWS = 11 };
static const struct { uint8_t mask; const char *name; } armory_table[ARMORY_ROWS] = {
    {1, "Weapon_Sword_Kokiri"}, {2, "Weapon_Sword_Master"}, {2, "Weapon_Sword_Giant"}, {2, "Weapon_Sword_Biggoron"},
    {2, "Weapon_Sword_BrokenGiant"}, {1, "Weapon_Shield_Deku"}, {3, "Weapon_Shield_Hylian"}, {2, "Weapon_Shield_Mirror"},
    {2, "Armor_Adult_Normal"}, {2, "Armor_Adult_Goron"}, {2, "Armor_Adult_Zora"},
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
    uint64_t build_order;       /* 0x160 the built list's actor nibbles (index + 1; 9-11 the tunics), up to 16 tiles */
    uint64_t open_order;        /* 0x168 */
    uint32_t direction;         /* 0x16c */
    uint64_t layout;            /* 0x170 */
    uint32_t equipped;          /* 0x178 */
    uint32_t marker;            /* 0x17c */
    uint32_t notice;            /* 0x180 */
    uint64_t native_list;       /* 0x188 */
    uint32_t place_state;       /* 0x190 0 pending, 1 native placement ran, 2 logged */
    uint64_t ui_layout;         /* 0x198 */
    uint64_t icon_layout;       /* the outer layout the Select icon was set on (0: the game's icon is untouched) */
    struct { uint64_t pane; uint32_t value; } ui[3 + SYNC_GUIDE_COUNT];   /* 0x1a0: item name, sort window, guide parts (Select, Sort), scroll bar */
    uint64_t outer_layout;
    uint64_t outer_for;         /* the list layout the outer layout was last used with (sync_outer_usable) */
    uint32_t outer_fresh;       /* sort_panes ran since the outer layout was last used */
    uint32_t pre_set;           /* the opening selection was set before the grid's gate (this open) */
    uint32_t pre_tile;          /* the tile it was set to */
    uint32_t pre_from;          /* the selection the game held before that: where its highlight still is */
    uint32_t look_lines;        /* the once-per-open State hook lines already written (bit 0 setup, bit 1 close) */
    /* the A press the drawer hides A from the game; the press edge is acted on by the grid update */
    uint32_t a_this_open;       /* an A edge happened this open (a release then only closes) */
    uint32_t close_ours;        /* this close is Sync's own L drawer close (set by its assign, used up by the close's Assign animation call) */
    uint32_t close_puts_on;     /* this close puts the cursor's item on (1, the default) or nothing (0: neutral release, close after an A) */
    uint32_t a_edge;            /* an A press edge the input hook saw, not yet acted on */
    uint64_t slept;             /* the drawer's own sound emitter put to sleep by us (so only the item's own sound plays); 0 = awake */
    uint64_t slept_at;          /* when (ns) */
    uint32_t drawer_open;       /* Sync's drawer is open (set at the open, cleared at every close); the only gate of the A strip with l_last */
    uint64_t l_last;            /* the last time (ns) L was seen held while the drawer was open */
    uint32_t a_hidden;          /* A is hidden from every pad until the pad that pressed it lets go */
    uint64_t a_ctl;             /* the pad that pressed it (logged only) */
    uint64_t a_last;            /* the last time (ns) any pad's held word had A */
    uint32_t pouch_ok;          /* the pouch the A action uses was proven the game's own (list filter / close assign x0 == the pouch cell) */
    uint32_t pouch_lines;       /* once-per-event pouch lines written (bit 0 proven, 1 mismatch, 2 A refused) */
    uint32_t pr_want;           /* the A prompt's action for the tile under the cursor (SYNC_A_*) */
    uint32_t pr_have;           /* what the label pane shows now: 0 original, 1 Equip, 2 Unequip (+ 4 when the A glyph is on the icon) */
    uint32_t pr_len;            /* the original label's length, 0 when not saved this open */
    uint32_t pr_lines;          /* once-per-event log lines already written */
    uint32_t pr_orig_len;       /* the game's label length kept in slot 0 of g.pr_buf across opens (the pause screen's layout lives on, so its label box may still hold ours at the next open) */
    uint32_t pr_open_lines;     /* the prompt's log lines this open (cap 6, reset at each open) */
} S;
/* how many of the order's sixteen nibbles are filled (a list's tile count) */
static uint32_t order_count(uint64_t order) {
    uint32_t n = 0;
    while (n < SYNC_MAX_TILES && nibble(order, n)) n++;
    return n;
}

static struct {
    uint64_t name[ARMORY_ROWS], slidelist, text_pane, sort_pane, sort_guide[SYNC_GUIDE_COUNT], scroll_pane, cursor_parts[4], arrow_kids[4], move_sound;
    uint64_t icon_path, key_file, key_rs, key_ls, lay_file, lay_icon, label_path, lay_label, pr_buf;   /* the Select icon: its pane path, the button icon table and its labels, the layout's own message */
} g;
static const char *const cursor_names[4] = {"N_Cursor_00", "P_CursorSh_00", "N_Arrow_00", "N_Arrow_01"};
static const char *const arrow_kid_names[4] = {"P_Arrow_00", "P_ArrowSh_00", "P_Arrow_01", "P_ArrowSh_01"};   /* children of N_Arrow_00 (x2) and _01 */
static const int cursor_offsets[4][2] = {{0, 64}, {0, 24}, {0, 64}, {0, 64}};   /* the arrows' x is set in position_cursor (sync_arrow_offset) */
static float nat_x[2];   /* the native x of tiles 0 and 1 in the last layout pass (read from the hooked call's vector argument) */
static uint32_t nat_seen;
static int grid_pitch(void) {   /* the native tile pitch (tile 1 minus tile 0) fitted to the window; GRID_WIDTH until it has been seen */
    return sync_pitch_fit(nat_seen == 3 ? nat_x[1] - nat_x[0] : 0.0f);
}

static int sync_on(void) {
    static int on = -1;
    if (on < 0) {
        on = hhs_env_on("HOS_HHS_SYNC");
        if (on) {
            for (int i = 0; i < ARMORY_ROWS; i++) g.name[i] = hhs_guest_copy(armory_table[i].name);
            g.slidelist = hhs_guest_copy("N_SlideList_00");   /* the tile list pane, whose height is the clip of the rows */
            g.text_pane = hhs_guest_copy("T_Text_00");
            g.sort_pane = hhs_guest_copy("Pa_SortWindow_00");
            g.scroll_pane = hhs_guest_copy("Pa_ShortCutScrollBar_00");
            for (int i = 0; i < SYNC_GUIDE_COUNT; i++) g.sort_guide[i] = hhs_guest_copy(sync_guide_names[i]);
            g.label_path = hhs_guest_copy("Pa_Guide_00/T_Guide_00");   /* the Select guide's label text, a path through the part */
            g.lay_label = hhs_guest_copy("Pa_Guide_00-T_Guide_00");    /* the layout's own message label for it */
            static const uint8_t pr_init[512] = {0xEE, 0x81, 0x95, 0xEE, 0x81, 0x80, 0, 0, 0xEE, 0x81, 0x95};   /* +0 RS + A glyphs, +8 RS only */
            g.pr_buf = hhs_guest_bytes(pr_init, sizeof pr_init);
            g.move_sound = hhs_guest_copy("mc_ItemSlide");
            g.icon_path = hhs_guest_copy("Pa_Guide_00/T_Icon_00");   /* the Select guide's icon text, a path through the part */
            g.key_file = hhs_guest_copy("StaticMsg/GuideKeyIcon");   /* the game's button icon table */
            g.key_rs = hhs_guest_copy("RS_LeftRight");               /* right stick, left/right arrows (U+E055) */
            g.key_ls = hhs_guest_copy("LS_LeftRight");               /* the left stick (U+E054): the fallback for restoring the R drawer's Select */
            g.lay_file = hhs_guest_copy("LayoutMsg/ShortCut_01");    /* the outer layout's own messages */
            g.lay_icon = hhs_guest_copy("Pa_Guide_00-T_Icon_00");    /* its Select icon, as the game fills it */
            for (int i = 0; i < 4; i++) g.cursor_parts[i] = hhs_guest_copy(cursor_names[i]);
            for (int i = 0; i < 4; i++) g.arrow_kids[i] = hhs_guest_copy(arrow_kid_names[i]);
            hos_log("[armory-sync] v1.4 ready (Longshot port; owned gear only; HOS_HHS_SYNC)");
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
static uint32_t read_current_equipment(Ctx *c, uint64_t s);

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
    for (int i = 0; i < ARMORY_ROWS; i++)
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

/* Entry hook (replace), the game's Quick Select open check (x0 = the object): it builds the list, then opens only for more than one
   entry (list count at +0x498 of the pouch object); the blank Unequip tiles used to keep a child's list above that. In the equipment
   drawer a single listed tile (a child with only a sword or only a shield) opens too: the check's last call, the open setter, is made
   again with "may open". Nothing listed stays shut: that is the game's own behaviour. Every other list: the game's check unchanged. */
int hhs_sync_open_check(Ctx *c) {
    if (!sync_on()) return 0;
    const uint64_t obj = c->x[0];
    call_native(c, NATIVE_OPEN_CHECK);   /* the original; the build runs inside it */
    if (!plausible(obj)) return 1;
    const uint64_t pc = hhs_u64(HHS_M(POUCH_CELL)), b = plausible(pc) ? hhs_u64(pc) : 0;
    if (plausible(b) && sync_open_check_forced(S.mode, S.build_order && order_count(S.build_order) == hhs_u32(b + LIST_COUNT), hhs_u32(b + LIST_COUNT))) hhs_call(c, OPEN_SETTER, obj + 0x30, 1);
    return 1;
}

void hhs_sync_entry(Ctx *c) {
    if (sync_on() && S.mode) c->x[1] = 1;
    f_80a8ef20(c);
}

static void prove_pouch(uint64_t obj, const char *where);

/* The drawer's opening tile (spec Decision 13, the user: "always open on the last equipped item"). Remembered, in memory for
   this game run (not saved), one item per age: the last item Sync put on, by a plain release that changed gear or by an A Equip, any
   row (tunics too). An A Unequip leaves it alone. Defaults and rules: sync_opening_tile. open_child is the age of the last list build. */
static uint32_t sync_last_put_on[2];
static uint32_t sync_open_child;
static uint32_t open_tile(uint64_t order, uint32_t count, uint32_t equipped) {
    return sync_opening_tile(order, count, equipped, sync_last_put_on[sync_open_child & 1], sync_open_child & 1);
}

void hhs_sync_filter(Ctx *c) {
    if (!sync_on() || !S.mode) { f_805b6af0(c); return; }
    uint64_t result = 0;
    const uint64_t obj = c->x[1];
    const uint64_t str = plausible(obj) ? hhs_u64(obj) : 0;   /* char * (any alignment) */
    const int row = str >= 0x10000 ? gear_row(str) : -1;
    const uint32_t child = (uint32_t)c->x[4] & 1;
    if (row >= 0) { prove_pouch(c->x[0], "list filter"); sync_open_child = child; }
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
        if (count < SYNC_MAX_TILES) S.build_order |= (uint64_t)(row + 1) << (count * 4);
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

/* Still under the native list-builder lock: the built list is put in the Equipment screen's order (no tiles are added: there
   are no Unequip tiles). */
void hhs_sync_append_blanks(Ctx *c) {
    const uint64_t b = c->x[19];
    if (sync_on() && S.mode && S.build_order) {
        const uint64_t v = b + 0x498;
        const uint32_t count = hhs_u32(v);
        const uint64_t entries = hhs_u64(v + 8);
        if (count >= 1 && count <= SYNC_MAX_TILES && plausible(entries)) {   /* up to 11 gear tiles (5 swords, 3 shields, 3 tunics) */
            /* the Equipment screen's order: the entry pointers and the recorded codes are permuted together (each node carries its
               own source index, so the item link follows the pointer); only when every entry has a recorded code */
            uint32_t coded = 0;
            for (uint32_t k = 0; k < count; k++) coded += nibble(S.build_order, k) != 0;
            if (coded == count && count > 1) {
                uint8_t perm[SYNC_MAX_TILES];
                uint64_t ptr[SYNC_MAX_TILES];
                for (uint32_t k = 0; k < count; k++) ptr[k] = hhs_u64(entries + k * 8ULL);
                const uint64_t sorted = sync_sort_order(S.build_order, count, perm);
                for (uint32_t k = 0; k < count; k++) hhs_store64(entries + k * 8ULL, ptr[perm[k]]);
                S.build_order = sorted;
            }
        }
    }
    f_851048a0(c);
}

/* ---- the shortcut screen ---------------------------------------------------------------------------------------------- */
static int arrow_half;   /* half the distance of the native arrow panes, read once from the untouched layout (0: not read or implausible: the fallback) */
static uint32_t arrow_tried;   /* the one read was attempted (the first call, before Sync writes the arrows); a failed read is never repeated */
static float kid_native[4];   /* the arrow child panes' native x (read with arrow_half, before Sync writes them) */
static uint32_t kid_read;
static void position_cursor(Ctx *c, uint64_t layout, int dx, int dy, uint32_t rows) {
    uint64_t p[4], k[4];
    for (int i = 0; i < 4; i++) p[i] = hhs_call(c, GRID_FIND_PANE, layout, g.cursor_parts[i]);
    for (int i = 0; i < 4; i++) k[i] = hhs_call(c, GRID_FIND_PANE, layout, g.arrow_kids[i]);
    if (!arrow_tried && p[2] && p[3]) {   /* once, before this call moves them: the layout's own places */
        arrow_tried = 1;
        const float l = hhs_bits_f32(hhs_u32(p[2] + 0x6c)), r = hhs_bits_f32(hhs_u32(p[3] + 0x6c));
        const float half = (r - l) / 2;
        if (half >= (float)GRID_ARROW_MIN && half <= (float)GRID_PITCH_MAX) arrow_half = (int)(half + 0.5f);
    }
    if (!kid_read && k[0] && k[1] && k[2] && k[3]) {   /* the child panes are untouched until this call writes them */
        kid_read = 1;
        for (int i = 0; i < 4; i++) kid_native[i] = hhs_bits_f32(hhs_u32(k[i] + 0x6c));
    }
    for (int i = 0; i < 4; i++) {
        int x = dx + cursor_offsets[i][0];
        if (i >= 2) x = sync_arrow_parent_x(i == 2 ? -1 : 1, arrow_half);   /* the N_Arrow parents stay at their native x (the animation owns it): the children carry the sideways move */
        if (p[i]) hhs_call_xy(c, GRID_SET_TRANSLATE, p[i], (float)x, (float)(dy + cursor_offsets[i][1]));
    }
    {   /* the tile list pane's size is the clip of the rows: three rows set its height to 136% of native, every other call writes the native back */
        static int list_read, list_ok;
        static uint32_t list_native;   /* the native height's bits */
        const uint64_t lp = plausible(layout) ? hhs_call(c, GRID_FIND_PANE, layout, g.slidelist) : 0;
        if (lp && !list_read) {   /* once, before any write: the pane's own size */
            list_read = 1;
            const float w = hhs_bits_f32(hhs_u32(lp + 0x58)), h = hhs_bits_f32(hhs_u32(lp + 0x5c));
            list_ok = sync_list_size_ok(w, h);
            list_native = hhs_u32(lp + 0x5c);
            hos_log("[armory-drawer] list pane size %.1f x %.1f: %s", w, h, list_ok ? "used" : "not a size, left alone");
        }
        if (lp && list_ok) hhs_store32(lp + 0x5c, hhs_f32_bits(sync_list_height(hhs_bits_f32(list_native), rows)));
    }
    if (kid_read) {   /* the N_Arrow parents sit at their native x, so the children carry the whole sideways move (zero offsets: the native x) */
        for (int i = 0; i < 4; i++) {
            const int sign = i < 2 ? -1 : 1;
            const int shift = dx || dy ? sync_arrow_kid_shift(dx, sign, sync_arrow_offset(grid_pitch(), arrow_half), arrow_half) : 0;
            if (k[i]) hhs_call_xy(c, GRID_SET_TRANSLATE, k[i], kid_native[i] + (float)shift, hhs_bits_f32(hhs_u32(k[i] + 0x70)));
        }
    }
}
/* The stock move path's sound: [part+0x18]->vtbl[0x98](sret, "mc_ItemSlide"), result ignored. Called on Sync's own stick moves only. */
static void play_move_sound(Ctx *c, uint64_t part) {
    const uint64_t obj = hhs_u64(part + 0x18);
    const uint64_t vt = plausible(obj) ? hhs_u64(obj) : 0;
    const uint64_t fn = plausible(vt) ? hhs_u64(vt + 0x98) : 0;
    uint64_t sp;
    const uint64_t buf = plausible(fn) ? hhs_scratch(c, &sp, 0x80) : 0;
    if (!buf) return;
    const uint64_t x8 = c->x[8];
    c->x[8] = buf;   /* the sret buffer */
    hhs_call_at5(c, fn, obj, g.move_sound, 0, 0, 0);
    c->x[8] = x8;
    hhs_scratch_end(c, sp);
}

/* ---- the Select icon: the right stick in the L drawer ----
   The game's per-pane text setter (PANE_SET_TEXT, main 0x439520) is called on the pane record GRID_FIND_PANE returns for the icon path, and only
   when its type bits say text pane (the same bits the game's own loop, 0x43b970, selects on). The descriptor comes from the game's own lookup
   (TEXT_FROM_LABEL) and its text pointer is into the game's message data: the setter keeps the pointer, it does not copy, so it is never scratch. */
/* the pane's text box: [[pane+8]+8] (the game's chain in 0x439520: 0x43b6b0 is `ldr x0,[x0,#8]`, then `ldr x21,[x0,#8]`) */
static uint64_t sync_icon_box(uint64_t pane) {
    const uint64_t o = hhs_u64(pane + 0x8);
    const uint64_t box = plausible(o) ? hhs_u64(o + 0x8) : 0;
    return plausible(box) ? box : 0;
}
/* the first code point of the text the pane holds now (the box's text pointer at +0xf0, its length at +0x124): memory reads only */
static uint32_t sync_icon_now(uint64_t pane) {
    const uint64_t box = plausible(pane) ? sync_icon_box(pane) : 0;
    if (!box) return SYNC_ICON_UNREADABLE;
    const uint64_t text = hhs_u64(box + 0xf0);
    if (text < 0x10000 || !hhs_u32(box + 0x124)) return SYNC_ICON_UNREADABLE;
    uint8_t b[4];
    for (int i = 0; i < 4; i++) b[i] = hhs_u8(text + (uint64_t)i);
    return sync_utf8_first(b, 4);
}
/* the Select icon's pane record in the outer layout: only a text pane with a readable text box, else 0 */
static uint64_t sync_icon_pane(Ctx *c, uint64_t outer) {
    if (!plausible(outer)) return 0;
    const uint64_t pane = hhs_call(c, GRID_FIND_PANE, outer, g.icon_path);
    return plausible(pane) && sync_pane_is_text(hhs_u32(pane + 0xa8)) && sync_icon_box(pane) ? pane : 0;
}
/* put the game message (file, label) into the pane with the game's per-pane setter. 1 when it was set. */
static uint32_t sync_icon_set(Ctx *c, uint64_t pane, uint64_t file, uint64_t label) {
    const uint64_t cell = hhs_u64(HHS_M(TEXT_MANAGER_CELL));
    const uint64_t holder = plausible(cell) ? hhs_u64(cell + 0x38) : 0;
    const uint64_t mgr = plausible(holder) ? hhs_u64(holder + 0xc8) : 0;
    if (!plausible(mgr)) return 0;
    uint64_t sp;
    const uint64_t s = hhs_scratch(c, &sp, 0x80);
    uint32_t ok = 0;
    if (s) {
        hhs_store64(s, file);
        hhs_store64(s + 0x8, label), hhs_store64(s + 0x10, 0);
        hhs_call(c, TEXT_DESC_INIT, s + 0x20, 0);
        const uint32_t rc = (uint32_t)hhs_call5(c, TEXT_FROM_LABEL, mgr, s + 0x20, s, s + 0x8, 0);
        const uint64_t text = hhs_u64(s + 0x20);
        const uint32_t len = hhs_u32(s + 0x28);
        if (rc == 0 && len && sync_text_outside(text, s - 0x10000, sp + 0x10000)) {   /* the message must be found, not empty and not in scratch */
            hhs_call5(c, PANE_SET_TEXT, pane, s + 0x20, 0, 0, 0);
            ok = 1;
        }
    }
    hhs_scratch_end(c, sp);
    return ok;
}
/* the L drawer's adjust, after the Select guide part is found: the right stick into its icon pane (the guide stays shown in every case) */
static void sync_select_icon(Ctx *c, uint64_t outer) {
    S.icon_layout = 0;
    const uint64_t pane = sync_icon_pane(c, outer);
    if (!pane || !sync_icon_set(c, pane, g.key_file, g.key_rs)) return;
    S.icon_layout = outer;
}
/* Each frame while the Select icon is set (called from the grid hook): read it back; set it again when it is another readable code point */
static void sync_icon_keep(Ctx *c) {
    const uint64_t outer = S.icon_layout;
    if (!outer || outer != S.outer_layout || !S.ui_layout || !sync_outer_usable(S.outer_layout, S.outer_for, S.outer_fresh, S.ui_layout)) return;
    const uint64_t pane = sync_icon_pane(c, outer);
    const uint32_t cp = pane ? sync_icon_now(pane) : SYNC_ICON_UNREADABLE;
    if (!sync_icon_stale(1, cp, SYNC_ICON_RS)) return;
    sync_icon_set(c, pane, g.key_file, g.key_rs);
}
/* ---- the A prompt: the Select guide's label reads "<its own text> / Equip" or "/ Unequip" for the tile under the cursor, and the A glyph
   follows the right-stick icon. The texts live in one guest block (g.pr_buf): +0 icon RS + A, +8 icon RS, label slots of 96 bytes at +32 (the
   game's own label), +128 (Equip), +224 (Unequip). The setter keeps the pointer, so it is always a pointer into that block or the game's data. */
#define PR_SLOT(k) (g.pr_buf + 32 + 96 * (uint64_t)(k))
static uint64_t sync_label_pane(Ctx *c, uint64_t outer) {
    if (!plausible(outer)) return 0;
    const uint64_t pane = hhs_call(c, GRID_FIND_PANE, outer, g.label_path);
    return plausible(pane) && sync_pane_is_text(hhs_u32(pane + 0xa8)) && sync_icon_box(pane) ? pane : 0;
}
static int sync_in_pr_buf(uint64_t p) { return g.pr_buf && p >= g.pr_buf && p < g.pr_buf + 512; }
static void sync_prompt_set(Ctx *c, uint64_t pane, uint64_t text, uint32_t len) {
    uint64_t sp;
    const uint64_t s = hhs_scratch(c, &sp, 0x40);
    if (s) {
        hhs_store64(s, text), hhs_store64(s + 8, len), hhs_store64(s + 0x10, ~0ull);
        hhs_call5(c, PANE_SET_TEXT, pane, s, 0, 0, 0);
    }
    hhs_scratch_end(c, sp);
}
static void sync_prompt_keep(Ctx *c) {
    const uint64_t outer = S.icon_layout;
    if (!outer || !g.pr_buf || outer != S.outer_layout || !S.ui_layout || !sync_outer_usable(S.outer_layout, S.outer_for, S.outer_fresh, S.ui_layout)) return;
    const uint64_t lp = sync_label_pane(c, outer), ip = sync_icon_pane(c, outer);
    if (!lp || !ip) return;
    const uint64_t lb = sync_icon_box(lp), ib = sync_icon_box(ip);
    if (!S.pr_len) {   /* the game's own label, saved once per open: from the box, or from slot 0 when the box still holds ours from an earlier open (same living layout) */
        const uint64_t t = hhs_u64(lb + 0xf0);
        const uint32_t n = hhs_u32(lb + 0x124);
        if (sync_in_pr_buf(t) && S.pr_orig_len) {
            S.pr_len = S.pr_orig_len;
            if (S.pr_open_lines < 6) { S.pr_open_lines++; hos_log("[armory-drawer] prompt: the box still held our text from an earlier open, the saved label is used (len %u)", S.pr_len); }
        } else {
            if (!n || n > 64 || t < 0x10000 || sync_in_pr_buf(t)) { if (S.pr_open_lines < 6) { S.pr_open_lines++; hos_log("[armory-drawer] prompt: the label is not readable, left as it is"); } return; }
            for (uint32_t i = 0; i < n; i++) {
                const uint8_t b = hhs_u8(t + i);
                hhs_store8(PR_SLOT(0) + i, b), hhs_store8(PR_SLOT(1) + i, b), hhs_store8(PR_SLOT(2) + i, b);
            }
            hhs_store8(PR_SLOT(0) + n, 0);
            for (uint32_t k = 1; k <= 2; k++) {
                const char *w = sync_a_label(k);
                uint32_t m = n;
                hhs_store8(PR_SLOT(k) + m++, ' '), hhs_store8(PR_SLOT(k) + m++, '/'), hhs_store8(PR_SLOT(k) + m++, ' ');
                for (const char *q = w; *q; q++) hhs_store8(PR_SLOT(k) + m++, (uint8_t)*q);
                hhs_store8(PR_SLOT(k) + m++, ' '), hhs_store8(PR_SLOT(k) + m++, ' '), hhs_store8(PR_SLOT(k) + m, 0);
            }
            S.pr_len = S.pr_orig_len = n;
            if (S.pr_open_lines < 6) { S.pr_open_lines++; hos_log("[armory-drawer] prompt: label saved (len %u)", n); }
        }
    }
    const uint32_t act = S.pr_want > 2 ? 0 : S.pr_want;
    if (!act && !S.pr_have && !sync_in_pr_buf(hhs_u64(lb + 0xf0))) return;   /* nothing written yet, nothing wanted, and the box does not hold ours from before */
    const uint32_t llen = act ? S.pr_len + 3 + (uint32_t)strlen(sync_a_label(act)) + 2 : S.pr_len;
    const uint64_t lwant = PR_SLOT(act), iwant = g.pr_buf + (act ? 0 : 8);
    const uint32_t ilen = act ? 6 : 3;
    /* as Quicker Boots Swap does: the icon first, then the label; the label's box is read back after each write, and the answer is logged (own cap) */
    if (hhs_u64(ib + 0xf0) != iwant || hhs_u32(ib + 0x124) != ilen) sync_prompt_set(c, ip, iwant, ilen);
    if (hhs_u64(lb + 0xf0) != lwant || hhs_u32(lb + 0x124) != llen) {
        sync_prompt_set(c, lp, lwant, llen);
        if (S.pr_open_lines < 6) {
            S.pr_open_lines++;
            hos_log("[armory-drawer] prompt: label set to %s, read back %s (%u of 6 this open)", act == SYNC_A_EQUIP ? "Equip" : act == SYNC_A_UNEQUIP ? "Unequip" : "the game's own",
                    hhs_u64(lb + 0xf0) == lwant && hhs_u32(lb + 0x124) == llen ? "ours" : "NOT ours", S.pr_open_lines);
        }
    }
    if (S.pr_have != act + 1) {
        S.pr_have = act + 1;
        if (S.pr_open_lines < 6) { S.pr_open_lines++; hos_log("[armory-drawer] prompt set (have %u)", S.pr_have); }
    }
}

/* The L close, on the same living layout only: the layout's own icon back by the same call and read back. 1: the guide's visibility may be
   restored; 0: the left stick could not be confirmed, so the guide was hidden and stays hidden (never the wrong stick in the R drawer). */
static uint32_t sync_select_icon_restore(Ctx *c, uint64_t outer, uint64_t guide) {
    const uint64_t was = S.icon_layout;
    S.icon_layout = 0;
    if (!was) return 1;
    if (!outer || outer != was) { S.pr_len = S.pr_have = 0; return 1; }   /* not the layout the icon was set on (it may be freed): nothing is written */
    {   /* the label back to the layout's own message when it holds ours */
        const uint64_t lp = sync_label_pane(c, outer), lb = lp ? sync_icon_box(lp) : 0;
        if (lb && sync_in_pr_buf(hhs_u64(lb + 0xf0))) sync_icon_set(c, lp, g.lay_file, g.lay_label);
        S.pr_len = S.pr_have = 0;
    }
    const uint64_t pane = sync_icon_pane(c, outer);
    uint32_t cp = SYNC_ICON_UNREADABLE;
    if (pane) {
        if (sync_icon_set(c, pane, g.lay_file, g.lay_icon)) cp = sync_icon_now(pane);
        if (!sync_icon_restored(cp) && sync_icon_set(c, pane, g.key_file, g.key_ls)) cp = sync_icon_now(pane);
    }
    if (sync_icon_restored(cp)) return 1;
    if (guide) hhs_call(c, GRID_SET_VISIBLE, guide, 0);
    return 0;
}

/* Each record holds a pane and its original Y or visibility; the layout is noted so R1 only restores values on the same
   living layout. adjust: the item name lowered by sync_name_drop (0 at the R drawer's own place), the sort window, the Sort guide part and the list's scroll bar hidden (Select and Back stay;
   the scroll bar is a part of the list layout itself, so it is hidden from the first frame; the R drawer is never adjusted). */
static void sync_ui(Ctx *c, uint64_t layout, int adjust, uint32_t rows) {   /* rows: this open's row count, never a remembered one */
    int first = 0;   /* a repeat on the same layout only adds the sort window and guide parts when the outer layout was unknown the first time */
    const uint64_t outer = sync_outer_usable(S.outer_layout, S.outer_for, S.outer_fresh, layout) ? S.outer_layout : 0;   /* never a screen's from before: it may be freed */
    if (adjust) {
        if (S.ui_layout == layout) {
            if (S.ui[1].pane || !outer) return;
            first = 1;
        }
        S.ui_layout = layout;
    } else {
        if (S.ui_layout != layout) return;
        S.ui_layout = 0;
    }
    for (int i = first; i < 3 + SYNC_GUIDE_COUNT; i++) {
        uint64_t p;
        const int bar = i == 2 + SYNC_GUIDE_COUNT;   /* the scroll bar belongs to the list layout, not the outer one */
        if (adjust) {
            if (bar && first) continue;   /* already recorded (hidden) on the first pass */
            const uint64_t owner = i == 0 || bar ? layout : outer;
            p = (i == 0 || bar ? owner : plausible(owner) ? owner : 0) ? hhs_call(c, GRID_FIND_PANE, owner, i == 0 ? g.text_pane : bar ? g.scroll_pane : i == 1 ? g.sort_pane : g.sort_guide[i - 2]) : 0;
            S.ui[i].pane = p;
            if (!p) continue;
            if (i) {
                if (!bar) S.outer_for = layout, S.outer_fresh = 0;   /* the outer layout just worked with this list layout */
                S.ui[i].value = hhs_u32(p + 0xa8) & 1;
                if (i == 2) sync_select_icon(c, outer);   /* the Select guide: the right stick; the guide is shown in every case */
                hhs_call(c, GRID_SET_VISIBLE, p, sync_guide_visible(i - 2));
                continue;
            }
            S.ui[i].value = hhs_u32(p + 0x70);
        } else {
            p = S.ui[i].pane;
            if (!p) continue;
            if (i) {
                if (i == 2 && S.icon_layout && !sync_select_icon_restore(c, outer, p)) continue;
                hhs_call(c, GRID_SET_VISIBLE, p, S.ui[i].value);
                continue;
            }
        }
        float y = hhs_bits_f32(S.ui[i].value);
        if (adjust) {
            y -= (float)sync_name_drop(rows);
            static uint32_t caption_lines;   /* its own small cap, apart from the drawer's */
            if (caption_lines < 40) {   /* the numbers of the caption place, for a play test's check */
                caption_lines++;
                hos_log("[armory-drawer] caption: %u rows, native y %.1f, drop %d, set y %.1f", rows, hhs_bits_f32(S.ui[0].value), sync_name_drop(rows), y);
            }
        }
        hhs_call_xy(c, GRID_SET_TRANSLATE, p, hhs_bits_f32(hhs_u32(p + 0x6c)), y);
    }
}

static uint32_t sync_refreshing;   /* set around Sync's own caption refresh (select_slot), to tell its caller from the game's */

/* the pad object the stick axes come from; its held word is at +0x114 (the game's update 0x36A220 reads and writes both on its x19) */
static uint64_t sync_pad(void) {
    const uint64_t pad_cell = hhs_u64(HHS_M(GRID_PAD_CELL));
    const uint64_t pad = plausible(pad_cell) ? hhs_u64(pad_cell + 0xc0) : 0;
    return plausible(pad) ? pad : 0;
}
/* the direction held right now: D-pad, then the left stick, then the right (sync_direction). Pad memory only. */
static uint32_t stick_dir_now(void) {
    const uint64_t pad = sync_pad();
    if (!pad) return 0;
    return sync_direction(hhs_u32(pad + 0x114), hhs_bits_f32(hhs_u32(pad + 0x120)), hhs_bits_f32(hhs_u32(pad + 0x124)),
                          hhs_bits_f32(hhs_u32(pad + 0x128)), hhs_bits_f32(hhs_u32(pad + 0x12c)));
}

static SyncRepeat sync_rep;
/* the stock grid update's own hold timing (0x33C9270): the timer takes the frame value [[0x84eb4b20] + 0x10]; the first delay and the rate are the bytes
   [slide + 0x56] / [slide + 0x57] converted to float, compared with that timer. The same values and units are used here, so the repeat is the game's;
   they are logged once (the unit is not proven statically). */
static int sync_repeat_now(uint64_t slide, uint32_t dir) {
    const uint64_t tc = hhs_u64(HHS_M(0x4E94B20));
    float dt = 0.0f;
    if (plausible(tc)) dt = hhs_bits_f32(hhs_u32(tc + 0x10));
    const float delay = (float)hhs_u8(slide + 0x56), rate = (float)hhs_u8(slide + 0x57);
    static uint32_t logged;
    if (dir && !logged) {
        logged = 1;
        char t[120];
        snprintf(t, sizeof t, "[armory-drawer] repeat timing (game's own): delay %.0f rate %.0f dt %.5f", (double)delay, (double)rate, (double)dt);
        extra_log(t);
    }
    return sync_repeat_step(&sync_rep, dir, dt, delay, rate);
}

/* the pause screen's sound emitter [[pl+0x198]+8] (as the boots mod finds it), 0 when the pause screen is not found */
static uint64_t pause_emitter(void) {
    const uint64_t mgr = hhs_u64(HHS_M(0x4e84518)), arr = plausible(mgr) ? hhs_u64(mgr + 0x10) : 0;
    const uint32_t cnt = plausible(mgr) ? hhs_u32(mgr + 8) : 0;
    uint64_t pl = 0;
    for (uint32_t i = 0; plausible(arr) && i < cnt && i < 256; i++) {
        const uint64_t o = hhs_u64(arr + 8ull * i);
        if (plausible(o) && hhs_u64(o) == HHS_M(0x4bebaa8)) { pl = o; break; }
    }
    const uint64_t pc = pl ? hhs_u64(pl + 0x198) : 0, pe = plausible(pc) ? hhs_u64(pc + 8) : 0;
    return plausible(pe) ? pe : 0;
}
/* An Equipment-screen sound on the pause emitter E (the technique of Quicker Boots Swap and Masquerade): u32 [E+0x180] = the kind, u32 [E+0x184] =
   the state before the press (1 equip, 2 unequip), posted once through 0xAA65D0 with x8 at a scratch buffer. E sleeps while bit 1 of byte [E+0x18]
   is set: cleared for the post and put back. 1 = posted. */
static int equip_sound(Ctx *c, uint32_t kind, uint32_t before) {
    static uint64_t nm;
    if (!nm) nm = hhs_guest_copy("button_decide_EquipmentMenu_Impl");
    const uint64_t pe = pause_emitter();
    if (!nm || !pe) return 0;
    uint64_t sp0;
    const uint64_t buf = hhs_scratch(c, &sp0, 0x40);
    if (!buf) { hhs_scratch_end(c, sp0); return 0; }
    hhs_store32(pe + 0x180, kind);
    hhs_store32(pe + 0x184, before);
    const uint64_t x8 = c->x[8];
    c->x[8] = buf;
    const uint8_t f0 = hhs_u8(pe + 0x18);
    if (f0 & 2) hhs_store8(pe + 0x18, (uint8_t)(f0 & ~2));
    hhs_call_at5(c, HHS_M(EMITTER_POST), pe, nm, 0, 0, 0);
    if (f0 & 2) hhs_store8(pe + 0x18, (uint8_t)(hhs_u8(pe + 0x18) | 2));
    c->x[8] = x8;
    hhs_scratch_end(c, sp0);
    return 1;
}

/* The drawer's own emitter [[[screen+0x18]+0x198]+8] (the one the game's choose and close sounds post on; the boots and mask mods put it to sleep
   the same way) sleeps while the item's own Equipment sound is the one to hear; woken by drawer_wake() after the close and at the next open. */
static void drawer_sleep(uint64_t screen) {
    const uint64_t dl = plausible(screen) ? hhs_u64(screen + 0x18) : 0, de = plausible(dl) ? hhs_u64(dl + 0x198) : 0, dd = plausible(de) ? hhs_u64(de + 8) : 0;
    if (!plausible(dd)) return;
    const uint8_t f = hhs_u8(dd + 0x18);
    if (!(f & 2)) { hhs_store8(dd + 0x18, (uint8_t)(f | 2)); S.slept = dd; }
    if (S.slept == dd) S.slept_at = (uint64_t)hos_now_ns();
}
static void drawer_wake(void) {
    if (!S.slept) return;
    if (plausible(S.slept)) { const uint8_t f = hhs_u8(S.slept + 0x18); if (f & 2) hhs_store8(S.slept + 0x18, (uint8_t)(f & ~2)); }   /* only if the bit is still set (ours) */
    S.slept = 0, S.slept_at = 0;
}

/* The A press in the L drawer (call hook at 0x36A1D4, the controller update 0x36A220 run for every pad). The game's own update runs first;
   then, while Sync's drawer is open (or an A it hid is still held), A (bit 0 of the held word at +0x114) is taken out of EVERY pad's words
   (+0x114 held, +0x08 pressed, +0x0C released, +0x10 repeat; +0x139 bit 0 is the update's early exit) so the game never sees it, whatever
   order the pads update in. The press edge is taken from any pad (one press seen by two pads in a frame is one A, sync_a_edge_ok) and noted
   for the grid update. The hidden state ends when sync_pad()'s pad shows A up (before the early returns), or, with the drawer closed, when
   no pad has shown A for 0.5 s (sync_a_stuck_clear): a pad that stops updating cannot hold A hidden. An A and an L release in the same
   frame are accepted as they come: the release closes after the A (a_this_open), which is the intended outcome. */
void hhs_sync_input(Ctx *c) {
    const uint64_t ctl = c->x[0];
    const uint32_t prev = plausible(ctl) ? hhs_u32(ctl + 0x114) : 0;
    f_8038a220(c);
    if (!plausible(ctl) || !sync_on()) return;
    const uint64_t now = (uint64_t)hos_now_ns();
    const uint32_t held = hhs_u32(ctl + 0x114);
    static SyncPadA pad_a;
    const uint32_t pad_edge = sync_pad_a_edge(&pad_a, ctl, held);   /* the raw bit, before anything is stripped */
    if (S.drawer_open && detect_armory()) S.l_last = now;
    if (sync_wake_due(S.slept != 0, now, S.slept_at, SYNC_WAKE_NS)) drawer_wake();
    const int live = (int)sync_strip_live(S.drawer_open, S.mode != 0, S.armory_screen != 0, S.open_order != 0, now, S.l_last, SYNC_DRAWER_L_NS);
    if (S.drawer_open && !live) S.drawer_open = 0;   /* L let go for the window: closed (cancel, or the game closed it) */
    const uint64_t last_before = S.a_last;
    sync_a_seen(held, now, &S.a_last, SYNC_A_STUCK_NS);
    if (S.a_hidden) {
        if (ctl == sync_pad() && !(held & 1)) S.a_hidden = 0;   /* the composite pad shows A up, whichever pad pressed it */
        else if (sync_a_stuck_clear((uint32_t)live, S.a_hidden, now, S.a_last, SYNC_A_STUCK_NS)) S.a_hidden = 0;
    }
    if (hhs_u8(ctl + 0x139) & 1) return;
    if (live && sync_a_edge_take(pad_edge, now, last_before, SYNC_A_DEDUPE_NS)) {
        S.a_edge = 1, S.a_hidden = 1, S.a_ctl = ctl;
        static uint32_t n_apress;   /* its own cap: the shared prompt counter used to eat these lines */
        if (n_apress < 8) { n_apress++; hos_log("[armory-drawer] A pressed: hidden from the game (%u of 8)", n_apress); }
    }
    if (live && (held & 1)) S.a_hidden = 1;   /* A held while the drawer is open is never the game's */
    uint32_t out = held;
    if ((live || S.a_hidden) && (held & 1)) out = held & ~1u;
    if (out != held) {
        hhs_store32(ctl + 0x114, out);
        hhs_store32(ctl + 0x08, out & ~prev);
        hhs_store32(ctl + 0x0C, prev & ~out);
        hhs_store32(ctl + 0x10, hhs_u32(ctl + 0x10) & ~(held & ~out));
    }
}

void hhs_sync_array(Ctx *c) {
    if (!sync_on()) { f_80a8f690(c); return; }
    const uint64_t lr = c->x[30], screen = c->x[19];
    if (lr == HHS_M(OPEN_ARRAY_LR)) {   /* grid_open_array */
        S.open_order = S.build_order;
        S.equipped = 0;   /* the worn bits of an earlier open (or from before an unequip outside the drawer): read again at the first gear setup */
        S.direction = S.marker = S.notice = 0;
        S.a_this_open = S.a_edge = S.pr_want = S.pr_have = S.pr_len = S.pr_open_lines = 0;
        drawer_wake();
        S.a_hidden = 0;   /* a stale hidden of an earlier open never blocks this open's first press (it only strips A)  */
        sync_repeat_reset(&sync_rep);
        S.pre_set = 0, S.look_lines = 0;
        S.close_ours = 0, S.close_puts_on = 1;   /* a stale close state never crosses an open */
        S.native_list = 0;
        S.place_state = 0;
        if (S.mode) {
            const uint64_t slide = hhs_u64(screen + 0x68);
            if (slide) S.native_list = hhs_u64(slide + 0x30);
        } else if (S.layout) {
            const uint64_t was = S.layout;
            S.layout = 0;
            if (hhs_u64(screen + 0x20) == was) {   /* back on the layout an Armory opening arranged: native places again */
                sync_ui(c, was, 0, 0);
                position_cursor(c, hhs_u64(screen + 0x20), 0, 0, 0);
            }
        }
        S.armory_screen = 0, S.cursor_moved = 0, S.open_gear = 0;   /* grid_open_resume */
        S.drawer_open = 0;
        if (S.mode) {
            S.open_gear = S.build_gear;
            S.armory_screen = screen;
            S.drawer_open = 1, S.l_last = (uint64_t)hos_now_ns();
            c->x[1] = 1;
        }
        f_80a8f690(c);
        return;
    }
    /* 0x33C8F50 keeps its caller's LR at [x29 + 8]: only the navigation caller follows a real change of cursor position */
    if (lr == HHS_M(NAME_ARRAY_LR) && screen == S.armory_screen &&
        (hhs_u64(c->x[29] + 8) & 0x0000ffffffffffffULL) == HHS_M(NAV_NAME_LR))
        S.cursor_moved = 1;
    if (lr == HHS_M(NAME_ARRAY_LR) && screen == S.armory_screen && S.armory_screen && S.mode) {   /* the stock caption refresh: x20 its tile */
        const int nav = (hhs_u64(c->x[29] + 8) & 0x0000ffffffffffffULL) == HHS_M(NAV_NAME_LR);
        const uint32_t from = (uint32_t)c->x[20];
        int redirected = 0;
        /* An open's first frames (no grid update has passed yet): the stock picks list index 0 and every refresh, the open's own and
           the stock update's, would caption it for ~130 ms. They are pointed at the opening tile instead (x20 as above). The list is
           the one S.open_order describes (set at this open, after the build), and sync_first_caption takes only a tile below its
           count. A held stick direction on the navigation caller is a real move and is left to the game. */
        if (!S.marker && !sync_refreshing && S.open_order && (!nav || !stick_dir_now())) {
            const uint32_t count = order_count(S.open_order);
            uint64_t sp2;
            const uint64_t s2 = count ? hhs_scratch(c, &sp2, 0x80) : 0;
            if (s2) {
                const uint32_t tile = open_tile(S.open_order, count, read_current_equipment(c, s2));
                const uint32_t to = sync_first_caption(1, from, tile, count);
                if (to != from) { c->x[20] = to; redirected = 1; }
            }
            if (count) hhs_scratch_end(c, sp2);
        }
    }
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
    if (row < 0 || row >= 8 || (uint32_t)(row >= 5) != kind) return;   /* a sword or a shield only: never a tunic row */
    hhs_store64(s + 0x20, g.name[row]);
    hhs_call5(c, SYNC_NATIVE_CLEAR, pouch, s + 0x20, 0, 0, 0);
    extra_log("[armory-sync] native unequip requested");
}

/* A on the tile under the cursor, at once: Unequip through the game's native clear, Equip through the owned check, equip by name and the
   equip event, the same calls the release used. The pouch is the object the game passes to those functions (the equip probe logs
   obj=pouch for it; hhs_sync_assign checks the same once more at run time). s: 0x80 scratch bytes. */
/* The pouch proof: the object the game passes to its own list filter (0x596AF0 at call site 0xA6E1E4, x0, run for every entry of every list
   build in Sync mode, so during the open) and to the close assign (x0) is the pouch the A action uses. pouch_ok is set on equality only. */
static void prove_pouch(uint64_t obj, const char *where) {
    S.pouch_ok = plausible(obj) && obj == hhs_u64(hhs_u64(HHS_M(POUCH_CELL)));
    const uint32_t bit = S.pouch_ok ? 1u : 2u;
    if (!(S.pouch_lines & bit)) {
        S.pouch_lines |= bit;
        hos_log(S.pouch_ok ? "[armory-drawer] pouch proof (%s): the game's object is the pouch the A action uses"
                           : "[armory-drawer] pouch proof FAILED (%s): the game's object differs from the pouch cell: A does nothing", where);
    }
}

/* 1: the A did something; 0: it was refused (it then does not count as an A this open, so the release still acts as before) */
static uint32_t sync_do_a(Ctx *c, uint64_t s, uint32_t code, uint32_t act) {
    const uint64_t pouch = hhs_u64(hhs_u64(HHS_M(POUCH_CELL)));
    const int row = (int)code - 1;
    if (!S.pouch_ok) {
        if (!(S.pouch_lines & 4u)) { S.pouch_lines |= 4u; extra_log("[armory-drawer] A: the pouch is not proven the game's own: nothing done"); }
        return 0;
    }
    if (!plausible(pouch) || row < 0 || row >= ARMORY_ROWS) return 0;
    if (act == SYNC_A_UNEQUIP) {
        if (row >= 8) return 0;   /* a tunic is never taken off */
        clear_equipped(c, s, pouch, row >= 5);
        equip_sound(c, sync_sound_kind(row, 1), sync_sound_state(1));   /* what the Equipment screen plays when the Unequip mod takes an item off */
        extra_log("[armory-drawer] A: unequip");
        return 1;
    }
    if (!((S.open_gear & S.build_gear) >> row & 1)) { extra_log("[armory-drawer] A: not equipped, not obtained"); return 0; }
    hhs_store64(s + 0x20, s + 0x2c);
    hhs_store32(s + 0x28, 0x40);
    hhs_store8(s + 0x6b, 0);
    const char *nm = armory_table[row].name;
    for (size_t i = 0; i <= strlen(nm); i++) hhs_store8(s + 0x2c + i, (uint8_t)nm[i]);
    if ((int32_t)(uint32_t)hhs_call5(c, OWNED_COUNT, pouch, s + 0x20, 1, 0, 0) >= 1) {
        hhs_call5(c, NATIVE_EQUIP_NAME, pouch, s + 0x20, 3, 0, 0);
        /* no NATIVE_EQUIP_EVENT here the event is fired once, at the close (bounce_slots), as a plain release does after its equip-by-name */
        sync_last_put_on[sync_open_child & 1] = code;   /* the last item put on */
        equip_sound(c, sync_sound_kind(row, 0), sync_sound_state(0));
        extra_log("[armory-drawer] A: equip");
        return 1;
    }
    extra_log("[armory-drawer] A: not equipped, not obtained");
    return 0;
}

void hhs_sync_assign(Ctx *c) {
    const uint64_t screen = c->x[19];
    S.close_ours = 0;
    S.close_puts_on = 1;   /* a close whose assign is not ours (or an open's) keeps the game's own animation and looks */
    if (!sync_on() || screen != S.armory_screen || !S.armory_screen) { f_81231c00(c); return; }
    if (c->x[30] != HHS_M(CLOSE_ASSIGN_LR)) { extra_log("[armory-drawer] blocked open assignment"); return; }
    S.close_ours = 1;
    S.drawer_open = 0;   /* the close: A is the game's again from here (a held, hidden A still ends by its own rules) */
    prove_pouch(c->x[0], "close assign");   /* before any early return below, so every close re-proves the pouch */
    S.pouch_ok = 0;   /* ... and the proof is used up: the next open proves afresh at its list build (never cleared between that and the grid) */
    /* The close function compares the R item it read before the drawer (w20) with its aimed tile's value (the local at [x29+0x1c],
       stored at 0x33C9A2C / 0x33C9A84 from w25, read at 0x33C9BB4 and written nowhere between this call at 0x33C9AB4 and there) and
       on a difference plays mc_ChangeItem, the double pop (0x33C9BB8 cmp w20, w8; 0x33C9BBC b.eq to the plain close). An L drawer tile
       never equals the R item, so it always did. The local is set to w20 unless the worn gear really changes. */
    uint32_t changed = 0;
    /* the native before-close handler excludes cancels and empty names before this call; a cursor change is required too */
    const uint32_t moved = S.cursor_moved;
    S.cursor_moved = 0;
    if (sync_release_closes_only(S.a_this_open)) {   /* an A acted this open: the release only closes (the cursor's tile is not put on) */
        S.a_this_open = 0;
        extra_log("[armory-drawer] close after A: no equipment change at release");
        S.close_puts_on = 0;   /* the close's assign animation and the cursor tile's light brown are skipped: the tiles stay as they are */
        drawer_wake();   /* the A press slept the drawer's emitter: the close pop (always single) is heard */
        { static uint32_t tl4; if (tl4 < 12) { tl4++; hos_log("[armory-drawer] close pop: single (after A)"); } }
        hhs_store32(c->x[29] + 0x1c, (uint32_t)c->x[20]);
        return;
    }
    if (!moved) {
        extra_log("[armory-drawer] neutral close: no equipment change");
        S.close_puts_on = 0;   /* no change: no choose animation, the tiles keep their looks (an unworn opening tile stays neutral) */
        hhs_store32(c->x[29] + 0x1c, (uint32_t)c->x[20]);
        return;
    }
    const uint64_t pouch = c->x[0];
    const uint32_t age = (uint32_t)c->x[1];   /* current age, passed by the native handler */
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x80);
    int done = 0;
    const uint32_t worn = s ? read_current_equipment(c, s) : 0;   /* before anything is equipped (uses s + 0x30..0x47) */
    int chosen_row = -1;
    uint32_t chosen = 0;
    if (s && plausible(pouch) && S.open_order == S.build_order) {
        const uint64_t slide = hhs_u64(screen + 0x68);
        const uint32_t sel = slide ? hhs_u32(slide + 0x4c) : SYNC_MAX_TILES;
        const uint32_t code = sel < SYNC_MAX_TILES ? nibble(S.open_order, sel) : 0;
        if (code) {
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
                    chosen = code;
                    chosen_row = row;
                } else {
                    extra_log("[armory-drawer] not equipped: not obtained");
                    done = 2;
                }
            }
        }
    }
    if (!done) extra_log("[armory-drawer] rejected equipment selection");
    const uint32_t gear_changed = sync_gear_changed(worn, chosen, chosen_row);
    if (gear_changed && chosen) sync_last_put_on[sync_open_child & 1] = chosen;   /* the last item put on */
    /* a plain release that changes gear: the item's equip sound with the single drawer-close pop (the user dropped the double pop) */
    if (sync_release_item_sound(0, gear_changed)) { equip_sound(c, sync_sound_kind(chosen_row, 0), sync_sound_state(0)); }
    S.close_puts_on = sync_close_plays_assign(0, 1, done == 1);
    { static uint32_t tl5; if (tl5 < 12) { tl5++; hos_log("[armory-drawer] close pop: single (plain release)"); } }
    hhs_store32(c->x[29] + 0x1c, sync_close_local(0, hhs_u32(c->x[29] + 0x1c), (uint32_t)c->x[20]));
    hhs_scratch_end(c, sp0);
}

/* the slot's icon part as an equipment frame (Armory) or put back as the stock item slot */
static void style_icon(Ctx *c, uint64_t slot, int equipment, int row) {   /* row: the gear table row of an equipment tile, else -1 */
    const uint64_t a = hhs_u64(slot + 0x20);
    if (!plausible(a)) return;
    const uint64_t lay = hhs_u64(a + GRID_PART_LAYOUT);
    if (!plausible(lay) || hhs_u16(lay + 0x13c) != 23) return;
    const uint64_t root = hhs_u64(lay + 0x100);
    if (!root) return;
    hhs_call(c, GRID_SET_VISIBLE, root + 0xd10, 1);   /* a stock slot can reuse a button that drew an Armory tile */
    if (equipment) {   /* the per-item offsets the game gives a pooled button (panes 1, 2 and 18: the Megaton Hammer moves 1 and 2, every item its own 18) back to plain */
        const uint64_t q[3] = {root + 0xb0, root + 0x160, root + 0xc60};
        for (int i = 0; i < 3; i++) {
            if (hhs_u32(q[i] + 0x6c) || hhs_u32(q[i] + 0x70)) hhs_call_xy(c, GRID_SET_TRANSLATE, q[i], 0.0f, 0.0f);
            if (hhs_bits_f32(hhs_u32(q[i] + 0x60)) != 1.0f || hhs_bits_f32(hhs_u32(q[i] + 0x64)) != 1.0f) hhs_call_xy(c, GRID_SET_SCALE, q[i], 1.0f, 1.0f);
        }
    }
    const SyncIcon ic = sync_icon(equipment ? row : -1);   /* the size, offset and turn of this gear (the stock slot: 100%, none) */
    const float sc = equipment ? GRID_ICON_SCALE : 1.0f, e = (float)ic.pct / 100.0f;
    /* the pane's Z turn (radians, + counterclockwise) is its local field +0x68, between scale (+0x60) and translate (+0x6c), read by the
       transform builder (main+0x152C040); a scale change through the setter marks the pane changed, so the angle is stored first
       and the scale nudged */
    const float turn = sync_icon_radians(ic.rot);
    if (hhs_u32(root + 0xd10 + 0x68) != hhs_f32_bits(turn)) {
        hhs_store32(root + 0xd10 + 0x68, hhs_f32_bits(turn));
        hhs_call_xy(c, GRID_SET_SCALE, root + 0xd10, sc * e + 1.0f, sc * e);
    }
    hhs_call_xy(c, GRID_SET_SCALE, root + 0xd10, sc * e, sc * e);   /* Pa_ReplaceIcon_00, 19 * 0xb0 */
    hhs_call_xy(c, GRID_SET_TRANSLATE, root + 0xd10, (equipment ? GRID_ICON_X : 0.0f) + (float)ic.dx, (equipment ? GRID_ICON_Y : 0.0f) - (float)ic.dy);
    if (!equipment) hhs_call(c, GRID_SET_VISIBLE, root + 0x630, 0);
}

static uint64_t icon_root(uint64_t slot) {   /* the slot's PaItemBtn_00 root, or 0 */
    const uint64_t a = hhs_u64(slot + 0x20);
    if (!plausible(a)) return 0;
    const uint64_t lay = hhs_u64(a + GRID_PART_LAYOUT);
    if (!plausible(lay) || hhs_u16(lay + 0x13c) != 23) return 0;
    return hhs_u64(lay + 0x100);
}

/* The display index of the slot being set up, or -1. At the hooked call the caller's index object (x20 at the function's
   entry, main+0x33CA110) is gone: the function overwrites x20 with the item value (w20 = w22 at main+0x33CA234/248) before
   the call, so c->x[20] is a small integer, not a pointer. The slot is matched against the slide list's slots by its layout
   (the grid update resolves a slot's layout as slot+0xa0 -> +0x80; here it is slot+0x20 -> +0x80), only when this very list
   is the open list and the getter returns a slot for every index below the count (the same guards as hhs_sync_grid). */
static int slot_display_index(Ctx *c, uint64_t slot) {
    const uint64_t a = hhs_u64(slot + 0x20);
    const uint64_t my = plausible(a) ? hhs_u64(a + GRID_PART_LAYOUT) : 0;
    if (!plausible(my) || !S.armory_screen || !S.native_list) return -1;
    const uint64_t slide = hhs_u64(S.armory_screen + 0x68);
    const uint64_t list = plausible(slide) ? hhs_u64(slide + 0x30) : 0;
    if (!plausible(list) || list != S.native_list) return -1;
    const uint32_t count = hhs_u32(list + 0x124);
    if (count - 1 > SYNC_MAX_TILES - 1) return -1;
    int found = -1;
    for (uint32_t k = 0; k < count; k++) {
        const uint64_t gs = hhs_call(c, GRID_SLOT_AT, list, k);
        if (!gs) continue;   /* not made yet: the slot being set up may still be at another index */
        const uint64_t p = hhs_u64(gs + 0xa0);
        if (plausible(p) && hhs_u64(p + GRID_PART_LAYOUT) == my) found = (int)k;
    }
    return found;
}

void hhs_sync_slot_icon(Ctx *c) {
    const uint64_t slot = c->x[0];
    if (!sync_on() || !S.mode) {   /* stock slot setup first, so its binding and animations stay native */
        f_80a95ef0(c);
        style_icon(c, slot, 0, -1);
        return;
    }
    const uint64_t name_obj = c->x[1];
    uint64_t saved[4];
    for (int i = 0; i < 4; i++) saved[i] = c->x[i];
    uint32_t code = 0;
    const int k = slot_display_index(c, slot);
    if (k >= 0) code = nibble(S.build_order, (uint32_t)k);
    for (int i = 0; i < 4; i++) c->x[i] = saved[i];
    c->x[2] = 0xffffffffu;   /* -1 skips the item-only texture helper: no item texture is queued for this slot */
    f_80a95ef0(c);
    if (code) {   /* gear (or tunic) tile: pane 9 (+0x630, the dark marker) stays hidden; the worn bits are still read for the light brown tile */
        const uint64_t groot = icon_root(slot);
        if (groot) {
            if (!S.equipped) {
                uint64_t sp1;
                const uint64_t t = hhs_scratch(c, &sp1, 0x80);
                S.equipped = read_current_equipment(c, t);
                hhs_scratch_end(c, sp1);
            }
            hhs_call(c, GRID_SET_VISIBLE, groot + 0x630, 0);
            hhs_call(c, GRID_SET_VISIBLE, groot + 0xdc0, 0);   /* pane 20, the amiibo mark: no gear tile is an amiibo item */
        }
    }
    const int row = gear_row(hhs_u64(name_obj));
    if (row < 0) return;
    style_icon(c, slot, 1, row);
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
static uint32_t read_current_equipment(Ctx *c, uint64_t s) {   /* the PlayerStatus members the HUD reads (sword, shield, tunic), as row bits */
    uint32_t bits = 0;
    const uint64_t cell = hhs_u64(HHS_M(GAME_DATA_CELL));
    if (!plausible(cell)) return 0;
    const uint64_t gd = hhs_u64(cell);
    if (!plausible(gd)) return 0;
    hhs_store64(s + 0x30, 0), hhs_store64(s + 0x38, 0);
    if (!(hhs_call5(c, GRID_FIND_STRUCT, gd, s + 0x30, PARENT_HASH, 0, 0) & 1)) return 0;
    static const uint64_t members[3] = {SWORD_MEMBER, SHIELD_MEMBER, ARMOR_MEMBER};
    for (int k = 0; k < 3; k++) {
        hhs_store64(s + 0x40, 0);
        if (!(hhs_call5(c, GRID_READ_EQUIPPED, gd, s + 0x40, s + 0x30, members[k], 0) & 1)) continue;
        const int row = gear_row(hhs_u64(s + 0x40));
        if (row >= 0) bits |= 1u << row;
    }
    return bits;
}

typedef struct { uint64_t part, slide; uint32_t count, sel; uint64_t order; } Grid;

static void select_slot(Ctx *c, uint64_t s, Grid *gr, uint32_t target) {
    hhs_store32(gr->slide + 0x4c, target);
    hhs_call5(c, GRID_MOVE_HIGHLIGHT, gr->part, gr->sel, target, 0, 0);
    gr->sel = target;
    sync_refreshing = 1;
    hhs_call(c, GRID_REFRESH_NAME, gr->part, gr->sel);
    sync_refreshing = 0;
}
/* the remembered row, on its worn item when listed, else the first tile */
static void restore_row(Ctx *c, uint64_t s, Grid *gr) {
    const uint32_t tile = open_tile(gr->order, gr->count, S.equipped);
    const uint32_t target = tile < gr->count ? tile : gr->sel;
    if (target != gr->sel) select_slot(c, s, gr, target);
}

/* Entry hook, the native shortcut part cursor update (x0 = the part): on the Armory screen the two equipment rows are placed
   and navigated here and 1 is returned (the stock update does not run); 0: the stock update runs as it was. */
static int sync_grid_inner(Ctx *c);
/* A frame the grid update does not take over (its gate has not passed): the stock update runs here, then the cursor and caption are put on
   the opening tile (Decision 13). Reads memory only
   (the open list is compared by its pointer; no list function is called). 1: handled (the stock update already ran). */
static int pre_gate(Ctx *c, uint64_t part) {
    if (!sync_on() || !S.mode || !S.armory_screen || part != S.armory_screen || !S.open_order) return 0;
    /* Only the current open is acted on: its first frames (before a grid update has passed). A close that Sync never sees (B)
       leaves the screen state set and the part may keep ticking: after a passed update nothing is recorded for a list that may
       be gone, so the recorded panes and caption are dropped, not touched. */
    if (S.marker) return 0;
    const uint64_t slide = hhs_u64(part + 0x68);
    if (!plausible(slide)) return 0;
    call_native(c, 0x33C9270);   /* the original of this hook (a64_lookup gives the original of a hooked function) */
    if (!S.marker) {   /* the first frames of an open: the cursor and caption on the opening tile, not the stock's single-row place */
        uint64_t sp1;
        const uint64_t s1 = hhs_scratch(c, &sp1, 0x80);
        const uint64_t layout = hhs_u64(part + 0x20);
        const uint32_t count = order_count(S.open_order);
        if (s1 && count && plausible(layout)) {
            const uint32_t tile = open_tile(S.open_order, count, read_current_equipment(c, s1));
            if (tile < count) {
                Tile t = grid_tile(S.open_order, count, tile);
                int cx, cy;
                grid_coordinates(&t, sync_row_count(S.open_order, count), grid_pitch(), &cx, &cy);
                position_cursor(c, layout, cx, cy, sync_row_count(S.open_order, count));   /* layout panes only */
                S.layout = layout;   /* noted now, so an R open after an L close before the grid update first ran restores the panes moved here */
                sync_ui(c, layout, 1, sync_row_count(S.open_order, count));   /* from the first frame: no "Y: Sort" prompt, sort window or Select guide flash (the outer layout may still be unknown: the grid's call adds them) */
                /* the game's own selection too: a release before the grid's gate passed closes through the stock path, which
                   animates the tile at slide+0x4c (the highlight itself is moved at the gate, from pre_from) */
                const uint32_t cur = hhs_u32(slide + 0x4c);
                if (sync_preselect(S.pre_set, cur, tile, count)) {
                    S.pre_set = 1, S.pre_from = cur, S.pre_tile = tile;
                    hhs_store32(slide + 0x4c, tile);
                    extra_log("[armory-drawer] opening selection set");
                }
            }
        }
        hhs_scratch_end(c, sp1);
    }
    return 1;
}

int hhs_sync_grid(Ctx *c) {
    const uint64_t part = c->x[0];
    if (S.icon_layout && part == S.armory_screen && sync_on()) sync_icon_keep(c);
    const int r = sync_grid_inner(c);
    if (r && S.icon_layout && part == S.armory_screen && sync_on()) sync_prompt_keep(c);
    else if (r && part == S.armory_screen && sync_on() && !S.icon_layout && S.marker && S.pr_open_lines < 6) {   /* once per open: why no prompt */
        S.pr_open_lines++;
        hos_log("[armory-drawer] prompt: no Select icon layout this open (outer %llx fresh %u for %llx, ui %llx)", (unsigned long long)S.outer_layout, S.outer_fresh, (unsigned long long)S.outer_for, (unsigned long long)S.ui_layout);
    }
    const int pre = r ? 0 : pre_gate(c, part);
    return r || pre;
}
/* the tile's State frame (0 normal, 1 light brown) as the game keeps it: [[[tile+0x38]+0x20]+0x18], the chain 0x33BCE60 reads;
   -1 when the chain is not whole */
static int tile_frame(uint64_t tile) {
    const uint64_t an = hhs_u64(tile + 0x38);
    if (!plausible(an)) return -1;
    const uint64_t in = hhs_u64(an + 0x20);
    if (!plausible(in)) return -1;
    const uint32_t bits = hhs_u32(in + 0x18);
    float f;
    memcpy(&f, &bits, sizeof f);
    if (f > -0.01f && f < 0.01f) return 0;
    if (f > 0.99f && f < 1.01f) return 1;
    return -1;
}

/* the tile's Assign ("choose") animation on the cursor tile after an A (the plain release's close plays it with the same call, 0x33C9BA4; Masquerade
   QT and Quicker Boots Swap call it on their A the same way): the cursor tile is found as light_tiles finds a tile (the list slot's key, 0x377BEB0(grid,
   key), the tile's own key [tile+0x20] equal to it), and 0x33BCF90 is called only on such a proven tile */
static void assign_play(Ctx *c, const Grid *gr, uint64_t list) {
    const uint64_t lay = hhs_u64(gr->part + 0x20);
    if (!plausible(lay) || gr->sel >= gr->count) return;
    const uint64_t grid = hhs_u64(lay + 0x28);
    if (!plausible(grid)) return;
    const uint64_t gs = hhs_call(c, GRID_SLOT_AT, list, gr->sel);
    if (!plausible(gs)) return;
    const uint64_t key = hhs_u64(gs + 0xa0);
    if (!plausible(key)) return;
    const uint64_t tile = hhs_call(c, TILE_AT, grid, key);
    if (!plausible(tile) || hhs_u64(tile + 0x20) != key) return;
    hhs_call(c, TILE_ASSIGN_PLAY, tile, 0);
}

/* the light brown tile of each row, set with the game's own State setter (0x33BCE60, as its close does for the selected tile): the
   tile is found as the game's close finds it ([[part+0x20]+0x28] the grid, the slot's key [slot+0xa0], 0x377BEB0(grid, key)) and
   accepted only when its own key [tile+0x20] is that key; the setter is called only on such a tile, only when its frame differs */
static void light_tiles(Ctx *c, const Grid *gr, uint64_t list) {
    const uint64_t lay = hhs_u64(gr->part + 0x20);
    if (!plausible(lay)) return;
    const uint64_t grid = hhs_u64(lay + 0x28);
    if (!plausible(grid)) return;
    const uint32_t mask = sync_light_mask(gr->order, gr->count, S.equipped);
    for (uint32_t k = 0; k < gr->count; k++) {
        const uint64_t gs = hhs_call(c, GRID_SLOT_AT, list, k);
        if (!plausible(gs)) continue;
        const uint64_t key = hhs_u64(gs + 0xa0);
        if (!plausible(key)) continue;
        const uint64_t tile = hhs_call(c, TILE_AT, grid, key);
        if (!plausible(tile) || hhs_u64(tile + 0x20) != key) continue;
        const int want = mask >> k & 1, now = tile_frame(tile);
        if (now < 0 || now == want) continue;
        hhs_call(c, TILE_STATE_SET, tile, (uint64_t)want);
    }
}

/* one line per open: each row's light brown tile (the worn item's actor, or Unequip), made by the State setter */
static void light_log(const Grid *gr) {
    if (S.drawer_lines >= DRAWER_LOG_LIMIT) return;
    S.drawer_lines++;
    const char *nm[3] = {"none", "none", "none"};
    for (uint32_t r = 0; r < 3; r++) {
        const uint32_t t = sync_row_tile(gr->order, gr->count, r, S.equipped);
        if (t >= gr->count) continue;
        const uint32_t code = nibble(gr->order, t);
        nm[r] = code <= ARMORY_ROWS ? armory_table[code - 1].name : "none";
    }
    hos_log("[armory-drawer] light brown tiles: sword row %s, shield row %s, tunic row %s (state)", nm[0], nm[1], nm[2]);
}

/* The game's own State call for a tile (0x33BCE60, x0 the tile, w1 the look), seen at two call sites of the L drawer: the tile's
   setup (0x33CA504, every tile starts at the game's own normal look) and the close's reset loop (0x33C9AD4, every tile goes
   back to normal). Only in Sync's L drawer and only on a tile proven to be one of the open list's: the list's slot k (the same
   getter and key the grid update uses) has [slot+0xa0] = the tile's own key [tile+0x20], and the game's tile lookup
   0x377BEB0(grid, key) returns this very tile. The hook then changes only w1 to the look the drawer wants, and the game's call
   goes on; anywhere else (the R drawer, the mask drawer, Sync off, a tile that is not proven) x1 is the game's own. Returns the
   slot index k, or -1. */
static int proven_tile(Ctx *c, uint64_t tile, uint32_t *count_out, uint64_t *slide_out) {
    if (!sync_on() || !S.mode || !S.armory_screen || !S.open_order || S.open_order != S.build_order || !plausible(tile)) return -1;
    const uint64_t part = S.armory_screen;
    const uint64_t slide = hhs_u64(part + 0x68);
    const uint64_t list = plausible(slide) ? hhs_u64(slide + 0x30) : 0;
    if (!plausible(list) || list != S.native_list) return -1;
    const uint64_t lay = hhs_u64(part + 0x20);
    const uint64_t grid = plausible(lay) ? hhs_u64(lay + 0x28) : 0;
    if (!plausible(grid)) return -1;
    const uint32_t count = hhs_u32(list + 0x124);
    if (count - 1 > SYNC_MAX_TILES - 1 || count != order_count(S.open_order)) return -1;
    const uint64_t own = hhs_u64(tile + 0x20);
    if (!plausible(own)) return -1;
    for (uint32_t k = 0; k < count; k++) {
        const uint64_t gs = hhs_call(c, GRID_SLOT_AT, list, k);
        if (!plausible(gs) || hhs_u64(gs + 0xa0) != own) continue;
        if (hhs_call(c, TILE_AT, grid, own) != tile) return -1;
        *count_out = count, *slide_out = slide;
        return (int)k;
    }
    return -1;
}

static void look_log(uint32_t bit, const char *msg) {
    if (S.look_lines & bit || S.drawer_lines >= DRAWER_LOG_LIMIT) return;
    S.look_lines |= bit;
    S.drawer_lines++;
    hos_log("%s", msg);
}

/* the State call of a tile's setup (the call at 0x33CA504, x0 = the tile): the tile's look from the first frame */
void hhs_sync_tile_setup(Ctx *c) {
    uint64_t saved[8];
    for (int i = 0; i < 8; i++) saved[i] = c->x[i];
    const uint64_t lr = c->x[30];
    uint32_t count = 0;
    uint64_t slide = 0;
    const int k = proven_tile(c, saved[0], &count, &slide);
    if (k >= 0) {
        if (!S.equipped) {   /* the worn bits are read here when no gear tile has asked for them yet */
            uint64_t sp0;
            const uint64_t s = hhs_scratch(c, &sp0, 0x80);
            if (s) S.equipped = read_current_equipment(c, s);
            hhs_scratch_end(c, sp0);
        }
        saved[1] = sync_light_mask(S.open_order, count, S.equipped) >> k & 1;
        look_log(1, "[armory-drawer] tile setup: looks set from the first frame");
    } else if (sync_on() && S.mode && S.armory_screen) {
        look_log(1, "[armory-drawer] tile setup: tile not proven, the game's look left (the grid update sets it)");
    }
    for (int i = 0; i < 8; i++) c->x[i] = saved[i];
    c->x[30] = lr;
    f_833dce60(c);
}

/* the close function's Assign animation on the cursor tile (the call at 0x33C9BA4, x0 = the tile): skipped when this close puts nothing on */
void hhs_sync_close_play(Ctx *c) {
    const uint32_t skip = sync_on() && sync_close_skips_play(S.close_ours, S.close_puts_on);
    S.close_ours = 0;
    S.close_puts_on = 1;
    if (skip) {
        static uint32_t tl; if (tl < 12) { tl++; hos_log("[armory-drawer] close: assign animation skipped"); }
        return;
    }
    f_833dcf90(c);
}

void hhs_sync_tile_close(Ctx *c);
/* the State call before the close's Assign animation (the call at 0x33C9B9C, x0 = the cursor's tile, w1 = 1, the light brown): the same
   look as the reset loop's, so a close that puts nothing on leaves the cursor tile as it was (neutral if not worn) */
void hhs_sync_close_state(Ctx *c) { hhs_sync_tile_close(c); }

/* the State call of the close's reset loop (the call at 0x33C9AD4, x0 = each tile, w1 = 0): the look the tile ends with */
void hhs_sync_tile_close(Ctx *c) {
    uint64_t saved[8];
    for (int i = 0; i < 8; i++) saved[i] = c->x[i];
    const uint64_t lr = c->x[30];
    uint32_t count = 0;
    uint64_t slide = 0;
    const int k = proven_tile(c, saved[0], &count, &slide);
    if (k >= 0) {
        const uint32_t cursor = hhs_u32(slide + 0x4c);
        saved[1] = sync_close_look(S.open_order, count, S.equipped, cursor, (uint32_t)k, S.close_puts_on);
        look_log(2, "[armory-drawer] close: tile looks set (cursor row: the cursor tile, other row: its worn tile)");
    }
    for (int i = 0; i < 8; i++) c->x[i] = saved[i];
    c->x[30] = lr;
    f_833dce60(c);
}

static int sync_grid_inner(Ctx *c) {
    if (!sync_on()) return 0;
    const uint64_t part = c->x[0];
    if (part != S.armory_screen || !S.armory_screen || !S.mode || !S.open_order) return 0;
    /* the stock cursor update's ready / open checks */
    const uint64_t a = hhs_u64(part + 0x60), b = hhs_u64(part + 0x20), d = hhs_u64(part + 0x18);
    if (!a || hhs_u32(a + 0x10) || !b || hhs_u8(b + 0x3a) != 2 || !d || (hhs_u8(d + 0x1a5) >> 7 & 1) || hhs_u8(d + 0x1a6) != 2 ||
        (hhs_u8(part + 0x29c) & 1))
        return 0;
    Grid gr = {part, hhs_u64(part + 0x68), 0, 0, S.open_order};
    uint64_t roots[SYNC_MAX_TILES];
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x80);
    int handled = 1;
    const uint64_t list = gr.slide ? hhs_u64(gr.slide + 0x30) : 0;
    if (!s || !list) goto fallback;
    gr.count = hhs_u32(list + 0x124);   /* 0x1504870: the logical slot count */
    if (gr.count - 1 > SYNC_MAX_TILES - 1) goto fallback;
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
    {   /* the worn gear is read again on every passed update (game data only), so the markers follow the real state */
        const uint32_t eq = sync_worn_keep(S.equipped, read_current_equipment(c, s));   /* a failed read (0) keeps what was known */
        if (S.marker && eq != S.equipped && S.drawer_lines < DRAWER_LOG_LIMIT) {
            S.drawer_lines++;
            hos_log("[armory-drawer] worn gear changed during the open: %02x -> %02x", S.equipped, eq);
        }
        S.equipped = eq;
    }
    if (!S.marker) {
        S.marker = 1;
        S.a_this_open = 0;
        sync_ui(c, hhs_u64(part + 0x20), 1, sync_row_count(gr.order, gr.count));
        if (S.pre_set) {   /* the selection was set early: the highlight is still on the stock's tile */
            gr.sel = S.pre_from;
            const uint32_t now = hhs_u32(gr.slide + 0x4c);
            if (sync_pre_moved(S.pre_set, S.pre_tile, now, gr.count)) {
                hhs_call5(c, GRID_MOVE_HIGHLIGHT, gr.part, gr.sel, now, 0, 0);   /* the stock moved it meanwhile: finish that move */
                gr.sel = now;
            }
        }
        restore_row(c, s, &gr);
        if (hhs_u32(gr.slide + 0x4c) != gr.sel) hhs_store32(gr.slide + 0x4c, gr.sel);   /* the game's selection is the cursor's tile, on any path */
        extra_log("[armory-drawer] grid cursor ready");
        light_log(&gr);
    }
    if (S.place_state == 1) {
        S.place_state = 2;
        extra_log("[armory-drawer] native tile positions applied");
    }
    /* the navigation controller the stock cursor's diagonal rejection reads (0x33C9408 left Y, 0x33C962C right Y) */
    {
        const uint32_t dir = stick_dir_now();
        S.direction = dir;
        if (sync_repeat_now(gr.slide, dir)) {   /* a press steps at once; a hold repeats at the game's own timing */
            const uint32_t to = grid_neighbor(gr.order, gr.count, gr.sel, dir);
            if (to != gr.sel) {
                select_slot(c, s, &gr, to);
                play_move_sound(c, part);   /* Sync's own stick move only (restores and the opening placement do not play it) */
                S.cursor_moved = 1;
                extra_log("[armory-drawer] grid selection moved");
            }
        }
    }
    int asg = 0;
    if (S.a_edge) {   /* A: acts on the tile under the cursor at once (an A on the worn tunic does nothing, but it still counts as an A this open) */
        S.a_edge = 0;
        const uint32_t code = nibble(gr.order, gr.sel), act = sync_a_action(code, S.equipped);
        if (act == SYNC_A_NONE) S.a_this_open = 1;   /* the worn tunic: nothing to do, still an A this open */
        else if (sync_do_a(c, s, code, act)) S.a_this_open = asg = 1;   /* a refused A leaves it as it was */
    }
    S.pr_want = sync_a_action(nibble(gr.order, gr.sel), S.equipped);
    int cx = 0, cy = 0;
    for (uint32_t k = 0; k < gr.count; k++) {
        const Tile t = grid_tile(gr.order, gr.count, k);
        int x, y;
        grid_coordinates(&t, sync_row_count(gr.order, gr.count), grid_pitch(), &x, &y);
        if (k == gr.sel) cx = x, cy = y;
        /* pane 9 (the dark marker) is hidden on every tile: the worn look is the light brown State below */
        hhs_call(c, GRID_SET_VISIBLE, roots[k] + 0xd10, 1);
        hhs_call(c, GRID_SET_VISIBLE, roots[k] + 0x630, 0);
    }
    if (asg) {   /* the new worn state at once, so the tile's look and its Assign animation belong together (equip and unequip), as the close sets the State, then plays the Assign */
        const uint32_t eq = read_current_equipment(c, s);
        if (eq) S.equipped = eq;
        drawer_sleep(part);   /* the game's own choose sound is not wanted: the item's own sound (sync_do_a) is the only one */
    }
    light_tiles(c, &gr, list);
    if (asg) assign_play(c, &gr, list);   /* after the new look, as the close sets the State and then plays the Assign */
    S.layout = hhs_u64(part + 0x20);
    position_cursor(c, S.layout, cx, cy, sync_row_count(gr.order, gr.count));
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
        if (count - 1 <= SYNC_MAX_TILES - 1 && index < count && nibble(S.open_order, index)) {
            const Tile t = grid_tile(S.open_order, count, index);
            int x, y;
            if (index < 2) {   /* the native pitch, kept for the layout */
                nat_x[index] = hhs_bits_f32((uint32_t)c->vreg[0][0]);
                nat_seen |= 1u << index;
            }
            grid_coordinates(&t, sync_row_count(S.open_order, count), grid_pitch(), &x, &y);
            c->vreg[0][0] = hhs_f32_bits((float)x), c->vreg[0][1] = 0;   /* s0, s1 (scvtf: the rest of q0, q1 zero) */
            c->vreg[1][0] = hhs_f32_bits((float)y), c->vreg[1][1] = 0;
            if (!S.place_state) S.place_state = 1;
        }
    }
    f_8022a3e0(c);
}

/* Y in the L drawer does nothing: the shortcut screen's sort method (main+0x33F9420) is not run while its gate byte has bit 0x10 set
   (no sort sound, no tile redraw). Every other case, the game's function runs unchanged. No game call and no write here. */
int hhs_sync_sort_method(Ctx *c) {
    const uint32_t l = sync_l_drawer_open(sync_on(), S.mode != 0, S.armory_screen != 0);
    if (!l || !plausible(c->x[0])) return 0;
    return sync_sort_method_skips(l, hhs_u8(c->x[0] + 0x12c)) ? 1 : 0;
}

/* The sort node handler (main+0x32EA730) in the L drawer: not run (it would rebuild the list and reset the cursor), only its last step
   done, the flag word at +0x18 (low 30 bits kept, bit 31 set). The one memory write of this change. Other modes: the game's function
   runs unchanged. */
int hhs_sync_sort_node(Ctx *c) {
    if (!sync_l_drawer_open(sync_on(), S.mode != 0, S.armory_screen != 0) || !plausible(c->x[0])) return 0;
    hhs_store32(c->x[0] + 0x18, sync_sort_node_flag(hhs_u32(c->x[0] + 0x18)));
    return 1;
}

void hhs_sync_sort_panes(Ctx *c) {   /* the enclosing UIShortCutScreen owns the sort window and button guide parts */
    if (sync_on()) S.outer_layout = hhs_u64(c->x[19] + 0x28), S.outer_fresh = 1;
    f_80228350(c);
}
