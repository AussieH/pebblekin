"""Draws every Pebblekin sprite, icon and font glyph and writes core/art.h.
Original artwork, drawn here in code. Run: .venv/Scripts/python tools/make_art.py"""
from PIL import Image, ImageDraw
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W = 32
SPR = []   # (id, name, image, eyeLeftX, eyeRightX, eyeY)

def sprite(id, name, eyes):
    """Decorator for a function that draws one 32x32 creature."""
    def deco(fn):
        im = Image.new("1", (W, W)); fn(ImageDraw.Draw(im)); SPR.append((id, name, im, *eyes)); return fn
    return deco

@sprite("EGG", "Egg", (0, 0, 0))
def _(d):
    d.ellipse((6,5,25,31), fill=1); d.ellipse((8,3,23,24), fill=1)
    d.line([(6,18),(9,15),(12,19),(15,15),(18,19),(21,15),(25,18)], fill=0)
    for x,y in ((12,8),(19,10),(11,25),(18,27),(20,23)): d.rectangle((x,y,x+1,y+1), fill=0)

# Dinosaurs are drawn in side view facing right; the game flips them when they turn.
@sprite("NIB", "Nib", (20, 20, 17))
def _(d):                                                         # hatchling still wearing its shell
    d.ellipse((13,12,25,23), fill=1); d.rectangle((22,18,27,21), fill=1)
    d.ellipse((9,19,22,30), fill=1); d.polygon([(10,23),(4,20),(9,28)], fill=1)
    d.rectangle((11,29,13,31), fill=1); d.rectangle((18,29,21,31), fill=1)
    d.polygon([(12,14),(14,9),(17,11),(19,8),(21,11),(24,10),(25,14)], fill=1)
    d.line([(13,14),(24,14)], fill=0); d.line([(24,20),(27,20)], fill=0)

@sprite("QUIBBLE", "Quibble", (22, 22, 9))
def _(d):                                                         # quick little runner
    d.ellipse((15,4,27,15), fill=1); d.rectangle((23,9,30,13), fill=1); d.line([(25,13),(30,13)], fill=0); d.line([(25,14),(29,14)], fill=1)
    d.polygon([(16,5),(11,1),(14,8)], fill=1); d.polygon([(16,9),(10,7),(15,12)], fill=1)
    d.polygon([(15,11),(21,14),(20,23),(12,25),(9,20)], fill=1)
    d.polygon([(11,18),(0,11),(2,16),(10,24)], fill=1)
    d.line([(19,18),(23,19),(24,17)], fill=1)
    d.polygon([(11,22),(16,23),(13,30),(10,30)], fill=1); d.rectangle((10,30,15,31), fill=1)
    d.polygon([(16,22),(20,21),(21,30),(18,30)], fill=1); d.rectangle((18,30,23,31), fill=1); d.line([(16,25),(16,29)], fill=0)

@sprite("LUMPKIN", "Lumpkin", (24, 24, 15))
def _(d):                                                         # tubby and stubborn
    d.ellipse((4,10,23,29), fill=1); d.ellipse((17,9,30,21), fill=1)
    d.polygon([(6,17),(0,21),(1,24),(8,27)], fill=1)
    for x in (6,16): d.rectangle((x,26,x+5,31), fill=1)
    d.rectangle((12,30,15,31), fill=0); d.line([(26,19),(29,18)], fill=0)
    d.ellipse((20,6,24,10), fill=1); d.line([(17,14),(18,20)], fill=0)
    for x,y in ((8,15),(12,13),(10,19)): d.rectangle((x,y,x+1,y+1), fill=0)

@sprite("PRISMAW", "Prismaw", (20, 20, 6))
def _(d):                                                         # great crested hunter
    d.polygon([(13,3),(17,1),(26,3),(31,6),(31,10),(22,11),(22,12),(30,13),(28,16),(19,16),(13,13)], fill=1)
    for x in (24,27,30): d.point((x,11), fill=1)
    d.polygon([(14,3),(12,0),(17,1)], fill=1); d.polygon([(13,7),(8,3),(13,4)], fill=1); d.polygon([(12,11),(7,8),(12,7)], fill=1)
    d.polygon([(13,9),(20,14),(20,22),(13,25),(7,22),(9,15)], fill=1)
    d.polygon([(9,15),(3,14),(0,9),(0,15),(3,20),(9,23)], fill=1)
    d.line([(20,18),(23,18),(23,20)], fill=1)
    d.polygon([(7,20),(13,20),(12,27),(9,30),(6,30),(8,26)], fill=1); d.rectangle((6,30,12,31), fill=1)
    d.polygon([(14,21),(19,20),(20,26),(18,30),(15,30),(16,26)], fill=1); d.rectangle((15,30,22,31), fill=1)
    d.line([(13,22),(13,26)], fill=0)

