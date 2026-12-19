/* Host logic test for Armory's pure top-right rules (hhs_armory_logic.h). No guest memory, no game. Exits non-zero on any failure. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "hhs_armory_logic.h"

static int bad, total;
#define CHECK(name, got, want) do { total++; long g_ = (long)(got), w_ = (long)(want); \
    if (g_ != w_) { bad++; printf("FAIL armory-logic: %s: got %ld, want %ld\n", name, g_, w_); } \
    else printf("PASS armory-logic: %s\n", name); } while (0)
/* floats compared at 1/1000 */
#define CHECKF(name, got, want) CHECK(name, lroundf((got) * 1000.0f), lroundf((want) * 1000.0f))

static void style_case(const char *n, int shield, uint32_t id, int pct, int dx, int dy, int rot) {
    ArmoryStyle s;
    char m[64];
    const int ok = armory_style(shield, id, &s);
    snprintf(m, sizeof m, "style %s known", n); CHECK(m, ok, 1);
    snprintf(m, sizeof m, "style %s percent", n); CHECK(m, s.percent, pct);
    snprintf(m, sizeof m, "style %s dx", n); CHECK(m, s.dx, dx);
    snprintf(m, sizeof m, "style %s dy", n); CHECK(m, s.dy, dy);
    snprintf(m, sizeof m, "style %s rotation", n); CHECKF(m, s.rot, -(float)rot * 0.017453292f);
}

static int frame_ok(const ArmoryXf *item, const ArmoryXf *root, const ArmoryXf *anc, const ArmoryXf *host, ArmoryFrame *f) {
    return armory_item_frame(item, root, anc, host, f);
}

