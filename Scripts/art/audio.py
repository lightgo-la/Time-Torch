"""Original sounds and music of Time Torch, synthesised in plain Python: no samples, no recordings.
A recording in Sounds/ (Scripts/sounds.py) takes the place of the synthesised sound with the same name.

Runs inside the editor (make_assets.py) and also alone to listen to the files:
    python Scripts/art/audio.py OUTPUT_FOLDER
"""
import array
import math
import os
import random
import sys
import wave

SR = 32000
TAU = 2 * math.pi


# ------------------------------------------------------------------------------------- building blocks

def silence(seconds):
    return [0.0] * int(SR * seconds)


def noise(seconds, seed):
    r = random.Random(seed)
    return [r.uniform(-1, 1) for _ in range(int(SR * seconds))]


def lowpass(x, hz, poles=1):
    k = 1 - math.exp(-TAU * hz / SR)
    for _ in range(poles):
        y, out = 0.0, []
        for v in x:
            y += k * (v - y)
            out.append(y)
        x = out
    return x


def highpass(x, hz):
    return [a - b for a, b in zip(x, lowpass(x, hz))]


def decay(x, seconds, attack=0.002):
    a = max(1, int(attack * SR))
    return [v * min(1.0, i / a) * math.exp(-i / (SR * seconds)) for i, v in enumerate(x)]


def sweep(seconds, f0, f1, curve=1.0):
    """Sine whose pitch moves from f0 to f1."""
    n, phase, out = int(SR * seconds), 0.0, []
    for i in range(n):
        out.append(math.sin(phase))
        phase += TAU * (f0 + (f1 - f0) * (i / n) ** curve) / SR
    return out


def tone(seconds, hz, partials, fall=0.5, attack=0.004):
    """Sum of partials (ratio, level, decay factor): bells, plucks and pads."""
    n, a = int(SR * seconds), max(1, int(attack * SR))
    out = [0.0] * n
    for ratio, level, speed in partials:
        w = TAU * hz * ratio / SR
        if hz * ratio > SR * .45:
            continue
        k, g = math.exp(-speed / (SR * fall)), level
        for i in range(n):
            out[i] += g * math.sin(w * i)
            g *= k
    end = int(.01 * SR)
    for i in range(min(a, n)):
        out[i] *= i / a
    for i in range(min(end, n)):
        out[n - 1 - i] *= i / end
    return out


def mix(target, part, at=0.0, gain=1.0, wrap=False):
    start, n = int(at * SR), len(target)
    for i, v in enumerate(part):
        k = start + i
        if wrap:
            k %= n
        elif k >= n:
            break
        target[k] += v * gain
    return target


def normal(x, peak=0.89, drive=0.0):
    if drive:
        top = max(1e-9, max(abs(v) for v in x))
        x = [math.tanh(v / top * drive) for v in x]
    top = max(1e-9, max(abs(v) for v in x))
    return [v * peak / top for v in x]


def loop_noise(seconds, seed, hz, poles=1, fade=.5):
    """Filtered noise without a seam: the end is blended into the start."""
    x = lowpass(noise(seconds + fade, seed), hz, poles)
    n, f = int(SR * seconds), int(SR * fade)
    for i in range(f):
        t = i / f
        x[i] = x[i] * math.sqrt(t) + x[n + i] * math.sqrt(1 - t)
    return x[:n]


BELL = ((1, 1, 1), (2.01, .5, 1.6), (3.9, .28, 2.6), (5.4, .16, 4))
PLUCK = ((1, 1, 1), (2, .45, 2), (3, .22, 3), (4, .1, 4))
PAD = ((1, 1, .2), (1.004, .8, .2), (2, .25, .3), (3.003, .1, .5))
BASS = ((1, 1, 1), (2, .5, 1.5), (3, .25, 2.5), (4, .12, 4))
note = lambda n: 440.0 * 2 ** ((n - 69) / 12)     # MIDI number to Hz


# ------------------------------------------------------------------------------------- effects

def shot(body, bright, length, seed, thump=1.0):
    out = silence(length)
    mix(out, decay(highpass(lowpass(noise(length, seed), bright, 2), 160), body), gain=1.0)
    mix(out, decay(noise(.02, seed + 1), .004, .0003), gain=.8)
    mix(out, decay(sweep(min(length, .22), 165, 48, .5), .05), gain=1.3 * thump)
    mix(out, decay(lowpass(noise(length, seed + 2), 900, 2), body * 2.8), gain=.8)
    return normal(out, drive=2.2)