@sprite("MICANECK", "Micaneck", (25, 25, 2))
def _(d):                                                         # gentle long-neck
    d.ellipse((20,0,29,7), fill=1); d.rectangle((26,3,31,6), fill=1); d.line([(28,5),(31,5)], fill=0)
    d.polygon([(20,3),(25,6),(24,20),(17,20)], fill=1)
    d.ellipse((4,14,24,27), fill=1); d.polygon([(6,17),(0,12),(0,16),(5,24)], fill=1)
    for x in (6,18): d.rectangle((x,24,x+4,31), fill=1)
    d.rectangle((12,25,13,29), fill=1); d.rectangle((15,25,16,29), fill=1)
    for x,y in ((9,18),(13,17),(16,20),(21,13),(22,9)): d.rectangle((x,y,x+1,y+1), fill=0)

@sprite("BASALHORN", "Basalhorn", (22, 22, 15))
def _(d):                                                         # three-horned charger
    d.ellipse((2,12,21,27), fill=1); d.polygon([(4,16),(0,20),(0,23),(5,24)], fill=1)
    d.ellipse((11,5,22,23), fill=1)                               # frill
    for x,y in ((11,6),(9,11),(10,17)): d.rectangle((x,y,x+2,y+2), fill=1)
    d.ellipse((12,7,20,21), outline=0)
    d.polygon([(18,12),(25,12),(31,19),(30,22),(27,21),(24,24),(18,22)], fill=1)
    d.polygon([(20,12),(28,3),(24,13)], fill=1); d.polygon([(27,15),(31,10),(30,18)], fill=1)
    d.line([(25,21),(28,20)], fill=0)
    for x in (4,15): d.rectangle((x,25,x+4,31), fill=1)
    d.rectangle((10,26,12,29), fill=1)

@sprite("BOULDOZE", "Bouldoze", (26, 26, 18))
def _(d):                                                         # armoured, with a club tail
    d.ellipse((6,11,27,34), fill=1); d.rectangle((0,29,31,31), fill=0)
    d.ellipse((21,15,31,25), fill=1); d.line([(28,23),(31,22)], fill=0)
    d.line([(8,22),(3,18)], fill=1, width=3); d.ellipse((0,12,6,19), fill=1)
    for x,y in ((8,12),(12,8),(17,7),(22,10)): d.polygon([(x-2,y+5),(x,y),(x+3,y+5)], fill=1)
    d.line([(8,23),(20,23)], fill=0)
    for x,y in ((11,16),(16,15),(13,20),(18,19)): d.rectangle((x,y,x+1,y+1), fill=0)
    for x in (9,20): d.rectangle((x,28,x+4,31), fill=1)

@sprite("SLATEBACK", "Slateback", (26, 26, 20))
def _(d):                                                         # plated plodder
    d.ellipse((5,13,24,28), fill=1); d.ellipse((21,18,31,26), fill=1); d.line([(28,24),(31,24)], fill=0)
    d.polygon([(7,18),(0,15),(1,19),(6,25)], fill=1); d.line([(1,16),(0,11)], fill=1); d.line([(3,17),(3,12)], fill=1)
    for x,y,w in ((7,10,2),(12,4,3),(18,6,3),(23,12,2)): d.polygon([(x-w,y+4),(x,y),(x+w,y+4),(x,y+9)], fill=1)
    d.line([(6,18),(9,14),(14,13),(20,14),(23,17)], fill=0)
    for x in (7,18): d.rectangle((x,26,x+4,31), fill=1)
    d.line([(10,22),(12,20)], fill=0); d.line([(16,20),(18,22)], fill=0)

@sprite("DUSTCLAW", "Dustclaw", (22, 22, 10))
def _(d):                                                         # feathered scrapper
    d.polygon([(16,8),(21,6),(26,8),(31,12),(31,14),(22,16),(17,15)], fill=1); d.line([(26,13),(30,13)], fill=0)
    for y in (4,7,10): d.polygon([(18,y+4),(11,y-2),(17,y+7)], fill=1)
    d.polygon([(16,13),(20,15),(20,21),(13,24),(8,20)], fill=1)
    d.polygon([(10,18),(0,16),(2,19),(0,20),(3,22),(12,24)], fill=1)
    d.polygon([(17,17),(25,21),(22,21),(23,24),(17,22)], fill=1)
    d.line([(12,23),(10,27),(13,30)], fill=1, width=2); d.rectangle((12,30,17,31), fill=1)
    d.line([(17,22),(16,26),(20,30)], fill=1, width=2); d.rectangle((19,30,24,31), fill=1); d.point((24,29), fill=1)

