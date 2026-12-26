#!/usr/bin/env python3
"""ANetCRAFT -- all the art: writes src/hd_data.c and src/hd.h.

  python3 tools/make_art.py [--png DIR]          (--png: also save the sheets, to look at)

Needs numpy, Pillow and cjxl (libjxl-tools).  tiles.py draws the blocks,
beings.py the creatures and things, draw.py is the brush.

One sprite sheet for each size of character cell SyncTERM's screen modes
have, as a JPEG XL (for SyncTERMs that decode it) and a PPM (for the rest),
with a PBM mask for both: SyncTERM ignores a JXL's alpha.  PPM samples are
BT.709-encoded (SyncTERM decodes them so), the JXL is sRGB."""
import hashlib, pathlib, subprocess, sys, tempfile, zlib
from multiprocessing import Pool
import numpy as np
from PIL import Image
from draw import Pic, S, noise
import tiles, beings as B
ROOT = pathlib.Path(__file__).resolve().parent.parent
CELLS = [(8, 16), (9, 16), (8, 14), (8, 8)]; SHEET_W = 1024
LEVEL = (.25, .42, .57, .7, .82, .92, 1.)          # a block's seven lights; darker than that is one black tile
NIGHT = (10, 14, 40)
BLOCKS = 'GRASS DIRT STONE COBBLE LOG LEAVES PLANKS SAND GRAVEL COAL_ORE IRON_ORE GOLD_ORE DIAMOND_ORE WATER LAVA TORCH TABLE BEDROCK GLASS FURNACE CHEST LADDER DOOR DOOR_OPEN BED SNOW ICE CACTUS TALL_GRASS FLOWER FARMLAND WHEAT OBSIDIAN BRICK WOOL SAPLING MUSHROOM CRYSTAL SANDSTONE'.split()
SKY = [((6, 8, 26), (20, 26, 62)), ((22, 20, 60), (112, 58, 92)), ((50, 58, 128), (246, 146, 86)), ((70, 124, 214), (236, 206, 170)), ((66, 138, 236), (174, 216, 252))]; BANDS = 13

def cloud(seed, w=64, h=32):
    p = Pic(w, h); r = np.random.default_rng(seed)
    for i in range(9): x = 12 + 40 * i / 8; k = 1 - abs(i - 4) / 5.5; p.oval(x, 21 - 4 * k, 7 + 3 * k, 3.5 + 6.5 * k * (.7 + .5 * r.random()), (255, 255, 255))
    p.cut(p.y > 24); p.c *= (1 - np.clip((p.y - 10) / 14, 0, 1) * .16)[..., None]; return p
def boom(f):
    p = Pic(56, 56); t = (f + 1) / 6; r = np.hypot(p.x - 28, p.y - 28); n = noise(56, 56, 7, 30 + f, False) * 6; R = 26 * t ** .5
    p.put(r + n < R, (92, 84, 82)); p.put(r + n < R * .86, (236, 96, 24)); p.put(r + n < R * .66, (255, 190, 60)); p.put(r + n < R * .42, (255, 250, 214)); p.cut(r + n < (t - .5) * 40) if t > .5 else 0; return p
