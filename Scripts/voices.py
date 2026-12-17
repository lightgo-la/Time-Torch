"""Optional: lets ElevenLabs speak the English radio lines. The game is complete without it (the radio hums then).

    python Scripts/voices.py                                        # lists the lines and the number of characters, calls nothing
    set ELEVENLABS_API_KEY=...                                      # only ever as an environment variable, never in a file here
    python Scripts/voices.py --go --wick VOICE_ID --ember VOICE_ID  # makes the recordings that are missing

The recordings are written to Voices/ and become part of the game with the next build. Choose voices that your plan lets you
use in a published game, and add ElevenLabs to the AI table in README.md and docs/ASSETS.md.
"""
import argparse
import json
import os
import re
import sys
import urllib.error
import urllib.request
import wave

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
RATE = 22050


def lines():
    with open(os.path.join(ROOT, 'Source', 'TimeTorch', 'TTStoryLogic.h'), encoding='utf-8') as f:
        found = re.findall(r'\{"(\w+)",\s*"(WICK|EMBER)",\s*"((?:[^"\\]|\\.)*)"\}', f.read())
    return {name: (speaker, text.replace('\\"', '"')) for name, speaker, text in found}


def speak(key, voice, model, text):
    request = urllib.request.Request(
        f'https://api.elevenlabs.io/v1/text-to-speech/{voice}?output_format=pcm_{RATE}',
        data=json.dumps({'text': text, 'model_id': model}).encode(),
        headers={'xi-api-key': key, 'Content-Type': 'application/json'})
    with urllib.request.urlopen(request, timeout=60) as answer:
        return answer.read()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--go', action='store_true', help='call ElevenLabs (uses up credits)')
    parser.add_argument('--wick', metavar='VOICE_ID')
    parser.add_argument('--ember', metavar='VOICE_ID')
    parser.add_argument('--model', default='eleven_multilingual_v2')
    args = parser.parse_args()

    folder = os.path.join(ROOT, 'Voices')
    script = lines()
    if not script:
        sys.exit('No radio lines found in TTStoryLogic.h.')
    missing = {n: l for n, l in script.items() if not os.path.exists(os.path.join(folder, f'VO_{n}.wav'))}
    for name, (speaker, text) in missing.items():
        print(f'{name:16} {speaker:6} {text}')
    print(f'{len(missing)} of {len(script)} lines are missing, {sum(len(t) for _, t in missing.values())} characters.')
    if not args.go:
        return
    key = os.environ.get('ELEVENLABS_API_KEY')
    if not key or not args.wick or not args.ember:
        sys.exit('Needs the environment variable ELEVENLABS_API_KEY and both --wick and --ember.')
    if not all(re.fullmatch(r'\w{8,64}', v) for v in (args.wick, args.ember)):
        sys.exit('That does not look like a voice id.')
    os.makedirs(folder, exist_ok=True)
    for name, (speaker, text) in missing.items():
        try:
            sound = speak(key, args.wick if speaker == 'WICK' else args.ember, args.model, text)
        except urllib.error.HTTPError as error:
            sys.exit(f'{name}: ElevenLabs answered {error.code}: {error.read(300).decode(errors="replace")}')
        except urllib.error.URLError as error:
            sys.exit(f'{name}: no connection: {error.reason}')
        path = os.path.join(folder, f'VO_{name}.wav')
        with wave.open(path + '.part', 'wb') as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes(sound[:len(sound) // 2 * 2])
        os.replace(path + '.part', path)   # a broken download never looks finished
        print('made', name)


if __name__ == '__main__':
    main()