@sprite("STALAGDON", "Stalagdon", (20, 20, 11))
def _(d):                                                         # dome-headed butter
    d.ellipse((14,3,25,14), fill=1); d.rectangle((21,11,28,16), fill=1); d.rectangle((16,10,22,16), fill=1)
    d.line([(15,9),(24,9)], fill=0); d.line([(25,14),(28,14)], fill=0)
    for x,y in ((13,8),(12,11),(13,14)): d.rectangle((x,y,x+2,y+1), fill=1)
    d.polygon([(15,14),(21,16),(21,24),(12,26),(8,21)], fill=1); d.polygon([(10,18),(0,17),(1,21),(11,26)], fill=1)
    d.line([(20,19),(24,20),(24,22)], fill=1)
    d.rectangle((11,24,15,31), fill=1); d.rectangle((18,23,21,31), fill=1); d.rectangle((13,30,17,31), fill=1); d.rectangle((20,30,24,31), fill=1); d.line([(17,26),(17,31)], fill=0)

@sprite("CINDERSAIL", "Cindersail", (22, 22, 11))
def _(d):                                                         # sail-backed snapper
    d.polygon([(4,18),(5,8),(8,3),(12,1),(16,4),(18,9),(18,18)], fill=1)
    for a,b in (((7,6),(8,16)),((11,3),(11,15)),((15,5),(14,15))): d.line([a,b], fill=0)
    d.polygon([(17,11),(21,9),(31,12),(31,15),(23,16),(30,17),(29,19),(18,18)], fill=1)
    for x in (26,29): d.point((x,16), fill=1)
    d.ellipse((3,14,21,26), fill=1); d.polygon([(5,18),(0,22),(0,25),(7,25)], fill=1)
    d.line([(4,16),(17,15)], fill=0); d.line([(20,20),(24,22)], fill=1, width=2)
    d.rectangle((6,24,10,31), fill=1); d.rectangle((14,24,18,31), fill=1); d.rectangle((8,30,12,31), fill=1); d.rectangle((16,30,21,31), fill=1)

# ---- More dinosaurs. New ones go at the END: saves store the position in this list.
def legs(d, xs, top, w=4):
    for x in xs: d.rectangle((x, top, x + w, 31), fill=1)
def feet(d, xs):                                                  # two-legged stance, toes forward
    for x in xs: d.rectangle((x, 24, x + 3, 31), fill=1); d.rectangle((x, 30, x + 5, 31), fill=1)
def dots(d, pts, c=0):
    for x, y in pts: d.rectangle((x, y, x + 1, y + 1), fill=c)

@sprite("CHERT", "Chert", (21, 21, 18))
def _(d):                                                         # round four-footed baby
    d.ellipse((7,18,23,30), fill=1); d.ellipse((16,13,27,24), fill=1); legs(d, (9,18), 28, 3)
    d.polygon([(9,21),(3,17),(8,27)], fill=1); d.polygon([(17,15),(17,10),(21,13)], fill=1); d.line([(24,22),(26,21)], fill=0)

@sprite("TUFFLE", "Tuffle", (19, 19, 16))
def _(d):                                                         # fluffy baby
    d.ellipse((9,12,23,30), fill=1); d.polygon([(21,16),(28,19),(21,21)], fill=1)
    for a in ([(14,13),(12,7),(17,12)], [(16,12),(17,6),(20,13)], [(10,20),(4,17),(9,24)], [(10,25),(5,25),(11,28)]): d.polygon(a, fill=1)
    d.rectangle((12,29,14,31), fill=1); d.rectangle((18,29,21,31), fill=1); d.line([(13,22),(15,25),(18,23)], fill=0)

@sprite("FLINTLET", "Flintlet", (22, 22, 16))
def _(d):                                                         # young frill-neck
    d.ellipse((5,15,20,28), fill=1); d.polygon([(7,18),(1,22),(7,25)], fill=1); d.ellipse((12,8,20,24), fill=1)
    d.arc((14,10,21,22), 90, 270, fill=0); d.polygon([(18,13),(25,13),(30,20),(27,23),(19,23)], fill=1)
    d.polygon([(26,15),(29,10),(29,18)], fill=1); legs(d, (7,15), 26); d.line([(25,21),(28,21)], fill=0)