def make():
    """[(name, Pic, light, tint)] in a fixed order, and the numbers for hd.h"""
    T = tiles.make(); out = []; tl = []
    for n, v in T.items():
        for i, p in enumerate(v):
            tl.append((n if i == 0 else None, len(v)))
            for k, l in enumerate(LEVEL): out.append(('TILES' if len(out) == 0 else None, p, l, (*NIGHT, .22 * (1 - l)) ))
    add = lambda n, p, l=1., t=None: out.append((n, p, l, t))
    dark = Pic(64, 64, (7, 7, 11)); add('DARK', dark)
    for a, (top, bot) in enumerate(SKY):
        for b in range(BANDS):
            p = Pic(64, 64); t = np.clip((p.y / 64 + b) / (BANDS - 1), 0, 1)[..., None] ** 1.3; p.c = np.array(top) * (1 - t) + np.array(bot) * t; p.a[:] = 1; add('SKY' if a + b == 0 else None, p)
    for d in range(2):
        for k, (l, t) in enumerate(((1, None), (.95, (250, 160, 130, .4)))):
            c = cloud(d + 3)
            for j in range(2):
                for i in range(4): p = Pic(); p.c = c.c[j * 16 * S:(j + 1) * 16 * S, i * 16 * S:(i + 1) * 16 * S].copy(); p.a = c.a[j * 16 * S:(j + 1) * 16 * S, i * 16 * S:(i + 1) * 16 * S].copy(); add('CLOUD' if d + k + i + j == 0 else None, p, l, t)
    for i, (x, y, r) in enumerate(((5, 6, .62), (11, 10, .8), (8, 4, .55))): p = Pic().oval(x, y, r, r, (232, 236, 255)); p.oval(15 - x, y + 4, .5, .5, (190, 200, 240)); add('STAR' if i == 0 else None, p)
    three = ((.42, (*NIGHT, .15)), (.72, (*NIGHT, .06)), (1., None), (1., (255, 40, 30, .55)))
    for a in range(4):
        for pose in range(8):
            h = B.hero(pose, a)
            for q in (h, h.flip()):
                for l, t in three: add('HERO' if a + pose == 0 and q is h and l == .42 else None, q, l, t)
    M = [lambda f: B.beast(f, 0), lambda f: B.beast(f, 1), B.zombie, B.skeleton, B.creeper, B.spider, B.guardian]
    for k, m in enumerate(M):
        for f in (0, 1):
            h = m(f)
            for q in (h, h.flip()):
                for l, t in three: add('MOB' if k + f == 0 and q is h and l == .42 else None, q, l, t)
    add('FUSE', B.creeper(0), 1, (255, 255, 255, .72))
    for i, (dx, dy) in enumerate(((6, 0), (5, 3), (5, -3), (-6, 0), (-5, 3), (-5, -3))): p = Pic(16, 10).line(8 - dx, 5 - dy, 8 + dx, 5 + dy, .55, (150, 110, 64)); p.oval(8 + dx, 5 + dy, 1.4, 1.2, (226, 230, 236)); p.oval(8 - dx, 5 - dy, 1.3, 1.1, (240, 240, 240)); add('ARROW' if i == 0 else None, p)
    p = Pic(12, 12).oval(6, 6, 5.4, 5.4, (150, 50, 220)); p.oval(6, 6, 3.8, 3.8, (226, 120, 255)); p.oval(6, 6, 2, 2, (255, 240, 255)); add('BOLT', p)
    for f in range(6): add('BOOM' if f == 0 else None, boom(f))
    p = Pic()
    for x, y, w, h in ((0, 0, 5, 1.2), (0, 0, 1.2, 5), (11, 0, 5, 1.2), (14.8, 0, 1.2, 5), (0, 14.8, 5, 1.2), (0, 11, 1.2, 5), (11, 14.8, 5, 1.2), (14.8, 11, 1.2, 5)): p.rect(x, y, w, h, (255, 236, 120))
    add('CURSOR', p)
    for k in range(4):
        p = Pic(); r = np.random.default_rng(6)
        for i in range(3 + k * 3):
            a = i * 2.4; x, y = 8, 8
            for _ in range(2 + k): a += r.random() * 1.2 - .6; u, v = x + 2.3 * np.cos(a), y + 2.3 * np.sin(a); p.line(x, y, u, v, .5, (18, 16, 18)); x, y = u, v
        add('CRACK' if k == 0 else None, p)
    TH = B.things(); slot = lambda q: Pic(16, 16, (24, 24, 28)).over(q, 0, 0) if q else Pic(16, 16, (24, 24, 28)); pic = {n: T[n][0] for n in T}; pic['WHEAT'] = T['WHEAT'][3]; pic['DOOR'] = T['DOOR_TOP'][0]
    add('ICON', slot(None))
    for n in BLOCKS: add(None, slot(pic[n]))
    for n in TH: add(None, slot(TH[n]))
    small = lambda q, n: q.done(n / 16, n / 16)
    for n, q in [(n, pic[n]) for n in BLOCKS] + list(TH.items()):
        for z in ((q, q.flip()) if n in TH else (q, q)): out.append(('HELD' if n == 'GRASS' and z is q and out[-1][0] != 'HELD' else None, z, 1., 'small%d' % (11 if n in TH else 7)))
    for n, f in (('HEART', B.heart), ('FOOD', B.drum)):
        for k in range(3): add(n if k == 0 else None, f(k))
    for k in range(2): add('AIR' if k == 0 else None, B.bubble(k))
    return out, tl

def bt709(a):
    """an sRGB sample -> light -> a BT.709 sample"""
    v = np.arange(256) / 255.; l = np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4); t = np.where(l < .018, 4.5 * l, 1.099 * l ** .45 - .099); return np.clip(np.round(t * 255), 0, 255).astype(np.uint8)[a]
