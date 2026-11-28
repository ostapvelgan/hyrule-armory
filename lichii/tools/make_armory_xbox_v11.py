"""Hyrule Armory v1.1 (Xbox) for Lichii, from the released v1.0 (Xbox) ZIP and the v1.1 executable.

The three Hyrule Armory editions share one subsdk4 and one IPS (checked here); the Xbox edition's own files are its
README and prompt textures, which this repository does not build. So the Xbox v1.1 ZIP is the released Xbox ZIP with
its subsdk4 replaced by v1.1's (built from source: build key armory-release-v101) and its README updated.

    python -I tools/make_armory_xbox_v11.py <folder with the built "Hyrule Armory v1.1 (PlayStation).zip">
"""
import io
import pathlib
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
FOLDER = "0400486024DEC000/Hyrule Armory/"
EXE, IPS, README = FOLDER + "exefs/subsdk4", FOLDER + "exefs/E0F3CCFAF50065AE4EA01EB5AEB13B1A45DA3348.ips", FOLDER + "README.txt"
NOTE = ("\r\nv1.1\r\n"
        "  A frame shows the equipped sword or shield only when Link owns it, as the\r\n"
        "  pause menu does. Install it with Hyrule Armory Sync v1.1, which lists and\r\n"
        "  equips only gear Link has found (v1.0 could also list and equip a Kokiri Sword\r\n"
        "  or Hylian Shield not found yet). Saves are not changed by the update.\r\n")


def main(built):
    built = pathlib.Path(built)
    with zipfile.ZipFile(ROOT / "dist" / "Hyrule Armory v1.0 (Xbox).zip") as x, \
         zipfile.ZipFile(ROOT / "dist" / "Hyrule Armory v1.0 (PlayStation).zip") as p, \
         zipfile.ZipFile(built / "Hyrule Armory v1.1 (PlayStation).zip") as n:
        if x.read(EXE) != p.read(EXE) or x.read(IPS) != p.read(IPS):
            raise SystemExit("the released Xbox edition does not share the PlayStation executable: stop")
        if n.read(IPS) != x.read(IPS):
            raise SystemExit("v1.1 changed the IPS: stop (only subsdk4 may change)")
        out = io.BytesIO()
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
            for info in x.infolist():
                data = x.read(info)
                if info.filename == EXE:
                    data = n.read(EXE)
                elif info.filename == README:
                    t = data.decode("utf-8")
                    for a, b in (("HYRULE ARMORY v1.0 — XBOX EDITION", "HYRULE ARMORY v1.1 — XBOX EDITION"),
                                 ("1. Hyrule Armory v1.0 (Xbox)  [this ZIP]", "1. Hyrule Armory v1.1 (Xbox)  [this ZIP]"),
                                 ("2. Hyrule Armory Sync v1.0   [separate download]",
                                  "2. Hyrule Armory Sync v1.1   [separate download]"),
                                 ("RELEASE NOTES\r\n", NOTE + "\r\nRELEASE NOTES\r\n")):
                        if a not in t:
                            raise SystemExit("the released Xbox README changed (%r not found): stop" % a)
                        t = t.replace(a, b, 1)
                    data = t.encode("utf-8")
                z.writestr(info, data)
    dst = built / "Hyrule Armory v1.1 (Xbox).zip"
    dst.write_bytes(out.getvalue())
    print(dst.name, len(out.getvalue()), "bytes")


if __name__ == "__main__":
    main(sys.argv[1])
