/* Host logic test for Sync's pure drawer rules (hhs_sync_logic.h). No guest memory, no game. Exits non-zero on any failure. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "hhs_sync_logic.h"

static int bad, total;
#define CHECK(name, got, want) do { total++; long g_ = (long)(got), w_ = (long)(want); \
    if (g_ != w_) { bad++; printf("FAIL sync-logic: %s: got %ld, want %ld\n", name, g_, w_); } \
    else printf("PASS sync-logic: %s\n", name); } while (0)

/* a drawer order, four bits per slot, slot 0 lowest */
static uint32_t pack(const uint32_t *codes, int n) {
    uint32_t o = 0;
    for (int i = 0; i < n; i++) o |= codes[i] << (i * 4);
    return o;
}

int main(void) {
    /* row_of: every code 0..15 (blank sword 9 is a sword row; 6 and up are the shield row otherwise) */
    static const uint32_t want_row[16] = {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1};
    for (uint32_t c = 0; c < 16; c++) { char n[32]; snprintf(n, sizeof n, "row_of(%u)", c); CHECK(n, row_of(c), want_row[c]); }

    /* direction_from_axes */
    CHECK("dir neutral", direction_from_axes(0.0f, 0.0f), 0);
    CHECK("dir neutral just under 0.5", direction_from_axes(0.49f, -0.49f), 0);
    CHECK("dir left", direction_from_axes(-1.0f, 0.0f), 1);
    CHECK("dir right", direction_from_axes(1.0f, 0.0f), 2);
    CHECK("dir up", direction_from_axes(0.0f, 1.0f), 3);
    CHECK("dir down", direction_from_axes(0.0f, -1.0f), 4);
    CHECK("dir right at 0.5", direction_from_axes(0.5f, 0.0f), 2);
    CHECK("dir diagonal tie right", direction_from_axes(0.8f, 0.8f), 2);
    CHECK("dir diagonal tie left", direction_from_axes(-0.8f, -0.8f), 1);
    CHECK("dir y wins when larger", direction_from_axes(0.6f, -0.9f), 4);
    CHECK("dir NaN x", direction_from_axes(NAN, 1.0f), 0);
    CHECK("dir NaN y", direction_from_axes(1.0f, NAN), 0);

    /* a two-row order with both blanks: swords row = slots 0,1 (blank sword 9, Kokiri 1); shields row = slots 2,3,4 (6, blank 10, 7) */
    const uint32_t codes[5] = {9, 1, 6, 10, 7};
    const uint32_t order = pack(codes, 5);
    CHECK("nibble 3", nibble(order, 3), 10);
    const uint32_t wrow[5] = {0, 0, 1, 1, 1}, wcol[5] = {0, 1, 0, 1, 2}, wwid[5] = {2, 2, 3, 3, 3};
    for (uint32_t i = 0; i < 5; i++) {
        char n[48]; const Tile t = grid_tile(order, 5, i);
        snprintf(n, sizeof n, "tile %u row", i); CHECK(n, t.row, wrow[i]);
        snprintf(n, sizeof n, "tile %u col", i); CHECK(n, t.col, wcol[i]);
        snprintf(n, sizeof n, "tile %u width", i); CHECK(n, t.width, wwid[i]);
        snprintf(n, sizeof n, "tile %u actor", i); CHECK(n, t.actor, codes[i] - 1);
    }
    int x, y;
    Tile t = grid_tile(order, 5, 0); grid_coordinates(&t, GRID_WIDTH, &x, &y);
    CHECK("coords slot 0 x", x, 0 * GRID_WIDTH - (2 - 1) * (GRID_WIDTH / 2)); CHECK("coords slot 0 y", y, GRID_ROW_Y - GRID_CENTER_Y);
    t = grid_tile(order, 5, 4); grid_coordinates(&t, GRID_WIDTH, &x, &y);
    CHECK("coords slot 4 x", x, 2 * GRID_WIDTH - (3 - 1) * (GRID_WIDTH / 2)); CHECK("coords slot 4 y", y, -GRID_ROW_Y - GRID_CENTER_Y);

    /* the native pitch fitted to the window, the arrows' offset and their child panes' shift */
    CHECK("pitch: a native pitch is used", sync_pitch_fit(300.0f), 300);
    CHECK("pitch: native rounds", sync_pitch_fit(299.6f), 300);
    CHECK("pitch: wider than 360 is used, no cap", sync_pitch_fit(500.0f), 500);
    CHECK("pitch: upper bound included", sync_pitch_fit((float)GRID_PITCH_MAX), GRID_PITCH_MAX);
    CHECK("pitch: over the bound falls back", sync_pitch_fit(801.0f), GRID_WIDTH);
    CHECK("pitch: lower bound included", sync_pitch_fit((float)GRID_PITCH_MIN), GRID_PITCH_MIN);
    CHECK("pitch: under the bound falls back", sync_pitch_fit(199.0f), GRID_WIDTH);
    CHECK("pitch: unknown (0) falls back", sync_pitch_fit(0.0f), GRID_WIDTH);
    CHECK("pitch: negative falls back", sync_pitch_fit(-300.0f), GRID_WIDTH);
    CHECK("pitch: NaN falls back", sync_pitch_fit(NAN), GRID_WIDTH);
    CHECK("arrow offset: the native half distance is used", sync_arrow_offset(500, 220), 220);
    CHECK("arrow offset: unknown native is the gap centre", sync_arrow_offset(500, 0), 250);
    CHECK("arrow offset: implausible native is the gap centre", sync_arrow_offset(500, 5), 250);
    CHECK("arrow offset: too wide native is the gap centre", sync_arrow_offset(500, 801), 250);
    CHECK("arrow kid shift: the native place is the cursor offset only", sync_arrow_kid_shift(100, -1, 220, 220), 100);
    CHECK("arrow kid shift: right arrow, wider gap", sync_arrow_kid_shift(100, 1, 250, 220), 130);
    CHECK("arrow kid shift: left arrow, wider gap", sync_arrow_kid_shift(100, -1, 250, 220), 70);
    CHECK("arrow kid shift: unknown native counts as 220", sync_arrow_kid_shift(0, 1, 230, 0), 10);
    CHECK("arrow kid shift: zero offsets keep the native place", sync_arrow_kid_shift(0, -1, 220, 220), 0);
    CHECK("arrow parent x: left at the native place", sync_arrow_parent_x(-1, 230), -230);
    CHECK("arrow parent x: right at the native place", sync_arrow_parent_x(1, 230), 230);
    CHECK("arrow parent x: unknown native is 220", sync_arrow_parent_x(1, 0), 220);
    CHECK("arrow parent x: implausible native is 220", sync_arrow_parent_x(-1, 801), -220);
    CHECK("outer usable: fresh from sort_panes", sync_outer_usable(0x1000, 0, 1, 0x2000), 1);
    CHECK("outer usable: same list layout as last time", sync_outer_usable(0x1000, 0x2000, 0, 0x2000), 1);
    CHECK("outer usable: another list layout, not fresh (possibly freed)", sync_outer_usable(0x1000, 0x2000, 0, 0x3000), 0);
    CHECK("outer usable: never noted", sync_outer_usable(0, 0x2000, 1, 0x2000), 0);
    t = grid_tile(order, 5, 4); grid_coordinates(&t, 300, &x, &y);
    CHECK("coords at pitch 300, slot 4 x", x, 2 * 300 - 300);
    t = grid_tile(order, 5, 3); grid_coordinates(&t, 300, &x, &y);
    CHECK("coords at pitch 300, slot 3 x", x, 0);

    /* grid_neighbor: 1 left, 2 right, 3 up, 4 down */
    CHECK("move right in row", grid_neighbor(order, 5, 0, 2), 1);
    CHECK("move left in row", grid_neighbor(order, 5, 1, 1), 0);
    CHECK("move right in shield row", grid_neighbor(order, 5, 2, 2), 3);
    CHECK("left edge stays", grid_neighbor(order, 5, 0, 1), 0);
    CHECK("right edge stays (sword row)", grid_neighbor(order, 5, 1, 2), 1);
    CHECK("right edge stays (shield row)", grid_neighbor(order, 5, 4, 2), 4);
    CHECK("up from sword row stays", grid_neighbor(order, 5, 1, 3), 1);
    CHECK("down from shield row stays", grid_neighbor(order, 5, 3, 4), 3);
    CHECK("down: row 0 to row 1 keeps column 0", grid_neighbor(order, 5, 0, 4), 2);
    CHECK("down: row 0 to row 1 keeps column 1", grid_neighbor(order, 5, 1, 4), 3);
    CHECK("up: row 1 to row 0 keeps column 0", grid_neighbor(order, 5, 2, 3), 0);
    CHECK("up: row 1 col 1 to row 0 col 1", grid_neighbor(order, 5, 3, 3), 1);
    CHECK("up: row 1 col 2 clamps to the shorter row's last tile", grid_neighbor(order, 5, 4, 3), 1);

    /* Y's sort hooks act only while Sync is on and its equipment drawer is the open list */
    CHECK("L drawer: the open equipment drawer", sync_l_drawer_open(1, 1, 1), 1);
    CHECK("L drawer: not with Sync off", sync_l_drawer_open(0, 1, 1), 0);
    CHECK("sort method skipped: L drawer, bit set", sync_sort_method_skips(1, 0x10), 1);
    CHECK("sort method skipped: other bits set too", sync_sort_method_skips(1, 0xff), 1);
    CHECK("sort method runs: bit clear", sync_sort_method_skips(1, 0xef), 0);
    CHECK("sort method runs: byte zero", sync_sort_method_skips(1, 0), 0);
    CHECK("sort method runs: not the L drawer", sync_sort_method_skips(0, 0x10), 0);
    CHECK("sort method runs: not the L drawer, byte 0xff", sync_sort_method_skips(0, 0xff), 0);
    CHECK("sort node flag: low bits kept, bit 31 set", sync_sort_node_flag(0x00000005u), 0x80000005u);
    CHECK("sort node flag: bit 30 cleared", sync_sort_node_flag(0x40000001u), 0x80000001u);
    CHECK("sort node flag: bit 31 already set", sync_sort_node_flag(0x80000000u), 0x80000000u);
    CHECK("sort node flag: all ones", sync_sort_node_flag(0xffffffffu), 0xbfffffffu);
    CHECK("sort node flag: zero", sync_sort_node_flag(0), 0x80000000u);
    CHECK("L drawer: not outside Armory mode (item drawer)", sync_l_drawer_open(1, 0, 1), 0);
    CHECK("Select guide shown in the drawer (the game's own icon)", sync_guide_visible(0), 1);
    CHECK("Sort guide hidden in the drawer", sync_guide_visible(1), 0);
    {   /* the first code point of the icon pane's text (UTF-8) */
        static const uint8_t rs[4] = {0xee, 0x81, 0x95, 0}, ls[4] = {0xee, 0x81, 0x94, 0}, ascii[4] = {'A', 0, 0, 0}, two[4] = {0xc3, 0xa9, 0, 0};
        static const uint8_t four[4] = {0xf0, 0x9f, 0x98, 0x80}, empty[4] = {0, 0, 0, 0}, cont[4] = {0x80, 0x81, 0x95, 0}, trunc[4] = {0xee, 0x81, 0, 0};
        static const uint8_t badc[4] = {0xee, 0x41, 0x95, 0}, over[4] = {0xc0, 0x80, 0, 0}, sur[4] = {0xed, 0xa0, 0x80, 0}, big[4] = {0xf4, 0x90, 0x80, 0x80};
        CHECK("utf8: the right stick icon (3-byte PUA)", sync_utf8_first(rs, 4), SYNC_ICON_RS);
        CHECK("utf8: the left stick icon", sync_utf8_first(ls, 4), SYNC_ICON_LS);
        CHECK("utf8: ASCII", sync_utf8_first(ascii, 4), 'A');
        CHECK("utf8: 2-byte", sync_utf8_first(two, 4), 0xe9);
        CHECK("utf8: 4-byte", sync_utf8_first(four, 4), 0x1f600);
        CHECK("utf8: empty text reads as 0", sync_utf8_first(empty, 4), 0);
        CHECK("utf8: only the first code point counts", sync_utf8_first(rs, 3), SYNC_ICON_RS);
        CHECK("utf8: a continuation byte first is bad", sync_utf8_first(cont, 4), SYNC_ICON_UNREADABLE);
        CHECK("utf8: truncated by the length", sync_utf8_first(rs, 2), SYNC_ICON_UNREADABLE);
        CHECK("utf8: truncated by a NUL", sync_utf8_first(trunc, 4), SYNC_ICON_UNREADABLE);
        CHECK("utf8: a bad continuation byte", sync_utf8_first(badc, 4), SYNC_ICON_UNREADABLE);
        CHECK("utf8: overlong", sync_utf8_first(over, 4), SYNC_ICON_UNREADABLE);
        CHECK("utf8: surrogate", sync_utf8_first(sur, 4), SYNC_ICON_UNREADABLE);
        CHECK("utf8: beyond U+10FFFF", sync_utf8_first(big, 4), SYNC_ICON_UNREADABLE);
        CHECK("utf8: no bytes", sync_utf8_first(rs, 0), SYNC_ICON_UNREADABLE);
        CHECK("utf8: no pointer", sync_utf8_first(NULL, 4), SYNC_ICON_UNREADABLE);
    }
    CHECK("icon stale: the left stick is another icon", sync_icon_stale(1, SYNC_ICON_LS, SYNC_ICON_RS), 1);
    CHECK("icon stale: the wanted icon stays", sync_icon_stale(1, SYNC_ICON_RS, SYNC_ICON_RS), 0);
    CHECK("icon stale: not set by Sync, never touched", sync_icon_stale(0, SYNC_ICON_LS, SYNC_ICON_RS), 0);
    CHECK("icon stale: unreadable pane, nothing done", sync_icon_stale(1, SYNC_ICON_UNREADABLE, SYNC_ICON_RS), 0);
    CHECK("icon stale: empty text counts as another icon", sync_icon_stale(1, 0, SYNC_ICON_RS), 1);
    CHECK("pane type: text", sync_pane_is_text(0x80914063u), 1);
    CHECK("pane type: a part (0x1800000) is not text", sync_pane_is_text(0x01914063u), 0);
    CHECK("pane type: none", sync_pane_is_text(0), 0);
    CHECK("text outside scratch: a low address is not a pointer", sync_text_outside(0x7000, 0x20000, 0x20080), 0);
    CHECK("text outside scratch: message data far away", sync_text_outside(0x8800000, 0x7f000000, 0x7f100000), 1);
    CHECK("text outside scratch: inside the scratch", sync_text_outside(0x7f000040, 0x7f000000, 0x7f100000), 0);
    CHECK("text outside scratch: at the end is outside", sync_text_outside(0x7f100000, 0x7f000000, 0x7f100000), 1);
    CHECK("text outside scratch: null", sync_text_outside(0, 0x7f000000, 0x7f100000), 0);
    CHECK("restored: the left stick", sync_icon_restored(SYNC_ICON_LS), 1);
    CHECK("restored: the right stick is not", sync_icon_restored(SYNC_ICON_RS), 0);
    CHECK("restored: unreadable is not", sync_icon_restored(SYNC_ICON_UNREADABLE), 0);
    CHECK("L drawer: not with no Armory screen open", sync_l_drawer_open(1, 1, 0), 0);
    CHECK("L drawer: not elsewhere", sync_l_drawer_open(1, 0, 0), 0);
    CHECK("L drawer: not, all off", sync_l_drawer_open(0, 0, 0), 0);
    /* the Equipment screen's order: a stable sort of the accepted codes (table row + 1) by row; the Unequip blanks go first per row after it */
    {
        static const struct { const char *name; uint32_t codes[4]; int n; uint32_t want[4]; } so[] = {
            {"adult Biggoron, Master, Hylian", {4, 2, 7}, 3, {2, 4, 7}},
            {"adult Master+Giant+Biggoron+broken, Mirror+Hylian", {5, 4, 3, 2}, 4, {2, 3, 4, 5}},
            {"adult broken Knife only, Mirror", {5, 8}, 2, {5, 8}},
            {"adult Giant's Knife, Mirror, Hylian", {3, 8, 7}, 3, {3, 7, 8}},
            {"adult Biggoron, Hylian, Mirror", {4, 7, 8}, 3, {4, 7, 8}},
            {"child Hylian, Deku, Kokiri", {7, 6, 1}, 3, {1, 6, 7}},
            {"child Deku, Kokiri", {6, 1}, 2, {1, 6}},
            {"child Kokiri, Hylian", {1, 7}, 2, {1, 7}},
            {"already ordered", {1, 6, 7}, 3, {1, 6, 7}},
        };
        for (unsigned i = 0; i < sizeof so / sizeof *so; i++) {
            uint8_t perm[8];
            const uint32_t got = sync_sort_order(pack(so[i].codes, so[i].n), so[i].n, perm);
            char n[96]; snprintf(n, sizeof n, "sort order: %s", so[i].name);
            CHECK(n, got, pack(so[i].want, so[i].n));
            int ok = 1;   /* the permutation names each accepted source once and agrees with the sorted codes */
            uint32_t seen = 0;
            for (int k = 0; k < so[i].n; k++) {
                ok &= perm[k] < so[i].n && !(seen >> perm[k] & 1) && so[i].codes[perm[k]] == so[i].want[k];
                seen |= 1u << perm[k];
            }
            snprintf(n, sizeof n, "sort permutation: %s", so[i].name);
            CHECK(n, ok, 1);
        }
        uint8_t perm[8];   /* stable: equal codes keep builder order */
        sync_sort_order(pack((const uint32_t[]){6, 1, 6}, 3), 3, perm);
        CHECK("sort stable: first 6 stays before the second", perm[1] == 0 && perm[2] == 2, 1);
        CHECK("sort of nothing", sync_sort_order(0, 0, perm), 0);
    }
    /* the opening tile: order is the built list with blanks first per row: 9 1 2 4 | 10 7 8  (Kokiri, Master, Biggoron; Hylian, Mirror) */
    {
        const uint32_t oc[7] = {9, 1, 2, 4, 10, 7, 8};
        const uint32_t oo = pack(oc, 7);
        const uint32_t kn = 1u << 1, hy = 1u << 6, mi = 1u << 7;
        CHECK("open: sword row, Master worn", sync_opening_tile(oo, 7, 0, kn | mi), 2);
        CHECK("open: sword row, nothing worn gives Unequip", sync_opening_tile(oo, 7, 0, mi), 0);
        CHECK("open: sword row, worn Giant's Knife (not listed) gives Unequip", sync_opening_tile(oo, 7, 0, 1u << 2), 0);
        CHECK("open: shield row, Mirror worn", sync_opening_tile(oo, 7, 1, kn | mi), 6);
        CHECK("open: shield row, Hylian worn", sync_opening_tile(oo, 7, 1, hy), 5);
        CHECK("open: shield row, nothing worn gives Unequip", sync_opening_tile(oo, 7, 1, kn), 4);
        CHECK("open: shield row, worn Deku (not listed) gives Unequip", sync_opening_tile(oo, 7, 1, 1u << 5), 4);
        CHECK("open: remembered row 0 ignores a worn shield", sync_opening_tile(oo, 7, 0, hy), 0);
        CHECK("open: Biggoron worn, remembered row 0", sync_opening_tile(oo, 7, 0, 1u << 3), 3);
        CHECK("open: no tile of the row (no blanks) is the count", sync_opening_tile(pack((const uint32_t[]){1, 2}, 2), 2, 1, 0), 2);
        CHECK("open: empty list is the count", sync_opening_tile(0, 0, 0, 0), 0);
    }
    /* a row that holds only its Unequip tile: up and down from it reach the other row; left/right/same-row stay */
    {
        const uint32_t sc[4] = {9, 1, 10, 7};   /* shield row has Unequip + Hylian */
        const uint32_t sc2[3] = {9, 10, 7};      /* sword row only Unequip */
        const uint32_t o2 = pack(sc2, 3);
        CHECK("only-Unequip row: up from it stays", grid_neighbor(o2, 3, 0, 3), 0);
        CHECK("only-Unequip row: left stays", grid_neighbor(o2, 3, 0, 1), 0);
        CHECK("only-Unequip row: right stays", grid_neighbor(o2, 3, 0, 2), 0);
        CHECK("only-Unequip row: down goes to the shield row's first tile", grid_neighbor(o2, 3, 0, 4), 1);
        CHECK("shield row: up from Hylian clamps to the lone Unequip tile", grid_neighbor(o2, 3, 2, 3), 0);
        const uint32_t o3 = pack(sc, 4);
        CHECK("sword row of two, down from Kokiri keeps column 1", grid_neighbor(o3, 4, 1, 4), 3);
        /* the right-edge guard: at the last tile of a row, right must stay, not wrap onto the previous column's tile */
        CHECK("right edge: last sword tile stays", grid_neighbor(o3, 4, 1, 2), 1);
        CHECK("right edge: last shield tile stays", grid_neighbor(o3, 4, 3, 2), 3);
        CHECK("right edge: lone tile stays", grid_neighbor(o2, 3, 2, 2), 2);
        CHECK("right edge: a step inside the row moves", grid_neighbor(o3, 4, 0, 2), 1);
    }
    /* the first-frames caption redirect: to the opening tile when valid, else the refresh is left alone */
    CHECK("caption: active goes to the opening tile", sync_first_caption(1, 0, 5, 7), 5);
    CHECK("caption: inactive keeps the refresh", sync_first_caption(0, 0, 5, 7), 0);
    CHECK("caption: a tile past the count keeps the refresh", sync_first_caption(1, 2, 7, 7), 2);
    CHECK("caption: opening tile = count (row has none) keeps the refresh", sync_first_caption(1, 3, sync_opening_tile(pack((const uint32_t[]){1, 2}, 2), 2, 1, 0), 2), 3);
    {   /* the reported case: Hylian worn, shield row remembered: the stock's index 0 is aimed at Hylian */
        const uint32_t oc2[7] = {9, 1, 2, 4, 10, 7, 8};
        const uint32_t o7 = pack(oc2, 7);
        CHECK("caption: Hylian worn, shield row", sync_first_caption(1, 0, sync_opening_tile(o7, 7, 1, 1u << 6), 7), 5);
        CHECK("caption: Biggoron worn, sword row", sync_first_caption(1, 0, sync_opening_tile(o7, 7, 0, 1u << 3), 7), 3);
    }
    /* the opening selection before the gate: once, a valid tile, only when it differs from the stock's index */
    CHECK("preselect: differs", sync_preselect(0, 0, 5, 7), 1);
    CHECK("preselect: already set this open", sync_preselect(1, 0, 5, 7), 0);
    CHECK("preselect: same tile", sync_preselect(0, 3, 3, 7), 0);
    CHECK("preselect: tile past count", sync_preselect(0, 0, 7, 7), 0);
    CHECK("preselect: stock index past count", sync_preselect(0, 9, 2, 7), 0);
    CHECK("pre moved: stock moved", sync_pre_moved(1, 5, 6, 7), 1);
    CHECK("pre moved: unchanged", sync_pre_moved(1, 5, 5, 7), 0);
    CHECK("pre moved: not preset", sync_pre_moved(0, 5, 6, 7), 0);
    CHECK("pre moved: past count", sync_pre_moved(1, 5, 9, 7), 0);
    {   /* the light brown tiles: one per row, the worn listed item or else the row's Unequip tile */
        const uint32_t ca[7] = {9, 1, 2, 4, 10, 7, 8};   /* adult-style order: sword blank, 3 swords, shield blank, 2 shields */
        const uint32_t cc[5] = {9, 1, 10, 7, 8};         /* a shorter (child) order */
        const uint32_t oa = pack(ca, 7), oc = pack(cc, 5);
        const uint32_t kn = 1u << 1, hy = 1u << 6, mi = 1u << 7;
        CHECK("light: adult, nothing worn: both Unequip", sync_light_mask(oa, 7, 0), (1u << 0) | (1u << 4));
        CHECK("light: adult, Master + Mirror worn", sync_light_mask(oa, 7, kn | mi), (1u << 2) | (1u << 6));
        CHECK("light: adult, Biggoron worn, no shield", sync_light_mask(oa, 7, 1u << 3), (1u << 3) | (1u << 4));
        CHECK("light: adult, worn-but-unlisted sword gives Unequip", sync_light_mask(oa, 7, 1u << 2), (1u << 0) | (1u << 4));
        CHECK("light: adult, worn-but-unlisted shield gives Unequip", sync_light_mask(oa, 7, 1u << 5), (1u << 0) | (1u << 4));
        CHECK("light: adult, Hylian only", sync_light_mask(oa, 7, hy), (1u << 0) | (1u << 5));
        CHECK("light: child, nothing worn", sync_light_mask(oc, 5, 0), (1u << 0) | (1u << 2));
        CHECK("light: child, Kokiri + Hylian worn", sync_light_mask(oc, 5, 1u | hy), (1u << 1) | (1u << 3));
        CHECK("light: child, Deku shield worn (not listed) gives Unequip", sync_light_mask(oc, 5, 1u | (1u << 5)), (1u << 1) | (1u << 2));
        CHECK("light: a row without tiles adds nothing", sync_light_mask(pack((const uint32_t[]){1, 2}, 2), 2, 1u << 1), 1u << 1);
        CHECK("light: empty list", sync_light_mask(0, 0, 0), 0);
        /* the final look at a close: the cursor's row has only the cursor tile light brown, the other row its worn / Unequip tile */
        {
            const uint32_t eq = 1u | hy;   /* Kokiri sword and Hylian shield worn */
            const uint32_t e2 = kn | mi;   /* Master (bit 1, tile 2) + Mirror */
            CHECK("close: cursor on Master: Master", sync_close_look(oa, 7, e2, 2, 2), 1);
            CHECK("close: cursor on Master: the other sword", sync_close_look(oa, 7, e2, 2, 1), 0);
            CHECK("close: cursor on Master: sword Unequip", sync_close_look(oa, 7, e2, 2, 0), 0);
            CHECK("close: cursor on Master: shield row keeps Mirror", sync_close_look(oa, 7, e2, 2, 6), 1);
            CHECK("close: cursor on Master: shield Unequip off", sync_close_look(oa, 7, e2, 2, 4), 0);
            CHECK("close: cursor on Master: other shield off", sync_close_look(oa, 7, e2, 2, 5), 0);
            CHECK("close: cursor on shield Unequip: it is lit", sync_close_look(oa, 7, e2, 4, 4), 1);
            CHECK("close: cursor on shield Unequip: Mirror off", sync_close_look(oa, 7, e2, 4, 6), 0);
            CHECK("close: cursor on shield Unequip: sword row keeps Master", sync_close_look(oa, 7, e2, 4, 2), 1);
            CHECK("close: cursor on Hylian, no sword worn: sword Unequip", sync_close_look(oa, 7, hy, 5, 0), 1);
            CHECK("close: cursor on Hylian, no sword worn: swords off", sync_close_look(oa, 7, hy, 5, 1), 0);
            CHECK("close: cursor on Hylian: Hylian", sync_close_look(oa, 7, hy, 5, 5), 1);
            CHECK("close: child list: Kokiri worn, cursor on Hylian", sync_close_look(oc, 5, eq, 3, 1), 1);
            CHECK("close: tile past count", sync_close_look(oa, 7, e2, 2, 7), 0);
            CHECK("close: cursor past count", sync_close_look(oa, 7, e2, 7, 2), 0);
        }
    }
    /* the shortcut layout guide parts the drawer adjusts are Select (shown) and Sort (hidden); Back stays, each name once */
    CHECK("guide parts", SYNC_GUIDE_COUNT, 2);
    for (int i = 0; i < SYNC_GUIDE_COUNT; i++) {
        char n[48]; snprintf(n, sizeof n, "guide %d name", i);
        CHECK(n, strncmp(sync_guide_names[i], "Pa_Guide_0", 10) == 0 && sync_guide_names[i][10] == '0' + i && !sync_guide_names[i][11], 1);
    }

    if (bad) { printf("sync-logic test: FAILED (%d of %d checks)\n", bad, total); return 1; }
    printf("sync-logic test: all %d checks passed\n", total);
    return 0;
}
