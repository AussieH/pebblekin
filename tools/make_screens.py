"""Turns screens saved by tools/test.py into the README pictures in docs/."""
import os
from PIL import Image
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
PICK = {"title": "01title", "hatch": "05hatched", "home": "70scene2", "menu": "08menu", "hop": "18hop", "boss": "81boss",
        "giant": "62team0", "meet": "33found", "mesh": "83listen", "gift": "85land", "album": "43album", "trophies": "72trophies"}
S, M = 3, 12                                          # pixel size, border
os.makedirs("docs", exist_ok=True)
def tint(im):                                         # OLED white on near black
    im = im.convert("L"); out = Image.new("RGB", im.size, (4, 7, 10)); out.paste((214, 240, 255), mask=im); return out
for name, shot in PICK.items():
    im = tint(Image.open(f"build/shots/{shot}.pbm")).resize((128 * S, 64 * S), 0)
    out = Image.new("RGB", (128 * S + 2 * M, 64 * S + 2 * M), (4, 7, 10)); out.paste(im, (M, M))
    out.save(f"docs/{name}.png", optimize=True)
tint(Image.open("build/coats.png")).save("docs/coats.png", optimize=True)
