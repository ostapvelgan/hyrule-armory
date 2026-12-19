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
static uint64_t pack(const uint32_t *codes, int n) {
    uint64_t o = 0;
    for (int i = 0; i < n; i++) o |= (uint64_t)codes[i] << (i * 4);
    return o;
}

int main(void) {
    /* row_of: every code 0..15 (9-11 tunics are row 2; there are no blank codes any more, 12-15 are never built and read as shields) */
    static const uint32_t want_row[16] = {0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1};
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

    /* a two-row order, no blanks: swords row = slots 0,1 (Kokiri 1, Master 2); shields row = slots 2,3,4 (Deku 6, Hylian 7, Mirror 8) */
    const uint32_t codes[5] = {1, 2, 6, 7, 8};
    const uint64_t order = pack(codes, 5);
    CHECK("nibble 3", nibble(order, 3), 7);
    const uint32_t wrow[5] = {0, 0, 1, 1, 1}, wcol[5] = {0, 1, 0, 1, 2}, wwid[5] = {2, 2, 3, 3, 3};
    for (uint32_t i = 0; i < 5; i++) {
        char n[48]; const Tile t = grid_tile(order, 5, i);
        snprintf(n, sizeof n, "tile %u row", i); CHECK(n, t.row, wrow[i]);
        snprintf(n, sizeof n, "tile %u col", i); CHECK(n, t.col, wcol[i]);
        snprintf(n, sizeof n, "tile %u width", i); CHECK(n, t.width, wwid[i]);
        snprintf(n, sizeof n, "tile %u actor", i); CHECK(n, t.actor, codes[i] - 1);
    }
    int x, y;
    Tile t = grid_tile(order, 5, 0); grid_coordinates(&t, 2, GRID_WIDTH, &x, &y);
    CHECK("coords slot 0 x", x, 0 * GRID_WIDTH - (2 - 1) * (GRID_WIDTH / 2)); CHECK("coords slot 0 y", y, GRID_ROW3_PITCH / 2 + 45);
    t = grid_tile(order, 5, 4); grid_coordinates(&t, 2, GRID_WIDTH, &x, &y);
    CHECK("coords slot 4 x", x, 2 * GRID_WIDTH - (3 - 1) * (GRID_WIDTH / 2)); CHECK("coords slot 4 y", y, -GRID_ROW3_PITCH / 2 + 45);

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
    t = grid_tile(order, 5, 4); grid_coordinates(&t, 2, 300, &x, &y);
    CHECK("coords at pitch 300, slot 4 x", x, 2 * 300 - 300);
    t = grid_tile(order, 5, 3); grid_coordinates(&t, 2, 300, &x, &y);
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
            const uint64_t got = sync_sort_order(pack(so[i].codes, so[i].n), so[i].n, perm);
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
    /* the cursor start (Decision 13): the worn sword's tile, else the worn shield's, else the first tile. Order: Kokiri, Master, Biggoron | Hylian, Mirror */
    {
        const uint32_t oc[5] = {1, 2, 4, 7, 8};
        const uint64_t oo = pack(oc, 5);
        const uint32_t ma = 1u << 1, hy = 1u << 6, mi = 1u << 7;
        CHECK("open: Master + Mirror worn: the sword", sync_opening_tile(oo, 5, ma | mi, 0, 0), 1);
        CHECK("open: nothing worn: the first tile", sync_opening_tile(oo, 5, 0, 0, 0), 0);
        CHECK("open: Biggoron worn", sync_opening_tile(oo, 5, 1u << 3, 0, 0), 2);
        CHECK("open: adult, only Hylian worn: the sword row's first tile", sync_opening_tile(oo, 5, hy, 0, 0), 0);
        CHECK("open: adult, only Mirror worn: the sword row's first tile", sync_opening_tile(oo, 5, mi, 0, 0), 0);
        CHECK("open: sword and shield worn: the sword wins", sync_opening_tile(oo, 5, (1u << 3) | hy, 0, 0), 2);
        CHECK("open: worn Giant's Knife (not listed) + Hylian: the sword row's first tile", sync_opening_tile(oo, 5, (1u << 2) | hy, 0, 0), 0);
        CHECK("open: worn Deku (not listed) alone: the first tile", sync_opening_tile(oo, 5, 1u << 5, 0, 0), 0);
        CHECK("open: a worn tunic alone: the first tile", sync_opening_tile(oo, 5, 1u << 9, 0, 0), 0);
        CHECK("open: empty list", sync_opening_tile(0, 0, 0, 0, 0), 0);
        const uint64_t ch = pack((const uint32_t[]){1, 6}, 2);
        CHECK("open: child, Deku worn", sync_opening_tile(ch, 2, 1u << 5, 0, 1), 1);
        CHECK("open: child, only the sword worn: the shield row's first tile", sync_opening_tile(ch, 2, 1u, 0, 1), 1);
        /* the remembered item (last put on at this age) wins when listed, worn now or not */
        CHECK("open: remembered Biggoron (not worn): its tile", sync_opening_tile(oo, 5, ma, 4, 0), 2);
        CHECK("open: remembered Mirror shield, adult: its tile", sync_opening_tile(oo, 5, ma, 8, 0), 4);
        CHECK("open: remembered item worn too: its tile", sync_opening_tile(oo, 5, ma | mi, 8, 0), 4);
        CHECK("open: remembered item not listed: adult default, worn sword", sync_opening_tile(oo, 5, ma, 5, 0), 1);
        CHECK("open: remembered not listed, nothing worn: sword row first", sync_opening_tile(oo, 5, 0, 5, 0), 0);
        CHECK("open: nothing remembered, adult, shield only: sword row first", sync_opening_tile(oo, 5, hy, 0, 0), 0);
        CHECK("open: nothing remembered, child, Hylian worn: that shield", sync_opening_tile(oo, 5, hy, 0, 1), 3);
        CHECK("open: nothing remembered, child, no shield worn: shield row first", sync_opening_tile(oo, 5, ma, 0, 1), 3);
        CHECK("open: child, remembered sword: its tile", sync_opening_tile(oo, 5, hy, 4, 1), 2);
        const uint64_t os = pack((const uint32_t[]){1, 2}, 2);   /* swords only */
        CHECK("open: default row absent (child, swords only): the first tile", sync_opening_tile(os, 2, 1u << 1, 0, 1), 0);
        const uint64_t ot = pack((const uint32_t[]){9, 10}, 2);   /* tunics only */
        CHECK("open: remembered tunic listed: its tile", sync_opening_tile(ot, 2, 0, 10, 0), 1);
        CHECK("open: tunics only, nothing remembered: the first tile", sync_opening_tile(ot, 2, 1u << 9, 0, 0), 0);
        /* a row's own tile: the worn listed item, else the count (nothing is lit; no Unequip tile) */
        CHECK("row tile: sword row, Master worn", sync_row_tile(oo, 5, 0, ma), 1);
        CHECK("row tile: shield row, Mirror worn", sync_row_tile(oo, 5, 1, mi), 4);
        CHECK("row tile: sword row, nothing worn is the count", sync_row_tile(oo, 5, 0, mi), 5);
        CHECK("row tile: shield row, nothing worn is the count", sync_row_tile(oo, 5, 1, 0), 5);
        CHECK("row tile: a row without tiles is the count", sync_row_tile(oo, 5, 2, 1u << 9), 5);
    }
    /* rows of one tile, and a missing row: up and down reach the next row that has tiles; left/right/same-row stay */
    {
        const uint32_t sc[3] = {1, 7, 8}, sc2[3] = {1, 2, 7}, sc3[2] = {7, 8};
        const uint64_t o2 = pack(sc, 3), o3 = pack(sc2, 3), o4 = pack(sc3, 2);
        CHECK("one-tile row: up from it stays", grid_neighbor(o2, 3, 0, 3), 0);
        CHECK("one-tile row: left stays", grid_neighbor(o2, 3, 0, 1), 0);
        CHECK("one-tile row: right stays", grid_neighbor(o2, 3, 0, 2), 0);
        CHECK("one-tile row: down goes to the shield row's first tile", grid_neighbor(o2, 3, 0, 4), 1);
        CHECK("shield row: up from Hylian goes to the lone sword", grid_neighbor(o2, 3, 1, 3), 0);
        CHECK("shield row: up from Mirror clamps to the lone sword", grid_neighbor(o2, 3, 2, 3), 0);
        CHECK("sword row of two, down from tile 1 clamps to the lone shield", grid_neighbor(o3, 3, 1, 4), 2);
        CHECK("sword row of two, down from tile 0", grid_neighbor(o3, 3, 0, 4), 2);
        CHECK("right edge: last sword tile stays", grid_neighbor(o3, 3, 1, 2), 1);
        CHECK("right edge: lone shield tile stays", grid_neighbor(o3, 3, 2, 2), 2);
        CHECK("right edge: a step inside the row moves", grid_neighbor(o3, 3, 0, 2), 1);
        CHECK("no sword row: up stays", grid_neighbor(o4, 2, 0, 3), 0);
        CHECK("no sword row: down stays", grid_neighbor(o4, 2, 0, 4), 0);
        CHECK("no sword row: right moves", grid_neighbor(o4, 2, 0, 2), 1);
    }
    /* the first-frames caption redirect: to the opening tile when valid, else the refresh is left alone */
    CHECK("caption: active goes to the opening tile", sync_first_caption(1, 0, 5, 7), 5);
    CHECK("caption: inactive keeps the refresh", sync_first_caption(0, 0, 5, 7), 0);
    CHECK("caption: a tile past the count keeps the refresh", sync_first_caption(1, 2, 7, 7), 2);
    CHECK("caption: an empty list keeps the refresh", sync_first_caption(1, 3, sync_opening_tile(0, 0, 0, 0, 0), 0), 3);
    {   /* the reported case: Hylian worn, shield row remembered: the stock's index 0 is aimed at Hylian */
        const uint32_t oc2[5] = {1, 2, 4, 7, 8};
        const uint64_t o7 = pack(oc2, 5);
        CHECK("caption: Hylian worn, no sword (adult: the sword row)", sync_first_caption(1, 0, sync_opening_tile(o7, 5, 1u << 6, 0, 0), 5), 0);
        CHECK("caption: Biggoron worn", sync_first_caption(1, 0, sync_opening_tile(o7, 5, 1u << 3, 0, 0), 5), 2);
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
    {   /* the light brown tiles: per row the worn listed item's tile; a row with nothing worn lights nothing */
        const uint32_t ca[5] = {1, 2, 4, 7, 8};   /* adult-style order: Kokiri, Master, Biggoron | Hylian, Mirror */
        const uint32_t cc[3] = {1, 7, 8};         /* a shorter (child-style) order */
        const uint64_t oa = pack(ca, 5), oc = pack(cc, 3);
        const uint32_t ma = 1u << 1, hy = 1u << 6, mi = 1u << 7;
        CHECK("light: adult, nothing worn: nothing lit", sync_light_mask(oa, 5, 0), 0);
        CHECK("light: adult, Master + Mirror worn", sync_light_mask(oa, 5, ma | mi), (1u << 1) | (1u << 4));
        CHECK("light: adult, Biggoron worn, no shield", sync_light_mask(oa, 5, 1u << 3), 1u << 2);
        CHECK("light: adult, worn-but-unlisted sword lights nothing", sync_light_mask(oa, 5, 1u << 2), 0);
        CHECK("light: adult, worn-but-unlisted shield lights nothing", sync_light_mask(oa, 5, 1u << 5), 0);
        CHECK("light: adult, Hylian only", sync_light_mask(oa, 5, hy), 1u << 3);
        CHECK("light: child, nothing worn", sync_light_mask(oc, 3, 0), 0);
        CHECK("light: child, Kokiri + Hylian worn", sync_light_mask(oc, 3, 1u | hy), (1u << 0) | (1u << 1));
        CHECK("light: child, Deku shield worn (not listed) lights only the sword", sync_light_mask(oc, 3, 1u | (1u << 5)), 1u << 0);
        CHECK("light: a row without tiles adds nothing", sync_light_mask(pack((const uint32_t[]){1, 2}, 2), 2, 1u << 1), 1u << 1);
        CHECK("light: empty list", sync_light_mask(0, 0, 0), 0);
        /* the final look at a close: the cursor's row has only the cursor tile light brown, the other row its worn tile (or none) */
        {
            const uint32_t e2 = ma | mi;   /* Master (bit 1, tile 1) + Mirror (tile 4) */
            CHECK("close puts nothing on: cursor on an unworn sword stays neutral", sync_close_look(oa, 5, e2, 2, 2, 0), 0);
            CHECK("close puts nothing on: the worn sword keeps its look", sync_close_look(oa, 5, e2, 2, 1, 0), 1);
            CHECK("close puts on: the cursor tile gets the look", sync_close_look(oa, 5, e2, 2, 2, 1), 1);
            CHECK("close puts nothing on, nothing worn: cursor tile neutral", sync_close_look(oa, 5, 0, 1, 1, 0), 0);
            CHECK("close skip: own close putting nothing on", sync_close_skips_play(1, 0), 1);
            CHECK("close skip: own close putting on", sync_close_skips_play(1, 1), 0);
            CHECK("close skip: another drawer's close", sync_close_skips_play(0, 0), 0);
            CHECK("close: cursor on Master: Master", sync_close_look(oa, 5, e2, 1, 1, 1), 1);
            CHECK("close: cursor on Master: the other sword", sync_close_look(oa, 5, e2, 1, 2, 1), 0);
            CHECK("close: cursor on Master: Kokiri off", sync_close_look(oa, 5, e2, 1, 0, 1), 0);
            CHECK("close: cursor on Master: shield row keeps Mirror", sync_close_look(oa, 5, e2, 1, 4, 1), 1);
            CHECK("close: cursor on Master: other shield off", sync_close_look(oa, 5, e2, 1, 3, 1), 0);
            CHECK("close: cursor on Hylian: it is lit", sync_close_look(oa, 5, e2, 3, 3, 1), 1);
            CHECK("close: cursor on Hylian: Mirror off", sync_close_look(oa, 5, e2, 3, 4, 1), 0);
            CHECK("close: cursor on Hylian: sword row keeps Master", sync_close_look(oa, 5, e2, 3, 1, 1), 1);
            CHECK("close: cursor on Hylian, no sword worn: no sword lit", sync_close_look(oa, 5, hy, 3, 0, 1) + sync_close_look(oa, 5, hy, 3, 1, 1) + sync_close_look(oa, 5, hy, 3, 2, 1), 0);
            CHECK("close: cursor on Hylian, no sword worn: Hylian", sync_close_look(oa, 5, hy, 3, 3, 1), 1);
            CHECK("close: child list: Kokiri worn, cursor on Hylian: Kokiri", sync_close_look(oc, 3, 1u | hy, 1, 0, 1), 1);
            CHECK("close: child list: Kokiri worn, cursor on Hylian: Hylian", sync_close_look(oc, 3, 1u | hy, 1, 1, 1), 1);
            CHECK("close: tile past count", sync_close_look(oa, 5, e2, 1, 5, 1), 0);
            CHECK("close: cursor past count", sync_close_look(oa, 5, e2, 5, 1, 1), 0);
        }
    }

    /* ---- three rows (a tunic row: codes 9-11 Kokiri / Goron / Zora tunic; blanks 12 sword, 13 shield; up to 16 tiles) ---- */
    CHECK("codes: tunics 9-11, 16 tiles, 3 rows", SYNC_TUNIC_FIRST == 9 && SYNC_MAX_TILES == 16 && SYNC_ROWS == 3, 1);
    CHECK("is_tunic: 9-11 only", sync_is_tunic(9) && sync_is_tunic(10) && sync_is_tunic(11) && !sync_is_tunic(8) && !sync_is_tunic(12) && !sync_is_tunic(0), 1);
    CHECK("nibble beyond 16 slots reads 0", nibble(~(uint64_t)0, 16), 0);
    CHECK("nibble slot 15 reads the top four bits", nibble((uint64_t)0xb << 60, 15), 11);
    {
        /* tiles: row 0 = 0:1 1:2 2:4 | row 1 = 3:7 4:8 | row 2 = 5:9 6:10 7:11 (3 / 2 / 3) */
        const uint32_t c[8] = {1, 2, 4, 7, 8, 9, 10, 11};
        const uint64_t o = pack(c, 8);
        CHECK("rows: a tunic makes 3", sync_row_count(o, 8), 3);
        CHECK("rows: no tunic makes 2", sync_row_count(pack(c, 5), 5), 2);
        CHECK("rows: sword row only is 1", sync_row_count(pack(c, 3), 3), 1);
        CHECK("rows: nothing listed is 1 (never 0)", sync_row_count(0, 0), 1);
        const int wy[3] = {437, 45, -347};
        const uint32_t pick[3] = {0, 3, 5};
        for (int r = 0; r < 3; r++) {
            char n[48]; Tile tt = grid_tile(o, 8, pick[r]); grid_coordinates(&tt, 3, GRID_WIDTH, &x, &y);
            snprintf(n, sizeof n, "3 rows: row %d y", r); CHECK(n, y, wy[r]);
        }
        t = grid_tile(o, 8, 0); grid_coordinates(&t, 2, GRID_WIDTH, &x, &y); CHECK("2 rows: sword row y", y, 241);
        t = grid_tile(o, 8, 3); grid_coordinates(&t, 2, GRID_WIDTH, &x, &y); CHECK("2 rows: shield row y", y, -151);
        t = grid_tile(o, 8, 6); grid_coordinates(&t, 3, GRID_WIDTH, &x, &y);
        CHECK("3 rows: tunic row column 1 of 3 x", x, GRID_WIDTH - GRID_WIDTH);
        CHECK("3 rows: tunic tile row", t.row, 2);
        CHECK("3 rows: tunic tile width", t.width, 3);
        CHECK("3 rows: tunic tile actor", t.actor, 9);
        /* 3 / 2 / 3: every direction */
        CHECK("3/2/3 down from col 2 clamps to the shorter row's last", grid_neighbor(o, 8, 2, 4), 4);
        CHECK("3/2/3 down from col 0", grid_neighbor(o, 8, 0, 4), 3);
        CHECK("3/2/3 down from row 1 col 1 to row 2 col 1", grid_neighbor(o, 8, 4, 4), 6);
        CHECK("3/2/3 down from row 1 col 0 to row 2 col 0", grid_neighbor(o, 8, 3, 4), 5);
        CHECK("3/2/3 down from the last row stays", grid_neighbor(o, 8, 6, 4), 6);
        CHECK("3/2/3 up from row 2 col 2 clamps to row 1's last", grid_neighbor(o, 8, 7, 3), 4);
        CHECK("3/2/3 up from row 2 col 0", grid_neighbor(o, 8, 5, 3), 3);
        CHECK("3/2/3 up from row 1 col 1 to row 0 col 1", grid_neighbor(o, 8, 4, 3), 1);
        CHECK("3/2/3 up from the first row stays", grid_neighbor(o, 8, 1, 3), 1);
        CHECK("3/2/3 left at the row start stays (no wrap to the row above)", grid_neighbor(o, 8, 5, 1), 5);
        CHECK("3/2/3 right at the row end stays (no wrap to the row below)", grid_neighbor(o, 8, 7, 2), 7);
        CHECK("3/2/3 right inside the tunic row", grid_neighbor(o, 8, 5, 2), 6);
        CHECK("3/2/3 left inside the tunic row", grid_neighbor(o, 8, 7, 1), 6);
    }
    {   /* 3 / 3 / 1 */
        const uint32_t c[7] = {1, 2, 3, 6, 7, 8, 10};
        const uint64_t o = pack(c, 7);
        CHECK("3/3/1 down from row 0 col 2", grid_neighbor(o, 7, 2, 4), 5);
        CHECK("3/3/1 down from row 1 col 2 clamps to the lone tunic", grid_neighbor(o, 7, 5, 4), 6);
        CHECK("3/3/1 up from the lone tunic goes to row 1 col 0", grid_neighbor(o, 7, 6, 3), 3);
        CHECK("3/3/1 left from the lone tunic stays", grid_neighbor(o, 7, 6, 1), 6);
        CHECK("3/3/1 right from the lone tunic stays", grid_neighbor(o, 7, 6, 2), 6);
    }
    {   /* a gap: no shield tile at all, swords and tunics only; and tunics only */
        const uint32_t c[4] = {1, 2, 9, 10};
        const uint64_t o = pack(c, 4);
        CHECK("gap row: down skips the empty shield row", grid_neighbor(o, 4, 1, 4), 3);
        CHECK("gap row: up skips the empty shield row", grid_neighbor(o, 4, 3, 3), 1);
        CHECK("gap row: down from col 0", grid_neighbor(o, 4, 0, 4), 2);
        CHECK("gap row: rows laid out are 2 (the empty shield row takes no space)", sync_row_count(o, 4), 2);
        const uint32_t d[2] = {9, 11};
        const uint64_t od = pack(d, 2);
        CHECK("tunics only: up stays", grid_neighbor(od, 2, 1, 3), 1);
        CHECK("tunics only: down stays", grid_neighbor(od, 2, 0, 4), 0);
        CHECK("tunics only: right", grid_neighbor(od, 2, 0, 2), 1);
    }
    {   /* the cursor start and the lights with a tunic row; equipped bit = code - 1 */
        const uint32_t c[7] = {1, 2, 7, 8, 9, 10, 11};   /* swords 0,1; shields 2,3; tunics 4,5,6 */
        const uint64_t o = pack(c, 7);
        CHECK("open: only a tunic worn: the first tile", sync_opening_tile(o, 7, 1u << 9, 0, 0), 0);
        CHECK("open: Master + Goron worn: the sword", sync_opening_tile(o, 7, (1u << 1) | (1u << 9), 0, 0), 1);
        CHECK("open: Hylian + Goron worn: the sword row's first tile", sync_opening_tile(o, 7, (1u << 6) | (1u << 9), 0, 0), 0);
        CHECK("open: Mirror worn: the sword row's first tile", sync_opening_tile(o, 7, 1u << 7, 0, 0), 0);
        CHECK("row tile: tunic row, Goron worn", sync_row_tile(o, 7, 2, 1u << 9), 5);
        CHECK("row tile: tunic row, none worn is the count", sync_row_tile(o, 7, 2, 1u), 7);
        const uint64_t on = pack((const uint32_t[]){1, 2, 7, 8}, 4);
        CHECK("light: three rows, Master + Goron worn", sync_light_mask(o, 7, (1u << 1) | (1u << 9)), (1u << 1) | (1u << 5));
        CHECK("light: three rows, nothing worn: nothing", sync_light_mask(o, 7, 0), 0);
        CHECK("light: no tunic listed, no light in a tunic row", sync_light_mask(on, 4, 1u << 9), 0);
        CHECK("close: cursor on Zora: only Zora in the tunic row", sync_close_look(o, 7, 1u << 9, 6, 6, 1), 1);
        CHECK("close: cursor on Zora: worn Goron off", sync_close_look(o, 7, 1u << 9, 6, 5, 1), 0);
        CHECK("close: cursor on Zora: sword row has nothing lit", sync_close_look(o, 7, 1u << 9, 6, 0, 1), 0);
        CHECK("close: cursor on a sword: tunic row keeps the worn Goron", sync_close_look(o, 7, 1u << 9, 1, 5, 1), 1);
        CHECK("close: cursor on a sword: the first tunic is off", sync_close_look(o, 7, 1u << 9, 1, 4, 1), 0);
        CHECK("close: cursor on a sword, no tunic worn: the first tunic is off too", sync_close_look(o, 7, 0, 1, 4, 1), 0);
    }
    {   /* a 16-tile word: sort and tile reads */
        const uint32_t c[16] = {11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 10, 9, 8, 7, 11};
        const uint64_t o = pack(c, 16);
        uint8_t perm[16];
        const uint64_t got = sync_sort_order(o, 16, perm);
        uint32_t want[16]; int k = 0;
        for (uint32_t code = 1; code <= 15; code++) for (int i = 0; i < 16; i++) if (c[i] == code) want[k++] = code;
        int ok = k == 16, stable = 1;
        for (int i = 0; i < 16 && ok; i++) ok &= nibble(got, i) == want[i] && c[perm[i]] == want[i];
        for (int i = 1; i < 16; i++) if (nibble(got, i) == nibble(got, i - 1)) stable &= perm[i] > perm[i - 1];
        CHECK("sort: 16 tiles come out ascending with matching permutation", ok, 1);
        CHECK("sort: 16 tiles, equal codes keep builder order", stable, 1);
        CHECK("sort: slot 15 survives", nibble(got, 15), 11);
        const Tile last = grid_tile(o, 16, 15);
        CHECK("tile 15: row (code 11 is a tunic)", last.row, 2);
        CHECK("tile 15: actor", last.actor, 10);
        CHECK("tile 15: column (the sixth tunic tile)", last.col, 5);
        CHECK("sort: n above 16 is clamped", sync_sort_order(o, 99, perm), got);
        CHECK("neighbor: slot 15 right stays", grid_neighbor(o, 16, 15, 2), 15);
        CHECK("neighbor: slot 15 up lands on the shield row (its last tile)", grid_neighbor(o, 16, 15, 3), 14);
    }
    {   /* two-row orders equal the old two-row answers: all owned combinations, a reference of the old rules (same row of the other kind, column clamped) */
        int bad_nb = 0, bad_row = 0, bad_y = 0, nord = 0;
        for (uint32_t sw = 1; sw < 32; sw++) for (uint32_t sh = 1; sh < 8; sh++) {
            uint32_t c[10]; int n = 0;
            for (uint32_t b = 0; b < 5; b++) if (sw >> b & 1) c[n++] = 1 + b;
            for (uint32_t b = 0; b < 3; b++) if (sh >> b & 1) c[n++] = 6 + b;
            const uint64_t o = pack(c, n);
            nord++;
            bad_row += sync_row_count(o, n) != 2;
            int rowstart[2] = {0, 0}, rowlen[2] = {0, 0};
            for (int i = 0; i < n; i++) { const int r = c[i] >= 6; if (!rowlen[r]) rowstart[r] = i; rowlen[r]++; }
            for (int i = 0; i < n; i++) {
                const int r = c[i] >= 6, col = i - rowstart[r];
                const int other = !r;
                const int clamp = col < rowlen[other] ? col : rowlen[other] - 1;
                const uint32_t vert = rowstart[other] + clamp;
                const uint32_t want_up = r ? vert : (uint32_t)i, want_down = r ? (uint32_t)i : vert;
                const uint32_t want_l = col ? (uint32_t)i - 1 : (uint32_t)i, want_r = col + 1 < rowlen[r] ? (uint32_t)i + 1 : (uint32_t)i;
                bad_nb += grid_neighbor(o, n, i, 3) != want_up || grid_neighbor(o, n, i, 4) != want_down
                       || grid_neighbor(o, n, i, 1) != want_l || grid_neighbor(o, n, i, 2) != want_r;
                Tile tt = grid_tile(o, n, i); int xx, yy;
                grid_coordinates(&tt, sync_row_count(o, n), GRID_WIDTH, &xx, &yy);
                bad_y += yy != (r ? -151 : 241);
            }
        }
        CHECK("two rows: 217 owned combinations built (both rows non-empty)", nord, 217);
        CHECK("two rows: always laid out as 2 rows", bad_row, 0);
        CHECK("two rows: every neighbour equals the old rule", bad_nb, 0);
        CHECK("two rows: y is 241 / -151 (the three-row pitch)", bad_y, 0);
    }


    /* ---- absent rows take no space: the rows present sit together, centred as the full drawer is ---- */
    {
        int x, y; Tile t;
        /* shields only (child with no sword): one row, centred: y -80 */
        const uint32_t sh[2] = {6, 7}; const uint64_t osh = pack(sh, 2);
        CHECK("shields only: 1 row", sync_row_count(osh, 2), 1);
        t = grid_tile(osh, 2, 0); grid_coordinates(&t, 1, GRID_WIDTH, &x, &y);
        CHECK("shields only: y centred", y, 45);
        CHECK("shields only: slot 0", t.slot, 0);
        /* a lone tile in a lone row */
        const uint32_t one[1] = {1}; const uint64_t o1 = pack(one, 1);
        t = grid_tile(o1, 1, 0); grid_coordinates(&t, sync_row_count(o1, 1), GRID_WIDTH, &x, &y);
        CHECK("one tile: y centred", y, 45); CHECK("one tile: x centred", x, 0);
        /* swords + tunics, no shields: 2 rows, tunic row where the shield row would be */
        const uint32_t st[3] = {1, 2, 9}; const uint64_t ost = pack(st, 3);
        CHECK("swords+tunics: 2 rows", sync_row_count(ost, 3), 2);
        t = grid_tile(ost, 3, 0); grid_coordinates(&t, 2, GRID_WIDTH, &x, &y); CHECK("swords+tunics: sword y", y, 241);
        t = grid_tile(ost, 3, 2); grid_coordinates(&t, 2, GRID_WIDTH, &x, &y); CHECK("swords+tunics: tunic y (slot 1)", y, -151);
        CHECK("swords+tunics: tunic slot", t.slot, 1);
        /* shields + tunics, no swords */
        const uint32_t ht[3] = {6, 7, 10}; const uint64_t oht = pack(ht, 3);
        t = grid_tile(oht, 3, 0); grid_coordinates(&t, sync_row_count(oht, 3), GRID_WIDTH, &x, &y); CHECK("shields+tunics: shield y", y, 241);
        t = grid_tile(oht, 3, 2); grid_coordinates(&t, sync_row_count(oht, 3), GRID_WIDTH, &x, &y); CHECK("shields+tunics: tunic y", y, -151);
        /* tunics only */
        const uint32_t tu[1] = {9}; const uint64_t otu = pack(tu, 1);
        t = grid_tile(otu, 1, 0); grid_coordinates(&t, sync_row_count(otu, 1), GRID_WIDTH, &x, &y); CHECK("tunics only: y centred", y, 45);
        /* all three rows, with a 1-tile row each: unchanged 437 / 45 / -347 */
        const uint32_t al[3] = {1, 6, 9}; const uint64_t oal = pack(al, 3);
        const int wy[3] = {437, 45, -347};
        for (uint32_t i = 0; i < 3; i++) {
            char n[48]; t = grid_tile(oal, 3, i); grid_coordinates(&t, sync_row_count(oal, 3), GRID_WIDTH, &x, &y);
            snprintf(n, sizeof n, "three 1-tile rows: row %u y", i); CHECK(n, y, wy[i]);
        }
        /* list height and caption follow the rows present: only three rows get the tall list and the lower caption */
        CHECK("list height: swords+tunics (2 rows) tall", (int)(sync_list_height(890.0f, sync_row_count(ost, 3)) + 0.5f), 2092);
        CHECK("name drop: swords+tunics (2 rows)", sync_name_drop(sync_row_count(ost, 3)), 0);
        CHECK("name drop: one row", sync_name_drop(sync_row_count(o1, 1)), 0);
        CHECK("name drop: three rows", sync_name_drop(sync_row_count(oal, 3)), 113);
        /* the game's own Quick Select check opens it only above one tile: forced open for one tile, only in the drawer */
        CHECK("open forced: one tile in the drawer", sync_open_check_forced(1, 1, 1), 1);
        CHECK("open forced: two tiles is the game's own", sync_open_check_forced(1, 1, 2), 0);
        CHECK("open forced: nothing listed stays shut", sync_open_check_forced(1, 1, 0), 0);
        CHECK("open forced: not the drawer (R drawer, other lists)", sync_open_check_forced(0, 1, 1), 0);
        CHECK("open forced: not Sync's own build (no proof)", sync_open_check_forced(1, 0, 1), 0);
    }

    /* N_SlideList_00's height: 235% of native with three rows, native for every other row count (decided from the row count, never from offsets) */
    CHECK("list height: native 890, three rows (235%)", (int)(sync_list_height(890.0f, 3) + 0.5f), 2092);
    CHECK("list height: two rows is tall", (int)(sync_list_height(890.0f, 2) + 0.5f), 2092);
    CHECK("list height: no rows (a close, the R drawer) is native", (int)sync_list_height(890.0f, 0), 890);
    CHECK("list height: one row is tall", (int)(sync_list_height(890.0f, 1) + 0.5f), 2092);
    CHECK("list size ok: 3840 x 890", sync_list_size_ok(3840.0f, 890.0f), 1);
    CHECK("list size ok: width too small", sync_list_size_ok(500.0f, 890.0f), 0);
    CHECK("list size ok: width too large", sync_list_size_ok(9000.0f, 890.0f), 0);
    CHECK("list size ok: height too small", sync_list_size_ok(3840.0f, 100.0f), 0);
    CHECK("list size ok: height too large", sync_list_size_ok(3840.0f, 2000.0f), 0);
    CHECK("list size ok: NaN width", sync_list_size_ok(NAN, 890.0f), 0);
    CHECK("list size ok: NaN height", sync_list_size_ok(3840.0f, NAN), 0);


    /* D-pad bits (16 up, 17 down, 18 left, 19 right) and axes: the D-pad wins over the left stick, which wins over the right; horizontal first */
    CHECK("dpad: none", dpad_direction(0), 0);
    CHECK("dpad: up", dpad_direction(1u << 16), 3);
    CHECK("dpad: down", dpad_direction(1u << 17), 4);
    CHECK("dpad: left", dpad_direction(1u << 18), 1);
    CHECK("dpad: right", dpad_direction(1u << 19), 2);
    CHECK("dpad: other bits (A, B, L, R) do nothing", dpad_direction(0x1 | 0x2 | (1u << 13) | (1u << 14)), 0);
    CHECK("dpad: stick bits 20-27 do nothing", dpad_direction(0x0ff00000u), 0);
    CHECK("dpad: left+up is left (horizontal wins)", dpad_direction((1u << 18) | (1u << 16)), 1);
    CHECK("dpad: left+right is left", dpad_direction((1u << 18) | (1u << 19)), 1);
    CHECK("dir: dpad over the left stick", sync_direction(1u << 17, 1.0f, 0.0f, 0.0f, 0.0f), 4);
    CHECK("dir: left stick when no dpad", sync_direction(0, 1.0f, 0.0f, 0.0f, 1.0f), 2);
    CHECK("dir: right stick when the left is neutral", sync_direction(0, 0.1f, 0.1f, 0.0f, 1.0f), 3);
    CHECK("dir: all neutral", sync_direction(0, 0.1f, 0.1f, 0.2f, -0.2f), 0);
    CHECK("dir: unrelated bits stay neutral", sync_direction(0x2001u, 0, 0, 0, 0), 0);
    /* hold repeat: a press steps at once, then after the first delay, then at the rate; release resets; at most one step a frame */
    {
        SyncRepeat r; sync_repeat_reset(&r);
        const float dt = 0.016f, delay = 0.40f, rate = 0.10f;   /* test values: the game's own bytes are read at run time */
        CHECK("repeat: neutral does not step", sync_repeat_step(&r, 0, dt, delay, rate), 0);
        CHECK("repeat: the press steps at once", sync_repeat_step(&r, 2, dt, delay, rate), 1);
        int steps = 0, frames = 0;
        for (; frames < 24; frames++) steps += sync_repeat_step(&r, 2, dt, delay, rate);   /* 24 * 16 ms = 384 ms: still inside the delay */
        CHECK("repeat: nothing before the first delay", steps, 0);
        CHECK("repeat: the first delay passes (416 ms) and steps", sync_repeat_step(&r, 2, dt, delay, rate), 1);
        steps = 0;
        for (frames = 0; frames < 6; frames++) steps += sync_repeat_step(&r, 2, dt, delay, rate);   /* 96 ms: under the rate */
        CHECK("repeat: nothing within one rate", steps, 0);
        CHECK("repeat: the next step at the rate", sync_repeat_step(&r, 2, dt, delay, rate), 1);
        sync_repeat_step(&r, 0, dt, delay, rate);
        CHECK("repeat: release resets, the next press steps at once", sync_repeat_step(&r, 2, dt, delay, rate), 1);
        for (frames = 0; frames < 30; frames++) sync_repeat_step(&r, 2, dt, delay, rate);
        CHECK("repeat: a direction change is a new press", sync_repeat_step(&r, 1, dt, delay, rate), 1);
        CHECK("repeat: and waits the first delay again", sync_repeat_step(&r, 1, dt, delay, rate), 0);
        SyncRepeat big; sync_repeat_reset(&big); sync_repeat_step(&big, 2, 5.0f, delay, rate);
        CHECK("repeat: a huge frame steps once, not many", sync_repeat_step(&big, 2, 5.0f, delay, rate), 1);
        SyncRepeat z; sync_repeat_reset(&z);
        CHECK("repeat: zero delay: the press still steps", sync_repeat_step(&z, 2, dt, 0.0f, rate), 1);
        steps = 0; for (frames = 0; frames < 100; frames++) steps += sync_repeat_step(&z, 2, dt, 0.0f, rate);
        CHECK("repeat: zero delay: never repeats", steps, 0);
        SyncRepeat nd; sync_repeat_reset(&nd); sync_repeat_step(&nd, 2, 0.0f, delay, rate);
        steps = 0; for (frames = 0; frames < 100; frames++) steps += sync_repeat_step(&nd, 2, -1.0f, delay, rate);
        CHECK("repeat: a bad dt never repeats", steps, 0);
    }

    /* the caption's drop below its native place: 80 for two rows, 113 for three (the list is taller, the rows lower) */
    CHECK("name drop: two rows", sync_name_drop(2), 0);
    CHECK("name drop: one row", sync_name_drop(1), 0);
    CHECK("name drop: no rows", sync_name_drop(0), 0);
    CHECK("name drop: three rows", sync_name_drop(3), 113);
    /* one pitch between present rows whatever their number, and the caption keeps the same clearance below the bottom row */
    {
        int x, y0, y1, y2;
        Tile a = {0}, b = {0}, c = {0};
        a.slot = 0; b.slot = 1; c.slot = 2;
        grid_coordinates(&a, 2, GRID_WIDTH, &x, &y0); grid_coordinates(&b, 2, GRID_WIDTH, &x, &y1);
        CHECK("pitch: two rows apart by the three-row pitch", y0 - y1, GRID_ROW3_PITCH);
        grid_coordinates(&a, 3, GRID_WIDTH, &x, &y0); grid_coordinates(&b, 3, GRID_WIDTH, &x, &y1); grid_coordinates(&c, 3, GRID_WIDTH, &x, &y2);
        CHECK("pitch: three rows, top pair", y0 - y1, GRID_ROW3_PITCH); CHECK("pitch: three rows, bottom pair", y1 - y2, GRID_ROW3_PITCH);
        for (uint32_t r = 1; r <= 3; r++) {
            char n[96]; Tile top = {0}; top.slot = 0; grid_coordinates(&top, r, GRID_WIDTH, &x, &y0);
            snprintf(n, sizeof n, "%u rows: caption never above the R place, never below the three-row place", r); CHECK(n, sync_name_drop(r) >= 0 && sync_name_drop(r) <= 113, 1);
            snprintf(n, sizeof n, "%u rows: caption-to-bottom-row margin at least the three-row one", r); CHECK(n, sync_bottom_y(r) + 0 >= sync_bottom_y(3) && (sync_name_drop(r) + sync_bottom_y(r) >= sync_name_drop(3) + sync_bottom_y(3) || sync_name_drop(r) == 0), 1);
            snprintf(n, sizeof n, "%u rows: list is the tall one", r); CHECK(n, (int)(sync_list_height(890.0f, r) + 0.5f), 2092);
            snprintf(n, sizeof n, "%u rows: bottom row no lower than the three-row one", r); CHECK(n, sync_bottom_y(r) >= sync_bottom_y(3), 1);
            snprintf(n, sizeof n, "%u rows: top row no higher than the three-row one", r); CHECK(n, y0 <= 437, 1);
        }
    }

    /* the drawer icon per table row: percent, sideways (+ right) and down (+ down) layout units, turn in degrees (+ clockwise) */
    {
        static const struct { int row, pct, dx, dy, rot; const char *what; } w[SYNC_GEAR_ROWS] = {
            {0, 93, 0, 0, 25, "Kokiri Sword"}, {1, 192, 0, -4, 25, "Master Sword"}, {2, 311, 140, -145, 25, "Giant's Knife"},
            {3, 311, 140, -145, 25, "Biggoron Sword"}, {4, 311, 140, -145, 25, "broken knife is the whole knife's"},
            {5, 95, -3, -8, 0, "Deku Shield"}, {6, 109, -5, -4, 0, "Hylian Shield"}, {7, 120, -5, -3, 0, "Mirror Shield"},
            {8, 88, 0, 0, 0, "Kokiri tunic"}, {9, 88, -5, 0, 0, "Goron tunic"}, {10, 88, -1, 0, 0, "Zora tunic"}};
        for (int i = 0; i < SYNC_GEAR_ROWS; i++) {
            SyncIcon ic = sync_icon(w[i].row); char n[64];
            snprintf(n, sizeof n, "icon %s pct", w[i].what); CHECK(n, ic.pct, w[i].pct);
            snprintf(n, sizeof n, "icon %s dx", w[i].what); CHECK(n, ic.dx, w[i].dx);
            snprintf(n, sizeof n, "icon %s dy", w[i].what); CHECK(n, ic.dy, w[i].dy);
            snprintf(n, sizeof n, "icon %s turn", w[i].what); CHECK(n, ic.rot, w[i].rot);
        }
        SyncIcon u = sync_icon(-1); CHECK("icon unknown row: 100%", u.pct, 100); CHECK("icon unknown row: no move", u.dx + u.dy + u.rot, 0);
        u = sync_icon(11); CHECK("icon row past the table: 100%", u.pct, 100);
        CHECK("icon turn radians: 25 degrees clockwise is -0.4363", (int)(sync_icon_radians(25) * -10000.0f + 0.5f), 4363);
        CHECK("icon turn radians: 0 is 0", (int)sync_icon_radians(0), 0);
        CHECK("icon turn radians: 0 is positive zero (no turn is stored again)", signbit(sync_icon_radians(0)) != 0, 0);
    }

    /* the close sound: changed (a double pop) only when the worn gear really changes. worn = the bits of the worn items by table row */
    {
        const uint32_t worn_kokiri = 1u << 0, worn_master_hylian = (1u << 1) | (1u << 6), none = 0;
        CHECK("close: another sword", sync_gear_changed(worn_master_hylian, 1, 0), 1);   /* code 1 = row 0 */
        CHECK("close: the same sword", sync_gear_changed(worn_master_hylian, 2, 1), 0);
        CHECK("close: the same shield", sync_gear_changed(worn_master_hylian, 7, 6), 0);
        CHECK("close: another shield", sync_gear_changed(worn_master_hylian, 6, 5), 1);
        CHECK("close: a sword with nothing worn", sync_gear_changed(none, 1, 0), 1);
        CHECK("close: the same tunic", sync_gear_changed(1u << 9, 10, 9), 0);
        CHECK("close: another tunic", sync_gear_changed((1u << 0) | (1u << 8), 10, 9), 1);
        CHECK("close: no code is no change", sync_gear_changed(worn_kokiri, 0, 0), 0);
        CHECK("close: an item without a row is no change", sync_gear_changed(none, 3, -1), 0);
        /* the compare local the close function reads: kept at the R item (w20) unless changed; then any other value */
        CHECK("close local: not changed gives w20", sync_close_local(0, 5, 9), 9);
        CHECK("close local: changed keeps a different local", sync_close_local(1, 5, 9), 5);
        CHECK("close local: changed and equal local is made different", sync_close_local(1, 9, 9) != 9, 1);
    }

    /* ---- A : the action per tile state, the prompt, the release rule, "changed since open" ---- */
    {
        const uint32_t ko = 1u, ma = 1u << 1, hy = 1u << 6, mi = 1u << 7, de = 1u << 5, gz = 1u << 9;
        CHECK("A: worn Kokiri unequips", sync_a_action(1, ko), SYNC_A_UNEQUIP);
        CHECK("A: worn Master unequips", sync_a_action(2, ma), SYNC_A_UNEQUIP);
        CHECK("A: a sword not worn equips", sync_a_action(2, ko), SYNC_A_EQUIP);
        CHECK("A: a sword not worn equips with nothing worn", sync_a_action(5, 0), SYNC_A_EQUIP);
        CHECK("A: worn Deku unequips", sync_a_action(6, de), SYNC_A_UNEQUIP);
        CHECK("A: worn Hylian unequips", sync_a_action(7, hy), SYNC_A_UNEQUIP);
        CHECK("A: worn Mirror unequips", sync_a_action(8, mi), SYNC_A_UNEQUIP);
        CHECK("A: a shield not worn equips", sync_a_action(8, hy), SYNC_A_EQUIP);
        CHECK("A: a shield not worn equips even with a sword worn", sync_a_action(7, ma), SYNC_A_EQUIP);
        CHECK("A: the worn tunic does nothing", sync_a_action(10, gz), SYNC_A_NONE);
        CHECK("A: a tunic not worn equips", sync_a_action(10, 0), SYNC_A_EQUIP);
        CHECK("A: a tunic not worn equips while another tunic is worn", sync_a_action(11, gz), SYNC_A_EQUIP);
        CHECK("A: no tile does nothing", sync_a_action(0, ma), SYNC_A_NONE);
        CHECK("A: a code past the table does nothing", sync_a_action(12, ~0u), SYNC_A_NONE);
        CHECK("prompt: equip", strcmp(sync_a_label(SYNC_A_EQUIP), "Equip"), 0);
        CHECK("prompt: unequip", strcmp(sync_a_label(SYNC_A_UNEQUIP), "Unequip"), 0);
        CHECK("prompt: nothing on the worn tunic", sync_a_label(sync_a_action(9, 1u << 8))[0], 0);
        CHECK("prompt: an unknown action is nothing", sync_a_label(7)[0], 0);
        CHECK("release: no A this open is the plain release", sync_release_closes_only(0), 0);
        CHECK("release: one A closes only", sync_release_closes_only(1), 1);
        CHECK("release: several As close only", sync_release_closes_only(3), 1);
    }

    /* the shortcut layout guide parts the drawer adjusts are Select (shown) and Sort (hidden); Back stays, each name once */
    CHECK("guide parts", SYNC_GUIDE_COUNT, 2);
    for (int i = 0; i < SYNC_GUIDE_COUNT; i++) {
        char n[48]; snprintf(n, sizeof n, "guide %d name", i);
        CHECK(n, strncmp(sync_guide_names[i], "Pa_Guide_0", 10) == 0 && sync_guide_names[i][10] == '0' + i && !sync_guide_names[i][11], 1);
    }

    /* A seen on any pad (time-based, fake clock), the edge dedupe across pads and the stuck-A bound */
    {
        const uint64_t MS = 1000000ull, W = SYNC_A_STUCK_NS, D = SYNC_A_DEDUPE_NS;
        uint64_t last = 0;
        CHECK("a seen: no A, never seen", sync_a_seen(0, 100 * MS, &last, W), 0);
        CHECK("a seen: no A leaves last at 0", last == 0, 1);
        CHECK("a seen: A held", sync_a_seen(1, 100 * MS, &last, W), 1);
        CHECK("a seen: A held stamps now", last == 100 * MS, 1);
        CHECK("a seen: other bits keep the stamp", last == 100 * MS && sync_a_seen(2, 200 * MS, &last, W) == 1 && last == 100 * MS, 1);
        CHECK("a seen: gone after the window", sync_a_seen(0, 100 * MS + W + 1, &last, W), 0);
        CHECK("a seen: just inside the window", sync_a_seen(0, 100 * MS + W, &last, W), 1);
        /* the edge: a second pad showing A in the same frame is the same press */
        CHECK("edge ok: A never seen", sync_a_edge_ok(500 * MS, 0, D), 1);
        CHECK("edge ok: another pad showed A this frame", sync_a_edge_ok(500 * MS, 500 * MS, D), 0);
        CHECK("edge ok: another pad showed A 16 ms ago", sync_a_edge_ok(516 * MS, 500 * MS, D), 0);
        CHECK("edge ok: a new press after the dedupe window", sync_a_edge_ok(500 * MS + D + 1, 500 * MS, D), 1);
        {
            SyncPadA t; memset(&t, 0, sizeof t);
            CHECK("pad edge: a pad seen the first time has no edge", sync_pad_a_edge(&t, 0x1000, 1), 0);
            CHECK("pad edge: A up", sync_pad_a_edge(&t, 0x1000, 0), 0);
            CHECK("pad edge: first press fires", sync_pad_a_edge(&t, 0x1000, 1), 1);
            CHECK("pad edge: held A is not new (a gap over the dedupe window)", sync_pad_a_edge(&t, 0x1000, 1), 0);
            CHECK("pad edge: still held", sync_pad_a_edge(&t, 0x1000, 1), 0);
            CHECK("pad edge: release", sync_pad_a_edge(&t, 0x1000, 0), 0);
            CHECK("pad edge: re-press fires again", sync_pad_a_edge(&t, 0x1000, 1), 1);
            CHECK("pad edge: other bits do not count", sync_pad_a_edge(&t, 0x2000, 2) == 0 && sync_pad_a_edge(&t, 0x2000, 2) == 0, 1);
            CHECK("pad edge: the second pad's own edge", sync_pad_a_edge(&t, 0x2000, 3), 1);
            /* the same press on two pad objects in one frame is one A */
            CHECK("edge take: first pad's edge", sync_a_edge_take(1, 900 * MS, 0, D), 1);
            CHECK("edge take: same frame on the second pad", sync_a_edge_take(1, 900 * MS, 900 * MS, D), 0);
            CHECK("edge take: a re-press after the window", sync_a_edge_take(1, 1100 * MS, 900 * MS, D), 1);
            CHECK("edge take: no pad edge, no A", sync_a_edge_take(0, 1100 * MS, 0, D), 0);
        }
        /* stuck A: hidden, drawer closed, no pad showed A for the window */
        CHECK("stuck: drawer open never clears", sync_a_stuck_clear(1, 1, 5000 * MS, 1 * MS, W), 0);
        CHECK("stuck: not hidden, nothing to clear", sync_a_stuck_clear(0, 0, 5000 * MS, 1 * MS, W), 0);
        CHECK("stuck: closed, A seen 100 ms ago, keeps", sync_a_stuck_clear(0, 1, 1000 * MS, 900 * MS, W), 0);
        CHECK("stuck: closed, A not seen past the window, clears", sync_a_stuck_clear(0, 1, 1000 * MS + W, 500 * MS, W), 1);
        CHECK("stuck: closed, A never seen, clears", sync_a_stuck_clear(0, 1, 1000 * MS, 0, W), 1);
        /* negative: a pad that stops updating (no stamps) cannot hold A hidden past the window */
        {
            uint64_t l = 0; sync_a_seen(1, 10 * MS, &l, W);
            int cleared_at = -1;
            for (int ms = 11; ms < 5000 && cleared_at < 0; ms++) { sync_a_seen(0, (uint64_t)ms * MS, &l, W); if (sync_a_stuck_clear(0, 1, (uint64_t)ms * MS, l, W)) cleared_at = ms; }
            CHECK("stuck: a silent pad is bounded to 0.5 s", cleared_at > 0 && cleared_at <= 10 + 501, 1);
        }
    }

        /* a failed (0) re-read keeps the known worn bits; a real read replaces them */
    CHECK("worn keep: failed read keeps known", sync_worn_keep(0x221u, 0), 0x221u);
    CHECK("worn keep: real read replaces", sync_worn_keep(0x221u, 0x204u), 0x204u);
    CHECK("worn keep: nothing known stays 0", sync_worn_keep(0, 0), 0);
    CHECK("worn keep: sword tile still Unequip after a failed read", sync_a_action(1, sync_worn_keep(0x221u, 0)), SYNC_A_UNEQUIP);
    CHECK("worn keep: worn tunic tile still no action", sync_a_action(10, sync_worn_keep(0x221u, 0)), SYNC_A_NONE);
    /* sounds, the single close pop, bounces */
    {
        static const uint32_t kinds[11] = {0, 1, 2, 2, 2, 5, 6, 7, 8, 8, 8};
        for (uint32_t r = 0; r < 11; r++) {
            CHECK("sound kind per row (equip)", sync_sound_kind((int)r, 0), kinds[r]);
            CHECK("sound kind per row (unequip: the item's own)", sync_sound_kind((int)r, 1), kinds[r]);
        }
        CHECK("sound kind: row out of range equips generic", sync_sound_kind(11, 0), 9);
        CHECK("sound kind: row out of range unequips generic", sync_sound_kind(-1, 1), 10);
        CHECK("sound state: equip", sync_sound_state(0), 1);
        CHECK("sound state: unequip", sync_sound_state(1), 2);
        CHECK("release item sound: plain release, gear changed", sync_release_item_sound(0, 1), 1);
        CHECK("release item sound: plain release, nothing changed", sync_release_item_sound(0, 0), 0);
        CHECK("release item sound: after A never (A played it)", sync_release_item_sound(1, 1), 0);
        for (uint32_t ch = 0; ch < 2; ch++) for (uint32_t lo = 0; lo < 3; lo++) {
            CHECK("close local: always the R item's value (single pop)", sync_close_local(0, lo, 7), 7);
        }
        /* the close's own assign animation (and the cursor tile's light brown) only when the release puts the cursor's item on */
        CHECK("close anim: plain release that put the item on", sync_close_plays_assign(0, 1, 1), 1);
        CHECK("close anim: release with no change (cursor never moved, no A)", sync_close_plays_assign(0, 0, 0), 0);
        CHECK("close anim: neutral release even if a stale done", sync_close_plays_assign(0, 0, 1), 0);
        CHECK("close anim: moved but rejected", sync_close_plays_assign(0, 1, 0), 0);
        CHECK("close anim: after an A", sync_close_plays_assign(1, 1, 1), 0);
        CHECK("close anim: after an A, cursor moved", sync_close_plays_assign(1, 0, 0), 0);
        /* the looks of a close that puts nothing on: every tile keeps its row's worn tile (a neutral, unworn first tile stays neutral) */
        {
            const uint64_t o = 0x54321ull;   /* nibbles 1..5: tiles 0..4 are rows' codes */
            for (uint32_t k = 0; k < 5; k++)
                CHECK("close look, no put-on: nothing worn, nothing light brown", sync_close_look(o, 5, 0, 0, k, 0), 0);
            CHECK("close look, put-on keeps the cursor tile lit", sync_close_look(o, 5, 0, 0, 0, 1), 1);
        }
        /* A is stripped only while Sync's drawer is open (flag), L was seen held within the window */
        {
            const uint64_t MS = 1000000ull, W3 = 250 * MS;
            CHECK("strip live: open, L seen now", sync_strip_live(1, 1, 1, 1, 1000 * MS, 1000 * MS, W3), 1);
            CHECK("strip live: open, L seen 100 ms ago (release + A same frame)", sync_strip_live(1, 1, 1, 1, 1000 * MS, 900 * MS, W3), 1);
            CHECK("strip live: closed flag, stale screen/order/mode (pause Equipment screen)", sync_strip_live(0, 1, 1, 1, 1000 * MS, 1000 * MS, W3), 0);
            CHECK("strip live: L not seen for a second (B cancel / game closed it)", sync_strip_live(1, 1, 1, 1, 2000 * MS, 1000 * MS, W3), 0);
            CHECK("strip live: L never seen", sync_strip_live(1, 1, 1, 1, 2000 * MS, 0, W3), 0);
            CHECK("strip live: no mode", sync_strip_live(1, 0, 1, 1, 1000 * MS, 1000 * MS, W3), 0);
            CHECK("strip live: no screen", sync_strip_live(1, 1, 0, 1, 1000 * MS, 1000 * MS, W3), 0);
            CHECK("strip live: no order", sync_strip_live(1, 1, 1, 0, 1000 * MS, 1000 * MS, W3), 0);
        }
        /* the drawer's own emitter sleeps while the item's own sound plays, and wakes after the window (not early) */
        {
            const uint64_t MS = 1000000ull, W4 = 400 * MS;
            CHECK("wake: nothing slept", sync_wake_due(0, 5000 * MS, 1000 * MS, W4), 0);
            CHECK("wake: too early (the A's / close's own sounds still post)", sync_wake_due(1, 1100 * MS, 1000 * MS, W4), 0);
            CHECK("wake: after the window, even with the drawer open (move sounds after an A)", sync_wake_due(1, 1500 * MS, 1000 * MS, W4), 1);
            CHECK("wake: slept at 0 ns never stays asleep", sync_wake_due(1, 900 * MS, 0, W4), 1);
        }
    }
if (bad) { printf("sync-logic test: FAILED (%d of %d checks)\n", bad, total); return 1; }
    printf("sync-logic test: all %d checks passed\n", total);
    return 0;
}
