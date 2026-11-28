"""Hyrule Armory Sync v1.1: only gear Link owns is listed and equipped (the GameBanana "unlocks the Kokiri Sword and
Hylian Shield" report). The native owned count is 0x5963E0(pouch, &name, 1, 0), as the game's own list filter asks it.

Every ArmorySyncTests test runs again on v1.1 with all gear owned (nothing else changed), and the v1.0 behaviour that
caused the report is pinned down so a later change cannot bring it back unnoticed."""
import unittest

from harness import A, STACK, hook
from test_armory_drawer_v09 import ArmorySyncTests, NAME, POUCH, SCREEN, SLIDE, SWORD, HYLIAN, DEKU

OWNED_COUNT = 0x5963E0
MASTER = "Weapon_Sword_Master"


class ArmorySyncV101Tests(ArmorySyncTests):
    key = "armory-sync-v101"
    mod = "armory-sync"   # (the registry mod: the same hooks as v1.0)

    def ready_line(self):
        return "[armory-sync] v1.1 ready\n"

    def setUp(self):
        self.owned = {}           # name -> count; missing: 1 (the inherited tests own everything)
        self.count_calls = []
        super().setUp()
        self.install_count()

    def count(self, m):
        name = m.read(m.q(m.reg(1)), 40).split(b"\0")[0].decode()
        self.count_calls.append((m.reg(0), m.reg(1), m.reg(2) & 0xFFFFFFFF, m.reg(3) & 0xFFFFFFFF, name))
        return self.owned.get(name, 1)

    def install_count(self):
        self.m.native(OWNED_COUNT, self.count)

    def ask(self, name, child=1, index=0):
        self.m.u32(POUCH + 0x498, index)
        self.m.write(NAME, name.encode() + b"\0")
        regs = {f"x{i}": 0x3000 + i for i in range(2, 16)} | {f"x{i}": 0x2000 + i for i in range(19, 30)}
        regs.update(x0=POUCH, x1=NAME + 0x80, x4=child)
        addr = hook("armory-sync", "filter")
        self.assertEqual(self.m.call(addr, until=addr + 4, **regs), addr + 4)
        for reg, value in regs.items():   # (every register but x0, the result, as the native filter returns)
            if reg not in ("x0", "x16", "x17"):
                self.assertEqual(self.m.reg(int(reg[1:])), value, reg)
        self.assertEqual(self.m.cpu.reg_read(A.UC_ARM64_REG_SP), STACK)
        return self.m.reg(0) & 0xFFFFFFFF

    def armory_build(self):
        from test_armory_drawer_v09 import PAD
        self.m.u32(PAD + 0x114, 0x2000)
        self.invoke("container", x0=POUCH)

    def test_unowned_gear_is_not_listed(self):
        self.owned = {SWORD: 0, HYLIAN: 0, DEKU: 1}
        self.armory_build()
        self.assertEqual(self.ask(SWORD), 0, "Kokiri Sword not found yet")
        self.assertEqual(self.ask(HYLIAN), 0, "Hylian Shield not bought yet")
        self.assertEqual(self.ask(DEKU), 1, "Deku Shield owned")
        self.assertEqual(self.count_calls[-1][:4], (POUCH, NAME + 0x80, 1, 0), "the native filter's own arguments")

    def test_gear_becomes_available_when_obtained(self):
        self.owned = {SWORD: 0}
        self.armory_build()
        self.assertEqual(self.ask(SWORD), 0)
        self.owned[SWORD] = 1            # (Link opens the Kokiri Sword chest)
        self.armory_build()
        self.assertEqual(self.ask(SWORD), 1)

    def test_age_rule_comes_first_and_is_unchanged(self):
        self.armory_build()
        self.assertEqual(self.ask(MASTER, child=1), 0, "Master Sword is adult only, owned or not")
        self.assertEqual(self.ask(MASTER, child=0), 1)
        self.assertEqual(self.ask(DEKU, child=0), 0, "Deku Shield is child only")

    def test_close_does_not_equip_gear_that_is_no_longer_owned(self):
        self.open()                      # (all three listed: owned when the drawer opened)
        self.owned = {SWORD: 0, HYLIAN: 0, DEKU: 0}
        equips = []
        self.m.native(0xA7ACD0, lambda m: equips.append(m.read(m.q(m.reg(1)), 40).split(b"\0")[0]))
        self.m.q(SCREEN + 0x2B0, 0)
        self.m.write(NAME, SWORD.encode() + b"\0")
        self.m.q(SCREEN + 0x2B0, NAME)
        self.m.u32(SLIDE + 0x4C, 0)
        self.update(1, 0)                # (a cursor move, so the release is a choice)
        self.invoke("close_assign", x0=POUCH, x1=1, x19=SCREEN)
        self.assertEqual(equips, [])


class ArmorySyncV10ReportTests(ArmorySyncTests):
    """v1.0 as released: the reported behaviour, kept reproducible (its ZIP rebuilds byte for byte)."""

    def test_v10_listed_unowned_gear(self):
        calls = []
        self.m.native(OWNED_COUNT, lambda m: calls.append(1) or 0)   # (nothing owned)
        from test_armory_drawer_v09 import PAD
        self.m.u32(PAD + 0x114, 0x2000)
        self.invoke("container", x0=POUCH)
        self.m.u32(POUCH + 0x498, 0)
        self.m.write(NAME, SWORD.encode() + b"\0")
        self.invoke("filter", x0=POUCH, x1=NAME + 0x80, x4=1)
        self.assertEqual(self.m.reg(0) & 0xFFFFFFFF, 1, "v1.0 lists the Kokiri Sword without asking the owned count")
        self.assertEqual(calls, [])


if __name__ == "__main__":
    unittest.main()
