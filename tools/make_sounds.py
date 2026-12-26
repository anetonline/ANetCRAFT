#!/usr/bin/env python3
"""ANetCRAFT sound effects: writes src/sound_data.c and src/sound_ids.h.
Every sound is built here from noise, ringing modes and moving
filters -- no recordings.  Needs numpy, and ffmpeg to pack them.

  python3 tools/make_sounds.py [--wav DIR]     (--wav: also save them, to listen)

They are 32 kHz mono IMA ADPCM .wav files, which every libsndfile reads.
SyncTERM keeps them in its cache, so each is sent once per BBS."""
import sys, subprocess, hashlib, pathlib, tempfile
import numpy as np
SR = 32000; ROOT = pathlib.Path(__file__).resolve().parent.parent
rng = np.random.RandomState(1)
def T(d): return np.arange(int(d * SR)) / SR
def noise(d): return rng.randn(int(d * SR))
def curve(d, *pts):
    """straight lines through (second, value)"""
    return np.interp(T(d), [p[0] for p in pts], [p[1] for p in pts])
def decay(d, t, a=.002): x = T(d); return np.minimum(1, x / a) * np.exp(-x / t)
def shape(x, gain):
    """filter that changes with time: gain(freqs, seconds) -> amplitude"""
    n, h = 1024, 256; w = np.hanning(n + 1)[:n]; p = np.concatenate([np.zeros(n), x, np.zeros(2 * n)]); out = np.zeros(len(p)); f = np.fft.rfftfreq(n, 1 / SR)
    for i in range(0, len(p) - n, h): out[i:i + n] += np.fft.irfft(np.fft.rfft(p[i:i + n] * w) * gain(f, max(0, (i - n / 2) / SR)), n) * w
    return out[n:n + len(x)] / 1.5
def band(x, c, octs=.6):
    """keep around c Hz (a number, or (second, Hz) points)"""
    c = [(0, c), (9, c)] if np.isscalar(c) else c; a, b = [p[0] for p in c], np.log2([p[1] for p in c]); return shape(x, lambda f, t: np.exp(-((np.log2(np.maximum(f, 10)) - np.interp(t, a, b)) / octs) ** 2))
def low(x, c): return shape(x, lambda f, t: 1 / (1 + (f / c) ** 4))
def high(x, c): return shape(x, lambda f, t: 1 - 1 / (1 + (f / c) ** 4))
def ring(d, modes, a=.0008):
    """struck metal, wood, glass: (Hz, seconds to die, loudness)"""
    x = T(d); return sum(g * np.sin(2 * np.pi * f * x + i) * np.exp(-x / t) for i, (f, t, g) in enumerate(modes)) * np.minimum(1, x / a)
def thump(d, f0, f1, t): x = T(d); f = f1 + (f0 - f1) * np.exp(-x / .025); return np.sin(2 * np.pi * np.cumsum(f) / SR) * decay(d, t)
def mix(d, *parts):
    """(second, loudness, sound)"""
    o = np.zeros(int(d * SR))
    for at, g, s in parts: i = int(at * SR); n = min(len(s), len(o) - i); o[i:i + n] += s[:n] * g
    return o
def n1(x): return x / (np.abs(x).max() + 1e-9)
def drive(x, k): return np.tanh(n1(x) * k) / np.tanh(k)
def room(x, t=.25, wet=.2, bright=4000):
    n = int(t * 3 * SR); ir = low(noise(t * 3) * np.exp(-np.arange(n) / SR / t), bright); ir[:int(.008 * SR)] = 0; ir /= np.sqrt((ir ** 2).sum()); m = len(x) + n; f = np.fft.rfft(x, 2 ** int(np.ceil(np.log2(m)))) * np.fft.rfft(ir, 2 ** int(np.ceil(np.log2(m)))); return x + np.fft.irfft(f)[:len(x)] * wet
def sweep(d, *pts): return 2 * np.pi * np.cumsum(curve(d, *pts)) / SR
def saw(ph): return 2 * ((ph / (2 * np.pi)) % 1) - 1
def steel(d, f, t): return ring(d, [(f * r, t * q, g) for r, q, g in ((1, 1, .6), (1.483, .8, .9), (2.09, .75, .8), (2.756, .6, .9), (3.41, .5, .6), (4.27, .42, .6), (5.404, .3, .5), (6.61, .25, .35), (7.9, .18, .3))])

