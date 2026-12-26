"""ANetCRAFT -- the blocks: 16 x 16 units each, some in several kinds."""
import numpy as np
from draw import Pic, noise, grain, S

def tex(col, seed, soft=.1, hard=.08, cell=4): return Pic(col=col).mul(1 + noise(16, 16, cell, seed) * soft + grain(16, 16, seed + 1) * hard)
def dirt(seed):
    p = tex((134, 94, 60), seed, .1, .09); r = np.random.default_rng(seed)
    for _ in range(5): x, y = r.random(2) * 13 + 1; p.oval(x + .4, y + .5, 1.2, .9, (84, 56, 36)); p.oval(x, y, 1.1, .8, (160, 124, 88))
    return p
def stone(seed):
    p = tex((124, 126, 132), seed, .13, .05, 5); r = np.random.default_rng(seed)
    for _ in range(3):
        x, y = r.random(2) * 10 + 2; a = r.random() * 1.2 - .6
        p.line(x, y, x + 4, y + 4 * a, .35, (88, 90, 96)); p.line(x, y + .7, x + 4, y + 4 * a + .7, .3, (148, 150, 156))
    return p
def cap(p, seed, col, under):
    """something growing or lying on top, hanging over the edge unevenly"""
    h = 4.2 + 1.8 * noise(16, 16, 2, seed)[0] + grain(16, 16, seed + 5)[0] * .9; m = p.y < h[None]; k = 1 + grain(16, 16, seed + 2) * .13 + np.where(p.y < 1.2, .2, 0)
    p.put((p.y < h[None] + 1), under); p.put(m, col, k); return p
def ore(seed, col, dark, light):
    p = stone(seed); r = np.random.default_rng(seed + 40)
    for x, y in ((4, 4.5), (11, 3.6), (7.4, 9), (12.4, 11), (3.8, 12.6)):
        x += r.random() * 1.6 - .8; y += r.random() * 1.6 - .8; k = 1.5 + r.random() * .7
        p.poly([(x - k - .5, y + .4), (x - .2, y - k - .4), (x + k + .5, y - .2), (x + .5, y + k + .5)], dark); p.poly([(x - k, y + .2), (x - .2, y - k), (x + k, y - .1), (x + .3, y + k)], col); p.poly([(x - k * .6, y), (x - .2, y - k * .75), (x + k * .4, y - k * .2)], light)
    return p
def cobble():
    p = Pic(col=(66, 66, 70))
    for i, (x, y, w, h) in enumerate(((.4, .4, 6, 4.4), (7, .4, 4.6, 5.4), (12.2, .4, 3.6, 4), (.4, 5.4, 4, 5), (5, 6.4, 5.6, 4.2), (11.2, 5, 4.6, 5.4), (.4, 11, 5.2, 4.6), (6.2, 11.2, 4.4, 4.4), (11.2, 11, 4.6, 4.6))):
        m = (np.abs((p.x - x - w / 2) / (w / 2)) ** 3.4 + np.abs((p.y - y - h / 2) / (h / 2)) ** 3.4) < 1; k = 1 + (y + h / 2 - p.y) / h * .45 + grain(16, 16, 70 + i) * .05; p.put(m, np.array((134, 134, 138)) * (1 + (i * 37 % 9 - 4) * .025), k)
    return p