def clicks(times, hz, seed):
    out = silence(max(times) + .12)
    for k, t in enumerate(times):
        mix(out, decay(highpass(noise(.05, seed + k), 1500), .008, .0003), t, .9)
        mix(out, tone(.08, hz * (1 + .12 * k), ((1, 1, 1), (2.76, .5, 2)), .012, .0005), t, .5)
    return normal(out, .6)


def jingle(notes, step, length, partials=BELL, fall=.35):
    out = silence(step * len(notes) + length)
    for k, n in enumerate(notes):
        mix(out, tone(length, note(n), partials, fall), k * step, .6)
    return normal(out, .7)


def engine():
    # One second holds a whole number of every wave, so it loops; the game changes the pitch.
    out = silence(1)
    for h, g in ((1, .7), (2, 1), (3, .55), (4, .7), (5, .3), (6, .35), (8, .2), (10, .1)):
        w = TAU * 42 * h / SR
        for i in range(SR):
            out[i] += g * math.sin(w * i + h * h) * (1 + .12 * math.sin(TAU * 7 * i / SR + h))
    mix(out, loop_noise(1, 5, 420, 2, .25), gain=2.2)
    return normal(out, .7, 1.4)


def siren():
    # Two sweeps up and down; the phase is corrected to end on a whole turn.
    n = int(SR * 3.2)
    hz = [690 + 520 * (.5 - .5 * math.cos(TAU * 2 * i / n)) for i in range(n)]
    total = sum(hz) / SR
    fix = round(total) / total
    out, phase = [], 0.0
    for f in hz:
        out.append(math.sin(phase) + .35 * math.sin(2 * phase) + .18 * math.sin(3 * phase))
        phase += TAU * f * fix / SR
    return normal(out, .5)


def skid():
    n = noise(.7, 21)
    band = highpass(lowpass(n, 2100, 2), 900)
    squeal = sweep(.7, 1180, 930)
    out = [(b * 1.6 + .25 * s) * math.sin(math.pi * i / len(n)) ** .6 for i, (b, s) in enumerate(zip(band, squeal))]
    return normal(out, .55)


def crash():
    out = silence(1.1)
    mix(out, decay(lowpass(noise(1.1, 31), 2600), .12), gain=1.2)
    mix(out, decay(sweep(.3, 120, 38, .6), .09), gain=1.4)
    for k, f in enumerate((417, 683, 1129, 1764, 2531)):
        mix(out, tone(.9, f, ((1, 1, 1),), .16 - k * .02, .0005), .004 * k, .22)
    r = random.Random(3)
    for _ in range(14):
        mix(out, tone(.12, r.uniform(2400, 6200), ((1, 1, 1),), .025, .0005), r.uniform(.06, .7), .09)
    return normal(out, drive=1.6)


def send_home():
    out = silence(1.5)
    for k, n in enumerate((76, 79, 83, 86, 90, 95)):
        mix(out, tone(.9, note(n), BELL, .22), .07 * k, .5)
    air = highpass(noise(1.1, 41), 2500)
    mix(out, [v * math.sin(math.pi * i / len(air)) ** 2 for i, v in enumerate(air)], gain=.16)
    return normal(out, .7)


def torch(on):
    out = silence(1.0)
    air = lowpass(noise(.9, 51), 1500, 2)
    for i, v in enumerate(air):
        t = i / len(air)
        out[i] += v * 2.4 * (math.exp(-((t - (.25 if on else .12)) / .2) ** 2))
    a, b = (110, 330) if on else (330, 96)
    body = sweep(.8, a, b, .6)
    mix(out, [v * math.sin(math.pi * min(1, i / len(body))) ** .8 for i, v in enumerate(body)], gain=.6)
    if on:
        mix(out, tone(.8, note(69), BELL, .3), .12, .35)
    return normal(out, .75)


def rewind():
    out = silence(1.5)
    for k, n in enumerate((88, 84, 81, 76, 72, 69, 64, 57)):
        mix(out, list(reversed(tone(.5, note(n), BELL, .16))), .13 * k, .5)
    mix(out, [v * (i / (SR * 1.4)) ** 2 for i, v in enumerate(lowpass(noise(1.4, 61), 2200))], gain=.5)
    return normal(out, .75)


