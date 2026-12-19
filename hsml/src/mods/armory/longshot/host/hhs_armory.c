/* (hhs) Hyrule HUD Suite on Longshot: Hyrule Armory v1.1, the Sword and Shield frames beside the Item button.

   Top-right look (big icons): per item sizes and offsets, the swords turned 25 degrees clockwise (hhs_armory_logic.h), the
   order Shield, Sword, Item (a Shield alone sits next to the Item), the quick-select marker on a third, picture-less clone
   (the "L prompt" copy) that follows the Sword frame, and a short hop after a change. Still the same two hooks and the same
   game functions as below; what is new is only struct fields the game's own code reads, each proven here:
   - child layout list: layout+0x128 head, +0x130 first, +8 next. Proof: the game's attach (main+0x215DC0, ATTACH_CHILD)
     inserts into this list and the baseline's membership walk already used it on rt.
   - a child layout's key +0x13e (the pane index it hangs from), parent pane +0x108, pane count +0x13c, pane array +0x100:
     read from the game's attach and layout code (same attach); the Item button's layout is the child of rt whose key is 18,
     whose parent pane is rt's pane 18, with 23 panes (BUTTON_PANES).
   - the attach keeps child layouts sorted by the index of the pane each hangs from, and a child layout draws right after its
     parent pane. The old clones hung from the scaler (pane 11), so they drew under the Item. The Sword and L prompt clones now
     hang from pane 16 of the Item layout (ITEM_PANE), so they draw over the Item tile and its R prompt but under pane 19, the
     R item's picture (the Megaton Hammer too). Proof: the spike's child-order log (played, 2026-12-17) and that attach code.
   - the Item layout's frame in the scaler's: pane 18's translate (+0x6c, +0x70) and scale (+0x60, +0x64) in rt, then the
     layout root's own, then pane 1 (ITEM_ANCESTOR, the one pane between root and pane 16 the game moves, for the Megaton
     Hammer), then pane 16's: place = origin + scale * local. Proof: the game's transform builder (main+0x152C040) composes
     parent to child this way; played with the Hammer, the clones stayed put.
   - a pane's Z rotation at +0x68 (radians, counterclockwise positive), read by the same transform builder; stored before a
     scale change so the setter (SET_SCALE) marks the pane changed. Proof: played, the swords showed turned.
   No new function address and no new hook. Per-frame code logs nothing; each change of equipment logs the lines it always did.

   v1.1: a frame shows the equipped sword or shield only when Link owns it (the pouch's count, as the game's own lists
   ask it). Nothing here ever wrote the save; a save Hyrule Armory Sync v1.0 gave unowned gear keeps it equipped.

   A port of the Lichii release's subsdk4 module (Hyrule HUD Suite src/equipment/gear_frames.s, build key armory-release, the
   same executable in the Nintendo, PlayStation and Xbox editions; only their prompt textures differ, and those are the
   package's RomFS files). Same two hooks (registry mods.sword), same native calls, checks, numbers, order and log lines:

   - PlayerStatus init, main+0x33F6638 (bl 0xA37320, x19 = the screen): the native call first, then, once per screen and
     layout, two clones of the HUD's own Item button (Pa_SelectItem_00, PaItemBtn_00) are made with the game's part cloner
     (0x771F70) on the screen's heap, checked, given picture replacers (the equipment icon, the prompt picture in
     P_MiniGameSubIcon_00, and on the Sword frame the quick-select marker in P_AmiiboIcon_00) and attached under N_ScaleR_00,
     hidden.
   - the UI update, main+0x340A4AC (bl 0x4E5420): the native call first, then, while that screen is the live PlayerStatus:
     each frame follows Link's equipped sword / shield (GameData), requests its icon by actor name and shows the frame once
     the texture is bound, only while the HUD is shown (HUD of Time's gate) and the Item slot is; the frames sit one pitch
     (284) left of the live Item button, the Sword one more when the Shield shows; the marker rides over their gap.

   The init and the update can run on different threads: one lock makes them exclusive (the init waits briefly, the update
   skips a frame), as on Lichii. HOS_HHS_ARMORY=0 turns it off (both hooks then only make the native calls). */
#include "hhs.h"
#include "hhs_armory_logic.h"
#include <stdio.h>
#include <string.h>
#if __has_include("hhs_armory_config.h")
#include "hhs_armory_config.h"   /* the package's edition (its prompt textures are its RomFS files) */
#endif
#ifndef HHS_ARMORY_EDITION
#define HHS_ARMORY_EDITION "?"
#endif

void f_80505420(Ctx *c);   /* main+0x4E5420, the UI resource update the hook at main+0x340A4AC calls */
void f_80a57320(Ctx *c);   /* main+0xA37320, the call at main+0x33F6638 in PlayerStatus init */

enum {
    MANAGER_CELL = 0x4C7E098, FIND_SCREEN = 0x837240, OPEN_GATE = 0xA687F0, EVENT_CELL = 0x4C7E090, EVENT_BUSY = 0xBCC100, CONTROLLER_CELL = 0x4C7EF30, HOLD_MASK = 0x114, L_BIT = 13,
    GAME_DATA = 0x4C7E180, FIND_STRUCT = 0x9B3EB0, READ_MEMBER = 0xA7A860,
    POUCH_CELL = 0x4C7E0D0, OWNED_COUNT = 0x5963E0,   /* (v1.1) [[cell]] the pouch; (pouch, &name, 1, 0) -> owned count */
    PLAYER_STATUS_VTABLE = 0x4BEB710, LOAD_LAYOUT_VSLOT = 0x2C8, LOAD_LAYOUT = 0x439830,
    IS_BUILT = 0x43A540, ATTACH_CHILD = 0x215DC0, FIND_PANE = 0x43E1E0, FIND_PART = 0x43C3E0,
    SET_TRANSLATE = 0x20A3E0, SET_VISIBLE = 0x20AEA0, SET_SCALE = 0xB29B20, SET_ALPHA = 0x2D8AC0,
    SCREEN_RESOURCE = 0x20, ARCHIVE_SELECTOR = 0x58, SELECTOR_MODE = 0x48, SELECT_SCREEN_ARCHIVE = 0x377BA60,
    SELECT_ARCHIVE_VSLOT = 0x40, ARCHIVE_DATA = 0x88, SARC_VTABLE_GOT = 0x4C973D0, SARC_INIT = 0x439CC0, SARC_LOOKUP_VSLOT = 0x30,
    CLONE_PART = 0x771F70, INIT_REPLACER = 0xA374D0, REPLACER_VTABLE = 0x4BE2CB8,
    REQUEST_TEXTURE = 0xA73920, RESOLVE_TEXTURE_PATH = 0xA74090, HASH_TEXTURE_PATH = 0x1739E0, PICTURE_ACCESSOR = 0x43B700,
    FRAME_HEAP_VT = 0x4BF7400, EXP_HEAP_VT = 0x4BF72C8, MIN_HEAP_ROOM = 0x100000,
    PANE_STRIDE = 0xB0, SCALER_INDEX = 11, ITEM_INDEX = 18, BUTTON_PANES = 23, ICON_PART_PANE = 19, GLYPH_PANE = 15,
    MARKER_PANE = 20, ITEM_PANE = 16, ITEM_ANCESTOR = 1, HOP_PANE = 17, UNSEEN_LIMIT = 600, INIT_SPIN = 0x20000,
};
#define PLAYER_STATUS_HASH 0x5C7F1C3CULL
#define PARENT_HASH 0x60890B0ULL
#define SWORD_MEMBER 0xB6F13A1DULL
#define SHIELD_MEMBER 0x820A7EA3ULL

