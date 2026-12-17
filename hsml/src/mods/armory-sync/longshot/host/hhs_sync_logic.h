/* Sync's drawer rules as pure functions: no guest memory, no calls. Included by hhs_sync.c and by the host logic test. */
#ifndef HHS_SYNC_LOGIC_H
#define HHS_SYNC_LOGIC_H
#include <stdint.h>

/* GRID_WIDTH is the fallback pitch (what Sync shipped before the game's own pitch was used); the native pitch (the x distance of the
   game's tiles 0 and 1) is used when it is within GRID_PITCH_MIN..GRID_PITCH_MAX, a sanity bound only */
enum { GRID_WIDTH = 360, GRID_PITCH_MIN = 200, GRID_PITCH_MAX = 800, GRID_ARROW_MIN = 20, GRID_ROW_Y = 176, GRID_CENTER_Y = 80, SYNC_BLANK_SWORD = 9, SYNC_BLANK_SHIELD = 10 };

enum { SYNC_GUIDE_COUNT = 2 };
/* the shortcut layout's button-guide parts (PaGuideKey_00 each): 00 is Select, 01 is Sort; 02 (Back) is left visible.
   The equipment drawer adjusts these two (sync_guide_visible: Select shown, Sort hidden) and hides the sort window. */
static const char *const sync_guide_names[SYNC_GUIDE_COUNT] = {"Pa_Guide_00", "Pa_Guide_01"};
/* The drawer shows the Select guide (part 0) (its icon is set to the right stick, see SYNC_ICON_RS); Sort (1) is hidden. */
static uint32_t sync_guide_visible(uint32_t guide) {
    return guide == 0 ? 1 : 0;
}
/* The drawer's Select icon is the right stick (GuideKeyIcon "RS_LeftRight", U+E055); the layout's own icon is the left stick (U+E054). The
   game's per-pane text setter keeps the icon text by reference in the pane's text box, and the game may write its own icon back, so the pane's
   first code point is read back (UTF-8) and compared. SYNC_ICON_UNREADABLE: the pane, its box or its text could not be read (or is not UTF-8):
   nothing is done then. */
