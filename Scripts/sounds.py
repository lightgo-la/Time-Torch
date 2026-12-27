"""Lets ElevenLabs make the sound effects, the music and the short calls of machines, police and passers-by. A sound without a recording is synthesised by Scripts/art/audio.py.

    python Scripts/sounds.py            # lists what is missing, calls nothing
    python Scripts/sounds.py --go       # makes what is missing; delete a file in Sounds/raw to have it made again
    python Scripts/sounds.py --song --go  # the lost song and its instruments, which the lines above leave out
    python Scripts/sounds.py --cut      # only cuts the raw recordings again (free)

Key: like Scripts/voices.py. Needs ffmpeg. Sounds/raw holds the answers of ElevenLabs (ignored by git), Sounds/*.wav goes into
the Windows game, site/play/sound/*.mp3 into the browser edition. The game never calls ElevenLabs.
"""
import argparse
import array
import concurrent.futures
import io
import json
import math
import os
import subprocess
import sys
import urllib.error
import urllib.request
import zipfile

from voices import EMBER, MAN, ROOT, api_key

RAW, OUT, WEB = (os.path.join(ROOT, *p) for p in (('Sounds', 'raw'), ('Sounds',), ('site', 'play', 'sound')))

# Name: (seconds to order, seconds to keep, peak, loop, description). Peaks are those of the synthesised sounds.
EFFECTS = {
    'Z_Moan1': (3.0, 2.4, .7, False, 'One long low tired groan of a sleepwalking man, breathy, close, no words, no music'),
    'Z_Moan2': (3.0, 2.4, .7, False, 'One slow raspy moan of a woman half asleep, hollow and sad, close, no words, no music'),
    'Z_Moan3': (2.5, 2.0, .7, False, 'Zombie breathing: one rattling breath in and a low growl out, close, no music'),
    'Z_Moan4': (3.0, 2.2, .7, False, 'One deep wavering groan of an old man, slow, falling in pitch, no words, no music'),
    'Z_Seen1': (1.5, 1.3, .8, False, 'Zombie notices somebody: one sudden hoarse rising snarl, starts at once, no music'),
    'Z_Seen2': (1.5, 1.3, .8, False, 'One sharp hungry growl of a zombie woman, rising, starts at once, no music'),
    'Z_Seen3': (1.5, 1.3, .8, False, 'One short throaty roar of a zombie, aggressive, starts at once, no music'),
    'Z_Down1': (2.0, 1.6, .7, False, 'A zombie sinks down with one long relieved sigh and falls asleep, soft fall of a body on concrete, no music'),
    'Z_Down2': (2.0, 1.6, .7, False, 'One fading groan that ends in a peaceful breath out, soft fall of a body, no music'),
    'S_Claw': (.8, .5, .7, False, 'Quick swing of an arm through the air and a dull thump on a coat, starts at once'),
    'S_Pistol': (1.0, .6, .89, False, 'Single semi-automatic pistol gunshot, close, punchy and dry, short tail in a concrete corridor, starts at once'),
    'S_SMG': (1.0, .4, .89, False, 'One single 9 mm gunshot in a dry studio, short crisp crack, silence afterwards, not automatic fire'),
    'S_Shotgun': (1.5, 1.0, .89, False, 'One single 12 gauge gunshot, one deep heavy boom that fades quickly, silence afterwards, no pump, no second shot'),
    'S_Rifle': (1.0, .8, .89, False, 'One single assault rifle gunshot, close, hard crack and low thump, short tail, starts at once'),
    'S_Reload': (1.5, 1.0, .6, False, 'Loud clear pistol magazine change: click, metal slide and firm clack, three distinct mechanical sounds right after each other, close microphone'),
    'S_Pickup': (.7, .5, .6, False, 'Picking up a small gear pouch: soft cloth and metal click with a short bright confirming note, game item pickup'),
    'S_SendHome': (1.6, 1.5, .7, False, 'Magical shimmer: a person dissolves into rising golden sparks, soft bells and airy whoosh, gentle'),
    'S_Engine': (4.0, 0, .7, True, 'Steady car engine at constant low revs, interior-exterior mix, no gear change, no acceleration, seamless constant hum'),
    'S_Siren': (10.0, 0, .5, True, 'Slow police siren in wail mode: the pitch rises for two seconds and falls for two seconds, again and again, clean, no traffic, no voices'),
    'S_Skid': (1.0, .8, .55, False, 'Short car tyre screech on dry asphalt, close, starts at once'),
    'S_Crash': (1.5, 1.3, .89, False, 'Car crash: heavy metal impact with crumpling and a few falling glass pieces, close, starts at once'),
    'S_Step': (.8, .16, .45, False, 'One footstep, a single dull tap of a rubber sole on concrete, then silence'),
    'S_Lesson': (.8, .7, .6, False, 'Friendly three note ascending chime, small glass bells, game tutorial step done'),
    'S_Win': (2.5, 2.3, .7, False, 'Triumphant short ascending bell and brass flourish, warm clock tower chimes, game victory'),
    'S_TorchOn': (1.2, 1.0, .75, False, 'A magical torch ignites and time slows down: flame whoosh sinking in pitch into a deep warm hum'),
    'S_TorchOff': (1.2, 1.0, .7, False, 'A magical flame goes out and time speeds up again: quick rising whoosh with a soft final puff'),
    'S_Rewind': (1.7, 1.5, .75, False, 'Time rewinds: reversed clock ticks and bells speeding up with a tape rewind swoosh, ends abruptly'),
    'S_Radio': (.5, .35, .4, False, 'Walkie-talkie push to talk: short static click and small beep'),
    'S_Token': (1.5, 1.0, .6, False, 'Two short bright bell notes, the second one higher, fading out softly, game collect sound'),
    'S_Unlock': (1.3, 1.2, .7, False, 'Heavy electronic vault lock opens: solid mechanical clunk and an ascending bright chime'),
    'S_BotAlert': (.8, .7, .55, False, 'Combat robot alarm: three quick rising harsh digital chirps, menacing, starts at once'),
    'S_BotDown': (1.5, 1.3, .6, False, 'Large robot shuts down: electric motor winds down in pitch with a few sparks and a dull metal thud'),
    'S_UIMove': (.5, .12, .25, False, 'One tiny soft wooden tick of a watch, very short, quiet, menu cursor moves'),
    'S_UIPick': (.6, .3, .4, False, 'One small brass clockwork click with a short warm bell overtone, menu confirm'),
    'S_Door': (1.2, .9, .6, False, 'A car door is pulled shut: latch click and one solid dull thud, close, dry, starts at once'),
    'S_Horn': (1.0, .8, .6, False, 'One short car horn beep of an ordinary passenger car, two tones, close, starts at once'),
    'S_Cash': (1.2, 1.0, .6, False, 'Old cash register: one key press, bright bell ding and the drawer slides open, close, clean, starts at once'),
    'S_Coins': (.8, .6, .55, False, 'A few coins and folded banknotes are picked up quickly from a table, light metal jingle, close, starts at once'),
    'S_Bell': (1.4, 1.2, .45, False, 'Small brass bell above a shop door rings once lightly as the door opens, close, clean, no voices'),
    'S_Drink': (1.4, 1.2, .55, False, 'Somebody takes one quick sip of hot coffee and puts the paper cup down with a soft tap, close, no voice'),
    'S_Beep': (.6, .16, .6, False, 'One single short clear radio beep of a hidden transmitter, electronic, 900 hertz, dry, starts at once, then silence'),
    'S_Ticking': (4.0, 0, .6, True, 'Loud ticking of a big brass alarm clock with a low electric hum below it, close, even, two ticks per second, no bell, no voices'),
    'S_Paper': (1.0, .8, .6, False, 'A sheet of paper is picked up from a wooden floor and rustles, close, clean, starts at once, no voices'),
    'A_Cafe': (20.0, 0, .35, True, 'Inside a small quiet coffee shop: soft murmur of a few guests far away, cups and spoons now and then, a gentle espresso machine, no music, no clear words'),
    'A_Vault': (20.0, 0, .4, True, 'Inside a huge concrete maze: low airy room tone, faint distant ventilation, very soft electric hum, no voices, no music, no footsteps'),
    'A_City': (20.0, 0, .5, True, 'Calm city ambience by day: distant traffic, light wind, a few birds, no voices, no horns, no music'),
}
# More takes of what is heard most often: S_Step2, S_Step3... The game chooses one and never the same twice in a row.
TAKES = {'S_Step': 4, 'S_Pistol': 3, 'S_SMG': 3, 'S_Shotgun': 3, 'S_Rifle': 3, 'S_Horn': 2}
EFFECTS.update({f'{name}{k}': EFFECTS[name] for name, count in TAKES.items() for k in range(2, count + 1)})
for k in (2, 3):
    EFFECTS[f'S_SMG{k}'] = (.8, .4, .89, False, 'Single gunshot of a small calibre gun, close and loud, sharp punchy crack with a very short tail, one shot only, starts at once')