/* the release's numbers, as bit patterns (gear_frames.s .equ, from hhs/equipment_hud.py) */
static float F(uint32_t bits) { return hhs_bits_f32(bits); }
#define EQUIP_X F(0xc4108000u)      /* -578: Sword and Shield start one pitch left of the Item home (-294) */
#define ICON_Y F(0xc3810000u)       /* -258 */
#define ICON_SCALE F(0x3f1fd130u)   /* the icon inside its frame */
#define ITEM_PITCH F(0x438e0000u)   /* 284 */
#define MARKER_X F(0x43270f0fu)
#define MARKER_Y F(0x433c3c3cu)
#define MARKER_SX F(0x3f4fcd44u)
#define MARKER_SY F(0x3e1bd9f3u)
#define GLYPH_Y F(0xc3480000u)      /* -200 */
#define FRAME_SCALE F(0x3f59999au)  /* 0.85, the Item button's */
#define ICON_OFF_X F(0x40d07507u)
#define ICON_OFF_Y F(0xc0adb6dbu)

/* PaItemBtn_00 panes (index, visible): N_ShortCut, N_HUD, T_Assign_00, P_MiniGameSubIcon_00, N_Item_00, P_AmiiboIcon_00,
   N_Num_00 (REORDERED: T_Assign_00 hidden, the prompt picture replaces it) */
static const uint8_t pane_states[][2] = {{3, 0}, {9, 1}, {14, 0}, {15, 0}, {16, 1}, {20, 0}, {21, 0}};
static const char *const sword_actors[] = {"Weapon_Sword_Kokiri", "Weapon_Sword_Master", "Weapon_Sword_Giant",
                                           "Weapon_Sword_Biggoron", "Weapon_Sword_BrokenGiant", NULL};
static const char *const shield_actors[] = {"Weapon_Shield_Deku", "Weapon_Shield_Hylian", "Weapon_Shield_Mirror", NULL};

/* a picture request's state (the icon's, a prompt's, the marker's): its replacer, request hash, phase
   (0 none / hidden, 1 pending, 2 bound or shown, 3 failed) */
typedef struct { uint64_t rep; uint32_t hash, phase; } Req;
typedef struct {
    int shield;   /* 0 sword, 1 shield, 2 the L prompt copy (no icon: it carries the quick-select marker) */
    const char *prefix;
    int in_item, hop_pending, ever;   /* hangs inside the Item layout; a hop waits for the icon; an item was seen before */
    int64_t hop_due, hop_t0;
    ArmoryHold hold;   /* the L hold's edges: no bounce for gear put back as it was at the open */
    uint64_t child, pane, replacer;   /* the clone's layout runtime, its root pane, the icon's replacer */
    uint32_t actor, hash, phase, polls;
    Req glyph;
} Block;

static Block sword = {.shield = 0, .prefix = "[armory] sword: "}, shield = {.shield = 1, .prefix = "[armory] shield: "},
             lprompt = {.shield = 2, .prefix = "[armory] L prompt: "};
static uint64_t item_host;     /* the Item button's layout (the child of rt hanging from pane 18), found at init */
static uint64_t marker_root;   /* the root pane the marker rides on: the L prompt clone, else the Sword frame */
static Req marker;                 /* the shared page's marker state */
static uint64_t st_screen, st_layout;
static uint32_t hud_seen;          /* bit 31: seen as the live PlayerStatus; else frames not (yet) */
static SRWLOCK lock = SRWLOCK_INIT;
static const char *const SHARED = "[armory] ";

static struct {
    uint64_t scaler, item, icon_part, item_file, item_buil, file, buil, sword_btn, shield_btn, picture, marker_pane,
        marker_tex, glyph_pane, glyph_sword, glyph_shield, sword_actor[5], shield_actor[3];
} g;

static void say(const char *prefix, const char *text) { hos_log("%s%s", prefix, text); }

static int armory_on(void) {
    static int on = -1;
    if (on < 0) {
        on = hhs_env_on("HOS_HHS_ARMORY");
        if (on) {
            g.scaler = hhs_guest_copy("N_ScaleR_00");
            g.item = hhs_guest_copy("Pa_SelectItem_00");
            g.icon_part = hhs_guest_copy("Pa_ReplaceIcon_00");
            g.item_file = hhs_guest_copy("PaItemBtn_00");
            g.item_buil = hhs_guest_copy("PaItemBtn_00.buil");
            g.file = hhs_guest_copy("PaReplaceIcon_00");
            g.buil = hhs_guest_copy("PaReplaceIcon_00.buil");
            g.sword_btn = hhs_guest_copy("HyruleSwordButton");
            g.shield_btn = hhs_guest_copy("HyruleShieldButton");
            g.picture = hhs_guest_copy("P_ReplaceIcon_00");
            g.marker_pane = hhs_guest_copy("P_AmiiboIcon_00");
            g.marker_tex = hhs_guest_copy("Mod_ArmorySelect");
            g.glyph_pane = hhs_guest_copy("P_MiniGameSubIcon_00");
            g.glyph_sword = hhs_guest_copy("Mod_ArmorySword");
            g.glyph_shield = hhs_guest_copy("Mod_ArmoryShield");
            for (int i = 0; i < 5; i++) g.sword_actor[i] = hhs_guest_copy(sword_actors[i]);
            for (int i = 0; i < 3; i++) g.shield_actor[i] = hhs_guest_copy(shield_actors[i]);
            hos_log("[armory] v1.4 ready (Longshot port, %s edition; owned gear only; HOS_HHS_ARMORY)", HHS_ARMORY_EDITION);
        } else {
            hos_log("[armory] off (HOS_HHS_ARMORY=0)");
        }
    }
    return on;
}

