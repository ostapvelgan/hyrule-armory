"""Hyrule Armory v1.1: a frame shows the equipped sword or shield only when Link owns it (the pouch's count,
0x5963E0(pouch, &name, 1, 0), as the game's own lists ask it). Every v1.4.3 test (the release's layout) runs again on
v1.1 with all gear owned; the v1.0 release keys still rebuild their released ZIPs byte for byte."""
import unittest
import zipfile

from harness import BASE, RAM, REGISTRY, PLATE, ROOT, mods
from test_armory_glyph_module import ArmorySpacingV143Tests
from test_gear_icon_module import SHIELD, SWORD

OWNED_COUNT, POUCH_CELL = 0x5963E0, 0x4C7E0D0
POUCH = RAM + 0x7A000


class ArmoryV101Tests(ArmorySpacingV143Tests):
    KEY, VERSION, NINTENDO = mods.ARMORY_RELEASE_V101, "v1.1", mods.ARMORY_RELEASE_NIN_V101

    def setUp(self):
        self.owned = {}          # actor name -> count; missing: 1
        self.count_calls = []
        super().setUp()
        self.m.q(BASE + POUCH_CELL, POUCH + 0x100)
        self.m.q(POUCH + 0x100, POUCH)
        self.m.native(OWNED_COUNT, self.count)

    def count(self, m):
        name = self.c_string(m.q(m.reg(1)))
        self.assertEqual((m.reg(0), m.reg(2) & 0xFFFFFFFF, m.reg(3) & 0xFFFFFFFF, m.u32(m.reg(1) + 8)), (POUCH, 1, 0, 0x40))
        self.count_calls.append(name)
        return self.owned.get(name, 1)

    def test_unowned_equipped_sword_leaves_its_frame_empty(self):
        self.owned[self.actors[SWORD]] = 0          # (a save Sync v1.0 equipped with a Kokiri Sword not found yet)
        self.shown()
        self.assertFalse(self.visible(SWORD))
        self.assertTrue(self.visible(SHIELD))
        self.assertIn(self.actors[SWORD], self.count_calls)

    def test_obtaining_it_shows_the_frame(self):
        self.owned[self.actors[SHIELD]] = 0
        self.shown()
        self.assertFalse(self.visible(SHIELD))
        self.owned[self.actors[SHIELD]] = 1          # (bought in the shop)
        for _ in range(31):                          # (asked again about twice a second)
            self.tick()
        self.bind(self.actors[SHIELD], SHIELD)
        self.tick()
        self.assertTrue(self.visible(SHIELD))

    def test_unequipping_keeps_nothing_shown_and_asks_nothing(self):
        self.shown()
        self.actors[SWORD] = None
        before = len(self.count_calls)
        self.tick()
        self.assertFalse(self.visible(SWORD))
        self.assertNotIn(None, self.count_calls[before:])

    def test_no_pouch_means_nothing_shown(self):
        self.m.q(BASE + POUCH_CELL, 0)
        self.build()
        self.tick()
        self.assertFalse(self.visible(SWORD))
        self.assertFalse(self.visible(SHIELD))

    def test_one_executable_for_every_edition(self):
        ps = mods.build_files(REGISTRY, mods.ARMORY_RELEASE_V101, PLATE)["exefs/subsdk4"]
        nin = mods.build_files(REGISTRY, mods.ARMORY_RELEASE_NIN_V101, PLATE)["exefs/subsdk4"]
        self.assertEqual(ps, nin)

    def test_v10_release_still_rebuilds_byte_identical(self):
        for key, edition in ((mods.ARMORY_RELEASE, "PlayStation"), (mods.ARMORY_RELEASE_NIN, "Nintendo")):
            with zipfile.ZipFile(ROOT / "dist" / f"Hyrule Armory v1.0 ({edition}).zip") as z:
                for name, data in mods.build_files(REGISTRY, key, PLATE).items():
                    self.assertEqual(z.read(f"0400486024DEC000/Hyrule Armory/{name}"), data, name)


if __name__ == "__main__":
    unittest.main()