def cjxl(rgb, d):
    with tempfile.TemporaryDirectory() as td:
        p = pathlib.Path(td); Image.fromarray(rgb).save(p / 'a.png'); subprocess.run(['cjxl', str(p / 'a.png'), str(p / 'a.jxl'), '-d', str(d), '-e', '8', '--quiet'], check=True, capture_output=True); return (p / 'a.jxl').read_bytes()
def deflate(b): c = zlib.compressobj(9, zlib.DEFLATED, -15, 9); return c.compress(b) + c.flush()
def sheet(cell):
    sx, sy = cell[0] / 8, cell[1] / 16; L = []
    for n, p, l, t in make()[0]:
        z = 1
        if isinstance(t, str): z = int(t[5:]) / 16; t = None
        a, m = p.done(sx * z, sy * z, l, t); L.append((n, a, np.ones(a.shape[:2], bool) if m is None else m))
    order = sorted(range(len(L)), key=lambda i: (-L[i][1].shape[0], -L[i][1].shape[1])); pos = {}; sky = np.zeros(SHEET_W, int)
    for i in order:                                    # each as low as it will go, over the skyline so far
        h, w = L[i][1].shape[:2]; top = np.lib.stride_tricks.sliding_window_view(sky, w).max(1); x = int(np.argmin(top)); y = int(top[x]); pos[i] = (x, y); sky[x:x + w] = y + h
    bottom = int(sky.max()); rgb = np.zeros((bottom, SHEET_W, 3), np.uint8); mask = np.zeros((bottom, SHEET_W), bool)
    for i, (n, a, m) in enumerate(L): x, y = pos[i]; h, w = m.shape; rgb[y:y + h, x:x + w] = a; mask[y:y + h, x:x + w] = m
    ppm = b'P6\n%d %d\n255\n' % (SHEET_W, bottom) + bt709(rgb).tobytes(); pbm = b'P4\n%d %d\n' % (SHEET_W, bottom) + np.packbits(mask, 1).tobytes()
    return dict(cell=cell, rect=[(pos[i][0], pos[i][1], L[i][1].shape[1], L[i][1].shape[0]) for i in range(len(L))], ppm=ppm, pbm=pbm, jxl=cjxl(rgb, .6), rgb=rgb, mask=mask)