static uint64_t pane_at(uint64_t panes, int i) { return panes + (uint64_t)i * PANE_STRIDE; }
static int visible(uint64_t pane) { return (int)(hhs_u32(pane + 0xa8) & 1); }
static void set_visible(Ctx *c, uint64_t pane, int on) { hhs_call(c, SET_VISIBLE, pane, (uint64_t)on); }
static void set_translate(Ctx *c, uint64_t pane, float x, float y) { hhs_call_xy(c, SET_TRANSLATE, pane, x, y); }
static void set_scale(Ctx *c, uint64_t pane, float x, float y) { hhs_call_xy(c, SET_SCALE, pane, x, y); }
static void set_alpha(Ctx *c, uint64_t pane, float a) { hhs_call_xy(c, SET_ALPHA, pane, a, 0.0f); }
static uint64_t heap_allocate(Ctx *c, uint64_t heap, uint64_t size) {
    return hhs_call_at5(c, hhs_u64(hhs_u64(heap) + 0x30), heap, size, 8, 0, 0);
}

static void forget_screen(void) {
    const uint64_t was = st_screen;
    st_screen = st_layout = 0;
    Block *const blocks[3] = {&sword, &shield, &lprompt};
    for (int i = 0; i < 3; i++) {
        Block *b = blocks[i];
        b->child = b->pane = b->replacer = 0;
        b->actor = b->hash = b->phase = b->polls = 0;
        b->in_item = b->hop_pending = b->ever = 0;
        b->hop_due = b->hop_t0 = 0;
        b->hold = (ArmoryHold){0, 0, 0};
        b->glyph.rep = 0, b->glyph.hash = b->glyph.phase = 0;
    }
    item_host = marker_root = 0;
    marker.rep = 0, marker.hash = marker.phase = 0;
    if (was) say(SHARED, "cleanup: discarded cached HUD references");
}

/* 1 when <buil> in the archive the loader selects (by <name> in name mode) is the descriptor the game already built from.
   s: 0x90 bytes of guest scratch. A failure logs its step and values (once per build of the screen, for the port's check). */
static int check_file(Ctx *c, uint64_t s, uint64_t screen, uint64_t name, uint64_t buil, uint64_t desc) {
    int step = 1;
    uint64_t sel = 0, key = 0, ar = 0, data = 0, vt = 0, ok = 0, f = 0, size = 0, off = 0;
    uint32_t mode = 0, magic = 0;
    const uint64_t res = hhs_u64(screen + SCREEN_RESOURCE);
    if (!res) goto fail;
    step = 2;
    sel = hhs_u64(res + ARCHIVE_SELECTOR);
    if (!sel) goto fail;
    mode = hhs_u8(sel + SELECTOR_MODE);
    if (mode == 1) {
        step = 3;
        key = hhs_call(c, SELECT_SCREEN_ARCHIVE, screen, 0);
        if (!key) goto fail;
        sel = hhs_u64(hhs_u64(screen + SCREEN_RESOURCE) + ARCHIVE_SELECTOR);
    } else {
        key = name;
    }
    step = 4;
    hhs_store64(s + 0x58, key);
    ar = hhs_call_at5(c, hhs_u64(hhs_u64(sel) + SELECT_ARCHIVE_VSLOT), sel, s + 0x58, 0, 0, 0);
    if (!ar) goto fail;
    step = 5;
    data = hhs_u64(ar + ARCHIVE_DATA);
    if (!data) goto fail;
    step = 6;
    vt = hhs_u64(HHS_M(SARC_VTABLE_GOT));
    if (!vt) goto fail;
    const uint32_t w9 = hhs_u32(data + 8);
    hhs_store64(s, vt + 0x10);
    hhs_store64(s + 8, data);
    hhs_store32(s + 0x10, w9);
    hhs_store32(s + 0x14, w9);
    for (int o = 0x18; o < 0x50; o += 8) hhs_store64(s + o, 0);
    hhs_store32(s + 0x50, 1);
    step = 7;
    ok = hhs_call(c, SARC_INIT, s, data);   /* (x0 the reader, x1 the archive's data: Lichii's x1 still held it) */
    if (!(ok & 1)) goto fail;
    hhs_store8(s + 0x1c, (uint8_t)ok);
    hhs_store64(s + 0x58, buil);
    hhs_store64(s + 0x60, 0);
    step = 8;
    f = hhs_call_at5(c, hhs_u64(hhs_u64(s) + SARC_LOOKUP_VSLOT), s, s + 0x58, s + 0x60, 0, 0);
    if (!f) goto fail;
    step = 9;
    size = hhs_u32(s + 0x64);
    if (size < 0xf0) goto fail;
    step = 10;
    magic = hhs_u32(f);
    if (magic != 0x48464642u) goto fail;
    step = 11;
    off = hhs_u64(f + 0x20);
    if (off < 0x28 || off > size - 0xf0) goto fail;
    step = 12;
    if (f + off == desc) return 1;
fail:;
    char n[40];
    hhs_text(buil, n, sizeof n);
    hos_log("[armory] check %s: step %d mode=%u sel=%#llx key=%#llx ar=%#llx data=%#llx vt=%#llx ok=%#llx f=%#llx size=%#llx "
            "magic=%08x off=%#llx f+off=%#llx desc=%#llx", n, step, mode, (unsigned long long)sel, (unsigned long long)key,
            (unsigned long long)ar, (unsigned long long)data, (unsigned long long)vt, (unsigned long long)ok,
            (unsigned long long)f, (unsigned long long)size, magic, (unsigned long long)off, (unsigned long long)(f + off),
            (unsigned long long)desc);
    return 0;
}

