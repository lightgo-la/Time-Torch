"""Surfaces of the maze walls, one for each of the five tiers. Those in the game are calculated by Scripts/walls_drawn.py;
pictures of ElevenLabs Image can take their place.

    python Scripts/walls.py              prepares the surfaces: Textures/ for Windows, site/play/wall/ for the browser
    python Scripts/walls.py --ask        shows which pictures are missing and what to ask for
    python Scripts/walls.py --go         makes the missing pictures first (needs the Pro plan; the key is read from .env)
    python Scripts/walls.py --only 3     does this for one tier

A picture made on the website works as well: save it as Textures/raw/hedge.png (brick, stone, steel, obsidian).
Where there is no picture, Scripts/walls_drawn.py calculates the surface.

The game never calls ElevenLabs. A picture is cut so that it repeats without a seam, its uneven light is taken out,
and a normal map is calculated from it.
"""
import json
import os
import sys
import time
import urllib.error
import urllib.request

import numpy as np
from PIL import Image

from voices import ROOT, api_key
from walls_drawn import drawn

RAW, OUT, WEB = os.path.join(ROOT, 'Textures', 'raw'), os.path.join(ROOT, 'Textures'), os.path.join(ROOT, 'site', 'play', 'wall')
MODEL, SIZE, SMALL = 'gemini-3-pro-image', 1024, 512
ASK = ('Seamless tileable texture for the wall of a video game, square. {} Photographed exactly from the front, flat orthographic view, no perspective, '
       'the pattern fills the whole picture up to every edge and continues over the edges. Even soft overcast light, no cast shadows, no vignette, '
       'no ground, no sky, no objects, no text, no letters, no logos. Photorealistic, sharp, high detail.')

# What the wall is made of; how deep the relief of the normal map is.
WALLS = [
    ('hedge', 2.2, 'A dense clipped forest hedge: thick layers of small dark green box and ivy leaves with a few lighter young leaves, some thin twigs and deep shade between them.'),
    ('brick', 1.6, 'An old red brick wall in running bond, about twenty even horizontal rows of bricks from top to bottom, warm red and brown bricks with small chips, pale grey mortar joints.'),
    ('stone', 2.2, 'An ancient wall of large weathered grey stone blocks, four horizontal rows of blocks from top to bottom, dark joints with green moss and small ferns growing out of them.'),
    ('steel', 1.8, 'Heavy riveted armour plates of dark steel, two by two square plates, rows of round rivets along the seams, scratched dark paint, streaks of orange rust.'),
    ('obsidian', 1.4, 'Polished black volcanic obsidian blocks with sharp facets, crossed by a sparse net of thin glowing veins of molten gold.'),
]


def call(path, body=None):
    request = urllib.request.Request('https://api.elevenlabs.io/v1/' + path, data=json.dumps(body).encode() if body else None,
                                     headers={'xi-api-key': api_key(), 'Content-Type': 'application/json'})
    try:
        with urllib.request.urlopen(request, timeout=120) as answer:
            return json.load(answer)
    except urllib.error.HTTPError as e:
        raise SystemExit(f'ElevenLabs answered {e.code}: {e.read().decode(errors="replace")[:400]}')


def make(k):
    started = call('flows/image', {'model_id': MODEL, 'prompt': ASK.format(WALLS[k][2]), 'aspect_ratio': '1:1', 'resolution': '2K'})
    for _ in range(90):
        time.sleep(3)
        state = call('flows/image/' + started['id'])
        if state['status'] == 'completed':
            with urllib.request.urlopen(state['content_url'], timeout=120) as answer:
                data = answer.read()
            os.makedirs(RAW, exist_ok=True)
            with open(raw(k), 'wb') as f:
                f.write(data)
            return
        if state['status'] == 'failed':
            raise SystemExit(f'{WALLS[k][0]}: {state["failure_reason"]}, {state["error_message"]}')
    raise SystemExit(f'{WALLS[k][0]}: not ready after some minutes')


def raw(k):
    return os.path.join(RAW, WALLS[k][0] + '.png')


