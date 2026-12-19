/* Sync's drawer rules as pure functions: no guest memory, no calls. Included by hhs_sync.c and by the host logic test. */
#ifndef HHS_SYNC_LOGIC_H
#define HHS_SYNC_LOGIC_H
#include <stdint.h>

/* GRID_WIDTH is the fallback pitch (what Sync shipped before the game's own pitch was used); the native pitch (the x distance of the
   game's tiles 0 and 1) is used when it is within GRID_PITCH_MIN..GRID_PITCH_MAX, a sanity bound only */
enum { GRID_WIDTH = 360, GRID_PITCH_MIN = 200, GRID_PITCH_MAX = 800, GRID_ARROW_MIN = 20, GRID_CENTER_Y = 80,
       /* three rows (a tunic row exists): y = GRID_ROW3_Y0 + GRID_ROW3_TOP - row * GRID_ROW3_PITCH - GRID_ROW3_DOWN, i.e. 437 / 45 / -347: the first row is GRID_ROW3_TOP (352) above Y0, the pitch is 392, the grid 5 lower, and the
          middle row sits GRID_ROW3_SHIFT (170) above the two-row centre line (y = -GRID_CENTER_Y) */
       GRID_ROW3_PITCH = 392, GRID_ROW3_SHIFT = 170, GRID_ROW3_Y0 = GRID_ROW3_SHIFT - GRID_CENTER_Y, GRID_ROW3_DOWN = 5, GRID_ROW3_TOP = 352,
       SYNC_GEAR_ROWS = 11,
       /* a tile's code is its gear table row + 1 (1-5 swords, 6-8 shields), 9-11 the Kokiri, Goron and Zora tunics (row 2),
          (no Unequip tiles: A on the worn item takes it off). The order word holds up to SYNC_MAX_TILES four-bit codes. */
       SYNC_TUNIC_FIRST = 9, SYNC_MAX_TILES = 16, SYNC_ROWS = 3 };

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
static uint32_t nibble(uint64_t order, uint32_t i) { return i < 16 ? (uint32_t)(order >> (i * 4) & 0xf) : 0; }
static uint32_t sync_is_tunic(uint32_t code) { return code >= SYNC_TUNIC_FIRST && code <= SYNC_TUNIC_FIRST + 2; }
static uint32_t row_of(uint32_t code) { return sync_is_tunic(code) ? 2 : code >= 6; }   /* sync_row */
/* does the order list a tile in this row? */
static uint32_t sync_row_has(uint64_t order, uint32_t count, uint32_t row) {
    for (uint32_t k = 0; k < count && k < SYNC_MAX_TILES; k++)
        if (nibble(order, k) && row_of(nibble(order, k)) == row) return 1;
    return 0;
}
typedef struct { uint32_t row, col, width, actor, slot; } Tile;   /* slot: how many rows below this one are present */
static Tile grid_tile(uint64_t order, uint32_t count, uint32_t index) {   /* index's row, column, row width, actor */
    Tile t;
    t.actor = nibble(order, index) - 1;
    t.row = row_of(t.actor + 1);
    t.col = t.width = t.slot = 0;
    for (uint32_t r = 0; r < t.row; r++) t.slot += sync_row_has(order, count, r);
    for (uint32_t k = 0; k < count && k < SYNC_MAX_TILES; k++, order >>= 4)
        if (row_of(order & 0xf) == t.row) {
            t.width++;
            if (k < index) t.col++;
        }
    return t;
}
/* the rows laid out: the rows that list a tile (an absent row takes no space), never fewer than 1 */
static uint32_t sync_row_count(uint64_t order, uint32_t count) {
    uint32_t n = 0;
    for (uint32_t r = 0; r < SYNC_ROWS; r++) n += sync_row_has(order, count, r);
    return n ? n : 1;
}
/* The game's Quick Select opens only when its list has more than one tile (the blank Unequip tiles used to guarantee that); in the
   drawer (mode) a single listed tile is opened anyway. 0: the game decides. */
static int sync_open_check_forced(int mode, int proven, uint32_t list_count) { return mode && proven && list_count == 1; }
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
/* N_SlideList_00 (the clip of the tile list): its size is read from the pane (width at +0x58, height at +0x5c, floats; the layout has
   3840 x 890) and used only when it is a size the layout can plausibly have; with three rows the height is 235% of native, with any
   other row count (0 too: a close, the R drawer) the native height is written back. */