/* the stock Item button object (0 after logging why not). screen, root object, root runtime. */
static uint64_t find_template(Ctx *c, uint64_t s, uint64_t screen, uint64_t root, uint64_t rt) {
    const char *why = "skipped: unexpected screen loader";
    if (hhs_u64(hhs_u64(screen) + LOAD_LAYOUT_VSLOT) != HHS_M(LOAD_LAYOUT)) goto fail;
    why = "skipped: unexpected anchor or Item button template";
    const uint16_t count = hhs_u16(rt + 0x13c);
    if (count < 33 || count > 128) goto fail;
    const uint64_t panes = hhs_u64(rt + 0x100);
    if (!panes) goto fail;
    const uint64_t scaler = pane_at(panes, SCALER_INDEX);
    if (hhs_call(c, FIND_PANE, root, g.scaler) != scaler) goto fail;
    if (hhs_u64(scaler + 0x18) != rt) goto fail;
    if (!hhs_u64(root + 0x68)) goto fail;
    const uint64_t item = hhs_call(c, FIND_PART, root, g.item);   /* the Item button part, owned by this screen's root */
    if (!item || hhs_u64(item + 0x28) != screen || hhs_u64(item + 0x30) != root) goto fail;
    const uint64_t irt = hhs_u64(item + 0x80);
    if (!irt || hhs_u16(irt + 0x13c) != BUTTON_PANES) goto fail;
    const uint64_t item_desc = hhs_u64(irt + 0xf8);
    if (!item_desc || hhs_u32(item_desc + 0xd8) != 1) goto fail;   /* exactly one sub-part: the icon */
    const uint64_t icon = hhs_call(c, FIND_PART, item, g.icon_part);   /* its icon part: a 7-pane leaf */
    if (!icon) goto fail;
    const uint64_t icrt = hhs_u64(icon + 0x80);
    if (!icrt || hhs_u16(icrt + 0x13c) != 7) goto fail;
    const uint64_t icon_desc = hhs_u64(icrt + 0xf8);
    if (!icon_desc || hhs_u32(icon_desc + 0xd8)) goto fail;
    if (!check_file(c, s, screen, g.item_file, g.item_buil, item_desc) || !check_file(c, s, screen, g.file, g.buil, icon_desc)) {
        why = "skipped: Item button files did not resolve";
        goto fail;
    }
    return item;
fail:
    say(SHARED, why);
    return 0;
}

/* Request a texture by name with the same native API as Classic, hashing the path with the game's own formatter and hasher
   so readiness is tied to this exact request. s: 0x130 bytes of guest scratch. */
static void request_icon(Ctx *c, uint64_t s, uint64_t rep, uint64_t name, uint32_t *hash, uint32_t *phase, const char *prefix) {
    hhs_store64(s + 0x110, name);
    hhs_call5(c, REQUEST_TEXTURE, rep, s + 0x110, 0, 0, 0);
    hhs_store64(s + 0x10, s + 0x1c);
    hhs_store32(s + 0x18, 0x100);
    hhs_store8(s + 0x1c, 0);
    hhs_store8(s + 0x11b, 0);
    hhs_store8(s + 8, 0);
    hhs_call5(c, RESOLVE_TEXTURE_PATH, rep, s + 0x10, s + 8, 0, 0);
    *hash = (uint32_t)hhs_call(c, HASH_TEXTURE_PATH, hhs_u64(s + 0x10), 0);
    *phase = 1;
    say(prefix, "icon resource requested");
}

/* A replacer's state 3 alone can also mean the binder skipped an invalid texture: the selected request hash, the bind flag
   and the material's image handle must agree with the loaded resource */
static int check_binding(Ctx *c, uint64_t rep, uint32_t hash) {
    if (hhs_u32(rep + 0x48) != 3 || hhs_u8(rep + 0x4f)) return 0;
    const uint64_t r = hhs_u64(rep + 0x20);
    if (!(hhs_u8(r + 0xe0) & 1)) return 0;
    const uint32_t i = hhs_u32(r + 0x14);
    if (i != hhs_u32(r + 0x10) || i >= hhs_u32(r)) return 0;
    if (hhs_u32(hhs_u64(r + 8) + (uint64_t)i * 0x30 + 0x28) != hash) return 0;
    const uint64_t t = hhs_u64(r + 0x18);
    if (!t) return 0;
    const uint64_t image = hhs_u64(t + 8);
    if (!image || image == ~0ULL) return 0;
    const uint64_t acc = hhs_call(c, PICTURE_ACCESSOR, hhs_u64(rep + 0x18), 0);
    if (!acc) return 0;
    uint64_t m = hhs_u64(acc + 0x20);
    if (!m) return 0;
    m = hhs_u64(m + 0x30);
    if (!m) return 0;
    return hhs_u64(m + 0x48) == image;   /* material texture index 0 */
}

/* a replacer just made for <pane> on this screen */
static int replacer_ok(uint64_t rep, uint64_t pane, uint64_t screen, int need_resource) {
    if (hhs_u64(rep) != HHS_M(REPLACER_VTABLE) || hhs_u64(rep + 0x18) != pane || !hhs_u64(rep + 0x20)) return 0;
    const uint64_t res = hhs_u64(rep + 0x28);
    if (need_resource && !res) return 0;
    return res == hhs_u64(screen + 0x280);
}

static uint64_t init_replacer(Ctx *c, uint64_t s, uint64_t rep, uint64_t owner, uint64_t pane_name, uint64_t heap) {
    hhs_store64(s + 0x18, pane_name);
    return hhs_call8(c, INIT_REPLACER, rep, owner, s + 0x18, heap, 0, 0, 0x40, 2);
}

/* <node> in <layout>'s child list */
static int in_list(uint64_t layout, uint64_t node) {
    const uint64_t head = layout + 0x128;
    uint64_t n = hhs_u64(layout + 0x130);
    for (int k = 64; k > 0 && n && n != head; k--, n = hhs_u64(n + 8))
        if (n == node) return 1;
    return 0;
}
/* the Item button's layout: the first child of rt hanging from pane 18 with the button's 23 panes (0: not found) */
static uint64_t find_item_host(uint64_t rt) {
    const uint64_t head = rt + 0x128, item = pane_at(hhs_u64(rt + 0x100), ITEM_INDEX);
    uint64_t n = hhs_u64(rt + 0x130);
    for (int k = 64; k > 0 && n && n != head; k--, n = hhs_u64(n + 8))
        if (hhs_u16(n + 0x13e) == ITEM_INDEX && hhs_u64(n + 0x108) == item && hhs_u16(n + 0x13c) == BUTTON_PANES && hhs_u64(n + 0x100))
            return n;
    return 0;
}
static ArmoryXf pane_xf(uint64_t p) {
    ArmoryXf x = {hhs_bits_f32(hhs_u32(p + 0x6c)), hhs_bits_f32(hhs_u32(p + 0x70)), hhs_bits_f32(hhs_u32(p + 0x60)),
                  hhs_bits_f32(hhs_u32(p + 0x64))};
    return x;
}
/* the Item layout's pane ITEM_PANE frame in the scaler's (0 when not valid) */
static int item_frame(uint64_t rt, ArmoryFrame *f) {
    if (!item_host) return 0;
    const uint64_t r = hhs_u64(item_host + 0x100);
    const ArmoryXf item = pane_xf(pane_at(hhs_u64(rt + 0x100), ITEM_INDEX)), root = pane_xf(r), anc = pane_xf(pane_at(r, ITEM_ANCESTOR)),
                   host = pane_xf(pane_at(r, ITEM_PANE));
    return armory_item_frame(&item, &root, &anc, &host, f);
}

