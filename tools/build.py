"""Builds the app for the MPC: build/Launchers/Pegz and dist/Pegz-<version>-MPC.zip.   python tools/build.py"""
import json, os, shutil, struct, subprocess, sys, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
PROJ = Path(__file__).resolve().parents[1]; SDK = Path(os.environ.get("MPC_SDK", PROJ.parents[1])); VERSION = "0.1.1"
ZIG = [str(SDK / ".sdk-tools/zigenv" / ("Scripts/python.exe" if os.name == "nt" else "bin/python")), "-m", "ziglang"]
TARGETS = {"arm32": ("arm-linux-gnueabihf.2.31", "cortex_a17", 1, 40), "arm64": ("aarch64-linux-gnu.2.31", "cortex_a55", 2, 183)}      # as the SDK's plugins
FLAGS = "-std=c++17 -O3 -Wall -Wextra -Werror -ffunction-sections -Wl,--gc-sections -Wl,-s".split()
README = """PEGZ - a peg game for your MPC

Shoot the ball. Light all 20 pink targets with 10 balls. Every hit plays the next note.

It is an app, not an instrument. It needs MPC OS 3.11 or later on a standalone MPC. It does not run on the MPC Sample.

INSTALL
1. Copy the folder "Launchers" to the top of a USB stick or SD card, and put that in the MPC. (Is there a Launchers folder already? Put "Pegz" in it.)
2. On the MPC: Preferences > Enhancements > Enable Enhancements. Launchers must be on.

PLAY
1. SAVE YOUR PROJECT. The MPC software closes while you play. Work that is not saved is lost.
2. Open the menu, go to the last page, touch "Pegz (save first)".
3. To stop: Back to the MPC, in the main menu. The MPC software starts again.

AIM    a finger on the screen, a Q-Link knob, the wheel, or pads 1 and 3 (hold to go faster)
SHOOT  the big red pad on the screen, or pad 4 or 8. Hold it while the ball falls to go faster.
OTHER  pad 6 aims at the middle, pad 16 is pause. Change them in Settings > Controls.

PEGS   pink star = target   green bolt = your power   yellow plus = 500 points   blue = 10 points
CRATE  the orange crate gives the ball back.
MORE   The more pegs with one ball, the more points. The more targets are gone, the more they count: x2, x3, x5, x10.

pegz.txt in this folder has your settings and results. Keep it when you update. log.txt tells about the last start.
Copyright (c) 2026 GreasyCratez, MIT license. Fonts: Archivo Black and Barlow (SIL Open Font License, see FONTS.txt).
Independent project, not affiliated with inMusic or Akai Professional.
"""


def compile_one(job):
    kind, out = job; target, cpu, bits, machine = TARGETS[kind]
    r = subprocess.run(ZIG + ["c++", "-target", target, "-mcpu=" + cpu] + FLAGS + ["src/main.cpp", "-o", str(out), "-lpthread"], cwd=PROJ, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode: return kind + ":\n" + r.stdout.decode("utf-8", "replace")
    b = out.read_bytes()[:20]; return "" if b[:4] == b"\x7fELF" and b[4] == bits and struct.unpack("<H", b[18:20])[0] == machine else kind + ": not a program for this device"


def main():
    out = PROJ / "build/Launchers/Pegz"; shutil.rmtree(out, ignore_errors=True); (out / "bin").mkdir(parents=True)
    with ThreadPoolExecutor(2) as pool: bad = [t for t in pool.map(compile_one, [(k, out / "bin" / ("pegz-" + k)) for k in TARGETS]) if t]
    if bad: print("\n".join(bad)); return 1
    text = lambda name, s: (out / name).write_text(s, encoding="utf-8", newline="\n")
    for f in ("art.bin", "sound.bin", "button.png"): shutil.copy(PROJ / "assets" / f, out / f)
    text("launcher.json", json.dumps({"name": "Pegz (save first)", "file32": "start32.sh", "file64": "start64.sh"}, indent=2) + "\n"); text("README.txt", README)
    text("FONTS.txt", "Archivo Black\n\n" + (PROJ / "tools/fonts/OFL-ArchivoBlack.txt").read_text(encoding="utf-8") + "\n\nBarlow Semi Condensed\n\n" + (PROJ / "tools/fonts/OFL.txt").read_text(encoding="utf-8"))
    for f in (PROJ / "launcher").glob("*.sh"): text(f.name, f.read_text(encoding="utf-8"))
    (PROJ / "dist").mkdir(exist_ok=True); pack = PROJ / ("dist/Pegz-%s-MPC.zip" % VERSION)
    with zipfile.ZipFile(pack, "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(p for p in out.rglob("*") if p.is_file()):
            i = zipfile.ZipInfo("Launchers/Pegz/" + f.relative_to(out).as_posix(), (2026, 12, 28, 0, 0, 0)); i.create_system, i.compress_type = 3, zipfile.ZIP_DEFLATED
            i.external_attr = (0o100755 if f.parent.name == "bin" or f.suffix == ".sh" else 0o100644) << 16; z.writestr(i, f.read_bytes())
    print("Built %s and %s (%.1f MB)" % (out, pack.name, pack.stat().st_size / 1e6)); return 0


sys.exit(main())
