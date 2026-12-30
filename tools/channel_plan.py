"""Finds the 500 kHz slot in 902-928 MHz furthest from the default mesh channels.
Meshtastic: slot = djb2(preset name) % slots, as in its RadioInterface.cpp (US region).
MeshCore: 910.525 MHz / 62.5 kHz, its US/Canada recommendation."""
def djb2(s):
    h = 5381
    for c in s: h = (h * 33 + ord(c)) & 0xFFFFFFFF
    return h
PRESETS = {"LongFast": 250, "LongSlow": 125, "LongMod": 125, "LongTurbo": 500, "MediumFast": 250, "MediumSlow": 250, "ShortFast": 250, "ShortSlow": 250, "ShortTurbo": 500}
used = [("MeshCore US/Canada", 910.525, 62.5)]
for n, bw in PRESETS.items():
    used.append(("Meshtastic " + n, 902 + bw/2000 + djb2(n) % int(26 / (bw/1000)) * bw/1000, bw))
for u in sorted(used, key=lambda u: u[1]): print(f"{u[1]:8.3f} MHz  {u[2]:5} kHz  {u[0]}")
def gap(f): return min(abs(f - u[1]) - u[2]/2000 - 0.25 for u in used)
best = sorted(((round(gap(f), 3), f) for f in (902.5 + i*0.25 for i in range(101)) if f <= 923.0), reverse=True)[:6]
print("clearest centres below the LoRaWAN downlinks at 923.3 MHz (gap MHz, centre):", best)
import re, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "main.cpp"), encoding="utf-8").read()
f = float(re.search(r"FREQ_MHZ = ([\d.]+)", src).group(1)); sync = re.search(r"SYNC_WORD = (0x\w+)", src)
print(f"firmware: {f} MHz, gap {gap(f):.3f} MHz, sync {sync and sync.group(1)}")
# Listening to the meshes: right channels, and only one place in the whole program that can transmit
def tuned(k): return tuple(re.search(rf"\b{k}_{n}" + r" = ([\w.]+)", src).group(1) for n in ("MHZ", "KHZ", "SF", "SYNC"))
core, tastic = tuned("MESH"), tuned("TASTIC"); fast = next(u for u in used if u[0] == "Meshtastic LongFast")
sends = src.count("ransmit("); listen = src[src.index("static void meshWork()"):src.index("static void radioWork()")]
print("listening to MeshCore:", core, "Meshtastic:", tastic, "transmit calls:", sends)
if core != ("910.525", "62.5", "7", "0x12") or (float(tastic[0]), float(tastic[1])) != fast[1:] or tastic[2:] != ("11", "0x2B") or sends != 1 or "ransmit" in listen: raise SystemExit("mesh listening is set up wrong")
raise SystemExit(0 if gap(f) >= 0.5 and sync and int(sync.group(1), 16) not in (0x12, 0x2B, 0x34) else 1)