/* One clone of the Item button template: b's frame, its icon, prompt picture and (Sword) the marker. */
static void build_frame(Ctx *c, uint64_t s, Block *b, uint64_t tmpl, uint64_t screen, uint64_t rt) {
    const char *why = "skipped: HUD heap unavailable or too small";
    const uint64_t heap = hhs_u64(screen + 0x168);
    if (!heap) goto done;
    const uint64_t vt = hhs_u64(heap);
    if (vt != HHS_M(FRAME_HEAP_VT) && vt != HHS_M(EXP_HEAP_VT)) goto done;
    if (hhs_call_at5(c, hhs_u64(vt + 0x90), heap, 8, 0, 0, 0) < MIN_HEAP_ROOM) goto done;
    const uint64_t obj = heap_allocate(c, heap, 0x98);
    if (!obj) goto done;
    const uint64_t rep = heap_allocate(c, heap, 0x58);
    if (!rep) goto done;
    why = "skipped: cloned button did not validate";
    hhs_call5(c, CLONE_PART, obj, tmpl, b->shield == 1 ? g.shield_btn : g.sword_btn, 0, 0);
    if (!(hhs_call(c, IS_BUILT, obj + 0x40, 0) & 1)) goto done;
    const uint64_t crt = hhs_u64(obj + 0x80);
    if (!crt) goto done;
    const uint64_t croot = hhs_u64(crt + 0x100);
    if (!croot) goto done;
    set_visible(c, croot, 0);   /* the whole button stays hidden until its icon is bound */
    if (hhs_u16(crt + 0x13c) != BUTTON_PANES) goto done;
    /* Item-slot look: HUD frame, label and icon; no shortcut-menu frame, count, minigame or amiibo marks */
    for (size_t i = 0; i < sizeof pane_states / sizeof pane_states[0]; i++)
        set_visible(c, pane_at(croot, pane_states[i][0]), pane_states[i][1]);
    ArmoryFrame fr;
    b->in_item = b->shield != 1 && item_frame(rt, &fr);
    if (b->in_item) {   /* the same place and size, in the Item layout's frame */
        float tx, ty, sx, sy;
        armory_in_frame(&fr, EQUIP_X, ICON_Y, FRAME_SCALE, &tx, &ty, &sx, &sy);
        set_scale(c, croot, sx, sy);
        set_translate(c, croot, tx, ty);
    } else {
        set_scale(c, croot, FRAME_SCALE, FRAME_SCALE);
        set_translate(c, croot, EQUIP_X, ICON_Y);
    }
    /* the equipment icon at its Equipment-menu size and offset relative to the frame */
    set_scale(c, pane_at(croot, ICON_PART_PANE), ICON_SCALE, ICON_SCALE);
    set_translate(c, pane_at(croot, ICON_PART_PANE), ICON_OFF_X, ICON_OFF_Y);
    const uint64_t part = hhs_call(c, FIND_PART, obj, g.icon_part);
    if (!part) goto done;
    const uint64_t picture = hhs_call(c, FIND_PANE, part, g.picture);
    const uint64_t prt = hhs_u64(part + 0x80);
    if (!prt || hhs_u16(prt + 0x13c) != 7) goto done;
    const uint64_t ppanes = hhs_u64(prt + 0x100);
    if (!ppanes || picture != pane_at(ppanes, 6)) goto done;
    const uint64_t acc = hhs_call(c, PICTURE_ACCESSOR, picture, 0);
    if (!acc || !hhs_u64(acc + 0x20)) goto done;
    set_visible(c, pane_at(ppanes, 4), 0);   /* the icon's shadow: not bound by the replacer */
    set_alpha(c, picture, 1.0f);
    init_replacer(c, s, rep, part, g.picture, heap);
    if (!replacer_ok(rep, picture, screen, 1)) goto done;
    if (b->in_item) hhs_call5(c, ATTACH_CHILD, item_host, crt, pane_at(hhs_u64(item_host + 0x100), ITEM_PANE), 0, 0);
    else hhs_call5(c, ATTACH_CHILD, rt, crt, pane_at(hhs_u64(rt + 0x100), SCALER_INDEX), 0, 0);

    if (b->shield == 2) {   /* the L prompt copy shows no frame and no icon */
        set_visible(c, pane_at(croot, 9), 0);
        set_visible(c, pane_at(croot, ICON_PART_PANE), 0);
    }
    /* the prompt picture, under the frame where the Item's own label sits (T_Assign_00 at 0, -192); none on the L prompt copy */
    const uint64_t glyph = b->shield == 2 ? 0 : heap_allocate(c, heap, 0x58);
    if (b->shield == 2) {
    } else if (!glyph) {
        say(b->prefix, "prompt picture skipped");
    } else {
        const uint64_t gp = pane_at(croot, GLYPH_PANE);
        set_translate(c, gp, 0.0f, GLYPH_Y);
        set_alpha(c, gp, 1.0f);   /* local alpha before the replacer records it */
        init_replacer(c, s, glyph, obj, g.glyph_pane, heap);
        if (!replacer_ok(glyph, gp, screen, 0)) {
            say(b->prefix, "prompt picture skipped");
        } else {
            b->glyph.rep = glyph;
            request_icon(c, s, glyph, b->shield == 1 ? g.glyph_shield : g.glyph_sword, &b->glyph.hash, &b->glyph.phase, b->prefix);
        }
    }
    if (b->shield == 2 || (!b->shield && !marker.rep)) {   /* one marker: on the L prompt copy, else on the Sword button */
        const uint64_t m = heap_allocate(c, heap, 0x58);
        const uint64_t mp = pane_at(croot, MARKER_PANE);
        if (!m) {
            say(b->prefix, "quick-select marker skipped");
        } else {
            set_scale(c, mp, MARKER_SX, MARKER_SY);
            set_translate(c, mp, 0.0f, MARKER_Y);
            set_alpha(c, mp, 1.0f);
            init_replacer(c, s, m, obj, g.marker_pane, heap);
            if (!replacer_ok(m, mp, screen, 0)) {
                say(b->prefix, "quick-select marker skipped");
            } else {
                marker.rep = m;   /* the shared page's marker state */
                marker_root = croot;
                request_icon(c, s, m, g.marker_tex, &marker.hash, &marker.phase, SHARED);
            }
        }
    }
    b->child = crt, b->pane = croot, b->replacer = rep;
    why = "frame resolved and attached, initially hidden";
done:
    say(b->prefix, why);
}

