/* Hyrule Armory's pure top-right rules: no game calls, no globals, so the host logic test (hsml/runtime/tests/armory_logic_test.c)
   can run them. hhs_armory.c does every read and write of the game's memory; this file only does the arithmetic. */
#ifndef HHS_ARMORY_LOGIC_H
#define HHS_ARMORY_LOGIC_H
#include <stdint.h>

/* Per-item look of the top-right icon: the size as a percent of the stock icon (scaled about the icon's centre), an offset
   (dx right, dy down, in the frame's units) and the Z rotation in radians as the pane stores it (+ counterclockwise, so the
   swords, turned 25 degrees clockwise, hold a negative value). Sword codes 1..5 (Kokiri, Master, Giant's Knife, Biggoron,
   broken Giant's Knife), shield codes 1..3 (Deku, Hylian, Mirror). Returns 0 for any other code. */
typedef struct { int percent, dx, dy; float rot; } ArmoryStyle;
#define ARMORY_SWORD_TURN_RAD (-25.0f * 0.017453292f)
static int armory_style(int shield, uint32_t id, ArmoryStyle *s) {
    s->percent = 100, s->dx = s->dy = 0, s->rot = 0.0f;
    if (shield) {
        if (id < 1 || id > 3) return 0;
        s->percent = id == 1 ? 95 : id == 2 ? 109 : 120;
        /* centred on the visible picture: the canvas is 341 texels, 277.2 units across here at 100% (176.3 px at 0.636 px a unit); the
           picture's centre is off the canvas centre by (-2.5, +3.5) / (0, -2) / (+0.5, -1) texels (Deku / Hylian / Mirror, alpha 64) */
        s->dx = id == 1 ? -2 : id == 2 ? -4 : -4, s->dy = id == 1 ? -9 : id == 2 ? -4 : -5;   /* Hylian measured in the top-right slot (round 2: 2.8 px right, 3.7 px low at 0.636 px a unit); Deku and Mirror = art value plus the Hylian shift (-4, -6), round 3, unmeasured */
        return 1;
    }
    if (id < 1 || id > 5) return 0;
    s->rot = ARMORY_SWORD_TURN_RAD;
    if (id == 1) s->percent = 93;
    else if (id == 2) s->percent = 192, s->dy = 2;
    else s->percent = 311, s->dy = 44;   /* Giant's Knife, Biggoron, broken Giant's Knife */
    return 1;
}

/* The hop after a change: the frame's pane 17 goes up and back, 200 ms, starting 140 ms after the change (the game's own
   delay for the R item). None on the first sight of a screen's equipment (ever = 0). */
enum { ARMORY_HOP_DELAY_MS = 140, ARMORY_HOP_MS = 200 };
static const float armory_hop_curve[] = {0.0f, 1.5f, 3.4f, 5.3f, 7.2f, 8.9f, 10.4f, 11.5f, 12.0f, 11.9f, 11.7f, 11.2f, 10.5f, 9.6f, 8.5f,
                                         7.3f, 5.9f, 4.6f, 3.2f, 2.0f, 1.0f, 0.3f, 0.0f};
/* a change: arms the hop (returns 1, *due = when it may start) unless this is the first sight */
static int armory_hop_arm(int ever, int64_t now_ns, int64_t *due) {
    if (!ever) return 0;
    *due = now_ns + (int64_t)ARMORY_HOP_DELAY_MS * 1000000;
    return 1;
}
/* a pending hop may start only while L is up: with L held the L drawer covers the slots, so the delay is re-armed from now and
   counts from the close (an A change inside the drawer hops after it, like a plain release's change at the close) */