@sprite("SKITTER", "Skitter", (23, 23, 7))
def _(d):                                                         # all legs and crest
    d.ellipse((17,3,27,12), fill=1); d.rectangle((25,8,31,10), fill=1); d.polygon([(19,4),(9,3),(18,8)], fill=1)
    d.polygon([(18,9),(22,11),(19,18),(15,17)], fill=1); d.ellipse((8,14,20,22), fill=1); d.polygon([(10,15),(0,13),(9,20)], fill=1)
    d.line([(11,20),(9,25),(12,31)], fill=1, width=2); d.line([(16,20),(16,26),(19,31)], fill=1, width=2)
    d.line([(12,31),(15,31)], fill=1); d.line([(19,31),(23,31)], fill=1); d.line([(18,17),(23,18)], fill=1)

@sprite("GRUMBIT", "Grumbit", (25, 25, 21))
def _(d):                                                         # grumpy little tank
    d.ellipse((4,13,24,32), fill=1); d.ellipse((19,17,30,28), fill=1); d.rectangle((0,30,31,31), fill=0)
    for x,y in ((7,14),(12,11),(17,12)): d.polygon([(x-2,y+4),(x,y-2),(x+3,y+4)], fill=1)
    d.polygon([(6,22),(0,20),(0,23),(6,27)], fill=1); legs(d, (7,17), 28); d.line([(23,19),(28,21)], fill=0); d.line([(26,26),(29,25)], fill=0)
    d.line([(8,20),(12,18),(17,20)], fill=0)

@sprite("SLOUCH", "Slouch", (24, 24, 15))
def _(d):                                                         # permanently unimpressed
    d.ellipse((6,11,20,28), fill=1); d.ellipse((17,11,29,21), fill=1); d.rectangle((24,16,31,20), fill=1); d.polygon([(12,11),(19,11),(18,18)], fill=1)
    d.polygon([(8,20),(0,28),(1,31),(10,27)], fill=1); feet(d, (9,15)); d.line([(22,13),(27,13)], fill=0); d.line([(26,18),(31,19)], fill=0)
    d.line([(18,21),(21,25)], fill=1, width=2)

@sprite("GARNOX", "Garnox", (22, 22, 7))
def _(d):                                                         # bull-browed hunter
    d.polygon([(14,4),(24,3),(30,6),(30,15),(20,15),(14,13)], fill=1); d.polygon([(17,5),(15,0),(20,4)], fill=1); d.polygon([(23,4),(25,0),(27,5)], fill=1)
    d.line([(23,12),(30,12)], fill=0); d.point((25,12), fill=1); d.point((28,12), fill=1)
    d.polygon([(14,10),(21,14),(20,23),(12,25),(7,21),(9,14)], fill=1); d.polygon([(9,14),(0,17),(0,19),(8,23)], fill=1)
    feet(d, (8,15)); d.polygon([(7,19),(14,20),(12,27),(8,27)], fill=1); d.line([(20,18),(22,19)], fill=1); d.line([(13,23),(13,28)], fill=0)
    dots(d, ((11,16),(15,18)))

@sprite("OPALISK", "Opalisk", (22, 22, 8))
def _(d):                                                         # twin fan crests
    d.polygon([(16,6),(25,5),(31,10),(31,14),(17,14)], fill=1); d.line([(24,12),(31,12)], fill=0)
    d.ellipse((14,0,20,8), fill=1); d.ellipse((20,0,26,8), fill=1); d.line([(20,1),(20,5)], fill=0); d.point((17,3), fill=0); d.point((23,3), fill=0)
    d.polygon([(15,8),(20,13),(19,22),(12,24),(7,20),(10,14)], fill=1); d.polygon([(10,14),(0,8),(1,13),(8,22)], fill=1)
    d.line([(19,17),(24,19),(23,21)], fill=1, width=2); feet(d, (9,15)); d.line([(13,23),(13,28)], fill=0)
    d.line([(9,17),(12,15)], fill=0); d.line([(11,20),(15,17)], fill=0)

@sprite("WILLOWBACK", "Willowback", (23, 23, 8))
def _(d):                                                         # sweeping hollow crest
    d.ellipse((18,5,28,14), fill=1); d.rectangle((25,10,31,13), fill=1); d.polygon([(22,5),(9,0),(8,2),(19,9)], fill=1)
    d.polygon([(18,10),(23,13),(22,21),(16,20)], fill=1); d.ellipse((6,14,23,26), fill=1); d.polygon([(8,16),(0,18),(0,21),(8,24)], fill=1)
    d.rectangle((9,24,13,31), fill=1); d.rectangle((9,30,15,31), fill=1); d.rectangle((19,22,21,31), fill=1); d.line([(18,20),(14,18)], fill=0)
    d.line([(21,6),(13,3)], fill=0)