def blurred(x, radius):
    """Soft copy of a picture that repeats."""
    fy, fx = np.fft.fftfreq(x.shape[0])[:, None], np.fft.rfftfreq(x.shape[1])[None]
    keep = np.exp(-2 * (np.pi * radius) ** 2 * (fx * fx + fy * fy))
    return np.stack([np.fft.irfft2(np.fft.rfft2(x[..., c]) * keep, x.shape[:2]) for c in range(x.shape[2])], -1)


def shift(x, side):
    """The crop at the far side that continues best with the near one: (length, error)."""
    x = x if side else x.transpose(1, 0, 2)
    n = x.shape[1]
    band = n // 16
    x = x[::4, ::1]
    best = min(range(int(n * .8), n - band + 1, 2), key=lambda s: float(np.mean((x[:, s:s + band] - x[:, :band]) ** 2)))
    return best, band


def seamless(x):
    """Cuts the picture to a whole number of rows and columns and fades the last strip into the first."""
    for side in (True, False):
        length, band = shift(x, side)
        y = x if side else x.transpose(1, 0, 2)
        a = np.linspace(0, 1, band)[None, :, None]
        a = a * a * (3 - 2 * a)
        y = np.concatenate([y[:, length:length + band] * (1 - a) + y[:, :band] * a, y[:, band:length]], 1)
        x = y if side else y.transpose(1, 0, 2)
    return x


def cut(k):
    name, depth, _ = WALLS[k]
    if os.path.exists(raw(k)):
        x = np.asarray(Image.open(raw(k)).convert('RGB').resize((SIZE + SIZE // 4,) * 2, Image.LANCZOS), np.float64) / 255
        x = seamless(x)
        x = np.asarray(Image.fromarray((x * 255).round().clip(0, 255).astype(np.uint8)).resize((SIZE, SIZE), Image.LANCZOS), np.float64) / 255
        # Large bright and dark places would show as a pattern when the picture repeats.
        grey = x.mean(-1, keepdims=True)
        x, h = (x * (grey.mean() / np.maximum(blurred(grey, SIZE / 7), .02)) ** .8).clip(0, 1), x.mean(-1)
    else:
        x, h = drawn(name)
    h = blurred(h[..., None], 1.2)[..., 0]
    dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * depth * 4, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * depth * 4
    n = np.stack([-dx, dy, np.ones_like(h)], -1)  # green points up
    n = n / np.linalg.norm(n, axis=-1, keepdims=True) * .5 + .5
    color, relief = (Image.fromarray((p * 255).round().astype(np.uint8)) for p in (x, n))
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(WEB, exist_ok=True)
    color.save(os.path.join(OUT, f'T_Wall{k}.png'), optimize=True)
    relief.save(os.path.join(OUT, f'T_Wall{k}_N.png'), optimize=True)
    # The browser gets one small file: colour above, relief below.
    both = Image.new('RGB', (SMALL, 2 * SMALL))
    both.paste(color.resize((SMALL, SMALL), Image.LANCZOS), (0, 0))
    both.paste(relief.resize((SMALL, SMALL), Image.LANCZOS), (0, SMALL))
    both.save(os.path.join(WEB, f'{k}.jpg'), quality=86)
    print(f'{name}: {"generated picture" if os.path.exists(raw(k)) else "calculated"}, mean colour {x.mean((0, 1)).round(2)}')


def main():
    only = [int(a) for a in sys.argv[sys.argv.index('--only') + 1:] if a.isdigit()] if '--only' in sys.argv else range(len(WALLS))
    for k in only:
        if os.path.exists(raw(k)) or not {'--ask', '--go'} & set(sys.argv):
            continue
        print(f'Textures/raw/{WALLS[k][0]}.png:\n{ASK.format(WALLS[k][2])}\n')
        if '--go' in sys.argv:
            if not api_key():
                raise SystemExit('No ELEVENLABS_API_KEY in .env')
            make(k)
    if '--ask' not in sys.argv:
        for k in only:
            cut(k)


if __name__ == '__main__':
    main()