/* Hook: main+0x33F6638 in PlayerStatus init (x19 = the screen). Only this hook constructs the clones. */
void hhs_armory_init(Ctx *c) {
    f_80a57320(c);
    if (!armory_on()) return;
    const uint64_t r = c->x[0], screen = c->x[19];
    int locked = 0;
    for (int spin = INIT_SPIN; spin > 0 && !locked; spin--) locked = TryAcquireSRWLockExclusive(&lock);   /* never build unlocked */
    if (!locked) {
        say(SHARED, "skipped: HUD update busy");
        return;
    }
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x140);
    if (s && hhs_u64(screen) == HHS_M(PLAYER_STATUS_VTABLE)) {
        const uint64_t root = hhs_u64(screen + 0x28), rt = root ? hhs_u64(root + 0x80) : 0;
        if (rt && !(screen == st_screen && rt == st_layout)) {
            forget_screen();
            hud_seen = 0;   /* not yet seen as the live screen */
            st_screen = screen, st_layout = rt;
            say(SHARED, "PlayerStatus initialized");
            const uint64_t tmpl = find_template(c, s, screen, root, rt);
            if (tmpl) {
                item_host = find_item_host(rt);
                if (!item_host) say(SHARED, "Item layout not found: the frames keep the old place");
                build_frame(c, s, &lprompt, tmpl, screen, rt);   /* first, so drawn first (under the frames) */
                build_frame(c, s, &shield, tmpl, screen, rt);
                build_frame(c, s, &sword, tmpl, screen, rt);   /* the Sword after the Shield, so it draws over it */
            }
        }
    }
    hhs_scratch_end(c, sp0);
    ReleaseSRWLockExclusive(&lock);
    c->x[0] = r;
}

/* L is held on any present controller (the same cell and hold words Armory Sync reads for its drawer): the drawer covers the slots */
static int l_held(void) {
    uint32_t masks = 0;
    const uint64_t cell = hhs_u64(HHS_M(CONTROLLER_CELL));
    const uint64_t ctl = (cell && !(cell & 7) && cell >= 0x10000) ? hhs_u64(cell) : 0;
    if (ctl && !(ctl & 7) && ctl >= 0x10000) {
        static const uint32_t at[3] = {0xb0, 0xd0, 0xd8};
        for (int i = 0; i < 3; i++) {
            const uint64_t p = hhs_u64(ctl + at[i]);
            if (p && !(p & 7) && p >= 0x10000) masks |= hhs_u32(p + HOLD_MASK);
        }
    }
    return (int)(masks >> L_BIT & 1);
}
/* a pending hop starts once L is up (see armory_hop_ready) */
static void hop_step(Block *b) {
    const int64_t now = hos_now_ns();
    if (b->hop_pending && armory_hop_ready(l_held(), now, &b->hop_due)) b->hop_pending = 0, b->hop_t0 = armory_hop_start(now, b->hop_due);
}

/* the gameplay HUD is really shown: HUD of Time's hud_gate, in the same order (no event flag, no event running, PlayerStatus
   visible and open) */
static int hud_visible(Ctx *c, uint64_t screen) {
    const uint64_t ev = hhs_u64(hhs_u64(HHS_M(EVENT_CELL)));
    if (!ev || (hhs_u32(ev + 0xb8) >> 14 & 1)) return 0;
    if (hhs_call(c, EVENT_BUSY, ev, 0) & 1) return 0;
    if (!(hhs_u8(screen + 0x1a8) & 1)) return 0;
    return (int)(hhs_call(c, OPEN_GATE, screen, 0) & 1);
}

/* the equipped actor's 1-based index in b's list (0: nothing supported), from GameData as Lichii reads it. s: scratch. */
static uint32_t sample_equipment(Ctx *c, uint64_t s, const Block *b, const char **name) {
    *name = NULL;
    const uint64_t gd = hhs_u64(hhs_u64(HHS_M(GAME_DATA)));
    if (!gd) return 0;
    hhs_store64(s + 0x20, 0), hhs_store64(s + 0x28, 0);
    if (!(hhs_call5(c, FIND_STRUCT, gd, s + 0x20, PARENT_HASH, 0, 0) & 1)) return 0;
    hhs_store64(s + 0x30, 0);
    if (!(hhs_call5(c, READ_MEMBER, gd, s + 0x30, s + 0x20, b->shield ? SHIELD_MEMBER : SWORD_MEMBER, 0) & 1)) return 0;
    const uint64_t str = hhs_u64(s + 0x30);
    if (!str) return 0;
    char text[64];
    size_t n = 0;
    for (; n + 1 < sizeof text; n++) {
        const uint8_t ch = hhs_u8(str + n);
        text[n] = (char)ch;
        if (!ch) break;
    }
    text[n] = 0;
    const char *const *list = b->shield ? shield_actors : sword_actors;
    for (uint32_t i = 0; list[i]; i++)
        if (!strcmp(text, list[i])) {
            /* (v1.1) and owned: the pouch's count, as the game's own lists ask it. A save that Sync v1.0 gave an unowned
               sword or shield keeps it equipped (nothing here writes the save), but its frame stays empty. Asked again when
               the equipped name changes and about twice a second */
            static uint32_t seen[2], owned[2], polls[2];
            const int k = b->shield ? 1 : 0;
            if (seen[k] != i + 1 || ++polls[k] >= 30) {
                const uint64_t pouch = hhs_u64(hhs_u64(HHS_M(POUCH_CELL)));
                uint32_t o = 0;
                if (pouch) {
                    hhs_store64(s + 0x80, s + 0x8c);   /* a local 64-byte name object, as the game's */
                    hhs_store32(s + 0x88, 0x40);
                    for (size_t j = 0; j <= n; j++) hhs_store8(s + 0x8c + j, (uint8_t)text[j]);
                    o = (int32_t)(uint32_t)hhs_call5(c, OWNED_COUNT, pouch, s + 0x80, 1, 0, 0) >= 1;
                }
                if (seen[k] == i + 1 && owned[k] == o) { polls[k] = 0; }
                else {
                    if (!o) say(b->prefix, "equipped but not obtained: frame left empty");
                    seen[k] = i + 1, owned[k] = o, polls[k] = 0;
                }
            }
            if (!owned[k]) return 0;
            *name = list[i];
            return i + 1;
        }
    return 0;
}