@sprite("FELDSPIRE", "Feldspire", (24, 24, 3))
def _(d):                                                         # tall-shouldered giant
    d.ellipse((19,1,28,8), fill=1); d.rectangle((25,4,30,7), fill=1); d.rectangle((20,0,22,2), fill=1)
    d.polygon([(19,4),(23,7),(22,18),(14,20)], fill=1); d.polygon([(4,20),(18,11),(22,17),(21,26),(6,26)], fill=1)
    d.polygon([(6,19),(0,24),(0,27),(6,25)], fill=1); legs(d, (5,17), 23); d.rectangle((11,25,12,29), fill=1)
    for y in (7,10,13): d.line([(19,y),(21,y+1)], fill=0)
    d.line([(9,20),(14,17)], fill=0); d.line([(10,23),(17,19)], fill=0)

@sprite("SHALERAM", "Shaleram", (22, 22, 12))
def _(d):                                                         # living battering ram
    d.ellipse((13,1,27,14), fill=1); d.rectangle((18,10,30,17), fill=1); d.line([(14,9),(28,9)], fill=0); d.line([(26,15),(30,15)], fill=0)
    for x in (12,15,18): d.rectangle((x,11,x+1,13), fill=1)
    d.polygon([(14,13),(21,16),(21,25),(9,26),(7,18)], fill=1); d.polygon([(9,17),(0,22),(1,25),(9,26)], fill=1)
    feet(d, (9,17)); d.line([(20,20),(25,21)], fill=1, width=2); d.line([(17,4),(20,3)], fill=0)

@sprite("GNEISSAW", "Gneissaw", (22, 22, 16))
def _(d):                                                         # crown of spikes
    d.ellipse((2,14,20,28), fill=1); d.polygon([(4,17),(0,21),(0,24),(5,25)], fill=1)
    for a in ([(14,12),(8,2),(18,10)], [(16,11),(15,0),(20,11)], [(12,15),(4,9),(14,20)], [(18,11),(23,2),(22,12)]): d.polygon(a, fill=1)
    d.ellipse((12,9,21,23), fill=1); d.arc((14,11,22,22), 80, 280, fill=0)
    d.polygon([(18,13),(26,14),(31,20),(28,23),(19,23)], fill=1); d.polygon([(27,16),(31,8),(31,19)], fill=1); legs(d, (4,15), 26); d.line([(25,21),(29,21)], fill=0)

@sprite("LOAMBELLY", "Loambelly", (22, 22, 4))
def _(d):                                                         # pot belly, garden-rake claws
    d.ellipse((17,1,26,9), fill=1); d.rectangle((23,5,29,7), fill=1); d.polygon([(17,5),(21,8),(20,16),(13,16)], fill=1)
    d.ellipse((4,11,22,29), fill=1); d.polygon([(6,20),(0,25),(1,28),(8,27)], fill=1); feet(d, (7,15))
    d.line([(18,15),(24,17)], fill=1, width=3)
    for y in (16,18,20): d.line([(24,y-1),(29,y+3)], fill=1)
    d.arc((8,16,20,28), 20, 160, fill=0)

@sprite("TARNBACK", "Tarnback", (26, 26, 20))
def _(d):                                                         # shield with side spikes
    d.ellipse((3,8,26,34), fill=1); d.rectangle((0,30,31,31), fill=0); d.ellipse((20,17,31,27), fill=1)
    d.line([(3,24),(25,24)], fill=0); d.arc((6,11,23,30), 190, 350, fill=0)
    for x in (4,10,16): d.polygon([(x,25),(x+2,30),(x+5,25)], fill=0); d.polygon([(x+1,25),(x+2,28),(x+4,25)], fill=1)
    d.polygon([(5,20),(0,14),(0,18),(4,25)], fill=1); d.polygon([(21,19),(18,13),(25,18)], fill=1); legs(d, (7,19), 28, 3); d.line([(28,25),(31,24)], fill=0)
    dots(d, ((11,15),(16,14),(14,19)))