enum { SYNC_LIST_PCT = 235, SYNC_LIST_W_MIN = 1000, SYNC_LIST_W_MAX = 8000, SYNC_LIST_H_MIN = 600, SYNC_LIST_H_MAX = 1200 };
static int sync_list_size_ok(float w, float h) {
    return w >= (float)SYNC_LIST_W_MIN && w <= (float)SYNC_LIST_W_MAX && h >= (float)SYNC_LIST_H_MIN && h <= (float)SYNC_LIST_H_MAX;
}
/* the tall list (235% of native) for every row count that lays out tiles, so no row count clips a tall icon (Biggoron's); native only with no rows */
static float sync_list_height(float native, uint32_t rows) { return rows >= 1 ? native * (float)SYNC_LIST_PCT / 100.0f : native; }
/* both the tile and its cursor, from the slide-list origin; rows: sync_row_count, the tile's row among the present ones by slot.
   One pitch, GRID_ROW3_PITCH, between present rows whatever their number, on the tall list: 3 rows 437 / 45 / -347, 2 rows 241 / -151,
   1 row 45 (the rows centred on the three-row middle row, so the bottom row is never lower than the three-row one) */
static void grid_coordinates(const Tile *t, uint32_t rows, int pitch, int *x, int *y) {
    const int mid = GRID_ROW3_Y0 + GRID_ROW3_TOP - GRID_ROW3_PITCH - GRID_ROW3_DOWN;   /* 45 */
    const int n = rows >= 3 ? 3 : (rows >= 2 ? 2 : 1);
    *x = (int)t->col * pitch - ((int)t->width - 1) * (pitch / 2);
    *y = mid + (n - 1) * GRID_ROW3_PITCH / 2 - (int)t->slot * GRID_ROW3_PITCH;
}
/* the lowest tile row's y (the bottom row's centre) for a row count */
static int sync_bottom_y(uint32_t rows) {
    Tile t = {0};
    int x, y;
    t.slot = rows >= 2 ? (rows >= 3 ? 2 : 1) : 0;
    grid_coordinates(&t, rows, GRID_WIDTH, &x, &y);
    return y;
}
/* the caption's drop below its native place. Three rows: 113, which fixes the caption-to-bottom-row margin. Fewer rows keep that margin
   (the caption rises as much as the bottom row is higher than the three-row one, both in layout units) but never above the R drawer's
   caption place: the R drawer's caption is never written by Sync, so its place is the pane's native y, drop 0 (also the no-rows drop).
   1 and 2 rows come to 0 (the bottom rows are 196 / 392 above, more than the 113 to spare) */
enum { SYNC_NAME_DROP = 113, SYNC_NAME_DROP_NONE = 0 };
static int sync_name_drop(uint32_t rows) {
    int d;
    if (rows < 1) return SYNC_NAME_DROP_NONE;
    d = SYNC_NAME_DROP - (sync_bottom_y(rows) - sync_bottom_y(3));
    return d < SYNC_NAME_DROP_NONE ? SYNC_NAME_DROP_NONE : d;   /* never above the three-row drop: no row count has its bottom row lower than three rows' */
}
static uint32_t direction_from_axes(float x, float y) {   /* 1 / 2 left / right, 3 / 4 up / down, 0 neutral */
    const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ax != ax || ay != ay) return 0;
    if (ax < ay) return ay < 0.5f ? 0 : y < 0.0f ? 4 : 3;
    return ax < 0.5f ? 0 : x >= 0.0f ? 2 : 1;
}
/* The controller's held word ([pad + 0x114], the pad the stick axes come from: the game's update 0x8038A220 reads and writes both on x19):
   bits 16 / 17 are D-pad Up / Down (the game's own, as the boots and mask drawers read them); 18 / 19 are Left / Right (the same
   run of bits; assumed from that run, not read from the game's code or a log: only bit 16 was ever observed). The stick bits are 20-27. */