FONT = {'A': (" ## ", "#  #", "####", "#  #", "#  #"), 'N': ("#  #", "## #", "# ##", "#  #", "#  #"), 'E': ("####", "#   ", "### ", "#   ", "####"), 'T': ("###", " # ", " # ", " # ", " # "), 'C': (" ###", "#   ", "#   ", "#   ", " ###"), 'R': ("### ", "#  #", "### ", "# # ", "#  #"), 'F': ("####", "#   ", "### ", "#   ", "#   ")}
def title():
    """80 x 24 cells: evening over a hillside, cut open to show what is under it"""
    T = tiles.make(); W, H = 40, 24; p = Pic(W * 16, H * 16); t = np.clip(p.y / 230, 0, 1)[..., None]; p.c = np.array((44, 66, 150)) * (1 - t) + np.array((252, 178, 116)) * t; p.a[:] = 1
    sun = np.hypot(p.x - 500, p.y - 205); p.c += np.clip(1 - sun / 200, 0, 1)[..., None] ** 2 * np.array((120, 90, 30)); p.oval(500, 205, 30, 30, (255, 240, 190))
    for s, x, y in ((3, 20, 96), (4, 470, 110), (5, 250, 120)): c = cloud(s); c.c = c.c * np.array((1, .86, .84)); p.over(c, x, y)
    for k, (base, amp, col) in enumerate(((206, 22, (128, 104, 146)), (226, 16, (84, 86, 112)))): m = p.y > base + (noise(W * 16, H * 16, 90 - k * 30, 5 + k)[0] * amp)[None]; p.put(m, col)
    r = np.random.default_rng(12); g = [14] * W; h = 14
    for x in range(W): h = min(16, max(13, h + (r.integers(-1, 2) if x % 3 == 0 else 0))); g[x] = h
    cave = lambda x, y: ((x - 9) / 6.5) ** 2 + ((y - 20.4) / 1.8) ** 2 < 1 or ((x - 30) / 7) ** 2 + ((y - 20.6) / 2.1) ** 2 < 1 or (9 < x < 30 and abs(y - 21 + (x % 7 == 3)) < .8); light = np.full((H, W), .0)
    lamps = [(6, 20), (13, 20), (22, 20), (28, 19), (35, 20)]
    put = lambda q, x, y, l=1.: p.over(q.copy().mul(l), x * 16, y * 16)
    for y in range(H):
        for x in range(W):
            if y < g[x]: continue
            d = min(np.hypot(x - a, (y - b) * 1.2) for a, b in lamps); l = float(np.clip(max(1.12 - d * .13, .95 - (y - g[x]) * .17), .16, 1.05)); v = (x * 7 + y * 13) % 2
            if cave(x, y): put(T['WALL_STONE'][v], x, y, l * 1.25); continue
            n = 'GRASS' if y == g[x] else 'DIRT' if y < g[x] + 3 else 'STONE'; k = r.random()
            if n == 'STONE' and k < .2: n = ('COAL_ORE', 'IRON_ORE', 'GOLD_ORE', 'DIAMOND_ORE')[int(k * 20)]
            put(T[n][v % len(T[n])], x, y, l)
    for x in (27, 28, 29): put(T['LAVA'][x % 2], x, 23)
    for x, y in lamps: put(T['TORCH'][0], x, y)
    for x, hh in ((3, 5), (10, 4), (36, 5)):
        for j in range(3): [put(T['LEAVES'][(x + i + j) % 2], x + i, g[x] - hh - 2 + j, .9) for i in range(-2 + (j == 0), 3 - (j == 0))]
        for j in range(1, hh): put(T['TRUNK'][0], x, g[x] - j, .95)
    for x in range(W):
        if (x * 5 + 3) % 7 == 0: put(T['TALL_GRASS'][x % 2], x, g[x] - 1)
        elif (x * 5) % 11 == 0: put(T['FLOWER'][x % 3], x, g[x] - 1)
    s = lambda q, x, y: p.over(q, x * 16 - q.w / 2, y * 16 - q.h)
    s(B.hero(3, 1), 11, 22); s(B.things()['PICK3'], 11.9, 21.2); s(B.zombie(0).flip(), 4.4, 22); s(B.creeper(0).flip(), 32.6, 22); s(B.skeleton(1).flip(), 26, 22); s(B.beast(0, 1), 20, g[20]); s(B.beast(1, 0).flip(), 15, g[15]); put(T['CHEST'][0], 8, 21)
    x = 1.35; rows = ('GRASS', 'DIRT', 'DIRT', 'STONE', 'STONE')          # the name, built of blocks
    for c in 'ANETCRAFT':
        for sh in (1, 0):
            for j in range(5):
                for i, ch in enumerate(FONT[c][j]):
                    if ch == '#': p.rect(x * 16 + i * 15.5 + 3, 16 + j * 15.5 + 4, 15.5, 15.5, (18, 14, 34)) if sh else p.over(T[rows[j]][(i + j) % 2].copy().bevel(up=1.3, down=.62).mul(1.12), x * 16 + i * 15.5, 16 + j * 15.5)
        x += len(FONT[c][0]) * 15.5 / 16 + .55
    return np.clip(p.c, 0, 255).astype(np.uint8)

def cstr(b):
    """bytes as a C string, short: octal only where it must be"""
    out = []
    for i in range(0, len(b), 96):
        r = b[i:i + 96]; t = []
        for k, c in enumerate(r):
            digit = k + 1 < len(r) and 48 <= r[k + 1] <= 57
            t.append(chr(c) if 32 <= c < 127 and c not in (34, 92, 63) else '\\%03o' % c if digit else '\\%o' % c)
        out.append('"' + ''.join(t) + '"')
    return '\n'.join(out)