@sprite("RUBBLEFIN", "Rubblefin", (24, 24, 18))
def _(d):                                                         # low, wide and sunny
    for i in range(6): d.polygon([(4+i*3,18),(5+i*3,8-(3-abs(i-2.5))*2),(8+i*3,18)], fill=1)
    d.ellipse((3,15,22,27), fill=1); d.ellipse((19,14,29,25), fill=1); d.rectangle((25,19,31,23), fill=1); d.line([(26,21),(31,21)], fill=0)
    d.polygon([(5,18),(0,24),(0,28),(7,25)], fill=1); legs(d, (5,16), 25); d.line([(5,17),(18,16)], fill=0)

@sprite("CROOKNECK", "Crookneck", (23, 23, 4))
def _(d):                                                         # long-legged gossip
    d.ellipse((18,1,27,8), fill=1); d.polygon([(25,4),(31,6),(25,8)], fill=1); d.line([(20,7),(22,11),(18,15)], fill=1, width=3)
    d.ellipse((5,12,20,22), fill=1); d.polygon([(7,13),(0,8),(0,13),(3,18),(7,20)], fill=1); d.line([(1,11),(5,14)], fill=0)
    d.line([(9,20),(8,25),(10,30)], fill=1, width=2); d.line([(15,20),(16,25),(15,30)], fill=1, width=2)
    d.line([(9,31),(13,31)], fill=1); d.line([(14,31),(19,31)], fill=1); d.arc((8,13,17,20), 20, 160, fill=0)

@sprite("GRITWING", "Gritwing", (21, 21, 11))
def _(d):                                                         # leathery glider
    d.polygon([(17,9),(22,8),(31,13),(23,16),(17,15)], fill=1); d.polygon([(19,9),(10,5),(17,12)], fill=1); d.line([(25,13),(31,13)], fill=0)
    d.polygon([(12,14),(19,14),(18,24),(12,25)], fill=1); d.polygon([(13,16),(2,3),(0,14),(4,18),(5,23),(12,24)], fill=1)
    d.line([(3,6),(5,17)], fill=0); d.line([(4,6),(9,18)], fill=0); d.polygon([(17,17),(27,20),(22,22),(20,26),(16,23)], fill=1)
    d.rectangle((12,24,14,30), fill=1); d.rectangle((16,24,18,30), fill=1); d.line([(12,31),(20,31)], fill=1); d.point((15,31), fill=0)

@sprite("SILTSNAP", "Siltsnap", (18, 18, 17))
def _(d):                                                         # mostly mouth
    d.ellipse((13,14,22,24), fill=1); d.polygon([(18,16),(31,18),(31,20),(19,21)], fill=1); d.polygon([(18,21),(31,22),(30,25),(17,26)], fill=1); d.line([(20,21),(31,21)], fill=0)
    for x in (22,25,28): d.point((x,21), fill=1)
    d.ellipse((4,17,20,28), fill=1); d.polygon([(6,18),(0,14),(0,18),(5,26)], fill=1); legs(d, (6,14), 27, 3); d.rectangle((6,30,11,31), fill=1); d.rectangle((14,30,19,31), fill=1)
    for x in (4,8,12): d.polygon([(x,19),(x+1,14),(x+4,18)], fill=1)

@sprite("CRAGTAIL", "Cragtail", (25, 25, 14))
def _(d):                                                         # swings a boulder
    d.ellipse((18,10,29,20), fill=1); d.rectangle((25,14,31,18), fill=1); d.line([(27,17),(31,17)], fill=0); d.polygon([(20,11),(19,6),(24,10)], fill=1)
    d.ellipse((7,14,23,27), fill=1); d.line([(9,19),(4,13),(5,8)], fill=1, width=3); d.ellipse((0,1,9,9), fill=1); d.line([(2,4),(4,6)], fill=0); d.point((6,3), fill=0)
    legs(d, (9,18), 25); d.line([(12,18),(12,22)], fill=0); d.line([(15,17),(15,22)], fill=0); d.line([(18,18),(18,22)], fill=0)