# ---- the sounds ----
def crumble(d, n, lo, hi, t): return mix(d, *[(rng.uniform(0, d * .6), rng.uniform(.2, 1), band(noise(.06), f, .7) * decay(.06, t)) for f in rng.uniform(lo, hi, n)])
def dig_soft(v): d = .16; return mix(d, (0, 1., n1(crumble(d, 7, 500 + 90 * v, 1900, .012))), (0, .7, thump(d, 150 - 12 * v, 70, .025)))
def dig_wood(v): d = .18; return mix(d, (0, 1., n1(ring(d, [(310 + 34 * v, .035, 1), (720 + 60 * v, .022, .7), (1390, .012, .4)]))), (0, .5, n1(band(noise(d), 1500, .9) * decay(d, .008))))
def dig_stone(v): d = .2; f = (1150, 1290, 1040)[v]; return mix(d, (0, .8, n1(ring(d, [(f, .03, 1), (f * 1.71, .022, .8), (f * 2.63, .012, .6)]))), (0, .8, n1(band(noise(d), 2900, .9) * decay(d, .008))), (0, .4, thump(d, 230, 110, .018)))
def break_soft(v): d = .34; return mix(d, (0, 1., n1(crumble(d, 26, 350, 1700, .02))), (0, .8, thump(d, 140 - 14 * v, 55, .05)))
def break_wood(v): d = .42; return mix(d, *[(t, g, dig_wood(k % 3)) for k, (t, g) in enumerate(((0, 1), (.05, .8), (.11, .9), (.19, .5)))], (0, .6, n1(crumble(d, 12, 900, 2600, .012))), (0, .5, thump(d, 170, 70, .05)))
def break_stone(v): d = .5; return mix(d, (0, 1., n1(crumble(d, 30, 700, 3800, .016))), (0, 1., thump(d, 190 - 20 * v, 60, .06)), *[(rng.uniform(.04, .3), rng.uniform(.2, .6), dig_stone(k % 3)) for k in range(5)])
def place(v): d = .2; return mix(d, (0, 1., thump(d, 210 - 20 * v, 85, .035)), (0, .6, n1(low(noise(d), 1500) * decay(d, .012))))
def hit(v): d = .24; return mix(d, (0, 1., thump(d, 240 - 30 * v, 80, .035)), (0, .8, n1(band(noise(d), 1300 + 200 * v, .9) * decay(d, .02))), (0, .25, n1(high(noise(d), 3000) * decay(d, .006))))
def voice(d, pts, form, rough=.25, breath=.15, a=.04):
    """a throat: a buzzing pitch through two mouth shapes"""
    x = saw(sweep(d, *pts)) * (1 + rough * n1(low(noise(d), 45))); return n1(sum(g * n1(band(x, f, w)) for f, w, g in form) + breath * n1(band(noise(d), form[-1][0], .8))) * curve(d, (0, 0), (a, 1), (d * .7, .8), (d, 0))