def main():
    png = pathlib.Path(sys.argv[sys.argv.index('--png') + 1]) if '--png' in sys.argv else None
    with Pool() as p: t = p.apply_async(title); SH = p.map(sheet, CELLS); im = t.get()
    names, tl = make(); tag = lambda b: hashlib.sha256(b).hexdigest()[:10]
    out = ['/* ANetCRAFT -- the HD art.  Generated by tools/make_art.py: do not edit. */', '#include "hd.h"', '']; table = []; ptable = []
    if png: Image.fromarray(im).save(png / 'title.png')
    for s in SH:
        k = '%dX%d' % s['cell']; z = deflate(s['ppm'])
        out.append('static const HdRect RECT%s[HD_COUNT] = {\n%s\n};' % (k, ',\n'.join('    { %d, %d, %d, %d }' % r for r in s['rect'])))
        for n, v in (('PPMZ', z), ('PBM', s['pbm']), ('JXL', s['jxl'])): out.append('static const unsigned char %s%s[] =\n%s;' % (n, k, cstr(v)))
        table.append('    { %d, %d, RECT%s, "anetcraft-%s.ppm", "anetcraft-%s.pbm", "anetcraft-%s.jxl", PPMZ%s, PBM%s, JXL%s, %d, %d, %d, %d }' % (*s['cell'], k, tag(s['ppm']), tag(s['pbm']), tag(s['jxl']), k, k, k, len(z), len(s['ppm']), len(s['pbm']), len(s['jxl'])))
        w, h = 80 * s['cell'][0], 24 * s['cell'][1]; pic = np.asarray(Image.fromarray(im).resize((w, h), Image.LANCZOS)); j = cjxl(pic, 1.2); ppm = b'P6\n%d %d\n255\n' % (w, h) + bt709(pic).tobytes(); z2 = deflate(ppm)
        out.append('static const unsigned char TPPMZ%s[] =\n%s;\nstatic const unsigned char TJXL%s[] =\n%s;' % (k, cstr(z2), k, cstr(j))); ptable.append('    { "anetcraft-title-%s.ppm", "anetcraft-title-%s.jxl", TPPMZ%s, TJXL%s, %d, %d, %d }' % (tag(ppm), tag(j), k, k, len(z2), len(ppm), len(j)))
        print('%s: %d pictures, sheet %dx%d, PPM %d (packed %d), PBM %d, JXL %d; title JXL %d' % (k, len(names), SHEET_W, s['rgb'].shape[0], len(s['ppm']), len(z), len(s['pbm']), len(s['jxl']), len(j)))
        if png: v = s['rgb'].copy(); v[~s['mask']] = (90, 0, 90); Image.fromarray(v).save(png / ('sheet%s.png' % k))
    out += ['const HdSheet g_hd_sheets[HD_SHEETS] = {', ',\n'.join(table), '};', 'const HdPicture g_hd_title[HD_SHEETS] = {', ',\n'.join(ptable), '};', 'const HdSheet *g_hds = &g_hd_sheets[0];', '']
    (ROOT / 'src/hd_data.c').write_text('\n'.join(out))
    h = ['/* ANetCRAFT -- the HD art (src/hd_data.c).  Generated by tools/make_art.py: do not edit. */', '#ifndef AC_HD_H', '#define AC_HD_H', '', 'typedef struct { short x, y, w, h; } HdRect;', '', '/* where each group of pictures starts */', 'enum {']
    h += ['    HD_%s = %d,' % (n[0], i) for i, n in enumerate(names) if n[0]] + ['    HD_COUNT = %d' % len(names), '};', '', '/* the blocks: HD_TILES + TL_x * TL_LEVELS + light; TLN_x: how many kinds of it */', '#define TL_LEVELS %d' % len(LEVEL), 'enum {'] + ['    TL_%s = %d, TLN_%s = %d,' % (n, i, n, c) for i, (n, c) in enumerate(tl) if n] + ['    TL_COUNT = %d' % len(tl), '};', '#define HD_SKIES %d' % len(SKY), '#define HD_BANDS %d' % BANDS, '',
         '/* one sheet for each size of SyncTERM character cell */', 'typedef struct {', '    int cw, ch;                                    /* the cell in pixels */', '    const HdRect *rect;                            /* [HD_COUNT] */', '    const char *ppm_file, *pbm_file, *jxl_file;    /* the names in the cache */', '    const unsigned char *ppmz, *pbm, *jxl;         /* ppmz: deflated */', '    unsigned ppmz_size, ppm_size, pbm_size, jxl_size;', '} HdSheet;',
         'typedef struct { const char *ppm_file, *jxl_file; const unsigned char *ppmz, *jxl; unsigned ppmz_size, ppm_size, jxl_size; } HdPicture;', '#define HD_SHEETS %d' % len(CELLS), 'extern const HdSheet g_hd_sheets[HD_SHEETS];', 'extern const HdPicture g_hd_title[HD_SHEETS];          /* 80 x 24 cells, for each */', 'extern const HdSheet *g_hds;                           /* the one in use (caps.c) */', '', '#endif', '']
    (ROOT / 'src/hd.h').write_text('\n'.join(h))
if __name__ == '__main__': main()