static uint32_t dpad_direction(uint32_t held) {   /* 1 / 2 left / right, 3 / 4 up / down, 0 none; horizontal first, as the axes */
    if (held & (1u << 18)) return 1;
    if (held & (1u << 19)) return 2;
    if (held & (1u << 16)) return 3;
    if (held & (1u << 17)) return 4;
    return 0;
}
/* the D-pad wins over the left stick, which wins over the right stick */
static uint32_t sync_direction(uint32_t held, float lx, float ly, float rx, float ry) {
    uint32_t d = dpad_direction(held);
    if (!d) d = direction_from_axes(lx, ly);
    if (!d) d = direction_from_axes(rx, ry);
    return d;
}
/* Hold repeat, the stock grid update's own rule (0x33C9270): a timer takes the frame time while held; before the first repeat it
   passes `delay`, then each `rate` is a step; neutral resets. The press itself steps. One step at most a frame. */
typedef struct { uint32_t dir; float timer; int repeating; } SyncRepeat;
static void sync_repeat_reset(SyncRepeat *r) { r->dir = 0, r->timer = 0.0f, r->repeating = 0; }
static int sync_repeat_step(SyncRepeat *r, uint32_t dir, float dt, float delay, float rate) {
    if (!dir) { sync_repeat_reset(r); return 0; }
    if (dir != r->dir) { r->dir = dir, r->timer = 0.0f, r->repeating = 0; return 1; }   /* a press, or another direction */
    if (!(delay > 0.0f) || !(rate > 0.0f) || !(dt >= 0.0f)) return 0;   /* no repeat without sane values: a single step per press */
    r->timer += dt > 1.0f ? 1.0f : dt;   /* a long frame counts as a second at most */
    const float need = r->repeating ? rate : delay;
    if (r->timer < need) return 0;
    r->timer -= need;
    if (r->timer > rate) r->timer = rate;   /* a long frame is one step, not a burst */
    r->repeating = 1;
    return 1;
}
/* a direction to a native slot index, filtered by row; up / down move to the next row above / below that has tiles (no wrap; none: stay),
   keeping the column, clamped to a short row's last tile */
static uint32_t grid_neighbor(uint64_t order, uint32_t count, uint32_t current, uint32_t dir) {
    const Tile t = grid_tile(order, count, current);
    uint32_t row = t.row, col = t.col;
    if (dir > 2) {
        if (dir == 3) {
            uint32_t r = t.row;
            while (r && !sync_row_has(order, count, r - 1)) r--;
            if (!r) return current;
            row = r - 1;
        } else {
            uint32_t r = t.row + 1;
            while (r < SYNC_ROWS && !sync_row_has(order, count, r)) r++;
            if (r >= SYNC_ROWS) return current;
            row = r;
        }
    } else if (dir == 1) {
        if (!col) return current;
        col--;
    } else {
        col++;   /* past the row's last tile the scan below ends on that tile, which is `current` */
    }
    uint32_t found = current;
    for (uint32_t k = 0; k < count && k < SYNC_MAX_TILES; k++, order >>= 4)
        if (row_of(order & 0xf) == row) {
            found = k;
            if (!col) return found;
            col--;
        }
    return found;
}

/* the Equipment screen's order: the builder accepts entries in its equipment array's order; `order` holds the accepted codes
   (table row + 1, four bits each, builder order). Stable sort by code (the table is already in screen order); returns the sorted
   codes and writes perm[i] = the builder index of the entry that goes to position i. n <= 16, perm holds 16. */
