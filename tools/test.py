"""Builds the desktop tests, runs every group in parallel and makes build/screens.png."""
import glob, os, subprocess, sys
from PIL import Image, ImageDraw
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); os.makedirs("build/shots", exist_ok=True)
exe = os.path.abspath("build/tests.exe" if os.name == "nt" else "build/tests")
zig = [sys.executable, "-m", "ziglang", "c++", "-std=c++17", "-O1", "-Wall", "-fsanitize=undefined", "-Icore"]
fake = os.path.abspath("build/board_test.exe" if os.name == "nt" else "build/board_test")
jobs = [subprocess.Popen(zig + a) for a in (["sim/tests.cpp", "core/game.cpp", "-o", exe], ["-Isim/board", "-Dprivate=public", "sim/board_test.cpp", "core/game.cpp", "-o", fake], ["-Isim/board", "-Dprivate=public", "-DHELTEC_V3", "sim/board_test.cpp", "core/game.cpp", "-o", fake.replace("board_test", "board_v3")])]
if any([j.wait() for j in jobs]): sys.exit("build failed")
runs = [(n, subprocess.Popen([exe, n], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)) for n in ("rules", "lives", "balance", "meet", "duel", "storm", "extras", "gameplay", "together", "mesh", "shots", "11", "22", "33")]
for n, f in (("board V4", fake), ("board V3", fake.replace("board_test", "board_v3"))): runs.append((n, subprocess.Popen([f], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)))
bad = 0
for n, p in runs:
    try: out = p.communicate(timeout=60)[0]
    except subprocess.TimeoutExpired: p.kill(); out = p.communicate()[0] + "TIMED OUT\n"
    print(out, end=""); bad += p.returncode != 0
fs = sorted(glob.glob("build/shots/*.pbm")); sheet = Image.new("RGB", (5*266, -(-len(fs)//5)*148), (60, 60, 70)); d = ImageDraw.Draw(sheet)
for i, f in enumerate(fs):
    x, y = i % 5*266 + 5, i//5*148 + 3
    sheet.paste(Image.open(f).convert("RGB").resize((256, 128), 0), (x, y)); d.text((x, y + 129), os.path.basename(f)[:-4], fill="white")
if fs: sheet.save("build/screens.png")
c = Image.open("build/coats.pbm").convert("RGB"); h = 16*34; two = Image.new("RGB", (c.width*2 + 12, h), (60, 60, 70))
two.paste(c.crop((0, 0, c.width, h)), (0, 0)); two.paste(c.crop((0, h, c.width, min(c.height, 2*h))), (c.width + 12, 0)); two.resize((two.width*2, two.height*2), 0).save("build/coats.png")
bad += subprocess.call([sys.executable, "tools/channel_plan.py"]) != 0
print("ALL PASSED" if not bad else f"{bad} GROUPS FAILED"); sys.exit(bad)