def radio():
    out = silence(.32)
    mix(out, decay(highpass(noise(.16, 71), 1200), .05, .002), gain=.45)
    mix(out, tone(.09, 1320, ((1, 1, .1),), .5, .006), .13, .4)
    mix(out, tone(.09, 1760, ((1, 1, .1),), .5, .006), .21, .4)
    return normal(lowpass(out, 3400), .4)


VOWELS = ((730, 1090, 2440), (530, 1840, 2480), (390, 1990, 2550), (570, 840, 2410), (440, 1020, 2240), (640, 1190, 2390))


def murmur(pitch, size, seed, rate):
    """Somebody speaks on a bad radio link: syllables with moving formants, but no words. Made from nothing but a buzz and noise."""
    r = random.Random(seed)
    length = 14.0
    out = silence(length)
    t, f0 = .05, pitch
    while t < length - .5:
        for k in range(r.randint(4, 9)):                                  # one phrase
            n = int(SR * r.uniform(.8, 1.35) / rate)
            a, b = r.choice(VOWELS), r.choice(VOWELS)
            hz = f0 * r.uniform(.94, 1.10) * (1.06 if k == 0 else 1)
            f0 = pitch * (1.08 - .03 * k)
            syl, states, phase = [0.0] * n, [[0.0, 0.0] for _ in range(3)], 0.0
            for i in range(n):
                u = i / n
                phase += hz * (1 - .06 * u) / SR
                phase -= int(phase)
                buzz = (1 - 2 * phase) + r.uniform(-.12, .12)
                v = 0.0
                for j in range(3):                                        # three resonances
                    f = size * (a[j] + (b[j] - a[j]) * min(1, u * 1.6))
                    w, q = TAU * f / SR, 1 - TAU * (55 + 25 * j) / SR / 2
                    s = states[j]
                    y = buzz * (1 - q) * 2 + 2 * q * math.cos(w) * s[0] - q * q * s[1]
                    s[1], s[0] = s[0], y
                    v += y * (1, .7, .35)[j]
                syl[i] = v * math.sin(math.pi * min(1, u * 3.2 if u < .16 else 1) / 2) * min(1, (1 - u) * 4)
            if r.random() < .55:
                mix(out, decay(highpass(noise(.06, seed + int(t * 1000)), r.choice((1800, 2600, 3400))), .016, .003), max(0, t - .03), r.uniform(.1, .3))
            mix(out, syl, t, r.uniform(.75, 1))
            t += n / SR * r.uniform(.86, .98)
        t += r.uniform(.14, .34)
    # The link: narrow band, some clipping, hiss that follows the voice.
    x = normal(lowpass(highpass(highpass(out, 380), 380), 2900, 2), 1, drive=2.6)
    level, hiss = 0.0, highpass(noise(length, seed + 9), 1400)
    for i, v in enumerate(x):
        level += (abs(v) - level) * .0015
        x[i] = v + hiss[i] * (.012 + .05 * level)
    return normal(x, .62)


def bot_alert():
    """A machine has seen the player: three rising data chirps."""
    out = silence(.7)
    for k, (a, b) in enumerate(((520, 900), (760, 1380), (1240, 2100))):
        s = sweep(.11, a, b, .7)
        mix(out, [(.6 * v + .4 * (1 if v > 0 else -1)) * math.sin(math.pi * i / len(s)) ** .4 for i, v in enumerate(s)], .12 * k, .6)
    mix(out, decay(lowpass([1 if math.sin(TAU * 92 * i / SR) > 0 else -1 for i in range(int(SR * .5))], 700, 2), .12), .34, .5)
    return normal(lowpass(out, 5200), .55)


def bot_down():
    """Power-down: a motor that runs out, with a few sparks."""
    out = silence(1.3)
    s = sweep(1.2, 420, 38, .55)
    mix(out, lowpass([(.5 * v + .5 * (1 if v > .2 else -1)) * (1 - i / len(s)) ** .7 for i, v in enumerate(s)], 1800), gain=.7)
    r = random.Random(77)
    for _ in range(9):
        mix(out, decay(highpass(noise(.03, r.randint(0, 9999)), 2600), .005, .0002), r.uniform(0, .5), r.uniform(.2, .6))
    return normal(out, .6)


def step():
    out = silence(.16)
    mix(out, decay(lowpass(noise(.16, 81), 900, 2), .02), gain=1.0)
    mix(out, decay(highpass(noise(.05, 82), 2500), .006), .012, .12)
    return normal(out, .45)