static uint64_t sync_sort_order(uint64_t order, uint32_t n, uint8_t *perm) {
    uint64_t out = 0;
    uint8_t p[SYNC_MAX_TILES];
    if (n > SYNC_MAX_TILES) n = SYNC_MAX_TILES;
    for (uint32_t i = 0; i < n; i++) p[i] = (uint8_t)i;
    for (uint32_t i = 1; i < n; i++) {   /* insertion sort: stable */
        const uint8_t v = p[i];
        uint32_t j = i;
        while (j && nibble(order, p[j - 1]) > nibble(order, v)) { p[j] = p[j - 1]; j--; }
        p[j] = v;
    }
    for (uint32_t i = 0; i < n; i++) { perm[i] = p[i]; out |= (uint64_t)nibble(order, p[i]) << (i * 4); }
    return out;
}
/* a row's tile: the worn listed item's (equipped = bit per code - 1); count when the row has none worn (no Unequip tile, no fallback) */
static uint32_t sync_row_tile(uint64_t order, uint32_t count, uint32_t row, uint32_t equipped) {
    for (uint32_t k = 0; k < count && k < SYNC_MAX_TILES; k++) {
        const uint32_t code = nibble(order, k);
        if (!code || row_of(code) != row) continue;
        if (equipped >> (code - 1) & 1) return k;
    }
    return count;
}
/* the slot the drawer opens on (spec Decision 13): the last item Sync put on at this age (`remembered`, a code, 0 = none; a
   plain release that changed gear or an A Equip, any row, in memory for the game run, one per age), when it is listed in this open,
   worn now or not. Otherwise the age's default row (adult: the sword row 0, child: the shield row 1): its worn tile, else the row's
   first tile; when that row is absent, the first tile (0; also for an empty list). An A Unequip never changes the remembered item. */
static uint32_t sync_opening_tile(uint64_t order, uint32_t count, uint32_t equipped, uint32_t remembered, uint32_t child) {
    if (remembered)
        for (uint32_t k = 0; k < count && k < SYNC_MAX_TILES; k++)
            if (nibble(order, k) == remembered) return k;
    const uint32_t row = child ? 1 : 0;
    const uint32_t t = sync_row_tile(order, count, row, equipped);
    if (t < count) return t;
    for (uint32_t k = 0; k < count && k < SYNC_MAX_TILES; k++)
        if (nibble(order, k) && row_of(nibble(order, k)) == row) return k;
    return 0;
}

/* which tiles of the drawer are light brown (bit k = slot k): per row the worn listed item's tile;
   a row with nothing worn adds nothing */
static uint32_t sync_light_mask(uint64_t order, uint32_t count, uint32_t equipped) {
    uint32_t m = 0;
    for (uint32_t r = 0; r < SYNC_ROWS; r++) {
        const uint32_t t = sync_row_tile(order, count, r, equipped);
        if (t < count && t < 32) m |= 1u << t;
    }
    return m;
}

/* the light brown look of tile k at a close, after the game reset every tile: in the cursor tile's row only the cursor tile is
   light brown; in another row that row's worn listed item's tile (none if nothing is worn). 0 for a tile or cursor past the count */
