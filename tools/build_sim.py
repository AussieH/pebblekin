"""Builds sim/pebblekin.html, a single self-contained page running the real game core."""
import base64, os, subprocess, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); os.makedirs("build", exist_ok=True)
subprocess.check_call([sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor", "-Os",
    "-std=c++17", "-fno-exceptions", "-Icore", "sim/web.cpp", "core/game.cpp", "-o", "build/pebblekin.wasm"])
b = base64.b64encode(open("build/pebblekin.wasm", "rb").read()).decode()
open("sim/pebblekin.html", "w", encoding="utf-8", newline="\n").write(open("sim/template.html", encoding="utf-8").read().replace("@WASM@", b))
print("sim/pebblekin.html", os.path.getsize("sim/pebblekin.html"), "bytes")
