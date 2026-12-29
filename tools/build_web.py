"""The games as one web page to try on a computer: build/web/Pegz.html   python tools/build_web.py"""
import base64, gzip, os, subprocess, sys
from pathlib import Path
PROJ = Path(__file__).resolve().parents[1]; SDK = Path(os.environ.get("MPC_SDK", PROJ.parents[1])); OUT = PROJ / "build/web"; OUT.mkdir(parents=True, exist_ok=True)
zig = [str(SDK / ".sdk-tools/zigenv" / ("Scripts/python.exe" if os.name == "nt" else "bin/python")), "-m", "ziglang"]
subprocess.run(zig + ["c++", "-target", "wasm32-wasi", "-std=c++17", "-O3", "-msimd128", "-fno-exceptions", "-mexec-model=reactor", "-Wall", "-Wextra", "-Wl,--strip-all", "src/web.cpp", "-o", str(OUT / "pegz.wasm")], cwd=PROJ, check=True)
b = lambda p: base64.b64encode(gzip.compress(Path(p).read_bytes(), 9)).decode()
page = (PROJ / "web/index.html").read_text(encoding="utf-8")
for k, p in (("WASM", OUT / "pegz.wasm"), ("ART", PROJ / "assets/art.bin"), ("SOUND", PROJ / "assets/sound.bin")): page = page.replace("%%" + k + "%%", b(p))
(OUT / "Pegz.html").write_text(page, encoding="utf-8"); print("Pegz.html %.1f MB" % (len(page) / 1e6))