def planks():
    p = Pic(col=(176, 136, 82)); 
    for j in range(4):
        m = p.R(0, j * 4, 16, 4); p.c[m] *= 1 + ((j * 7) % 3 - 1) * .06; p.c *= 1 + (noise(16, 16, 8, 90 + j) * .0)[..., None]; x = (5, 12, 3, 9)[j]; p.rect(0, j * 4 + 3.3, 16, .7, (104, 74, 42)); p.rect(0, j * 4, 16, .5, (204, 164, 108)); p.rect(x, j * 4, .6, 4, (104, 74, 42))
        for dx in (-1.4, 1.6): p.oval(x + dx, j * 4 + 1.7, .4, .4, (90, 62, 38))
    f = np.kron(np.random.default_rng(9).random((32, 1)) * 2 - 1, np.ones((S // 2, 16 * S))); return p.mul(1 + f * .07)
def bark(p, x, w):
    k = np.kron(np.random.default_rng(12).random((1, 32)) * 2 - 1, np.ones((16 * S, S // 2))); c = 1 - ((p.x - x - w / 2) / (w / 2)) ** 2 * .42 + k * .13; p.put(p.R(x, 0, w, 16), (118, 84, 50), c)
    for i, (a, b, l) in enumerate(((.2, 2, 5), (.45, 8, 6), (.7, 1, 6), (.85, 9, 5), (.3, 11, 4))): p.rect(x + a * w, b, .6, l, (66, 44, 26))
    return p
def leaves(seed, holes=True):
    p = Pic(col=(30, 74, 28)); r = np.random.default_rng(seed)
    for i in range(46):
        x, y = r.random(2) * 16; k = .7 + r.random() * .6; a = 1.7 + r.random()
        for dx in (-16, 0, 16):
            for dy in (-16, 0, 16): p.oval(x + dx, y + dy, a, a * .72, np.array((62, 138, 48)) * k); p.oval(x + dx - .4, y + dy - .4, a * .55, a * .3, np.array((92, 172, 66)) * k)
    if holes: p.cut(noise(16, 16, 3, seed + 8) > .62)
    return p
def fluid(seed, a, b, top):
    n = noise(16, 16, 4, seed) + .5 * noise(16, 16, 2, seed + 1); n = np.clip(n * .8 + .5, 0, 1)[..., None]; p = Pic(); p.c = np.array(a, float) * (1 - n) + np.array(b, float) * n; p.a[:] = 1
    return p
def surface(p, y0, foam):
    w = y0 + .5 * np.sin(p.x / 16 * 2 * np.pi * 2); p.put(p.y < w + 1, foam); return p.cut(p.y < w)
def blades(p, base, tips, col):
    for i, (x, dx, h) in enumerate(tips): p.poly([(x - .8, base), (x + .8, base), (x + dx, base - h)], np.array(col) * (.8 + .13 * (i % 4)))
    return p
def brick(col, mortar, bw, bh, seed):
    p = Pic(col=mortar)
    for j in range(int(16 / bh)):
        for i in range(-1, int(16 / bw) + 1): x = i * bw + (bw / 2 if j % 2 else 0); k = 1 + (hash((i % int(16 / bw), j, seed)) % 7 - 3) * .025; p.rect(x + .3, j * bh + .3, bw - .7, bh - .7, np.array(col) * k); p.rect(x + .3, j * bh + .3, bw - .7, .6, np.array(col) * 1.2); p.rect(x + .3, j * bh + bh - 1, bw - .7, .6, np.array(col) * .76)
    return p.mul(1 + grain(16, 16, seed) * .05)

def torch(f):
    p = Pic().rect(7.1, 7, 1.8, 9, (132, 94, 52)); p.rect(7.1, 7, .7, 9, (170, 126, 74)); dx = (.4, -.5)[f]; p.oval(8, 5.4, 2.1, 2.5, (240, 110, 24)); p.poly([(6.2, 5), (9.8, 5), (8 + dx, .6)], (240, 110, 24)); p.oval(8, 5.8, 1.4, 1.8, (255, 206, 70)); p.oval(8, 6.2, .8, 1, (255, 250, 210)); return p
def chest():
    p = Pic().rect(1, 3, 14, 13, (166, 108, 44), 1 + np.kron(np.random.default_rng(3).random((32, 1)) * 2 - 1, np.ones((S // 2, 16 * S))) * .08); p.bevel(1, 3, 14, 13, 1.35, .6); p.rect(1, 8, 14, .9, (74, 46, 18))
    for x in (1, 13.4): p.rect(x, 3, 1.6, 13, (96, 92, 92))
    p.rect(6.6, 6.8, 2.8, 3.6, (226, 194, 84)); p.rect(7.5, 8.2, 1, 1.4, (60, 44, 20)); return p
def door(top):
    p = Pic().rect(3, 0, 10, 16, (150, 104, 54)); p.rect(3, 0, 1, 16, (190, 140, 80)); p.rect(12, 0, 1, 16, (98, 64, 32))
    for y, h in (((1.5, 6), (9.5, 6.5)) if top else ((0, 6.5), (8.5, 6))): p.rect(5, y, 6, h, (112, 74, 38)); p.rect(5.7, y + .7, 4.6, max(.5, h - 1.4), (140, 196, 224) if top and y < 5 else (134, 92, 48))
    if not top: p.oval(11.3, 1.6, .7, .7, (240, 208, 90))
    if top: p.rect(3, 0, 10, .8, (190, 140, 80))
    return p
def make():
    """name -> [variants]; masked where they don't fill the block"""
    T = {}
    T['DIRT'] = [dirt(1), dirt(11)]; T['GRASS'] = [cap(dirt(s), s, (92, 170, 58), (64, 96, 40)) for s in (1, 11)]; T['SNOW'] = [cap(dirt(s), s, (238, 244, 252), (170, 184, 208)) for s in (1, 11)]
    T['STONE'] = [stone(21), stone(31)]; T['COBBLE'] = [cobble()]; T['PLANKS'] = [planks()]
    T['SAND'] = [tex((222, 204, 146), 41, .06, .06, 6), tex((222, 204, 146), 47, .06, .06, 6)]
    g = Pic(col=(98, 92, 90)); r = np.random.default_rng(5)
    for i in range(60): x, y = r.random(2) * 16; k = .8 + r.random() * .55; g.oval(x, y, .9 + r.random() * .9, .8 + r.random() * .5, np.array((136, 128, 124)) * k)
    T['GRAVEL'] = [g]
    T['COAL_ORE'] = [ore(21, (42, 42, 48), (20, 20, 24), (92, 92, 104))]; T['IRON_ORE'] = [ore(31, (218, 168, 132), (120, 82, 60), (250, 220, 196))]; T['GOLD_ORE'] = [ore(21, (246, 202, 52), (142, 98, 20), (255, 246, 170))]; T['DIAMOND_ORE'] = [ore(31, (84, 226, 226), (24, 110, 124), (224, 255, 255))]
    T['LOG'] = [bark(Pic(), 0, 16)]; T['TRUNK'] = [bark(Pic(), 3, 10)]; T['LEAVES'] = [leaves(51), leaves(61)]
    W = [fluid(s, (30, 78, 176), (62, 128, 226), 0) for s in (71, 75)]; L = [fluid(s, (212, 62, 10), (255, 190, 50), 0) for s in (81, 85)]
    T['WATER'] = W; T['WATER_TOP'] = [surface(w.copy(), 1.6, (190, 226, 255)) for w in W]; T['WATER_LOW'] = [surface(w.copy(), 9, (190, 226, 255)) for w in W]
    T['LAVA'] = L; T['LAVA_TOP'] = [surface(l.copy(), 1.6, (255, 244, 170)) for l in L]; T['LAVA_LOW'] = [surface(l.copy(), 9, (255, 244, 170)) for l in L]
    T['TORCH'] = [torch(0), torch(1)]
    t = planks().mul(.9); t.rect(0, 0, 16, 4, (196, 146, 86)); t.bevel(0, 0, 16, 4, 1.25, .5); t.bevel(0, 4, 16, 12, 1, .6)
    for x in (2, 9.5): t.rect(x, 6, 4.5, 6.5, (92, 60, 32))
    t.line(3, 11, 5.6, 7.4, .6, (190, 190, 200)); t.rect(10.6, 7.2, 1, 4.6, (160, 116, 66)); t.rect(9.9, 7, 3.4, 1.7, (176, 176, 186)); T['TABLE'] = [t]
    b = tex((60, 60, 66), 91, .5, .16, 3); T['BEDROCK'] = [b]
    q = Pic(); q.rect(0, 0, 16, 16, (196, 230, 240)); q.cut(q.R(1.2, 1.2, 13.6, 13.6)); q.line(3, 9, 9, 3, .5, (232, 250, 255)); q.line(4.4, 11.4, 6.8, 9, .5, (232, 250, 255)); T['GLASS'] = [q]
    T['FURNACE'] = []
    for f in (0, 1):
        p = cobble().mul(.92); p.rect(2.4, 7, 11.2, 7.6, (30, 26, 28)); p.rect(3, 2, 10, 2.6, (52, 50, 54))
        for x, h in zip((3.6, 5.8, 8, 10.2, 12.2), ((3, 5, 4, 5.4, 3), (4.4, 3.4, 5.6, 3.6, 4.4))[f]): p.poly([(x - 1.4, 14.4), (x + 1.4, 14.4), (x, 14.4 - h)], (240, 112, 26)); p.poly([(x - .7, 14.4), (x + .7, 14.4), (x, 14.4 - h * .6)], (255, 220, 90))
        T['FURNACE'].append(p.bevel())
    T['CHEST'] = [chest()]
    l = Pic()
    for y in (1.2, 5.2, 9.2, 13.2): l.rect(2, y, 12, 1.7, (150, 110, 62)); l.rect(2, y, 12, .6, (194, 150, 92))
    for x in (2, 12): l.rect(x, 0, 2, 16, (166, 124, 70)); l.rect(x + 1.4, 0, .6, 16, (108, 76, 42))
    T['LADDER'] = [l]; T['DOOR_TOP'] = [door(1)]; T['DOOR'] = [door(0)]
    o = Pic().rect(1, 0, 3, 16, (128, 86, 44)); o.rect(1, 0, .8, 16, (190, 140, 80)); T['DOOR_OPEN'] = [o]
    d = Pic().rect(0, 9, 16, 4, (196, 44, 44)); d.rect(0, 9, 16, .9, (232, 92, 84)); d.rect(0, 12.6, 16, 1.6, (140, 98, 52)); d.rect(.4, 7.2, 5, 3.4, (240, 240, 236)); d.rect(0, 5, 1.1, 11, (120, 82, 42)); d.rect(14.9, 8, 1.1, 8, (120, 82, 42)); T['BED'] = [d]
    i = tex((158, 204, 242), 101, .08, .02, 5); i.line(2, 6, 9, 2, .3, (222, 242, 255)); i.line(5, 13, 13, 8, .3, (222, 242, 255)); T['ICE'] = [i.bevel(up=1.12, down=.86)]
    c = Pic(); k = 1 - ((c.x - 8) / 7) ** 2 * .45 + np.where((c.x * .7).astype(int) % 2, .12, -.08); c.put(c.R(2, 0, 12, 16), (72, 152, 62), k)
    for x, y in ((4, 2), (8, 5), (12, 3), (5.4, 9), (10.6, 11), (7.6, 14)): c.line(x, y, x + .9, y - .9, .28, (240, 240, 214))
    T['CACTUS'] = [c]
    T['TALL_GRASS'] = [blades(Pic(), 16, ((2, -1, 8), (4.6, 1, 11), (7, -1.4, 9), (9, 1, 12), (11.6, -.6, 8), (13.6, 1.4, 10)), (100, 170, 62)), blades(Pic(), 16, ((3, 1, 6), (6, -1, 9), (8.4, 1.6, 7), (11, 0, 10), (13, 1, 6)), (100, 170, 62))]
    T['FLOWER'] = []
    for col, mid in (((236, 76, 112), (255, 220, 90)), ((250, 206, 66), (170, 96, 30)), ((120, 140, 250), (255, 250, 220))):
        f = Pic().line(8, 16, 8, 8, .55, (66, 138, 52)); f.oval(5.8, 12.4, 2, .9, (76, 152, 58))
        for a in range(6): f.oval(8 + 2.4 * np.cos(a * np.pi / 3), 6 + 2.4 * np.sin(a * np.pi / 3), 1.6, 1.6, np.array(col) * (1.08 if a > 2 else .88))
        f.oval(8, 6, 1.4, 1.4, mid); T['FLOWER'].append(f)
    m = dirt(1).mul(.74)
    for x in range(1, 16, 4): m.rect(x, 0, 2, 2.4, (60, 38, 22)); m.rect(x + 2, 0, 2, 1, (128, 88, 54))
    T['FARMLAND'] = [m]; T['WHEAT'] = []
    for n in range(4):
        w = Pic(); H = (4, 7.6, 11, 12.6)[n]; col = ((92, 164, 60), (104, 172, 60), (146, 176, 62), (220, 184, 72))[n]
        for i, x in enumerate((2, 5, 8, 11, 14)):
            w.line(x, 16, x + (.5, -.4)[i % 2], 16 - H, .5, np.array(col) * (.85 + .1 * (i % 3)))
            if n > 1:
                for j in range(4): w.oval(x + (.5, -.4)[i % 2] + (.7, -.7)[j % 2], 16 - H + j * 1.1, .8, .9, np.array(col) * (1.12 if j % 2 else .95))
        T['WHEAT'].append(w)
    b = tex((38, 26, 60), 111, .3, .12, 4)
    for x, y in ((3, 4), (10, 7), (6, 12), (13, 13)): b.line(x, y, x + 2, y - 1.4, .4, (112, 78, 164))
    T['OBSIDIAN'] = [b]; T['BRICK'] = [brick((130, 130, 136), (78, 78, 84), 8, 4, 3)]; T['SANDSTONE'] = [brick((216, 196, 138), (164, 142, 92), 16, 5.3, 4)]
    w = Pic(col=(236, 236, 232)); r = np.random.default_rng(8)
    for n in range(30): x, y = r.random(2) * 16; w.oval(x, y, 1.9, 1.5, np.array((236, 236, 232)) * (.9 + r.random() * .13))
    T['WOOL'] = [w]
    s = Pic().line(8, 16, 8, 7, .7, (112, 80, 44))
    for x, y, a in ((5.4, 7.6, 2.8), (10.6, 7, 2.8), (8, 4, 3)): s.oval(x, y, a, a * .8, (62, 142, 50)); s.oval(x - .6, y - .6, a * .5, a * .35, (104, 184, 76))
    T['SAPLING'] = [s]
    m = Pic().rect(6.8, 9, 2.4, 7, (232, 220, 198)); m.put(m.O(8, 9.6, 5.2, 5.2) & (m.y < 10), (206, 60, 48)); m.oval(6, 7, .9, .7, (250, 230, 216)); m.oval(9.8, 6.4, .8, .6, (250, 230, 216)); m.oval(8.4, 8.6, .7, .5, (250, 230, 216)); T['MUSHROOM'] = [m]
    c = Pic()
    for x, y, h, w, k in ((4, 15.6, 9, 2, .8), (12, 15.6, 8, 2, .75), (8, 15.8, 14.4, 2.7, 1)):
        c.poly([(x - w, y), (x - w, y - h * .7), (x, y - h), (x + w, y - h * .7), (x + w, y)], np.array((186, 116, 250)) * k); c.poly([(x - w, y), (x - w, y - h * .7), (x, y - h), (x - .3, y)], np.array((236, 200, 255)) * k)
    T['CRYSTAL'] = [c]
    for n, f, k in (('WALL_DIRT', dirt, .47), ('WALL_STONE', stone, .42)):
        T[n] = []
        for s in (121, 131): p = f(s); p.c = p.c.mean((0, 1)) + (p.c - p.c.mean((0, 1))) * .6; T[n].append(p.mul(k * np.array((.96, .96, 1.08))[None, None, 0]))
    for n, (x, y, w, h) in (('EDGE_T', (0, 0, 16, 1)), ('EDGE_B', (0, 15, 16, 1)), ('EDGE_L', (0, 0, 1, 16)), ('EDGE_R', (15, 0, 1, 16))): T[n] = [Pic().rect(x, y, w, h, (24, 20, 22))]
    return T
