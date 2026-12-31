"""Lets ElevenLabs speak the English radio lines. Without the recordings the game is complete too (the radio hums then).

    python Scripts/voices.py          # lists the missing lines and the number of characters, calls nothing
    python Scripts/voices.py --go     # makes the recordings that are missing; delete a file to have it made again

The key comes from the environment variable ELEVENLABS_API_KEY or from the file .env (which git ignores). It is only needed
here: the game plays finished recordings and never calls ElevenLabs. Needs ffmpeg for the sound of the radio link.

Voices/VO_*.wav become part of the Windows game with the next build, site/play/voice/*.mp3 belong to the browser edition.
Choose voices that your plan lets you use in a published game, and keep README.md and docs/ASSETS.md up to date.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
RATE = 22050
WICK = 'pqHfZKP75CvOlQylNhV4'    # Bill: old, wise
EMBER = 'EXAVITQu4vr4xnSDxMaL'   # Sarah: calm, confident
MAN = 'bIHbv24MWmeRgasZH58o'     # Will: young, relaxed; Ember as a man
ROSA = 'pFZP5JQG7iQjIQuC4Bku'    # Lily: warm; the same as in the conversations (sounds.py)
# A narrow band and some compression, like a radio link, and the same loudness for every line.
RADIO = 'highpass=f=260,lowpass=f=4800,acompressor=threshold=-20dB:ratio=3:attack=5:release=120,loudnorm=I=-17:TP=-2:LRA=7'

# The vault guard is Ember, forty years older and inside a machine: her own voice, told to be old, deeper and slower, through metal.
AGE = '[elderly %s, frail, tired, slow] '
ELDER = f'asetrate={RATE}*0.9,aresample={RATE},highpass=f=150,lowpass=f=6500,aecho=0.8:0.6:17|37:0.3|0.18,acompressor=threshold=-20dB:ratio=3,loudnorm=I=-17:TP=-2:LRA=7'

# Rosa's tapes: an old cassette, with a little wow and the noise of the tape.
TAPE = 'highpass=f=170,lowpass=f=5200,vibrato=f=1.3:d=0.09,acompressor=threshold=-20dB:ratio=3:attack=5:release=120,loudnorm=I=-17:TP=-2:LRA=7'
MANNER = {'ELDER': AGE, 'ROSA': '[elderly woman, warm, close, a little tired] '}


def api_key():
    key = os.environ.get('ELEVENLABS_API_KEY')
    env = os.path.join(ROOT, '.env')
    if not key and os.path.exists(env):
        with open(env, encoding='utf-8') as f:
            found = re.search(r'^ELEVENLABS_API_KEY=(\S+)', f.read(), re.M)
        key = found and found.group(1)
    return key


def lines():
    found = []
    for name in ('TTStoryLogic.h', 'TTZombieLogic.h', 'TTRoyaleLogic.h', 'TTLessonLogic.h', 'TTMapLogic.h', 'TTTaleLogic.h'):
        with open(os.path.join(ROOT, 'Source', 'TimeTorch', name), encoding='utf-8') as f:
            source = f.read()
        found += re.findall(r'\{"(\w+)",\s*"(WICK|EMBER|ELDER)",\s*"((?:[^"\\]|\\.)*)"\}', source)
        found += [(name, 'ROSA', text) for name, text in re.findall(r'"(TaleTape\d+)",\s*"((?:[^"\\]|\\.)*)"\}', source)]
    script = {}
    for name, speaker, text in found:
        text = text.replace('\\"', '"')
        # As TTHero::Say: the player and the old guard also as a man (M), and lines with the name also without it (N).
        plain = re.sub(r'^(.)', lambda m: m[1].upper(), re.sub(r'^Ember, |, Ember(?=[.,!?])', '', text))
        for man in (False, True) if speaker in ('EMBER', 'ELDER') else (False,):
            for bare in (False, True) if plain != text else (False,):
                tail = 'M' * man + 'N' * bare
                script[name + ('_' + tail if tail else '')] = (speaker, plain if bare else text, man)
    return script


def speak(key, voice, model, text):
    request = urllib.request.Request(
        f'https://api.elevenlabs.io/v1/text-to-speech/{voice}?output_format=pcm_{RATE}',
        data=json.dumps({'text': text, 'model_id': model, 'seed': 2026}).encode(),
        headers={'xi-api-key': key, 'Content-Type': 'application/json'})
    with urllib.request.urlopen(request, timeout=60) as answer:
        return answer.read()


def convert(raw, target, sound, *options):
    part = target + '.part'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', raw, '-af', sound, '-ar', str(RATE),
                    '-map_metadata', '-1', *options, part], check=True)
    os.replace(part, target)   # a broken file never looks finished


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--go', action='store_true', help='call ElevenLabs (uses up credits)')
    parser.add_argument('--wick', metavar='VOICE_ID', default=WICK)
    parser.add_argument('--ember', metavar='VOICE_ID', default=EMBER)
    parser.add_argument('--man', metavar='VOICE_ID', default=MAN)
    parser.add_argument('--model', default='eleven_v4')
    args = parser.parse_args()

    folder, web = os.path.join(ROOT, 'Voices'), os.path.join(ROOT, 'site', 'play', 'voice')
    script = lines()
    if not script:
        sys.exit('No radio lines found in TTStoryLogic.h.')
    files = {n: (os.path.join(folder, f'VO_{n}.wav'), os.path.join(web, f'{n}.mp3')) for n in script}
    missing = {n: l for n, l in script.items() if not all(map(os.path.exists, files[n]))}
    for name, (speaker, text, man) in missing.items():
        print(f'{name:16} {speaker:6} {"man" if man else "":4} {text}')
    print(f'{len(missing)} of {len(script)} lines are missing, {sum(len(t) for _, t, _ in missing.values())} characters.')
    if not args.go:
        return
    key = api_key()
    if not key:
        sys.exit('Needs ELEVENLABS_API_KEY, as an environment variable or in the file .env.')
    if not shutil.which('ffmpeg'):
        sys.exit('ffmpeg was not found.')
    if not all(re.fullmatch(r'\w{8,64}', v) for v in (args.wick, args.ember, args.man)):
        sys.exit('That does not look like a voice id.')
    os.makedirs(folder, exist_ok=True)
    os.makedirs(web, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        raw = os.path.join(temp, 'line.pcm')
        for name, (speaker, text, man) in missing.items():
            try:
                manner = MANNER.get(speaker, '')
                sound = speak(key, {'WICK': args.wick, 'ROSA': ROSA}.get(speaker) or (args.man if man else args.ember), args.model, (manner % ('man' if man else 'woman') if '%s' in manner else manner) + text)
            except urllib.error.HTTPError as error:
                sys.exit(f'{name}: ElevenLabs answered {error.code}: {error.read(300).decode(errors="replace")}')
            except urllib.error.URLError as error:
                sys.exit(f'{name}: no connection: {error.reason}')
            with open(raw, 'wb') as f:
                f.write(sound)
            through = {'ELDER': ELDER, 'ROSA': TAPE}.get(speaker, RADIO)
            convert(raw, files[name][0], through, '-c:a', 'pcm_s16le', '-f', 'wav')
            convert(raw, files[name][1], through, '-c:a', 'libmp3lame', '-b:a', '56k', '-f', 'mp3')
            print('made', name)


if __name__ == '__main__':
    main()