ICONS = {
"FEED":   "...#.....|..###....|.##.##...|.#...#...|.##.##...|..###..#.|...#..###|......###|.......#.",
"PLAY":   "..#####..|.#..#..#.|#...#...#|#..###..#|###...###|#..###..#|#...#...#|.#..#..#.|..#####..",
"TRAIN":  ".........|.##...##.|.##...##.|###...###|#########|###...###|.##...##.|.##...##.|.........",
"BATTLE": "##.....##|###...###|.###.###.|..##.##..|...#.#...|#.##.##.#|.##...##.|.##...##.|#..#.#..#",
"CLEAN":  ".......##|......##.|.....##..|....##...|..###....|.#####...|######...|#####....|.###.....",
"LIGHT":  "..#####..|.#.....#.|#..#.#..#|#...#...#|.#..#..#.|..#.#.#..|..#####..|...###...|...###...",
"MED":    "...###...|...#.#...|...#.#...|####.####|#.......#|####.####|...#.#...|...#.#...|...###...",
"STATUS": "#########|#.......#|#.###.#.#|#.......#|#.#####.#|#.......#|#.##.##.#|#.......#|#########",
"ALBUM":  "####.####|#...#...#|#.#.#.#.#|#...#...#|#.#.#.#.#|#...#...#|####.####|....#....|.........",
"TRIP":   "......##.|.....###.|....##...|.##......|####..##.|.##..####|......##.|.##......|####.....",
"SNACK":  "...#...|..###..|.#####.|##.#.##|#######|.#####.|...#...",
"TOY0":   "......##|.....##.|.#..##..|..###...|..##....|.##.....|##......",
"TOY1":   "..###..|.#...#.|#.#...#|#.....#|#...#.#|.#...#.|..###..",
"TOY2":   "..####..|.#....#.|#..##..#|#.#..#.#|#.#.#..#|.#..###.|..##....",
"TOY3":   "...#....|..###...|.##.##..|..###...|...#....|....#.#.|.....#..",
"TOY4":   ".######.|#......#|.######.|#.#..#.#|#..##..#|#.#..#.#|.######.",
"TOY5":   "...#...|..#.#..|.#.#.#.|.#.#.#.|.#.#.#.|..#.#..|...#...",
"TOY6":   ".......#|......##|.....##.|#...##..|.#.##...|..##....|.##.....",
"TOY7":   "..####..|.##..##.|.#....#.|.######.|########|........|........",
"CUP":    "#.#####.#|#.#####.#|#.#####.#|.#.###.#.|...###...|....#....|...###...|..#####..",
"HAT1":   "....##...|..####...|.######..|#########|.........",
"HAT2":   ".#.#.|##.##|..#..|##.##|.#.#.",
"HAT3":   "#..#..#|##.#.##|#######|#######",
"HAT4":   "...#...|..#.#..|..###..|.#...#.|.#####.|#.....#|#######",
"HAT5":   "...###...|..#.#.#..|.#..#..#.|#########",
"HAT6":   "##...##|###.###|.#####.|###.###|##...##",
"HAT7":   "..#####..|..#####..|..#...#..|..#####..|#########",
"MEET":   ".#.....#.|#..#.#..#|#.#...#.#|#.#.#.#.#|#.#...#.#|#..###..#|.#..#..#.|....#....|...###...",
"SET":    "...###...|.#.###.#.|#########|.##...##.|###...###|.##...##.|#########|.#.###.#.|...###...",
"HEART":  ".##.##.|#######|#######|.#####.|..###..|...#...|.......",
"HEART0": ".##.##.|#..#..#|#.....#|.#...#.|..#.#..|...#...|.......",
"GEM":    ".#####.|#######|#######|.#####.|..###..|...#...|.......",
"PEB":    ".......|..###..|.#####.|#######|#######|.#####.|.......",
"PEB0":   ".......|..###..|.#...#.|#.....#|#.....#|.#####.|.......",
"MESS":   "....#.....|...##.....|...###....|..#####...|.######...|..#######.|.########.|##########",
"SKULL":  ".#####.|#######|#..#..#|#..#..#|###.###|.#####.|.#.#.#.",
"ALERT":  ".##.|####|####|.##.|.##.|....|.##.",
"ROCK":   "..###..|.#####.|##.####|####.##|#######|#######",
"BOLT":   "..###..|.#####.|###.###|##...##|###.###|.#####.|..###..",
"NOTE":   "..####|..#..#|..#..#|..#..#|###.##|###.##",
"SPARK":  "...#...|...#...|..#.#..|##...##|..#.#..|...#...|...#...",
}
# The TeaTime mark, a robot in a hat, redrawn by hand to read at this size
LOGO = """
.....#######.....
.....#######.....
.....#.....#.....
.....#######.....
#################
#.#.#...........#
#################
..#############..
..##...###...##..
..#.....#.....#..
..#..#..#..#..#..
..#.....#.....#..
..##...###...##..
..#############..
...###########...
....#########....
....##.....##....
....#########....
.....##...##.....
.....#######.....
......##.##......
......#####......
.......###.......
.......###.......
........#........""".split()
F = {}
def g(c, h): F[c] = [int(x, 16) for x in h.split()]
for c, h in {"0":"3E 51 49 45 3E","1":"00 42 7F 40 00","2":"42 61 51 49 46","3":"21 41 45 4B 31","4":"18 14 12 7F 10",
"5":"27 45 45 45 39","6":"3C 4A 49 49 30","7":"01 71 09 05 03","8":"36 49 49 49 36","9":"06 49 49 29 1E",
"A":"7E 11 11 11 7E","B":"7F 49 49 49 36","C":"3E 41 41 41 22","D":"7F 41 41 22 1C","E":"7F 49 49 49 41","F":"7F 09 09 09 01",
"G":"3E 41 49 49 7A","H":"7F 08 08 08 7F","I":"00 41 7F 41 00","J":"20 40 41 3F 01","K":"7F 08 14 22 41","L":"7F 40 40 40 40",
"M":"7F 02 0C 02 7F","N":"7F 04 08 10 7F","O":"3E 41 41 41 3E","P":"7F 09 09 09 06","Q":"3E 41 51 21 5E","R":"7F 09 19 29 46",
"S":"46 49 49 49 31","T":"01 01 7F 01 01","U":"3F 40 40 40 3F","V":"1F 20 40 20 1F","W":"3F 40 38 40 3F","X":"63 14 08 14 63",
"Y":"07 08 70 08 07","Z":"61 51 49 45 43","!":"00 00 5F 00 00","?":"02 01 51 09 06",".":"00 60 60 00 00",",":"00 50 30 00 00",
":":"00 36 36 00 00","-":"08 08 08 08 08","+":"08 08 3E 08 08","/":"20 10 08 04 02","%":"23 13 08 64 62","'":"00 05 03 00 00",
"<":"08 14 22 41 00",">":"00 41 22 14 08"}.items(): g(c, h)