int main(void) {
    /* the size table: swords turned 25 degrees clockwise (stored negative), shields upright */
    style_case("kokiri", 0, 1, 93, 0, 0, 25);
    style_case("master", 0, 2, 192, 0, 2, 25);
    style_case("giant", 0, 3, 311, 0, 44, 25);
    style_case("biggoron", 0, 4, 311, 0, 44, 25);
    style_case("broken giant", 0, 5, 311, 0, 44, 25);
    style_case("deku", 1, 1, 95, -2, -9, 0);
    style_case("hylian", 1, 2, 109, -4, -4, 0);
    style_case("mirror", 1, 3, 120, -4, -5, 0);
    { ArmoryStyle s; CHECK("style sword 0 unknown", armory_style(0, 0, &s), 0);
      CHECK("style sword 6 unknown", armory_style(0, 6, &s), 0);
      CHECK("style shield 0 unknown", armory_style(1, 0, &s), 0);
      CHECK("style shield 4 unknown", armory_style(1, 4, &s), 0); }

    /* the L hold: gear put back as it was at the open does not hop */
    { ArmoryHold h = {0, 0, 0};
      CHECK("hold: no edge, nothing", armory_hold_step(&h, 0, 3, 0), 0);
      CHECK("hold: rise remembers", armory_hold_step(&h, 1, 3, 0), 0);
      CHECK("hold: changed inside, still held", armory_hold_step(&h, 1, 4, 1), 0);
      CHECK("hold: fall with another item keeps the hop", armory_hold_step(&h, 0, 4, 1), 0);
      armory_hold_step(&h, 1, 4, 0);
      CHECK("hold: emptied then the same back, fall cancels", (armory_hold_step(&h, 1, 0, 0), armory_hold_step(&h, 1, 4, 1), armory_hold_step(&h, 0, 4, 1)), 1);
      armory_hold_step(&h, 1, 4, 0);
      CHECK("hold: another and back, fall cancels", (armory_hold_step(&h, 1, 5, 1), armory_hold_step(&h, 1, 4, 1), armory_hold_step(&h, 0, 4, 1)), 1);
      armory_hold_step(&h, 1, 4, 0);
      CHECK("hold: emptied for good, nothing pending, no cancel", (armory_hold_step(&h, 1, 0, 0), armory_hold_step(&h, 0, 0, 0)), 0);
      CHECK("hold: nothing worn at the open, equipped: hop kept", (armory_hold_step(&h, 1, 0, 0), armory_hold_step(&h, 1, 6, 1), armory_hold_step(&h, 0, 6, 1)), 0);
      CHECK("hold: nothing worn at the open, equipped then emptied: cancel", (armory_hold_step(&h, 1, 0, 0), armory_hold_step(&h, 1, 6, 1), armory_hold_step(&h, 1, 0, 1), armory_hold_step(&h, 0, 0, 1)), 1);
      CHECK("hold: a hop pending before the rise is never cancelled", (armory_hold_step(&h, 1, 6, 1), armory_hold_step(&h, 0, 6, 1)), 0);
      CHECK("hold: a plain release's pending hop is kept", (armory_hold_step(&h, 1, 6, 0), armory_hold_step(&h, 1, 7, 1), armory_hold_step(&h, 0, 7, 1)), 0); }
    /* the hop: nothing on first sight, 140 ms delay, 200 ms long, up to 12 and back to 0 */
    { int64_t due = -1;
      CHECK("hop first sight: none", armory_hop_arm(0, 5000000000LL, &due), 0);
      CHECK("hop later change: armed", armory_hop_arm(1, 5000000000LL, &due), 1);
      CHECK("hop due 140 ms later", due, 5000000000LL + 140000000LL);
      CHECK("hop held L: not ready", armory_hop_ready(1, 7000000000LL, &due), 0);
      CHECK("hop held L: due re-armed from now", due, 7000000000LL + 140000000LL);
      CHECK("hop held L later: due moves on", (armory_hop_ready(1, 8000000000LL, &due), due), 8000000000LL + 140000000LL);
      CHECK("hop L up: ready", armory_hop_ready(0, 8100000000LL, &due), 1);
      CHECK("hop L up: due kept 140 ms after the last held frame", due, 8000000000LL + 140000000LL);
      due = 5000000000LL + 140000000LL;
      CHECK("hop start: icon bound before due waits", armory_hop_start(4000000000LL, due), due);
      CHECK("hop start: icon bound after due is now", armory_hop_start(9000000000LL, due), 9000000000LL); }
    { float y = -1.0f;
      CHECK("hop before start: waits", armory_hop_y(-5.0, &y), 1); CHECKF("hop before start: y 0", y, 0.0f);
      CHECK("hop at 0 ms running", armory_hop_y(0.0, &y), 1); CHECKF("hop at 0 ms", y, 0.0f);
      CHECK("hop at 100 ms running", armory_hop_y(100.0, &y), 1);
      CHECKF("hop at 100 ms (sample 11)", y, 11.2f);
      CHECK("hop at 200 ms ends", armory_hop_y(200.0, &y), 0); CHECKF("hop at 200 ms: y 0", y, 0.0f);
      CHECK("hop at 500 ms ends", armory_hop_y(500.0, &y), 0); CHECKF("hop at 500 ms: y 0", y, 0.0f);
      armory_hop_y(36.363636, &y); CHECKF("hop at 4 sample steps: 7.2", y, 7.2f);
      armory_hop_y(54.545455, &y); CHECKF("hop at 6 sample steps: 10.4", y, 10.4f);
      armory_hop_y(72.727273, &y); CHECKF("hop at 8 sample steps: peak 12", y, 12.0f);
      armory_hop_y(40.909091, &y); CHECKF("hop between samples 4 and 5: 8.05", y, 8.05f);
      float peak = 0.0f;
      for (int ms = 0; ms < 200; ms++) { armory_hop_y((double)ms, &y); if (y > peak) peak = y; }
      CHECK("hop peak over the run is about 12 and never above", peak > 11.9f && peak <= 12.0f, 1); }

    /* the Item-frame composition: HUD pane 18, the Item root, its pane 1, pane 16 */
    { const ArmoryXf id = {0, 0, 1, 1};
      ArmoryFrame f;
      CHECK("frame identity ok", frame_ok(&id, &id, &id, &id, &f), 1);
      CHECKF("frame identity x", f.x, 0); CHECKF("frame identity y", f.y, 0);
      CHECKF("frame identity sx", f.sx, 1); CHECKF("frame identity sy", f.sy, 1);
      /* the Megaton Hammer: the game moves pane 1 to y -120 (pane 2's +120 is not in this chain) */
      const ArmoryXf hammer1 = {0, -120, 1, 1}, pane2 = {0, 120, 1, 1}, item = {-150, 40, 1, 1};
      CHECK("frame hammer ok", frame_ok(&item, &id, &hammer1, &id, &f), 1);
      CHECKF("frame hammer x", f.x, -150); CHECKF("frame hammer y", f.y, 40 - 120);
      CHECK("frame hammer, pane 2 moved alone: no effect", frame_ok(&item, &id, &id, &id, &f), 1);
      CHECKF("frame pane 2 x", f.x, -150); CHECKF("frame pane 2 y", f.y, 40);
      (void)pane2;
      /* a scale on every level: place = o + s * local, outer to inner */
      const ArmoryXf it = {10, 20, 2, 3}, rt = {5, 6, 0.5f, 0.25f}, an = {7, 8, 4, 2}, ho = {1, 2, 0.5f, 2};
      CHECK("frame scaled ok", frame_ok(&it, &rt, &an, &ho, &f), 1);
      /* after pane 18 and the root: ax = 10 + 2*5 = 20, ay = 20 + 3*6 = 38, s = 1.0, 0.75
         after pane 1: ax = 20 + 1.0*7 = 27, ay = 38 + 0.75*8 = 44, s = 4.0, 1.5
         pane 16: x = 27 + 4*1 = 31, y = 44 + 1.5*2 = 47, s = 2.0, 3.0 */
      CHECKF("frame scaled x", f.x, 31); CHECKF("frame scaled y", f.y, 47);
      CHECKF("frame scaled sx", f.sx, 2); CHECKF("frame scaled sy", f.sy, 3);
      /* the clone's own local place and scale for a wanted place and size in the scaler's frame */
      float tx, ty, sx, sy;
      armory_in_frame(&f, -578.0f, -258.0f, 0.85f, &tx, &ty, &sx, &sy);
      CHECKF("in_frame tx", tx, (-578.0f - 31.0f) / 2.0f); CHECKF("in_frame ty", ty, (-258.0f - 47.0f) / 3.0f);
      CHECKF("in_frame sx", sx, 0.85f / 2.0f); CHECKF("in_frame sy", sy, 0.85f / 3.0f);
      /* invalid scales are refused */
      const ArmoryXf zero = {0, 0, 0, 1}, huge = {0, 0, 1, 200};
      CHECK("frame zero scale refused", frame_ok(&id, &id, &id, &zero, &f), 0);
      CHECK("frame huge scale refused", frame_ok(&id, &id, &id, &huge, &f), 0);
      CHECK("frame tiny scale refused", frame_ok(&id, &id, &id, &(ArmoryXf){0, 0, 0.005f, 1}, &f), 0); }

    /* the order shield, sword, Item */
    { float sw, sh;
      armory_slots(-300.0f, 284.0f, 1, &sw, &sh);
      CHECKF("slots both: sword", sw, -584.0f); CHECKF("slots both: shield", sh, -868.0f);
      armory_slots(-300.0f, 284.0f, 0, &sw, &sh);
      CHECKF("slots shield only: shield next to the Item", sh, -584.0f);
      CHECKF("marker with shield: left of the sword", armory_marker_x(1, 142.0f), -142.0f);
      CHECKF("marker without shield: over the sword", armory_marker_x(0, 142.0f), 0.0f); }

    printf("armory-logic: %d checks, %d failed\n", total, bad);
    return bad ? 1 : 0;
}