# Name: (milliseconds, peak, description)
MUSIC = {
    'M_City': (90000, .62, 'Instrumental background music for a heist game in a sunny modern city. 92 bpm, A minor. Warm electric piano chords, '
               'muted plucked guitar, soft upright bass, light brushed drums and a quiet ticking clock as percussion. Relaxed, clever, slightly '
               'mysterious. Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Still': (90000, .6, 'Instrumental music for a dead city at dusk in which all clocks have stopped. 60 bpm, A minor. Very sparse: a slow low cello drone, '
                'a detuned music box with single notes, distant wind-like pads, now and then one muted clock bell. Lonely and uneasy, no drums, no jump '
                'scares. Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Vault': (90000, .66, 'Instrumental tense music for a stealth heist inside a concrete maze guarded by robots. 116 bpm, A minor. A ticking clock '
                'in front, pulsing low synth bass, tight dark percussion, short low bells, cold pads. Urgent and focused, no melody on top. Even level '
                'from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Chase': (90000, .72, 'Instrumental chase music for a heist inside a concrete maze: robots have seen the thief. 116 bpm, A minor. Driving distorted '
                'synth bass in eighth notes, hard punchy drums with toms, a fast ticking clock, short brass stabs. Dangerous and energetic, no melody on '
                'top. Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Escape': (90000, .72, 'Instrumental escape music for the end of a heist: the thief has the coin and runs for the gate against the clock. 116 bpm, '
                 'A minor. Racing string ostinato in sixteenth notes, a loud ticking clock, pulsing synth bass, driving drums, bright bells of a clock '
                 'tower. Urgent but hopeful. Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Royale': (90000, .68, 'Instrumental music for a last-one-standing match in a big modern city. 104 bpm, D minor. Low pulsing synth bass, tense '
                 'marching snare and taiko drums played softly, a ticking clock, cold brass swells, short plucked strings. Watchful and dangerous, no '
                 'melody on top. Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    # Inside the houses, by what they are, and the musician in the street.
    'M_Cafe': (60000, .5, 'Instrumental background music of a cosy coffee shop. 84 bpm. Small jazz trio: warm upright piano, double bass and brushed drums, '
               'a little vinyl warmth. Friendly and unhurried. Even level from the first to the last bar, no intro, no ending, made to loop.'),
    'M_Shop': (60000, .5, 'Instrumental background music of a bright fashion shop. 108 bpm. Light nu-disco: clean funky guitar, round bass, soft electric piano, '
               'finger snaps and a gentle beat. Fresh and stylish. Even level from the first to the last bar, no intro, no ending, made to loop.'),
    'M_Store': (60000, .5, 'Instrumental music from the old radio of a hardware store. 96 bpm. Relaxed blues rock: twangy electric guitar, simple bass, dry drums, a '
                'little harmonica. Rough and good-natured. Even level from the first to the last bar, no intro, no ending, made to loop.'),
    'M_Lobby': (60000, .45, 'Instrumental background music of an elegant quiet lobby. 70 bpm. Soft vibraphone, warm pads, slow electric piano and a very light '
                'shaker. Calm, clean, almost not there. Even level from the first to the last bar, no intro, no ending, made to loop.'),
    'M_Busker': (60000, .6, 'Instrumental solo of a street musician: one acoustic steel-string guitar, fingerpicked folk with a steady thumb bass, 100 bpm, G major. '
                 'Sunny, open, a little wistful, nothing but the guitar. Even level from the first to the last bar, no intro, no ending, made to loop.'),
}
# The lost song of the street musician: ordered as one piece, taken apart by the stem separation, and put together again in four steps.
# M_Song1 is the guitar alone; with every page that is found one more instrument plays. All four have the same length and the same beat.
SONG = (60000, .62, 'Instrumental upbeat folk rock song of a street band of four, 100 bpm, G major. A loud full drum kit with snare on two and four and a tambourine '
        'drives it from the first bar to the last. A bright violin plays the tune in front, loud and clear, all the time. One acoustic steel-string guitar strums '
        'and picks the chords, a round electric bass plays with the drums. All four are equally loud. Happy and hopeful. Even level from the first '
        'to the last bar, no intro, no break, no ending, made to loop.')
SONG_BAR, SONG_START, SONG_BARS = 2.4, 4, 16 # seconds of a bar (measured: 100.0 bpm), the first bar of the loop and how many it has
LAYERS = (('guitar', 1.3), ('bass', .8), ('drums', .7), ('other', 2.4)) # stem and how loud it is in the mix; 'other' is the violin
# These play at the same time and only their volumes change, so they get the same tempo and the same length, bar on bar.
# Name: beats per minute of the raw recording (measured; measure again after making it again).
TOGETHER, TEMPO, BARS = {'M_Vault': 115, 'M_Chase': 116, 'M_Escape': 115}, 115, 32
# Calls in the world. The machines speak with the voice of Ember, lower and through a small metal speaker: she built them.
MACHINE = 'asetrate=44100*0.82,aresample=44100,atempo=1.12,highpass=f=170,lowpass=f=5200,aecho=0.8:0.7:11|23:0.45|0.3,acompressor=threshold=-20dB:ratio=4'
PERSON = 'highpass=f=110,acompressor=threshold=-18dB:ratio=3'
ADAM, JESSICA, ERIC = 'pNInz6obpgDQGcFmaJgB', 'cgSgspJ2msm6clMCkdW9', 'cjVigY5qzO86Huf0OWal'
LAURA, MATILDA, LIAM, GEORGE = 'FGY2WhTYpPnrIDTdsKH5', 'XrExE9yKIg1WjnnlVkGX', 'TX3LPaxmHKxFdv7VOQHJ', 'JBFqnCBsd6RMkjVDRZzb'
SPEECH = {
    'B_Seen1': (EMBER, MACHINE, '[flat, cold] Intruder.'), 'B_Seen2': (EMBER, MACHINE, '[flat, cold] Target found.'),
    'B_Seen3': (EMBER, MACHINE, '[flat, cold] All units, converge.'), 'B_Seen4': (EMBER, MACHINE, '[flat, cold] You are out of time.'),
    'B_Lost1': (EMBER, MACHINE, '[flat, cold] Target lost.'), 'B_Lost2': (EMBER, MACHINE, '[flat, cold] Returning to patrol.'),
    'B_Down1': (EMBER, MACHINE, '[flat, slowing down] Shutting down.'), 'B_Down2': (EMBER, MACHINE, '[flat, cold] System failure.'),
    'P_Halt1': (ADAM, PERSON, '[shouting] Police! Stop right there!'), 'P_Halt2': (ADAM, PERSON, '[shouting] Hands where I can see them!'),
    'P_Halt3': (ADAM, PERSON, "[shouting] Don't move!"),
    'C_Fear1': (JESSICA, PERSON, '[scared, shouting] Look out!'), 'C_Fear2': (ERIC, PERSON, '[scared, shouting] Somebody call the police!'),
    'C_Fear3': (JESSICA, PERSON, '[scared, shouting] Run!'), 'C_Fear4': (ERIC, PERSON, '[scared, shouting] Hey! Watch out!'),
    'P_Halt4': (MATILDA, PERSON, '[shouting] Police! Get down on the ground!'), 'P_Halt5': (MATILDA, PERSON, '[shouting] Stay where you are!'),
    'P_Halt6': (MATILDA, PERSON, '[shouting] Suspect in sight!'), 'P_Halt7': (ADAM, PERSON, '[shouting] Drop it! Now!'),
    'P_Halt8': (ADAM, PERSON, '[shouting] We need backup over here!'), 'P_Halt9': (MATILDA, PERSON, "[shouting] There's nowhere to run!"),
    'P_Halt10': (ADAM, PERSON, "[shouting] You're under arrest!"),
    'C_Fear5': (LAURA, PERSON, '[scared, shouting] What is happening?'), 'C_Fear6': (LAURA, PERSON, '[scared, shouting] Get away from me!'),
    'C_Fear7': (LAURA, PERSON, '[scared, shouting] Oh no, oh no!'), 'C_Fear8': (LIAM, PERSON, '[scared, shouting] Get inside, quick!'),
    'C_Fear9': (LIAM, PERSON, "[scared, shouting] They're shooting!"), 'C_Fear10': (LIAM, PERSON, '[scared, shouting] Go, go, go!'),
    'C_Fear11': (GEORGE, PERSON, '[scared, shouting] Good heavens!'), 'C_Fear12': (GEORGE, PERSON, '[scared, shouting] Somebody do something!'),
    'C_Fear13': (MATILDA, PERSON, '[scared, shouting] Help! Over here!'), 'C_Fear14': (JESSICA, PERSON, '[scared, shouting] I want to go home!'),
    'C_Fear15': (ERIC, PERSON, '[scared, shouting] Is that a robot?'), 'C_Fear16': (GEORGE, PERSON, '[scared, shouting] Mind the road!'),
}
BELLA, CHRIS, ALICE, SEAN = 'hpp4J3VqNfWAUOO0d1Us', 'iP95p4xoKVk53GoZ742B', 'Xb7hH8MSUJpSbSDYk0k2', 'DwwuoY7Uz8AP8zrY5TAo'
LILY, BRIAN, ROGER, LAUREN = 'pFZP5JQG7iQjIQuC4Bku', 'nPczCjzI2devNBz1zQrb', 'CwhRBWXzGAHq8TQ4Fs17', 'DODLEQrClDo8wCz460ld'
RIVER, HARRY, DANIEL, CALLUM = 'SAz9YHcvj6GT2YYXdXww', 'SOYHLrjzK2X1ezoPC6cr', 'onwK4e9ZLuTAKqWW03F9', 'N2lVS1w4EtoT3dr4eOWO'
# Who stands behind the counters (Hi: the greeting, Ty: something was bought, No: not enough money) and whom one meets in the streets (W, M).
# The names are those of TTFolkLogic.h.
FOLK = {
    'K_ShopHi': (BELLA, '[friendly] Hi there! Everything on the rack is new.', '[friendly] Welcome in. That jacket would suit you.',
                 "[cheerful] Looking for something to wear? You're in the right place."),
    'K_ShopTy': (BELLA, '[happy] Great choice. It looks good on you.', '[happy] Thank you, come back soon!'),
    'K_ShopNo': (BELLA, "[sorry] That's a little more than you have, I'm afraid."),
    'K_CafeHi': (CHRIS, '[warm] Hey, welcome. The coffee is fresh.', '[cheerful] What can I get you? Something hot, something sweet?',
                 "[warm] Take a seat upstairs if you like. It's quieter there."),
    'K_CafeTy': (CHRIS, "[warm] Here you go. Careful, it's hot.", "[cheerful] Enjoy! You'll be running in no time."),
    'K_CafeNo': (CHRIS, "[gentle] Ah, that's not quite enough. Next time."),
    'K_LobbyHi': (ALICE, '[polite] Good day. Do you have an appointment?', '[polite] Welcome. Our lawyers are upstairs.',
                  '[quiet, confiding] If the police are after you, we can make a call.'),
    'K_LobbyTy': (ALICE, '[polite] Consider it settled.', '[polite] A pleasure doing business with you.'),
    'K_LobbyNo': (ALICE, "[cool] Our services are not free, I'm afraid."),
    'K_StoreHi': (SEAN, "[gruff, friendly] Need supplies? I've got supplies.", '[gruff] Tools, parts, rounds. No questions asked.',
                  '[gruff] Watch your step. The good stuff is upstairs.'),
    'K_StoreTy': (SEAN, '[gruff, friendly] Good stuff. Use it well.', '[gruff] Deal. Stay sharp out there.'),
    'K_StoreNo': (SEAN, "[gruff] Come back when you've got the money."),
    'K_HospitalHi': (LILY, '[caring] Hello, are you hurt? Let me see.', '[caring] You look like you had a rough day.', '[calm] The ward is upstairs. Please be quiet there.'),
    'K_HospitalTy': (LILY, '[caring] There, much better. Be careful out there.', '[caring] Hold still. All done.'),
    'K_HospitalNo': (LILY, "[sorry] I'm sorry, somebody has to pay for the bandages."),
    'K_StationHi': (BRIAN, '[stern, calm] Police station. State your business.', '[calm] Paying a fine? Then we can forget about it.', '[stern] No running in here, please.'),
    'K_StationTy': (BRIAN, '[calm] Paid in full. Stay out of trouble.', "[calm] All right. You're free to go."),
    'K_StationNo': (BRIAN, '[stern] That does not cover it.'),
    'N_CitizenW': (LAUREN, '[friendly] Hello! Lovely day, right?', '[curious] What is that light you carry?', '[thoughtful] All the houses are open today. Even upstairs.'),
    'N_CitizenM': (ERIC, '[friendly] Hey, how are you doing?', '[worried] They say machines guard that maze over there.', '[amused] Nice outfit. Where did you get it?'),
    'N_JoggerW': (JESSICA, "[out of breath] Can't stop, best time today!", '[out of breath] One more lap around the block!', '[out of breath, cheerful] Come on, run with me!'),
    'N_JoggerM': (LIAM, '[out of breath] Hey! Keep moving!', '[out of breath] Five blocks down, five to go!', '[out of breath] Coffee makes you faster. Trust me.'),
    'N_TouristW': (LAURA, '[excited] Oh wow, look at these towers!', '[curious] Excuse me, where is the old clock?', '[excited] Smile! This one is for my album.'),
    'N_TouristM': (ROGER, '[amused] I think I am holding the map upside down.', '[curious] Is that maze on the tour?', '[relaxed] Best holiday in years.'),
    'N_WorkerW': (LAUREN, '[busy] Careful, wet paint.', '[busy] We are fixing this street until Friday.', '[tired, friendly] The hardware store has everything. Really everything.'),
    'N_WorkerM': (ADAM, '[busy] Mind your step, please.', '[tired] Ten more windows, then lunch.', '[gruff] Somebody shoots holes into walls, and I fill them.'),
    'N_ElderW': (MATILDA, '[elderly woman, frail, warm] Oh, hello, dear. Take your time.', '[elderly woman, frail] In my day the clocks went slower.',
                 '[elderly woman, frail, warm] You remind me of somebody I used to know.'),
    'N_ElderM': (GEORGE, '[elderly man, slow, warm] No hurry. Time is all we have.', '[elderly man, slow] Old Wick? He used to repair my watch.',
                 '[elderly man, slow, chuckling] These knees do not like stairs.'),
    'N_CourierW': (RIVER, '[hurried] Sorry, late delivery!', '[hurried] Second floor again. Always the second floor.', '[hurried] If you find a parcel, it is mine!'),
    'N_CourierM': (HARRY, '[hurried] Coming through!', '[hurried] Three stops in four minutes. Easy.', '[hurried] No time to talk!'),
    'N_OfficeW': (MATILDA, '[businesslike] I have a meeting in five minutes.', '[businesslike] Good lawyers are worth every dollar.', '[into the phone] No, sell it. Sell it now.'),
    'N_OfficeM': (DANIEL, '[businesslike] Time is money, my friend.', '[businesslike] The bank says the vault is safe. We shall see.', '[into the phone] One coin? Worth how much?'),
    'N_BuskerM': (CALLUM, '[friendly] Any requests? I know four songs.', '[friendly] Thanks for listening. Stay as long as you like.', '[grateful] Much obliged! This one is for you.'),
}
# The side jobs (TTErrandLogic.h): who asks for help, says thank you or is sorry, and who is met on the way.
SPEECH.update({name: (voice, PERSON, text) for name, voice, text in (
    ('E_ParcelAsk', RIVER, '[hurried, friendly] You look fast. My bike is broken, and this parcel is late. House and floor are on the label. Can you run it up?'),
    ('E_ParcelTy', RIVER, '[relieved, happy] Delivered? You are a lifesaver. Here, the whole fee is yours.'),
    ('E_ParcelNo', RIVER, '[disappointed] Too late. They sent it back. Well, we tried.'),
    ('E_Handed', DANIEL, '[pleased, dry] Finally, my parcel! And you are not even out of breath.'),
    ('E_PhotoAsk', ROGER, '[friendly, eager] My camera is full, and my sister will not believe me. Could you take two pictures for me?'),
    ('E_PhotoTy', ROGER, '[delighted] Oh, these are wonderful. She will be so jealous. Thank you!'),
    ('E_PhotoNo', ROGER, '[resigned] My bus is leaving. Never mind, I will describe it to her.'),
    ('E_SignalAsk', LAUREN, '[annoyed, friendly] My radio howls like a wolf. Somebody hid a transmitter in one of these houses. Just follow the beeping. Can you find it?'),
    ('E_SignalTy', LAUREN, '[relieved] Silence. Beautiful silence. Here, this is for you.'),
    ('E_SignalNo', LAUREN, '[tired] It stopped, and now it howls somewhere else. Thanks for trying.'),
    ('E_DisguiseAsk', MATILDA, '[elderly woman, frail, whispering] That was no person, dear. It smiled, but it ticked. A machine, dressed like one of us. Three people saw it. Will you ask them?'),
    ('E_DisguiseTy', MATILDA, '[elderly woman, frail, pleased] I knew it. My eyes are old, but my ears are not. Thank you, dear.'),
    ('E_DisguiseNo', MATILDA, '[elderly woman, frail, sad] It is gone. It will change its clothes now, and we start again.'),
    ('E_BombsAsk', DANIEL, '[nervous] Do you hear the ticking? Clock bombs, four of them. When one goes off, the whole street stands still. Can you stop them?'),
    ('E_BombsTy', DANIEL, '[relieved] The ticking is gone. My heart is still going. Thank you!'),
    ('E_BombsNo', DANIEL, '[dazed] Everything stood still for a moment. What day is it?'),
    ('E_ScoreAsk', CALLUM, '[wistful, friendly] The wind took my song! Three pages, through three open windows. I only remember the guitar part. Will you help me?'),
    ('E_ScoreTy', CALLUM, '[overjoyed] That is it! That is the whole song. Stay and listen, this one is yours.'),
    ('E_ScoreNo', CALLUM, '[gentle] Never mind. I will play the part I remember.'),
    ('E_Top1', JESSICA, '[excited] It wore red. A bright red top.'), ('E_Top2', JESSICA, '[sure] Blue. The top was blue, I am sure.'),
    ('E_Top3', JESSICA, '[excited] Yellow, like a taxi.'), ('E_Top4', JESSICA, '[thoughtful] Green. Green like a park bench.'),
    ('E_Hat1', ERIC, '[puzzled] It had headphones on, but no music came out.'), ('E_Hat2', ERIC, '[amused] It wore a woolly hat. In this weather!'),
    ('E_Hat3', ERIC, '[uneasy] Sunglasses. You could not see the eyes.'),
    ('E_Extra1', ALICE, '[whispering] There was a backpack, and it was humming.'), ('E_Extra2', ALICE, '[thoughtful] It had a scarf around the neck, very neat.'),
    ('E_WrongW', LAURA, '[offended] Me? A machine? I have a dentist!'), ('E_WrongM', CHRIS, '[offended] Excuse me? I am as human as you are.'))})
SPEECH['B_Found'] = (EMBER, MACHINE, '[flat, cold] Disguise rejected. Engage.')
SPEECH.update({f'{group}{k}': (voice, PERSON, text) for group, (voice, *texts) in FOLK.items() for k, text in enumerate(texts, 1)})
# The machines have the voice of the player: with a man as the player it is the voice of a man (BM_).
SPEECH.update({'BM' + name[1:]: (MAN, *line[1:]) for name, line in [*SPEECH.items()] if name.startswith('B_')})


def order(name):
    if name in SPEECH:
        voice, _, text = SPEECH[name]
        path, body = f'text-to-speech/{voice}?output_format=mp3_44100_128', {'text': text, 'model_id': 'eleven_v4', 'seed': 2026}
    elif name in MUSIC:
        length, _, text = MUSIC[name]
        path, body = 'music?output_format=mp3_44100_192', {'prompt': text, 'music_length_ms': length, 'model_id': 'music_v2', 'force_instrumental': True}
    else:
        seconds, _, _, loop, text = EFFECTS[name]
        path, body = 'sound-generation?output_format=mp3_44100_192', {'text': text, 'duration_seconds': seconds, 'loop': loop, 'prompt_influence': .5}
    request = urllib.request.Request('https://api.elevenlabs.io/v1/' + path, data=json.dumps(body).encode(),
                                     headers={'xi-api-key': api_key(), 'Content-Type': 'application/json'})
    try:
        with urllib.request.urlopen(request, timeout=300) as answer:
            sound = answer.read()
    except urllib.error.HTTPError as error:
        return f'{name}: ElevenLabs answered {error.code}: {error.read(300).decode(errors="replace")}'
    except (urllib.error.URLError, TimeoutError) as error:
        return f'{name}: no connection: {error}'
    part = raw(name) + '.part'
    with open(part, 'wb') as f:
        f.write(sound)
    os.replace(part, raw(name))
    return f'made {name}'


def separate():
    """Orders the lost song and takes it apart: Sounds/raw/M_Song.mp3 and one file for each instrument."""
    if not os.path.exists(raw('M_Song')):
        MUSIC['M_Song'] = SONG
        print(order('M_Song'))
        del MUSIC['M_Song']
    line = 'TimeTorchSong'
    with open(raw('M_Song'), 'rb') as f:
        song = f.read()
    body = b''.join((f'--{line}\r\nContent-Disposition: form-data; name="stem_variation_id"\r\n\r\nsix_stems_v1\r\n'.encode(),
                     f'--{line}\r\nContent-Disposition: form-data; name="file"; filename="song.mp3"\r\nContent-Type: audio/mpeg\r\n\r\n'.encode(), song, f'\r\n--{line}--\r\n'.encode()))
    request = urllib.request.Request('https://api.elevenlabs.io/v1/music/stem-separation?output_format=mp3_44100_192', data=body,
                                     headers={'xi-api-key': api_key(), 'Content-Type': f'multipart/form-data; boundary={line}'})
    try:
        with urllib.request.urlopen(request, timeout=600) as answer:
            stems = zipfile.ZipFile(io.BytesIO(answer.read()))
    except urllib.error.HTTPError as error:
        sys.exit(f'stems: ElevenLabs answered {error.code}: {error.read(300).decode(errors="replace")}')
    for item in stems.namelist():
        name = os.path.splitext(os.path.basename(item))[0].lower()
        with open(raw('M_Song_' + name), 'wb') as f:
            f.write(stems.read(item))
        print('made M_Song_' + name)


def raw(name):
    return os.path.join(RAW, name + '.mp3')


def steady(x, per_second, join):
    """Leaves out a quiet beginning and end, and ends where the music sounds like the beginning, so that the beat goes on in the loop."""
    hop = per_second // 100 // 2 * 2
    level = [math.sqrt(sum(v * v for v in x[k:k + hop:8]) / (hop / 8)) for k in range(0, len(x) - hop, hop)]
    second = [sum(level[k:k + 100]) / 100 for k in range(0, len(level) - 99, 100)]
    enough = sorted(second)[len(second) // 2] * .85
    loud = [k for k, v in enumerate(second) if v >= enough]
    start, end, window = loud[0] * 100, (loud[-1] + 1) * 100, 400

    def onsets(at):
        d = [max(0.0, level[k + 1] - level[k]) for k in range(at, at + window)]
        mean = sum(d) / window
        d = [v - mean for v in d]
        size = math.sqrt(sum(v * v for v in d)) or 1
        return [v / size for v in d]
    ends = [(k, onsets(k)) for k in range(end - window - 1500, end - window - 1)]
    like, start, best = max((sum(a * b for a, b in zip(begin, o)), s, k) for s in range(start, start + 300, 10) for begin in [onsets(s)] for k, o in ends)
    print(f'  loop from {start / 100:.1f} s to {best / 100:.1f} s, likeness of the beat {like:.2f}')
    return x[start * hop:best * hop + int(join * per_second)]


def in_step(name, rate, channels, join):
    """The piece in exactly TEMPO, BARS long. The music model starts with the first beat of a bar and keeps the tempo; the first bar is left out."""
    x = array.array('f', subprocess.run(['ffmpeg', '-v', 'error', '-i', raw(name), '-af', f'atempo={TEMPO / TOGETHER[name]:.6f}', '-f', 'f32le', '-ar', str(rate),
                                         '-ac', str(channels), '-'], check=True, capture_output=True).stdout)
    bar = 240 / TEMPO * rate
    start, end = round(bar), round(bar + BARS * bar) + int(join * rate)
    if len(x) < end * channels:
        sys.exit(f'{name} is too short.')
    return x[start * channels:end * channels]


def pcm(path, rate, channels):
    return array.array('f', subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 'f32le', '-ar', str(rate), '-ac', str(channels), '-'], check=True, capture_output=True).stdout)


def song():
    """The lost song in four steps, all cut at the same places, so that they can be heard in step."""
    rate, join = 44100, SONG_BAR
    part = slice(round(SONG_START * SONG_BAR * rate) * 2, round(((SONG_START + SONG_BARS) * SONG_BAR + join) * rate) * 2)
    sound, n = array.array('f', bytes(4 * (part.stop - part.start))), int(rate * join) * 2
    for k, (stem, gain) in enumerate(LAYERS, 1):
        for i, v in enumerate(pcm(raw('M_Song_' + stem), rate, 2)[part]):
            sound[i] += v * gain
        x = array.array('f', sound)
        body = len(x) - n
        for i in range(n):
            t = (i // 2) / (n // 2)
            x[i] = x[i] * t ** .5 + x[body + i] * (1 - t) ** .5
        x = x[:body]
        # The first ones are not made as loud as the whole: a guitar alone has to sound smaller.
        save(f'M_Song{k}', x, rate, 2, SONG[1] * (.8 + .2 * k / len(LAYERS)), '112k')
        print(f'M_Song{k}     {len(x) / 2 / rate:6.2f} s')


def save(name, x, rate, channels, peak, bits):
    gain = peak / max(map(abs, x))
    data = array.array('f', (v * gain for v in x)).tobytes()
    source = ['ffmpeg', '-v', 'error', '-y', '-f', 'f32le', '-ar', str(rate), '-ac', str(channels), '-i', '-', '-map_metadata', '-1']
    subprocess.run([*source, '-c:a', 'pcm_s16le', os.path.join(OUT, name + '.wav')], input=data, check=True)
    subprocess.run([*source, '-c:a', 'libmp3lame', '-b:a', bits, os.path.join(WEB, name + '.mp3')], input=data, check=True)


def cut(name):
    """Starts at the first sound, keeps the useful length, joins the ends of loops and sets the level."""
    music, speech = name in MUSIC, name in SPEECH
    rate, channels = (44100, 2) if music else (32000, 1)
    _, keep, peak, loop, _ = (0, 0, MUSIC[name][1], True, '') if music else (0, 14 if name.startswith('E_') else 4, .8, False, '') if speech else EFFECTS[name]
    data = subprocess.run(['ffmpeg', '-v', 'error', '-i', raw(name), *(['-af', SPEECH[name][1]] if speech else []), '-f', 'f32le', '-ar', str(rate), '-ac', str(channels), '-'], check=True, capture_output=True).stdout
    x = array.array('f', data)
    top = max(map(abs, x))
    loud = [k for k in range(0, len(x), channels) if abs(x[k]) > top * .03]
    first, last = loud[0], loud[-1] + channels
    if loop:
        # Music may fade out: the join uses the part before it. The end is blended into the start.
        x = in_step(name, rate, channels, 1.0) if name in TOGETHER else x[first:last]
        if name in MUSIC and name not in TOGETHER:
            x = steady(x, rate * channels, 2.0)
        n = int(rate * (1.0 if name in TOGETHER else 2.0 if music else .5 if len(x) > 8 * rate else .25)) * channels
        body = len(x) - n
        for k in range(n):
            t = (k // channels) / (n // channels)
            x[k] = x[k] * t ** .5 + x[body + k] * (1 - t) ** .5
        x = x[:body]
    else:
        x = x[max(0, first - int(.002 * rate)):][:int(min(keep, (last - first) / rate + .05) * rate) if speech else int(keep * rate)]
        fade = min(len(x), int(.03 if speech else min(.12, keep * .3) * rate))
        for k in range(fade):
            x[-1 - k] *= k / fade
    save(name, x, rate, channels, peak, '112k' if music else '64k')
    return f'{name:11} {len(x) / channels / rate:6.2f} s'


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--go', action='store_true', help='call ElevenLabs (uses up credits)')
    parser.add_argument('--cut', action='store_true', help='cut the raw recordings again')
    parser.add_argument('--only', nargs='*', help='names; default: all')
    parser.add_argument('--song', action='store_true', help='only the lost song: with --go it is ordered and taken apart (uses up credits)')
    args = parser.parse_args()
    if args.song:
        os.makedirs(RAW, exist_ok=True)
        if args.go:
            separate()
        song()
        return
    names = args.only or [*EFFECTS, *SPEECH, *MUSIC]
    # The raw recordings are not in the repository. What was cut already is there and is only ordered again when it is named.
    done = lambda n: os.path.exists(os.path.join(OUT, n + '.wav')) and os.path.exists(os.path.join(WEB, n + '.mp3'))
    missing = [n for n in names if not os.path.exists(raw(n)) and (args.only or not done(n))]
    print(f'{len(missing)} of {len(names)} recordings are missing: {" ".join(missing)}')
    if not args.go and not args.cut:
        return
    for folder in (RAW, OUT, WEB):
        os.makedirs(folder, exist_ok=True)
    if args.go and missing:
        if not api_key():
            sys.exit('Needs ELEVENLABS_API_KEY, as an environment variable or in the file .env.')
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            for line in pool.map(order, missing):
                print(line, flush=True)
    for name in names:
        if os.path.exists(raw(name)):
            print(cut(name), flush=True)


if __name__ == '__main__':
    main()