out = ["// Generated by tools/make_art.py - edit that file, not this one.", "#pragma once", "#include <stdint.h>", ""]
out.append("enum SpriteId : uint8_t { " + ", ".join("SP_" + s[0] for s in SPR) + ", SP_COUNT };")
out.append("struct Sprite { const char* name; uint8_t eyeL, eyeR, eyeY; uint32_t row[32]; };  // bit 31 = left pixel")
out.append("static const Sprite SPRITES[SP_COUNT] = {")
for id, name, im, l, r, y in SPR:
    rows = [sum(1 << (31 - x) for x in range(32) if im.getpixel((x, yy))) for yy in range(32)]
    out.append(f'  {{"{name}", {l}, {r}, {y}, {{' + ",".join(f"0x{v:08X}" for v in rows) + "}},")
out.append("};\n\nstruct Icon { uint8_t w, h; uint16_t row[9]; };  // bit 15 = left pixel")
for k, s in ICONS.items():
    rows = s.split("|"); assert len({len(r) for r in rows}) == 1, k
    v = [sum(0x8000 >> x for x, c in enumerate(r) if c == "#") for r in rows]
    out.append(f"static const Icon IC_{k} = {{{len(rows[0])}, {len(rows)}, {{" + ",".join(f"0x{n:04X}" for n in v) + "}};")
assert {len(r) for r in LOGO} == {17}
out.append(f"\nstatic const uint32_t LOGO[{len(LOGO)}] = {{" + ",".join(f"0x{sum(1 << (31 - x) for x, c in enumerate(r) if c == '#'):08X}" for r in LOGO) + "};  // TeaTime mark, bit 31 = left pixel")
out.append("\nstatic const uint8_t FONT[64][5] = {  // ASCII 32..95")
for c in range(32, 96):
    out.append("  {" + ",".join(f"0x{b:02X}" for b in F.get(chr(c), [0]*5)) + "},")
out.append("};")
open(os.path.join(ROOT, "core", "art.h"), "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")

COLS, CELL = 8, 104
sheet = Image.new("RGB", (COLS*CELL, -(-len(SPR)//COLS)*(CELL + 12)), (30, 30, 30)); d = ImageDraw.Draw(sheet)
for i, (id, name, im, l, r, y) in enumerate(SPR):
    t = im.convert("RGB")
    if i:
        for dy in range(3):
            for dx in range(2): t.putpixel((l + dx, y + dy), (0, 0, 0))
    x0, y0 = i % COLS*CELL + 3, i // COLS*(CELL + 12) + 3
    sheet.paste(t.resize((96, 96), 0), (x0, y0)); d.text((x0, y0 + 98), name, fill="white")
os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
sheet.save(os.path.join(ROOT, "build", "sprites.png"))