static uint32_t sync_close_look(uint64_t order, uint32_t count, uint32_t equipped, uint32_t cursor, uint32_t k, uint32_t puts_on) {
    if (k >= count || cursor >= count) return 0;
    const uint32_t kr = row_of(nibble(order, k)), cr = row_of(nibble(order, cursor));
    if (puts_on && kr == cr) return k == cursor;   /* a close that puts nothing on (neutral, after an A) leaves every row on its worn tile */
    return sync_row_tile(order, count, kr, equipped) == k;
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

/* the drawer's icon for a gear table row (0-4 swords, 5-7 shields, 8-10 tunics): percent of the stock equipment icon, sideways (+ right)
   and down (+ down) in layout units, and the turn in degrees (+ clockwise). The broken knife uses the whole knife's values. The shields' dx / dy centre the visible picture (the canvas is 341 texels; visible centre
   from the canvas centre: Deku -2.5 / +3.5, Hylian 0 / -2, Mirror +0.5 / -1 texels at alpha 64; one texel is 313.8 * pct / 100 / 341 units here). The icon
   is scaled about its centre. A row outside the table is left as it was (100%, no move). */
typedef struct { int pct, dx, dy, rot; } SyncIcon;
static SyncIcon sync_icon(int row) {
    static const SyncIcon t[SYNC_GEAR_ROWS] = {
        {93, 0, 0, 25}, {192, 0, -4, 25}, {311, 140, -145, 25}, {311, 140, -145, 25}, {311, 140, -145, 25},
        {95, -3, -8, 0}, {109, -5, -4, 0}, {120, -5, -3, 0},   /* shields: Hylian and Mirror measured on screen (the picture sat 3.5 / 4 and 2.8 / 2.6 px right / low of its tile centre at 0.667 px a unit); Deku = its art value plus the mean shift (-5, -5), unmeasured */
        {88, 0, 0, 0}, {88, -5, 0, 0}, {88, -1, 0, 0}};
    static const SyncIcon plain = {100, 0, 0, 0};
    return row >= 0 && row < SYNC_GEAR_ROWS ? t[row] : plain;
}
static float sync_icon_radians(int rot_clockwise_deg) { return rot_clockwise_deg ? -(float)rot_clockwise_deg * 0.017453292f : 0.0f; }   /* the pane's Z turn is counterclockwise */

/* does closing on this tile change the worn gear? worn: bits of the worn items by table row (read before anything is equipped); code:
   the chosen tile (0 none); row: its table row, or -1. Another item changes it; the same item or no tile does not. */
static uint32_t sync_gear_changed(uint32_t worn, uint32_t code, int row) {
    if (!code || row < 0 || row >= SYNC_GEAR_ROWS) return 0;
    return !(worn >> row & 1u);
}
/* the close function compares the R item it read before (w20) with a local (the aimed tile's value); equal keeps the plain close sound,
   different plays the item-change sound. Unchanged gear: the local becomes w20. Changed: the local stays, or any other value if it equals w20. */
static uint32_t sync_close_local(uint32_t changed, uint32_t local, uint32_t w20) {
    return changed ? (local != w20 ? local : w20 ^ 1u) : w20;
}

/* A in the drawer per tile state. code = the tile's code, worn = bits of the worn items (bit code - 1).
   A worn sword or shield is taken off; an item not worn is put on (replacing the row's worn one); the worn tunic does nothing. */
enum { SYNC_A_NONE = 0, SYNC_A_EQUIP = 1, SYNC_A_UNEQUIP = 2 };
static uint32_t sync_a_action(uint32_t code, uint32_t worn) {
    if (code < 1 || code > SYNC_GEAR_ROWS) return SYNC_A_NONE;
    const uint32_t on = worn >> (code - 1) & 1u;
    if (!on) return SYNC_A_EQUIP;
    return sync_is_tunic(code) ? SYNC_A_NONE : SYNC_A_UNEQUIP;
}
/* the A prompt's word for an action; the empty string shows nothing */
static const char *sync_a_label(uint32_t action) {
    return action == SYNC_A_EQUIP ? "Equip" : action == SYNC_A_UNEQUIP ? "Unequip" : "";
}
/* a release after any A in this open only closes (the cursor's tile is not put on); with no A it is the plain release */
static uint32_t sync_release_closes_only(uint32_t a_this_open) { return a_this_open != 0; }
/* A seen on any pad (time-based across pads, as Masquerade's other-drawer window): stamps *last when the held word has A; true while A was
   seen within the window. The window of a stuck A is 0.5 s, and one press seen by two pads in a frame is told by the dedupe window. */
#define SYNC_A_STUCK_NS 500000000ull
#define SYNC_WAKE_NS 400000000ull   /* the drawer's emitter wakes this long after it was last put to sleep, closed */
#define SYNC_DRAWER_L_NS 250000000ull   /* L unseen this long = the drawer is closed */
#define SYNC_A_DEDUPE_NS 50000000ull
static uint32_t sync_a_seen(uint32_t held, uint64_t now, uint64_t *last, uint64_t window) {
    if (held & 1u) *last = now;
    return *last && now - *last <= window;
}
/* a press edge counts only when no pad showed A in the dedupe window before (the same press on a child pad updated in the same frame is one A) */
static uint32_t sync_a_edge_ok(uint64_t now, uint64_t last_seen, uint64_t window) { return !last_seen || now - last_seen > window; }
/* The press edge per pad object, from the RAW A bit (before our strip) of the same pad's previous call: a held A is never new, whatever
   a_hidden says. A pad seen the first time has no edge (its previous bit is taken as the current one). 16 pads, replaced round-robin. */
#define SYNC_PADA_N 16
typedef struct { uint64_t ctl[SYNC_PADA_N]; uint8_t raw[SYNC_PADA_N]; uint32_t next; } SyncPadA;
static uint32_t sync_pad_a_edge(SyncPadA *t, uint64_t ctl, uint32_t raw_held) {
    const uint8_t now = raw_held & 1u;
    for (uint32_t i = 0; i < SYNC_PADA_N; i++)
        if (t->ctl[i] == ctl) { const uint32_t e = now && !t->raw[i]; t->raw[i] = now; return e; }
    const uint32_t k = t->next++ % SYNC_PADA_N;
    t->ctl[k] = ctl, t->raw[k] = now;
    return 0;
}
/* an edge counts when the pad's own raw edge is there and no pad showed A in the dedupe window before (one press on two pad objects is one A) */
static uint32_t sync_a_edge_take(uint32_t pad_edge, uint64_t now, uint64_t last_seen, uint64_t window) { return pad_edge && sync_a_edge_ok(now, last_seen, window); }
/* the worn bits after a re-read: a tunic is always worn, so a read of 0 is a failed read and the bits known before are kept (a 0 here made every tile read "Equip") */
static uint32_t sync_worn_keep(uint32_t known, uint32_t read) { return read ? read : known; }
/* a hidden A is let go when the drawer is closed and no pad has shown A held for the window (a pad that stopped updating cannot hold it hidden) */
static uint32_t sync_a_stuck_clear(uint32_t live, uint32_t hidden, uint64_t now, uint64_t last_seen, uint64_t window) {
    return hidden && !live && (!last_seen || now - last_seen > window);
}
/* A is stripped only while Sync's drawer is really open: the open flag (set at the open, cleared at the close), the captured screen/list
   and L seen held within the window. The screen and list stay set after a close and the pause Equipment/Items screens are other uses of
   the same screen object, so those alone must never gate the strip. L not seen = the drawer is closed (release, B cancel, the game closing it). */
static uint32_t sync_strip_live(uint32_t open_flag, uint32_t mode, uint32_t screen, uint32_t order, uint64_t now, uint64_t l_last, uint64_t window) {
    return open_flag && mode && screen && order && l_last && now - l_last <= window ? 1 : 0;
}
/* the drawer's emitter was put to sleep (so the game's own choose/close sounds do not play over the item's own sound): wake it once the
   A's or the close's own sounds are past (open or closed: the cursor's move sounds after an A in the same open are the drawer's too).
   at: when it was last put to sleep */
static uint32_t sync_wake_due(uint32_t slept, uint64_t now, uint64_t at, uint64_t window) {
    return slept && (!at || now - at > window) ? 1 : 0;
}
/* the close function's own Assign animation (and the cursor tile's light brown) only when the release really puts the cursor's item on:
   a plain release (no A this open) after the cursor moved onto an item that was equipped. Neutral and after-A closes play none. */
static uint32_t sync_close_plays_assign(uint32_t closes_only, uint32_t moved, uint32_t equipped_by_release) { return !closes_only && moved && equipped_by_release; }
/* the close's Assign animation call is skipped only in Sync's own close (ours: set by Sync's assign for the open L drawer) that puts nothing on:
   the mask and R drawers' closes never match (their assign leaves ours at 0) */
static uint32_t sync_close_skips_play(uint32_t ours, uint32_t puts_on) { return ours && !puts_on; }

/* ---- Equipment sounds, the single close pop, the slot bounces --------------------------------------------------------- */
/* The pause emitter's kind per gear row (0-4 swords, 5-7 shields, 8-10 tunics), measured on the Equipment screen (Kokiri 0, Master 1,
   Biggoron 2, Deku 5, Hylian 6, Mirror 7, every tunic 8). Giant's Knife and the broken knife (rows 2, 4) are not measured and the game's
   mapping was not found: they use Biggoron's kind 2. A row outside the table plays the generic equip (9) / unequip (10) sound. */
static uint32_t sync_sound_kind(int row, uint32_t unequip) {
    static const uint8_t k[SYNC_GEAR_ROWS] = {0, 1, 2, 2, 2, 5, 6, 7, 8, 8, 8};
    return row >= 0 && row < SYNC_GEAR_ROWS ? k[row] : unequip ? 10u : 9u;
}
/* the state before the press: 1 = the item was not worn (the press equips), 2 = it was (the press unequips) */
static uint32_t sync_sound_state(uint32_t unequip) { return unequip ? 2u : 1u; }
/* a plain release (no A this open) that changes gear plays the item's equip sound; after an A the A played it */
static uint32_t sync_release_item_sound(uint32_t a_this_open, uint32_t gear_changed) { return !a_this_open && gear_changed; }