def hurt(v): return mix(.34, (0, .8, voice(.3, ((0, 190 + 22 * v), (.3, 120)), ((620, .35, 1), (1250, .3, .6)))), (0, .7, thump(.3, 180, 70, .04)))
def jump(): d = .13; return n1(band(noise(d), [(0, 500), (.13, 1300)], .7) * curve(d, (0, 0), (.03, 1), (.13, 0))) + .5 * thump(d, 130, 190, .03)
def eat(): d = .75; return mix(d, *[(i * .2 + rng.uniform(0, .02), 1 - i * .15, n1(crumble(.16, 10, 900, 3200, .012))) for i in range(3)], (.56, .3, thump(.15, 240, 130, .04)))
def boom(v): d = 1.7; return drive(room(mix(d, (0, 1.3, thump(d, 140 - 15 * v, 30, .3)), (0, 1., n1(low(noise(d), 1500) * decay(d, .09))), (.03, 1., n1(low(noise(d), 260) * decay(d, .42))), (.25, .5, n1(crumble(1.2, 40, 400, 2600, .02)))), .5, .3, 2200), 1.9)
def bow(): d = .42; return mix(d, (0, 1., n1(ring(d, [(196, .07, 1), (392, .05, .6), (590, .03, .4)]))), (.01, .6, n1(band(noise(d), [(0, 3200), (.3, 1400)], .6) * decay(d, .07))))
def fuse(): d = 1.45; return n1(high(noise(d), 2700) * curve(d, (0, 0), (.05, .5), (1.3, 1), (1.45, 0)) * (1 + .4 * n1(low(noise(d), 40))))
def splash(): d = .9; return room(mix(d, (0, .5, thump(d, 130, 55, .06)), (0, 1., n1(band(noise(d), [(0, 1300), (.12, 2400), (.9, 800)], 1.1) * curve(d, (0, 0), (.02, 1), (.2, .45), (.9, 0)))), *[(rng.uniform(.2, .7), rng.uniform(.1, .3), np.sin(sweep(.1, (0, a), (.1, a * 2.1))) * decay(.1, .025, .008)) for a in rng.uniform(220, 600, 9)]), .2, .2)
def door(): d = .5; return mix(d, (0, .5, n1(band(saw(sweep(.25, (0, 70), (.25, 120))) * noise(.25), 900, .6)) * curve(.25, (0, 0), (.05, 1), (.25, 0))), (.22, 1., dig_wood(0)), (.22, .8, thump(.25, 150, 70, .05)))
def tone(d, f, t, a=.004): return ring(d, [(f, t, 1), (f * 2, t * .6, .4), (f * 3, t * .4, .22), (f * 1.004, t, .5)], a)
def notes(d, *n): return mix(d, *[(t, g, tone(min(d - t, .9), f, .18)) for t, g, f in n])
def got(v): return mix(.16, (0, 1., np.sin(sweep(.09, (0, 620 + 90 * v), (.09, 1350 + 120 * v))) * curve(.09, (0, 0), (.02, 1), (.09, 0))))
def done(): return room(notes(1.3, (0, .7, 587.3), (.1, .7, 740), (.2, .8, 880), (.32, 1, 1174.7), (.32, .5, 880)), .4, .3)
def die(): return room(mix(2.2, *[(t, .8, tone(1., f, .35, .01)) for t, f in ((0, 440), (.3, 415.3), (.6, 349.2), (.95, 293.7), (.95, 220))], (0, .8, thump(1., 120, 40, .2))), .6, .3)
def roar(): d = 1.9; return drive(room(voice(d, ((0, 62), (.4, 96), (1.9, 44)), ((210, .5, 1), (560, .5, .8), (1300, .5, .35)), .7, .4, .12), .7, .4, 2400), 2.2)
def smash(): return drive(mix(.8, (0, 1.2, thump(.8, 120, 36, .14)), (0, 1., break_stone(0)), (.08, .8, break_stone(1))), 1.5)
def zombie(v): return voice(1.1, ((0, 88 + 10 * v), (.4, 104 + 8 * v), (1.1, 70)), ((430 + 60 * v, .4, 1), (980, .4, .5)), .6, .25, .18)
def skeleton(): d = .6; return mix(d, *[(t, g, ring(.09, [(f, .012, 1), (f * 1.8, .008, .6)])) for t, g, f in zip(np.sort(rng.uniform(0, .45, 9)), rng.uniform(.4, 1, 9), rng.uniform(1100, 2300, 9))])
def spider(): d = .7; return n1(high(noise(d), 3400) * curve(d, (0, 0), (.1, 1), (.4, .5), (.7, 0)) * (1 + .8 * np.sin(2 * np.pi * 31 * T(d))))
def cow(): return voice(1.3, ((0, 118), (.3, 152), (1.3, 104)), ((330, .4, 1), (760, .4, .45)), .1, .08, .16)
def sheep(): d = .8; x = T(d); return voice(d, ((0, 300), (.2, 340), (.8, 270)), ((760, .4, 1), (1700, .35, .6)), .1, .1, .05) * (1 + .55 * np.sin(2 * np.pi * 9.5 * x))
def craft(): return mix(.42, (0, .8, dig_wood(1)), (.13, .8, dig_wood(2)), (.26, .8, notes(.16, (0, 1, 988))))
def select(): d = .1; return ring(d, [(980, .014, 1), (1570, .01, .6)]) + .25 * n1(high(noise(d), 1500)) * decay(d, .004)
def brass(f, d, a=.02): x = T(d); e = curve(d, (0, 0), (a, 1), (a + .06, .8), (max(a + .07, d - .09), .72), (d, 0)); p = 2 * np.pi * f * x; return sum(np.sin(k * p * (1 + .0007 * (k % 3))) * e ** (1 + k * .22) / k for k in range(1, 12))
def win(): d = 3.4; return room(mix(d, *[(t, g, brass(f, n)) for t, n, g, f in ((0, .2, .6, 392), (.22, .2, .6, 392), (.44, .2, .6, 523.3), (.66, .6, .6, 659.3), (.66, .6, .4, 523.3), (1.3, .25, .6, 587.3), (1.58, 1.7, .6, 784), (1.58, 1.7, .5, 659.3), (1.58, 1.7, .4, 523.3), (1.58, 1.7, .6, 130.8))], (1.58, .5, thump(1.2, 100, 40, .3))), .6, .3, 5000)
def chat(): return notes(.3, (0, .7, 1046.5), (.07, .8, 1396.9))
three = lambda f: [lambda: f(0), lambda: f(1), lambda: f(2)]
two = lambda f: three(f)[:2]
# id: (loudness, [the versions of it]);  DIG_* and BREAK_*: soft, wood, stone, in that order (sim.c)
S = {'DIG_SOFT': (-24, three(dig_soft)), 'DIG_WOOD': (-23, three(dig_wood)), 'DIG_STONE': (-24, three(dig_stone)), 'BREAK_SOFT': (-20, two(break_soft)), 'BREAK_WOOD': (-19, two(break_wood)), 'BREAK_STONE': (-19, two(break_stone)),
     'PLACE': (-21, two(place)), 'HIT': (-18, two(hit)), 'HURT': (-17, two(hurt)), 'JUMP': (-29, [jump]), 'EAT': (-22, [eat]), 'BOOM': (-12, two(boom)), 'BOW': (-20, [bow]), 'FUSE': (-22, [fuse]), 'SPLASH': (-20, [splash]), 'DOOR': (-20, [door]),
     'GOT': (-27, two(got)), 'DONE': (-18, [done]), 'DIE': (-16, [die]), 'ROAR': (-12, [roar]), 'SMASH': (-14, [smash]), 'COW': (-22, [cow]), 'SHEEP': (-23, [sheep]), 'ZOMBIE': (-21, two(zombie)), 'SKELETON': (-24, [skeleton]), 'SPIDER': (-25, [spider]),
     'CRAFT': (-21, [craft]), 'SELECT': (-27, [select]), 'WIN': (-15, [win]), 'CHAT': (-25, [chat])}