/* the game still holds b's clone: it is in its parent layout's child list (never built counts as held) */
static int held(Block *b, uint64_t rt) {
    if (!b->child) return 1;
    return b->in_item ? item_host && in_list(rt, item_host) && in_list(item_host, b->child) : in_list(rt, b->child);
}

/* One frame of one icon, after the shared screen and layout checks. Returns 0 hidden or nothing equipped, 1 equipped
   (pending or shown), 2 lost. */
static int update_icon(Ctx *c, uint64_t s, Block *b, int gate, uint64_t screen, uint64_t rt) {
    const uint64_t crt = b->child, croot = b->pane;
    int result = 0;
    if (!crt) return 0;   /* this icon was never built */
    if (armory_hold_step(&b->hold, l_held(), b->actor, b->hop_pending)) b->hop_pending = 0;   /* before any change of this frame is read */
    /* live list membership before any cached child data is used */
    if (!held(b, rt)) return 2;
    const uint64_t resource = hhs_u64(screen + 0x280);
    if (hhs_u64(b->replacer + 0x28) != resource) return 2;
    if (b->glyph.phase == 1) {
        if (hhs_u64(b->glyph.rep + 0x28) != resource) return 2;
        const char *msg = NULL;
        if (check_binding(c, b->glyph.rep, b->glyph.hash)) b->glyph.phase = 2, msg = "prompt picture bound and shown";
        else if (hhs_u32(b->glyph.rep + 0x48) == 4) b->glyph.phase = 3, msg = "prompt texture failed; prompt hidden";
        if (msg) {
            if (b->glyph.phase == 2) set_visible(c, pane_at(croot, GLYPH_PANE), 1);   /* the button root still shows and hides it */
            say(b->prefix, msg);
        }
    }
    if (!gate) goto hide;
    const char *name;
    const uint32_t id = sample_equipment(c, s, b, &name);
    if (!name) {
        b->ever = 1;   /* a sword or shield appearing later hops */
        if (!b->actor) goto hide;
        b->actor = 0, b->phase = b->polls = 0;
        say(b->prefix, "nothing supported equipped");
        goto hide;
    }
    result = 1;
    if (b->actor != id) {
        set_visible(c, croot, 0);
        const uint32_t old = b->actor;
        b->actor = id, b->phase = b->polls = 0;
        if (old) say(b->prefix, "equipment changed");
        if (armory_hop_arm(b->ever, hos_now_ns(), &b->hop_due)) b->hop_pending = 1;
        b->ever = 1;
        say(b->prefix, name);
        {   /* this item's size, offset and turn */
            ArmoryStyle st;
            armory_style(b->shield, id, &st);
            const uint64_t ip = pane_at(croot, ICON_PART_PANE);
            const float e = (float)st.percent / 100.0f;
            if (hhs_u32(ip + 0x68) != hhs_f32_bits(st.rot)) {   /* stored first so the setter marks the pane changed */
                hhs_store32(ip + 0x68, hhs_f32_bits(st.rot));
                set_scale(c, ip, ICON_SCALE * e + 1.0f, ICON_SCALE * e);
            }
            set_scale(c, ip, ICON_SCALE * e, ICON_SCALE * e);
            set_translate(c, ip, ICON_OFF_X + (float)st.dx, ICON_OFF_Y - (float)st.dy);
        }
        request_icon(c, s, b->replacer, (b->shield ? g.shield_actor : g.sword_actor)[id - 1], &b->hash, &b->phase, b->prefix);
        return result;
    }
    switch (b->phase) {
    case 2: hop_step(b); goto show;
    case 3: return 0;   /* failed: the Item keeps its place */
    case 1: break;
    default: return result;
    }
    if (check_binding(c, b->replacer, b->hash)) {
        b->phase = 2;
        say(b->prefix, "requested texture bound to picture");
        hop_step(b);
        goto show;
    }
    if (hhs_u32(b->replacer + 0x48) != 4 && ++b->polls < 300) return result;   /* (4: the native failed state) */
    b->phase = 3;
    say(b->prefix, "icon resource failed or timed out; pane hidden");
    return 0;
show:
    if (!visible(croot)) {
        set_visible(c, croot, 1);
        say(b->prefix, "icon pane marked visible");
    }
    return result;
hide:
    if (visible(croot)) set_visible(c, croot, 0);
    return result;
}

/* the two validated clones relative to the live Item X: one pitch left, the Sword one more while the Shield shows */
static void place_frame(Ctx *c, uint64_t p, float x) {
    if (!p || !visible(p) || x == hhs_bits_f32(hhs_u32(p + 0x6c))) return;
    set_translate(c, p, x, hhs_bits_f32(hhs_u32(p + 0x70)));
}
static void place_equipment(Ctx *c, uint64_t rt) {
    float sword_x, shield_x;
    armory_slots(hhs_bits_f32(hhs_u32(pane_at(hhs_u64(rt + 0x100), ITEM_INDEX) + 0x6c)), ITEM_PITCH,
                 sword.pane && visible(sword.pane), &sword_x, &shield_x);
    ArmoryFrame fr;
    if (!sword.in_item) {
        place_frame(c, sword.pane, sword_x);
    } else if (sword.pane && item_frame(rt, &fr)) {   /* in the Item layout's frame, which the game moves (the Megaton Hammer) */
        const uint64_t p = sword.pane;
        float tx, ty, sx, sy;
        armory_in_frame(&fr, sword_x, ICON_Y, FRAME_SCALE, &tx, &ty, &sx, &sy);
        if (sx != hhs_bits_f32(hhs_u32(p + 0x60)) || sy != hhs_bits_f32(hhs_u32(p + 0x64))) set_scale(c, p, sx, sy);
        if (tx != hhs_bits_f32(hhs_u32(p + 0x6c)) || ty != hhs_bits_f32(hhs_u32(p + 0x70))) set_translate(c, p, tx, ty);
    }
    place_frame(c, shield.pane, shield_x);
}