static int armory_hop_ready(int l_held, int64_t now_ns, int64_t *due) {
    if (!l_held) return 1;
    *due = now_ns + (int64_t)ARMORY_HOP_DELAY_MS * 1000000;
    return 0;
}
/* the L hold (the drawer open) as one step per frame: at the rise the actor then is remembered (and whether a hop was already pending,
   which is then never cancelled); at the fall a hop armed only by changes inside the hold is dropped (returns 1) when the slot ended
   with the same actor it had at the rise (A put the same item back: unequip then equip, or another and back) */
typedef struct { int l_prev, ok; uint32_t at_open; } ArmoryHold;
static int armory_hold_step(ArmoryHold *h, int l_now, uint32_t actor, int hop_pending) {
    int cancel = 0;
    if (l_now && !h->l_prev) h->at_open = actor, h->ok = !hop_pending;
    else if (!l_now && h->l_prev) cancel = hop_pending && h->ok && actor == h->at_open, h->ok = 0;
    h->l_prev = l_now;
    return cancel;
}
/* the icon is bound at now_ns: the hop starts at the due time, or now if that has passed */
static int64_t armory_hop_start(int64_t now_ns, int64_t due) { return now_ns > due ? now_ns : due; }
/* y for ms since the start: returns 1 while the hop is still to run or running, 0 once over (y is 0 then and before the start) */
static int armory_hop_y(double ms, float *y) {
    const int n = (int)(sizeof armory_hop_curve / sizeof armory_hop_curve[0]) - 1;
    *y = 0.0f;
    if (ms < 0) return 1;
    if (ms >= ARMORY_HOP_MS) return 0;
    const double u = ms / ARMORY_HOP_MS * n;
    const int i = (int)u;
    *y = armory_hop_curve[i] + (float)(u - i) * (armory_hop_curve[i + 1] - armory_hop_curve[i]);
    return 1;
}

/* One pane's local translate and scale. */
typedef struct { float x, y, sx, sy; } ArmoryXf;
/* A place and a scale in the HUD scaler's frame (place = o + s * local). */
typedef struct { float x, y, sx, sy; } ArmoryFrame;
/* The frame of the Item layout's pane 16 in the scaler's: the HUD's Item pane (18), the Item layout's root, its pane 1 (the
   game moves it for the Megaton Hammer; pane 2 is not in the chain) and pane 16, outer to inner. Returns 0 when a scale
   is not plausible (the layout is mid-change or not what was expected). */
static int armory_item_frame(const ArmoryXf *item, const ArmoryXf *root, const ArmoryXf *anc, const ArmoryXf *host, ArmoryFrame *f) {
    float ax = item->x + item->sx * root->x, ay = item->y + item->sy * root->y, asx = item->sx * root->sx, asy = item->sy * root->sy;
    ax += asx * anc->x, ay += asy * anc->y, asx *= anc->sx, asy *= anc->sy;
    f->sx = asx * host->sx, f->sy = asy * host->sy, f->x = ax + asx * host->x, f->y = ay + asy * host->y;
    return f->sx > 0.01f && f->sx < 100.0f && f->sy > 0.01f && f->sy < 100.0f;
}
/* the local place and scale a clone hung from that pane needs to show at (x, y) at scale k in the scaler's frame */
static void armory_in_frame(const ArmoryFrame *f, float x, float y, float k, float *tx, float *ty, float *sx, float *sy) {
    *tx = (x - f->x) / f->sx, *ty = (y - f->y) / f->sy, *sx = k / f->sx, *sy = k / f->sy;
}

/* Order shield, sword, Item: the sword one pitch left of the Item; the shield one more when the sword shows, else directly
   left of the Item. */
static void armory_slots(float item_x, float pitch, int sword_visible, float *sword_x, float *shield_x) {
    *sword_x = item_x - pitch;
    *shield_x = sword_visible ? *sword_x - pitch : *sword_x;
}
/* the quick-select marker's x on the L prompt copy: over the gap left of the sword while the shield shows, else over the sword */
static float armory_marker_x(int shield_visible, float marker_x) { return shield_visible ? -marker_x : 0.0f; }
#endif
