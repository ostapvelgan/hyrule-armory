"""Prompt texture tooling (hhs/armory_textures.py): tiling verified against the game's own
textures, container invariants, and the art."""

import struct
import unittest

from harness import PLATE
from hhs import armory_textures as T


def _game_texture(name):
    """(width, height, blh, tiled bytes) of one BC4 texture from the user's Common layout textures."""
    import zstandard
    archive = PLATE.parent / "UI!Layout2Archive!Common.Product.100.Nin_Ounce_NVN2.bntx.zs"
    if not archive.exists():
        raise unittest.SkipTest("Common layout textures not extracted")
    b = zstandard.ZstdDecompressor(dict_data=T.game_dictionary(PLATE.parent)).decompress(
        archive.read_bytes(), max_output_size=1 << 30)
    i = b.find(b"BRTI")
    while i >= 0:
        name_at = struct.unpack_from("<Q", b, i + 0x60)[0]
        n = struct.unpack_from("<H", b, name_at)[0]
        if b[name_at + 2:name_at + 2 + n].decode() == name:
            fmt, _, w, h, _, _, blh = struct.unpack_from("<IIIIIII", b, i + 0x1C)
            size = struct.unpack_from("<I", b, i + 0x50)[0]
            data = struct.unpack_from("<Q", b, struct.unpack_from("<Q", b, i + 0x70)[0])[0]
            assert fmt == 0x1D01
            return w, h, blh, b[data:data + size]
        i = b.find(b"BRTI", i + 4)
    raise KeyError(name)


def _bc4_image(w, h, blh, tiled, offset):
    bw, bh = (w + 3) // 4, (h + 3) // 4
    img = [[0] * (bw * 4) for _ in range(bh * 4)]
    for by in range(bh):
        for bx in range(bw):
            o = offset(bx * 8, by, bw * 8, blh)
            blk = tiled[o:o + 8]
            r0, r1 = blk[0], blk[1]
            bits = int.from_bytes(blk[2:8], "little")
            pal = [r0, r1] + ([(r0 * (7 - k) + r1 * k) // 7 for k in range(1, 7)] if r0 > r1
                              else [(r0 * (5 - k) + r1 * k) // 5 for k in range(1, 5)] + [0, 255])
            for t in range(16):
                img[by * 4 + t // 4][bx * 4 + t % 4] = pal[(bits >> (3 * t)) & 7]
    return img


def _variation(img):
    return sum(abs(row[x] - row[x + 1]) for row in img for x in range(len(row) - 1)) + \
        sum(abs(img[y][x] - img[y + 1][x]) for y in range(len(img) - 1) for x in range(len(img[0])))


def _switch1_offset(x, y, width_bytes, blh):
    """The commonly documented Switch 1 GOB formula, for comparison."""
    bh = 1 << blh
    gx = (width_bytes + 63) // 64
    return ((y // (8 * bh)) * gx * bh * 512 + (x // 64) * bh * 512 + ((y % (8 * bh)) // 8) * 512
            + ((x % 64) // 32) * 256 + ((y % 8) // 2) * 64 + ((x % 32) // 16) * 32 + (y % 2) * 16 + (x % 16))


class TilingTests(unittest.TestCase):
    def test_round_trip(self):
        data = bytes(range(256)) * 64
        tiled, blh = T.swizzle(data, 64, 64, 4)
        self.assertEqual((blh, len(tiled)), (3, 0x4000))
        self.assertEqual(T.deswizzle(tiled, 64, 64, 4, blh), data)

    def test_game_textures_decode_cleanly_with_this_layout(self):
        for name in ("KeyTexFontY_00", "HeartFrame_01"):
            w, h, blh, tiled = _game_texture(name)
            ours = _variation(_bc4_image(w, h, blh, tiled, T.gob_offset))
            theirs = _variation(_bc4_image(w, h, blh, tiled, _switch1_offset))
            self.assertLess(ours * 1.4, theirs, name)

    def test_block_height_and_sizes_match_the_game(self):
        for name in ("KeyTexFontY_00", "HeartFrame_01"):
            w, h, blh, tiled = _game_texture(name)
            rows = (h + 3) // 4
            self.assertEqual(T.block_height_log2(rows), blh, name)
            self.assertEqual(T.tiled_size(((w + 3) // 4) * 8, rows, blh), len(tiled), name)


class ContainerTests(unittest.TestCase):
    def test_pointer_fields_named_by_the_relocation_table(self):
        tiled, blh = T.swizzle(bytes(64 * 64 * 4), 64, 64, 4)
        for name in ("Mod_ArmorySword", "Mod_ArmoryShield_Sh"):
            f = T.bntx(name, 64, 64, tiled, blh=blh)
            rlt = struct.unpack_from("<I", f, 0x18)[0]
            self.assertEqual((f[rlt:rlt + 4], struct.unpack_from("<I", f, 0x1C)[0]), (b"_RLT", len(f)))
            pointers = []
            for k in range(5):
                off, structs, ptrs, skip = struct.unpack_from("<IHBB", f, rlt + 0x40 + 8 * k)
                for st in range(structs):
                    for p in range(ptrs):
                        pointers.append(off + (st * (ptrs + skip) + p) * 8)
            self.assertEqual(len(pointers), 13)          # 2 + 4 + 2 + 3 + 2
            for at in pointers:
                target = struct.unpack_from("<Q", f, at)[0]
                self.assertTrue(0 < target < len(f), (name, hex(at)))
            brti = struct.unpack_from("<Q", f, 0x198)[0]
            self.assertEqual(f[brti:brti + 4], b"BRTI")
            name_at = struct.unpack_from("<Q", f, brti + 0x60)[0]
            self.assertEqual(f[name_at + 2:name_at + 2 + len(name)].decode(), name)
            ref = struct.unpack_from("<i", f, struct.unpack_from("<Q", f, 0x38)[0] + 0x18)[0]
            raw = name.encode()
            self.assertTrue((raw[ref >> 3] >> (ref & 7)) & 1)
            self.assertTrue((raw[len(raw) - 1 - (ref >> 3)] >> (ref & 7)) & 1)
            mip = struct.unpack_from("<Q", f, struct.unpack_from("<Q", f, brti + 0x70)[0])[0]
            self.assertEqual(f[mip:mip + len(tiled)], tiled)


class ArtTests(unittest.TestCase):
    def test_prompts_are_opaque_plates_with_dark_symbols(self):
        for kind in ("Y", "Square", "ZL", "L2", "L", "L1", "L2+", "ZL+", "L1+", "L+"):
            img = T.draw_prompt(kind)
            self.assertEqual(img.size, (64, 64))
            centre = img.getpixel((32, 32))
            corner = img.getpixel((0, 0))
            self.assertEqual(corner[3], 0, kind)
            alpha = [p[3] for p in img.convert("RGBA").getdata()] if False else list(img.getchannel("A").tobytes())
            dark = sum(1 for p in zip(img.getchannel("R").tobytes(), alpha) if p[1] > 200 and p[0] < 100)
            self.assertGreater(dark, 25, kind)          # a visible symbol (thin native-style L: 38)
            self.assertGreater(sum(1 for a in alpha if a > 200), 900, kind)
            del centre


if __name__ == "__main__":
    unittest.main()