/* the L prompt copy's root follows the Sword frame's visibility, place and size */
static void follow_sword(Ctx *c, uint64_t p) {
    const int on = visible(sword.pane);
    if (visible(p) != on) set_visible(c, p, on);
    const float sx = hhs_bits_f32(hhs_u32(sword.pane + 0x6c)), sy = hhs_bits_f32(hhs_u32(sword.pane + 0x70));
    if (sx != hhs_bits_f32(hhs_u32(p + 0x6c)) || sy != hhs_bits_f32(hhs_u32(p + 0x70))) set_translate(c, p, sx, sy);
    const float kx = hhs_bits_f32(hhs_u32(sword.pane + 0x60)), ky = hhs_bits_f32(hhs_u32(sword.pane + 0x64));
    if (kx != hhs_bits_f32(hhs_u32(p + 0x60)) || ky != hhs_bits_f32(hhs_u32(p + 0x64))) set_scale(c, p, kx, ky);
}

/* the quick-select marker: shown once its texture is bound (it rides on the L prompt copy, which follows the Sword frame),
   centred over the Sword-Shield gap (left of the Sword) while the Shield frame shows, else over the Sword */
static void update_marker(Ctx *c, uint64_t screen) {
    if (!marker.rep || !sword.pane || !marker_root) return;
    if (hhs_u64(marker.rep + 0x28) != hhs_u64(screen + 0x280)) return;
    if (marker_root != sword.pane) follow_sword(c, marker_root);
    const uint64_t mp = pane_at(marker_root, MARKER_PANE);
    if (marker.phase == 1 && check_binding(c, marker.rep, marker.hash)) {
        marker.phase = 2;
        set_visible(c, mp, 1);
        say(SHARED, "quick-select marker bound and shown");
    }
    const float x = armory_marker_x(shield.pane && visible(shield.pane), MARKER_X);
    if (x == hhs_bits_f32(hhs_u32(mp + 0x6c))) return;
    set_translate(c, mp, x, MARKER_Y);
}

/* the hop after a change: the Item layout's pane 17 offset of the frame, along the curve, once the icon is bound */
static void run_hop(Ctx *c, Block *b) {
    if (!b->pane || !b->hop_t0) return;
    const uint64_t hp = pane_at(b->pane, HOP_PANE);
    float y = 0.0f;
    if (!armory_hop_y((double)(hos_now_ns() - b->hop_t0) / 1e6, &y)) b->hop_t0 = 0;
    if (y != hhs_bits_f32(hhs_u32(hp + 0x70))) set_translate(c, hp, hhs_bits_f32(hhs_u32(hp + 0x6c)), y);
}

/* about once a second (HOS_HHS_LAYOUT_LOG=0: off): the Item button and the two frames, local and drawn, for the parity check */
static void layout_line(uint64_t rt, int gate) {
    static int on = -1;
    static int64_t next;
    if (on < 0) on = hhs_env_on("HOS_HHS_LAYOUT_LOG");
    const int64_t now = hos_now_ns();
    if (!on || now < next) return;
    next = now + 1000000000LL;
    char line[512];
    int n = snprintf(line, sizeof line, "[armory:layout] gate=%d", gate);
    const uint64_t panes[3] = {pane_at(hhs_u64(rt + 0x100), ITEM_INDEX), sword.pane, shield.pane};
    static const char *const label[3] = {"item", "sword", "shield"};
    for (int i = 0; i < 3 && n < (int)sizeof line - 120; i++) {
        const uint64_t p = panes[i];
        if (!p) { n += snprintf(line + n, sizeof line - n, " %s=-", label[i]); continue; }
        n += snprintf(line + n, sizeof line - n, " %s=%s L(%.1f,%.1f)s(%.3f) D(%.1f,%.1f)s(%.3f)", label[i], visible(p) ? "on" : "off",
                      (double)hhs_bits_f32(hhs_u32(p + 0x6c)), (double)hhs_bits_f32(hhs_u32(p + 0x70)),
                      (double)hhs_bits_f32(hhs_u32(p + 0x60)), (double)hhs_bits_f32(hhs_u32(p + 0x4c)),
                      (double)hhs_bits_f32(hhs_u32(p + 0x50)), (double)hhs_bits_f32(hhs_u32(p + 0x28)));
    }
    if (sword.pane && marker_root) {
        const uint64_t mp = pane_at(marker_root, MARKER_PANE);
        snprintf(line + n, sizeof line - n, " marker=%s phase=%u L(%.1f,%.1f) glyphs=%u/%u", visible(mp) ? "on" : "off", marker.phase,
                 (double)hhs_bits_f32(hhs_u32(mp + 0x6c)), (double)hhs_bits_f32(hhs_u32(mp + 0x70)), sword.glyph.phase, shield.glyph.phase);
    }
    hos_log("%s", line);
}

/* Hook: main+0x340A4AC in the UI update. */
void hhs_armory_ui(Ctx *c) {
    f_80505420(c);
    if (!armory_on()) return;
    const uint64_t r = c->x[0];
    if (!TryAcquireSRWLockExclusive(&lock)) return;   /* the HUD is being built: skip this frame */
    uint64_t sp0;
    const uint64_t s = hhs_scratch(c, &sp0, 0x140);
    const uint64_t screen = st_screen;
    if (!s || !screen) goto done;
    const uint64_t mgr = hhs_screens();
    if (!mgr || hhs_call(c, FIND_SCREEN, mgr, PLAYER_STATUS_HASH) != screen) {
        /* built but not the live PlayerStatus: before it has ever been live this is the window before the game registers it,
           so wait (nothing is dereferenced); after, it is gone */
        if (hud_seen >> 31 || ++hud_seen >= UNSEEN_LIMIT) forget_screen();
        goto done;
    }
    const uint64_t root = hhs_u64(screen) == HHS_M(PLAYER_STATUS_VTABLE) ? hhs_u64(screen + 0x28) : 0;
    const uint64_t rt = root ? hhs_u64(root + 0x80) : 0;
    if (!root || rt != st_layout || !hhs_u64(rt + 0x100)) {
        forget_screen();
        goto done;
    }
    hud_seen = 0x80000000u;   /* live: from now on a mismatch means it is gone */
    /* shown only while the game shows its HUD and the Item slot */
    const int gate = hud_visible(c, screen) & (int)hhs_u32(pane_at(hhs_u64(rt + 0x100), ITEM_INDEX) + 0xa8) & 1;
    if (update_icon(c, s, &sword, gate, screen, rt) == 2 || update_icon(c, s, &shield, gate, screen, rt) == 2 ||
        !held(&lprompt, rt)) {   /* the L prompt copy is written below: check the game still holds it */
        forget_screen();
        goto done;
    }
    place_equipment(c, rt);
    run_hop(c, &sword);
    run_hop(c, &shield);
    update_marker(c, screen);
    layout_line(rt, gate);
done:
    hhs_scratch_end(c, sp0);
    ReleaseSRWLockExclusive(&lock);
    c->x[0] = r;
}