#define SYNC_ICON_RS 0xE055u
#define SYNC_ICON_LS 0xE054u
#define SYNC_ICON_UNREADABLE 0xFFFFFFFFu
/* the first code point of up to n bytes of UTF-8; a NUL first byte is the empty text (0); bad, truncated, overlong, surrogate or too big: UNREADABLE */
static uint32_t sync_utf8_first(const uint8_t *b, uint32_t n) {
    if (!b || !n) return SYNC_ICON_UNREADABLE;
    const uint32_t b0 = b[0];
    uint32_t len, cp, min;
    if (b0 < 0x80) return b0;
    if ((b0 & 0xe0) == 0xc0) len = 2, cp = b0 & 0x1f, min = 0x80;
    else if ((b0 & 0xf0) == 0xe0) len = 3, cp = b0 & 0x0f, min = 0x800;
    else if ((b0 & 0xf8) == 0xf0) len = 4, cp = b0 & 0x07, min = 0x10000;
    else return SYNC_ICON_UNREADABLE;
    if (n < len) return SYNC_ICON_UNREADABLE;
    for (uint32_t i = 1; i < len; i++) {
        if ((b[i] & 0xc0) != 0x80) return SYNC_ICON_UNREADABLE;
        cp = cp << 6 | (b[i] & 0x3f);
    }
    if (cp < min || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return SYNC_ICON_UNREADABLE;
    return cp;
}
/* set the icon again only when it was set by Sync (active) and the pane holds another readable code point (also the empty text) */
static uint32_t sync_icon_stale(uint32_t active, uint32_t current, uint32_t want) {
    return active && current != SYNC_ICON_UNREADABLE && current != want ? 1 : 0;
}
/* a pane record is a text pane (the type bits the game's own text setter loop selects: flags & 0x3c00000 == 0x800000) */
static uint32_t sync_pane_is_text(uint32_t flags) {
    return (flags & 0x3c00000u) == 0x800000u ? 1 : 0;
}
/* the text the game's lookup gave must not be Sync's own scratch (the setter keeps the pointer, it does not copy): outside [lo, hi), and set */
static uint32_t sync_text_outside(uint64_t text, uint64_t lo, uint64_t hi) {
    return text >= 0x10000 && (text < lo || text >= hi) ? 1 : 0;
}
/* after the close the layout's own icon must be back (the left stick), or the Select guide is hidden: never the wrong stick in the R drawer */
static uint32_t sync_icon_restored(uint32_t current) {
    return current == SYNC_ICON_LS ? 1 : 0;
}
/* Sync's L (equipment) drawer is the open list: Sync is on, Armory mode is on and the Armory screen is captured. Y's sort hooks act
   only then; the item drawer (R) and everything else keep the game's own Y */
static uint32_t sync_l_drawer_open(uint32_t sync_enabled, uint32_t mode, uint32_t armory_screen_open) {
    return sync_enabled && mode && armory_screen_open ? 1 : 0;
}
/* Y in Sync's L drawer is silent and still: the shortcut screen's sort method (main+0x33F9420) is not run when the drawer is the
   equipment drawer and its gate byte ([screen+0x12c]) has bit 0x10 set; in every other case the game's function runs */
static uint32_t sync_sort_method_skips(uint32_t l_drawer, uint32_t gate_byte) {
    return l_drawer && (gate_byte & 0x10u) ? 1 : 0;
}
/* the sort node handler (main+0x32EA730), skipped in the L drawer, still ends the way the game's own does: the node's flag word
   at +0x18 gets its low 30 bits kept and bit 31 set (bfxil 0..29 into 0x80000000) */
static uint32_t sync_sort_node_flag(uint32_t word) {
    return (word & 0x3fffffffu) | 0x80000000u;
}
static uint32_t nibble(uint32_t order, uint32_t i) { return order >> (i * 4) & 0xf; }
static uint32_t row_of(uint32_t code) { return code == SYNC_BLANK_SWORD ? 0 : code >= 6; }   /* sync_row */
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
/* the pitch laid out: the game's native pitch, no cap (the native drawers show more than 3 tiles in their window); GRID_WIDTH while it
   is not known (NaN, 0) or outside the sanity bound */
static int sync_pitch_fit(float native) {
    if (!(native >= (float)GRID_PITCH_MIN && native <= (float)GRID_PITCH_MAX)) return GRID_WIDTH;
    return (int)(native + 0.5f);
}
/* the scroll arrows' distance from the cursor tile: where the native layout puts them (half the distance between the two arrow panes,
   read before Sync moves them) when that is plausible, else the centre of the gap between neighbouring tiles (half a pitch) */
static int sync_arrow_offset(int pitch, int native_half) {
    return native_half >= GRID_ARROW_MIN && native_half <= GRID_PITCH_MAX ? native_half : pitch / 2;
}
/* The scroll arrows' own animation sets the x of the arrow panes (N_Arrow_00/01) every frame, so Sync leaves those parents at their native
   x (sync_arrow_parent_x) and moves their child panes instead: how far a child pane goes from its native x. sign: -1 left arrow,
   +1 right arrow; offset: the wanted distance of the arrow from the cursor tile (sync_arrow_offset); native_half: the native half
   distance (the animation's own place), 220 when unknown. Parent plus child then add up right even on a frame the animation skips. */
static int sync_arrow_parent_x(int sign, int native_half) {   /* a N_Arrow parent's x: its native place */
    return sign * (native_half >= GRID_ARROW_MIN && native_half <= GRID_PITCH_MAX ? native_half : 220);
}
/* may the outer (UIShortCutScreen) layout noted by sort_panes be used with this list layout? Only when sort_panes ran since it was
   last used (a new open of a possibly new screen) or when it last worked with this very list layout: otherwise it may belong to a
   freed screen */
static int sync_outer_usable(uint64_t outer, uint64_t outer_for, uint32_t fresh, uint64_t layout) {
    return outer && (fresh || outer_for == layout);
}
static int sync_arrow_kid_shift(int dx, int sign, int offset, int native_half) {
    const int nat = native_half >= GRID_ARROW_MIN && native_half <= GRID_PITCH_MAX ? native_half : 220;
    return dx + sign * (offset - nat);
}
static void grid_coordinates(const Tile *t, int pitch, int *x, int *y) {   /* both the tile and its cursor, from the slide-list origin */
    *x = (int)t->col * pitch - ((int)t->width - 1) * (pitch / 2);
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
        col++;   /* past the row's last tile the scan below ends on that tile, which is `current` */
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

/* the Equipment screen's order: the builder accepts entries in its equipment array's order; `order` holds the accepted codes
   (table row + 1, four bits each, builder order). Stable sort by code (the table is already in screen order); returns the sorted
   codes and writes perm[i] = the builder index of the entry that goes to position i. n <= 8. */
static uint32_t sync_sort_order(uint32_t order, uint32_t n, uint8_t *perm) {
    uint32_t out = 0;
    uint8_t p[8];
    for (uint32_t i = 0; i < n && i < 8; i++) p[i] = (uint8_t)i;
    for (uint32_t i = 1; i < n && i < 8; i++) {   /* insertion sort: stable */
        const uint8_t v = p[i];
        uint32_t j = i;
        while (j && nibble(order, p[j - 1]) > nibble(order, v)) { p[j] = p[j - 1]; j--; }
        p[j] = v;
    }
    for (uint32_t i = 0; i < n && i < 8; i++) { perm[i] = p[i]; out |= nibble(order, p[i]) << (i * 4); }
    return out;
}
/* the slot the drawer opens on: in the remembered row, the worn item if it is listed (equipped = bit per table row), else that
   row's Unequip tile; count when the row has no tile at all (the caller keeps its own choice) */
static uint32_t sync_opening_tile(uint32_t order, uint32_t count, uint32_t last_row, uint32_t equipped) {
    uint32_t blank = count;
    for (uint32_t k = 0; k < count && k < 8; k++) {
        const uint32_t code = nibble(order, k);
        if (row_of(code) != last_row) continue;
        if (code >= SYNC_BLANK_SWORD) blank = k;
        else if (equipped >> (code - 1) & 1) return k;
    }
    return blank;
}

/* which tiles of the drawer are light brown (bit k = slot k): per row the worn listed item's tile, else the row's Unequip tile;
   a row with neither adds nothing */
static uint32_t sync_light_mask(uint32_t order, uint32_t count, uint32_t equipped) {
    uint32_t m = 0;
    for (uint32_t r = 0; r < 2; r++) {
        const uint32_t t = sync_opening_tile(order, count, r, equipped);
        if (t < count && t < 32) m |= 1u << t;
    }
    return m;
}

/* the light brown look of tile k at a close, after the game reset every tile: in the cursor tile's row only the cursor tile is
   light brown; in the other row that row's worn listed item's tile, else its Unequip tile (what the game's own close then sets
   for the cursor tile agrees). 0 for a tile or cursor past the count */
static uint32_t sync_close_look(uint32_t order, uint32_t count, uint32_t equipped, uint32_t cursor, uint32_t k) {
    if (k >= count || cursor >= count) return 0;
    const uint32_t kr = row_of(nibble(order, k)), cr = row_of(nibble(order, cursor));
    if (kr == cr) return k == cursor;
    return sync_opening_tile(order, count, kr, equipped) == k;
}

/* the caption refresh of an open's first frames (before its first passed grid update, outside Y's window, no stick direction held
   on the stock navigation caller): aimed at the opening tile when it is a valid slot of the list, else left on `from` */
static uint32_t sync_first_caption(uint32_t active, uint32_t from, uint32_t tile, uint32_t count) {
    return active && tile < count ? tile : from;
}

/* the opening selection before the grid's gate has passed: the game's own selection (the tile its close animates) is set to the
   opening tile once per open, when it is a valid tile of the list and not already the selection (`cur` is the stock's index) */
static int sync_preselect(uint32_t done, uint32_t cur, uint32_t tile, uint32_t count) {
    return !done && tile < count && cur < count && cur != tile;
}

/* at the gate, after an early selection: the stock moved the selection meanwhile (stick input), so its highlight move left the
   real highlight on the stock's tile and the move must be finished from there to where the selection now is */
static int sync_pre_moved(uint32_t pre_set, uint32_t pre_tile, uint32_t cur, uint32_t count) {
    return pre_set && cur != pre_tile && cur < count;
}

#endif
