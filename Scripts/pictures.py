"""Icons, shop signs, posters and the pictures of the game modes. They are drawn as SVG by the code in Scripts/drawings.

    python Scripts/pictures.py                    makes all of them: Textures/ for Windows, site/play/pic/ for the browser
    python Scripts/pictures.py --only icons       only one: icons, signs, posters, modes
    python Scripts/pictures.py --look FOLDER      writes the drawings to a folder instead, to look at them

Needs Pillow, an installed Chrome or Edge (it turns SVG into pixels) and the font Roboto, which comes with Unreal Engine (Apache 2.0).
"""
import argparse
import glob
import os
import shutil
import subprocess
import tempfile

from PIL import Image

from drawings import icons, modes, street

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT, WEB = os.path.join(ROOT, 'Textures'), os.path.join(ROOT, 'site', 'play', 'pic')

ALL = ('icons', 'signs', 'posters', 'modes')


def first(kind, places):
    for p in places:
        found = sorted(glob.glob(os.path.expandvars(p)))
        if found:
            return found[-1]
    raise SystemExit(f'{kind} was not found. Looked in: ' + ', '.join(places))


def pixels(svg, w, h):
    """The drawing as a picture with alpha."""
    browser = os.environ.get('BROWSER_EXE') or first('Chrome or Edge', [r'%ProgramFiles%\Google\Chrome\Application\chrome.exe', r'%ProgramFiles(x86)%\Google\Chrome\Application\chrome.exe', r'%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe'])
    fonts = os.environ.get('ROBOTO') or os.path.dirname(first('Roboto', [rf'{p}\Epic Games\UE_5.*\Engine\Content\Slate\Fonts\Roboto-Black.ttf' for p in ('%ProgramFiles%', '%UserProfile%', 'D:', 'E:')]))
    uri = 'file:///' + fonts.replace('\\', '/').replace(' ', '%20')
    faces = ''.join(f"@font-face{{font-family:Roboto;font-weight:{w_};font-style:{s};src:url('{uri}/Roboto-{n}.ttf')}}" for w_, s, n in (
        (300, 'normal', 'Light'), (400, 'normal', 'Regular'), (500, 'normal', 'Medium'), (700, 'normal', 'Bold'), (900, 'normal', 'Black'), (400, 'italic', 'Italic'), (700, 'italic', 'BoldItalic'), (900, 'italic', 'BlackItalic')))
    faces += f"@font-face{{font-family:Narrow;font-weight:700;src:url('{uri}/Roboto-BoldCondensed.ttf')}}"
    folder = tempfile.mkdtemp(prefix='tt_pictures_')
    try:
        page, shot = os.path.join(folder, 'page.html'), os.path.join(folder, 'shot.png')
        with open(page, 'w', encoding='utf8') as f:
            f.write(f'<!doctype html><meta charset="utf-8"><style>{faces}html,body{{margin:0;background:transparent}}svg{{display:block}}</style>{svg}')
        subprocess.run([browser, '--headless=new', '--no-first-run', '--disable-gpu', '--hide-scrollbars', '--allow-file-access-from-files', '--force-device-scale-factor=1', '--default-background-color=00000000', '--virtual-time-budget=3000',
                        f'--user-data-dir={os.path.join(folder, "profile")}', f'--window-size={w},{h}', f'--screenshot={shot}', 'file:///' + page.replace('\\', '/')], check=True, capture_output=True, timeout=120)
        with Image.open(shot) as i:
            return i.convert('RGBA').crop((0, 0, w, h))
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def make(name):
    if name == 'icons':
        return [(pixels(*icons.sheet()), 'T_Icons.png', 'icons.png')]
    if name == 'signs':
        return [(pixels(*street.signs()).convert('RGB'), 'T_Signs.png', 'signs.jpg')]
    if name == 'posters':
        return [(pixels(*street.posters()).convert('RGB'), 'T_Posters.png', 'posters.jpg')]
    whole = pixels(*modes.sheet()).convert('RGB')
    # The browser gets one file for each mode.
    return [(whole, 'T_Modes.png', None)] + [(whole.crop((0, k * 640, 1024, k * 640 + 576)).resize((960, 540), Image.LANCZOS), None, f'{mode}.jpg') for k, (mode, _) in enumerate(modes.MODES)]


def main():
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument('--only', choices=ALL)
    ask.add_argument('--look')
    a = ask.parse_args()
    for folder in (a.look,) if a.look else (OUT, WEB):
        os.makedirs(folder, exist_ok=True)
    for name in (a.only,) if a.only else ALL:
        for picture, windows, web in make(name):
            for where in [os.path.join(a.look or folder, file) for folder, file in ((OUT, windows), (WEB, web)) if file]:
                picture.save(where, optimize=True, quality=84)
                print(where, picture.size, os.path.getsize(where) // 1024, 'KB')


if __name__ == '__main__':
    main()