# ------------------------------------------------------------------------------------- music

def kick():
    return normal(mix(decay(sweep(.3, 118, 44, .45), .09), decay(noise(.01, 1), .002, .0002), gain=.2), 1)


def hat(seed, length=.05):
    return normal(decay(highpass(highpass(noise(length, seed), 5200), 5200), length * .25, .0005), 1)


def tick(high):
    """The clock that runs through all of the music."""
    return normal(decay(tone(.06, 2350 if high else 1780, ((1, 1, 1), (2.7, .6, 1.4)), .009, .0003), .02), 1)


def city_music():
    """92 bpm, 16 bars: warm chords, a slow plucked line and the clock in the background."""
    beat = 60 / 92
    out = silence(beat * 64)
    chords = ((57, 64, 67, 71, 72), (53, 60, 64, 69, 72), (50, 57, 65, 69, 76), (52, 59, 62, 69, 71))
    line = ((76, 0), (74, 1.5), (72, 2), (71, 3), None, (69, 0), (72, 1), (76, 2.5), None,
            (77, 0), (76, 1.5), (74, 2), (69, 3), None, (71, 0), (74, 1), (71, 2.5), (69, 3.5), None)
    for bar in range(16):
        at, chord = bar * 4 * beat, chords[(bar // 2) % 4]
        if bar % 2 == 0:
            for k, n in enumerate(chord):
                mix(out, tone(beat * 8.6, note(n), PAD, beat * 5, .5), at, .13 if k else .17, True)
        for b, g in ((0, .34), (1.75, .2), (2.5, .26)):
            mix(out, tone(beat * 1.2, note(chord[0] - 12), BASS, .28, .006), at + b * beat, g, True)
        for b in (0, 2):
            mix(out, kick(), at + b * beat, .34, True)
        if bar >= 4:
            for b in range(8):
                mix(out, hat(100 + b), at + (b + .5) * beat / 2 * 1.0, .035 if b % 2 else .055, True)
    for repeat in range(2):
        group = 0                         # two bars, one chord
        for item in line:
            if item is None:
                group += 1
                continue
            n, b = item
            mix(out, tone(1.6, note(n + 12 * repeat), PLUCK, .42), (repeat * 32 + group * 8 + b * 2) * beat, .12 - .04 * repeat, True)
    for k in range(64):
        mix(out, tick(k % 2 == 0), k * beat, .05, True)
    return normal(out, .62, .9)


def vault_music():
    """116 bpm, 16 bars: the clock comes to the front, a pulsing bass and short low bells."""
    beat = 60 / 116
    out = silence(beat * 64)
    roots = (45, 45, 48, 44, 45, 45, 41, 40)
    for bar in range(16):
        at, root = bar * 4 * beat, roots[(bar // 2) % 8]
        for e in range(8):
            n = root + (12 if e in (3, 6) else 0)
            mix(out, tone(beat * .5, note(n), BASS, .1, .003), at + e * beat / 2, .34 if e % 2 == 0 else .22, True)
        for b in (0, 1, 2, 3):
            mix(out, kick(), at + b * beat, .42 if b % 2 == 0 else .26, True)
        for s in range(16):
            mix(out, tick(s % 4 == 0), at + s * beat / 4, (.17, .05, .1, .05)[s % 4], True)
            if bar % 4 == 3 and s >= 8:
                mix(out, hat(200 + s), at + s * beat / 4, .07, True)
        if bar % 2 == 0:
            for k, n in enumerate((root + 24, root + 27, root + 31)):
                mix(out, tone(beat * 8, note(n), PAD, beat * 4, .8), at, .06, True)
        for b, n in (((0, 24), (1.5, 27), (3, 31)), ((.5, 34), (2, 31), (3.5, 26)))[bar % 2]:
            mix(out, tone(1.1, note(root + n), BELL, .2), at + b * beat, .09, True)
    return normal(out, .66, 1.2)


def city_air():
    """12 s of distant traffic and wind, without a seam."""
    n = int(SR * 12)
    low, high = loop_noise(12, 301, 240, 2, 2), loop_noise(12, 302, 900, 1, 2)
    out = [low[i] * 3.2 * (1 + .35 * math.sin(TAU * 2 * i / n)) + high[i] * .22 * (1 + .6 * math.sin(TAU * 3 * i / n + 1)) for i in range(n)]
    r = random.Random(9)
    for _ in range(7):
        f, t = r.uniform(2500, 3600), r.uniform(0, 12)
        for k in range(r.randint(2, 4)):
            mix(out, [v * math.sin(math.pi * i / (SR * .07)) for i, v in enumerate(sweep(.07, f, f * 1.18))], t + k * .13, .035, True)
    return normal(out, .5)


SOUNDS = {
    'S_Pistol': lambda: shot(.05, 4200, .5, 11),
    'S_SMG': lambda: shot(.032, 5200, .32, 12, .7),
    'S_Shotgun': lambda: shot(.1, 3000, .8, 13, 1.4),
    'S_Rifle': lambda: shot(.07, 5200, .7, 14, 1.1),
    'S_Reload': lambda: clicks((0, .16, .42), 900, 15),
    'S_Pickup': lambda: jingle((76, 83), .07, .35, PLUCK, .14),
    'S_SendHome': send_home, 'S_Engine': engine, 'S_Siren': siren, 'S_Skid': skid, 'S_Crash': crash, 'S_Step': step,
    'S_UIMove': lambda: normal(tone(.05, 880, PLUCK, .014, .001), .3),
    'S_UIPick': lambda: jingle((72, 79), .045, .16, PLUCK, .06),
    'S_Lesson': lambda: jingle((72, 76, 79), .08, .5, BELL, .2),
    'S_Win': lambda: jingle((69, 72, 76, 79, 81, 88), .11, 1.4, BELL, .5),
    'S_TorchOn': lambda: torch(True), 'S_TorchOff': lambda: torch(False), 'S_Rewind': rewind, 'S_Radio': radio,
    'S_Token': lambda: jingle((81, 88), .07, .5, BELL, .25), 'S_Unlock': lambda: jingle((69, 76, 81, 88, 93), .07, .9, BELL, .35),
    'S_BotAlert': bot_alert, 'S_BotDown': bot_down, 'V_Wick': lambda: murmur(104, 1.0, 301, 8.2), 'V_Ember': lambda: murmur(186, 1.14, 302, 8.8),
    'A_City': city_air, 'M_City': city_music, 'M_Vault': vault_music,
}
LOOPS = {'S_Engine', 'S_EngineBike', 'S_EngineTruck', 'S_EngineRover', 'S_Siren', 'S_Ticking', 'S_RingBurn', 'S_Heart'}


def loops(name):
    """All music and all air goes on without an end. Without recordings M_Vault stands for M_Chase and M_Escape."""
    return name.startswith(('M_', 'A_')) or name in LOOPS


def write(folder, only=None):
    os.makedirs(folder, exist_ok=True)
    paths = {}
    for name, make in SOUNDS.items():
        if only and name not in only:
            continue
        data = array.array('h', (int(max(-1.0, min(1.0, v)) * 32767) for v in make()))
        paths[name] = os.path.join(folder, name + '.wav')
        with wave.open(paths[name], 'wb') as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(SR)
            f.writeframes(data.tobytes())
    return paths


def import_waves(paths):
    import unreal
    tasks = []
    for name, path in paths.items():
        t = unreal.AssetImportTask()
        for key, value in (('filename', path), ('destination_path', '/Game/TT/Audio'), ('destination_name', name),
                           ('automated', True), ('replace_existing', True), ('save', False)):
            t.set_editor_property(key, value)
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name in paths:
        asset = unreal.load_asset(f'/Game/TT/Audio/{name}')
        if not asset:
            raise RuntimeError(f'could not import {name}')
        asset.set_editor_property('looping', loops(name))
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        unreal.log(f'TTART sound {name}')


def build_all(folder):
    # Recordings made with Scripts/voices.py and Scripts/sounds.py, if there are any.
    recorded = {}
    for name in ('Voices', 'Sounds'):
        source = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', name))
        for f in sorted(os.listdir(source)) if os.path.isdir(source) else ():
            if f.endswith('.wav'):
                recorded[f[:-4]] = os.path.join(source, f)
    missing = set(SOUNDS) - set(recorded)
    import_waves({**(write(folder, missing) if missing else {}), **recorded})


if __name__ == '__main__' and 'unreal' not in sys.modules:
    write(sys.argv[1] if len(sys.argv) > 1 else 'audio', set(sys.argv[2:]) or None)