def finish(x, db):
    """trim the silence, set how loud the loudest quarter second is, and round off the peaks"""
    x = x - x.mean(); k = np.nonzero(np.abs(x) > np.abs(x).max() * .003)[0]; x = x[max(0, k[0] - 16):k[-1] + 1].copy(); n = min(len(x), 320); x[-n:] *= np.linspace(1, 0, n); w = SR // 4; p = np.convolve(high(x, 60) ** 2, np.ones(w) / w); x = x * 10 ** (db / 20) / np.sqrt(p.max()); a = np.abs(x); return np.where(a > .6, np.sign(x) * (.6 + .36 * np.tanh((a - .6) / .36)), x)
def pack(x):
    with tempfile.TemporaryDirectory() as t:
        p = subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', str(SR), '-ac', '1', '-i', '-', '-c:a', 'adpcm_ima_wav', '-block_size', '512', '-bitexact', '-map_metadata', '-1', '-y', t + '/a.wav'], input=(np.clip(x, -1, 1) * 32767).astype('<i2').tobytes(), check=True); return open(t + '/a.wav', 'rb').read()
def main():
    out = ['/* ANetCRAFT -- the sound effects.  Generated by tools/make_sounds.py: do not edit. */', '#include "sound_ids.h"', '']; tab = []; first = []; total = 0
    for name, (db, vs) in S.items():
        first.append((len(tab), len(vs)))
        for i, f in enumerate(vs):
            rng.seed(sum(name.encode()) * 7 + i); x = finish(f(), db); z = pack(x); total += len(z); ident = '%s%d' % (name.lower(), i)
            if '--wav' in sys.argv: d = pathlib.Path(sys.argv[sys.argv.index('--wav') + 1]); d.mkdir(parents=True, exist_ok=True); (d / (ident + '.wav')).write_bytes(z)
            sp = np.abs(np.fft.rfft(x)) ** 2; fr = np.fft.rfftfreq(len(x), 1 / SR); print('%-9s %.2fs peak %.2f center %5d Hz %6d bytes' % (ident, len(x) / SR, np.abs(x).max(), (sp * fr).sum() / sp.sum(), len(z)))
            out.append('static const unsigned char %s[] = {' % ident); out += [','.join(map(str, z[j:j + 32])) + ',' for j in range(0, len(z), 32)]; out.append('};'); tab.append('    { "anetcraft-%s-%s.wav", %s, %d },' % (ident, hashlib.sha256(z).hexdigest()[:8], ident, len(z)))
    out += ['const SoundFile g_sound_files[SOUND_FILES] = {'] + tab + ['};', '/* first file, how many versions */', 'const unsigned char g_sound_of[SFX_COUNT][2] = { %s };' % ', '.join('{ %d, %d }' % f for f in first), '']; (ROOT / 'src/sound_data.c').write_text('\n'.join(out))
    (ROOT / 'src/sound_ids.h').write_text('\n'.join(['/* ANetCRAFT -- the sound effects.  Generated by tools/make_sounds.py: do not edit. */', '#ifndef AC_SOUND_IDS_H', '#define AC_SOUND_IDS_H', 'enum {'] + ['    SFX_%s,' % n for n in S] + ['    SFX_COUNT', '};', '#define SOUND_FILES %d' % len(tab), 'typedef struct { const char *file; const unsigned char *data; unsigned size; } SoundFile;', 'extern const SoundFile g_sound_files[SOUND_FILES];', 'extern const unsigned char g_sound_of[SFX_COUNT][2];', '#endif', '']))
    print('%d sounds, %d files, %d KB' % (len(S), len(tab), total // 1024))
if __name__ == '__main__': main()
