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
import re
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
    'ZW_Moan1': (3.0, 2.4, .7, False, 'One slow raspy moan of a woman half asleep, hollow and sad, close, no words, no music'),
    'Z_Moan2': (3.0, 2.4, .7, False, 'One hoarse gurgling groan of a big man who sleeps on his feet, slow, close, no words, no music'),
    'Z_Moan5': (2.5, 2.2, .7, False, 'One thin dry wheeze of a zombie that ends in a creaking groan, male, close, no words, no music'),
    'ZW_Moan2': (3.0, 2.4, .7, False, 'One long trembling breathy groan of an old woman, eerie, close, no words, no music'),
    'ZW_Moan3': (2.5, 2.0, .7, False, 'Female zombie breathing: one rattling breath in and a soft low whimper out, close, no music'),
    'ZW_Moan4': (3.0, 2.4, .7, False, 'One hollow moan of a young woman, sliding slowly down in pitch, dazed, close, no words, no music'),
    'Z_Moan3': (2.5, 2.0, .7, False, 'Zombie breathing: one rattling breath in and a low growl out, close, no music'),
    'Z_Moan4': (3.0, 2.2, .7, False, 'One deep wavering groan of an old man, slow, falling in pitch, no words, no music'),
    'Z_Seen1': (1.5, 1.3, .8, False, 'Zombie notices somebody: one sudden hoarse rising snarl, starts at once, no music'),
    'ZW_Seen1': (1.5, 1.3, .8, False, 'One sharp hungry growl of a zombie woman, rising, starts at once, no music'),
    'Z_Seen2': (1.5, 1.3, .8, False, 'One guttural barking growl of a big male zombie, short, starts at once, no music'),
    'Z_Seen4': (1.5, 1.3, .8, False, 'One raspy rising shriek of a male zombie, hoarse, starts at once, no music'),
    'Z_Seen5': (1.5, 1.4, .8, False, 'One deep gargling snarl of a zombie that wakes up, starts at once, no music'),
    'ZW_Seen2': (1.5, 1.3, .8, False, 'One piercing hoarse shriek of a female zombie, short, starts at once, no music'),
    'ZW_Seen3': (1.5, 1.3, .8, False, 'One hissing breath of a zombie woman that turns into a snarl, starts at once, no music'),
    'ZW_Seen4': (1.5, 1.3, .8, False, 'One throaty growl of an old woman zombie, trembling and angry, starts at once, no music'),
    'ZW_Seen5': (1.5, 1.4, .8, False, 'One rising wail of a zombie woman that breaks at the end, starts at once, no music'),
    'Z_Grab1': (1.0, .9, .8, False, 'One short violent grunt of a male zombie that lunges, starts at once, no music'),
    'Z_Grab2': (1.0, .9, .8, False, 'One short wet snarl of a male zombie that grabs somebody, starts at once, no music'),
    'Z_Grab3': (1.0, .9, .8, False, 'One hoarse gasp and growl of a zombie that reaches out, male, starts at once, no music'),
    'ZW_Grab1': (1.0, .9, .8, False, 'One short violent grunt of a female zombie that lunges, starts at once, no music'),
    'ZW_Grab2': (1.0, .9, .8, False, 'One short sharp snarl of a female zombie that grabs somebody, starts at once, no music'),
    'ZW_Grab3': (1.0, .9, .8, False, 'One hoarse shriek of a zombie woman that reaches out, very short, starts at once, no music'),
    'Z_Hurt1': (1.0, .8, .75, False, 'One dull surprised groan of a male zombie that is pushed back, short, starts at once, no music'),
    'Z_Hurt2': (1.0, .8, .75, False, 'One short low grunt of a zombie that stumbles, male, starts at once, no music'),
    'Z_Hurt3': (1.0, .8, .75, False, 'One short hoarse cough and growl of a male zombie, starts at once, no music'),
    'ZW_Hurt1': (1.0, .8, .75, False, 'One dull surprised groan of a female zombie that is pushed back, short, starts at once, no music'),
    'ZW_Hurt2': (1.0, .8, .75, False, 'One short raspy yelp of a zombie woman, starts at once, no music'),
    'ZW_Hurt3': (1.0, .8, .75, False, 'One short hoarse hiss of a zombie woman that stumbles, starts at once, no music'),
    'Z_Down3': (2.0, 1.6, .7, False, 'One long rattling breath out of a big man who finally falls asleep, soft fall of a body, no music'),
    'Z_Down4': (2.0, 1.6, .7, False, 'A male zombie groans, his voice sinks lower and lower and stops, no music'),
    'ZW_Down1': (2.0, 1.6, .7, False, 'A zombie woman sinks down with one long relieved sigh and falls asleep, soft fall of a body on concrete, no music'),
    'ZW_Down2': (2.0, 1.6, .7, False, 'One fading moan of a woman that ends in a peaceful breath out, no music'),
    'ZW_Down3': (2.0, 1.6, .7, False, 'An old woman yawns hoarsely and falls asleep, soft rustle of a coat on the ground, no music'),
    'ZW_Down4': (2.0, 1.6, .7, False, 'One trembling breath out of a woman, slower and slower, then silence, no music'),
    'S_HitBot': (.8, .45, .7, False, 'One bullet hits the metal armour of a robot: hard bright clang with a short ricochet, starts at once'),
    'S_HitWall': (.8, .4, .6, False, 'One bullet hits a concrete wall: dry crack and a few falling crumbs, starts at once'),
    'S_HitCoat': (.7, .35, .65, False, 'One dull thump of a heavy blow on a thick winter coat, no voice, starts at once'),
    'S_Thud': (.7, .4, .7, False, 'One heavy dull body blow, padded, low thud with a short breathless cloth sound, no voice, starts at once'),
    'S_Empty': (.6, .2, .6, False, 'Dry fire: one single metallic click of an empty pistol, close, starts at once'),
    'S_Select': (.8, .45, .5, False, 'Changing the weapon: quick cloth rustle and one firm metal click, close, starts at once'),
    'S_Alarm': (1.4, 1.2, .5, False, 'Two short urgent electronic warning beeps, then one more, clean police dispatch alert tone, no voices'),
    'S_Cuffs': (1.2, 1.0, .65, False, 'Handcuffs close: two quick ratcheting metal clicks right after each other, close, starts at once'),
    'S_Slide': (1.4, 1.2, .45, False, 'An automatic glass sliding door of a shop opens: soft motor whirr, air and a gentle stop, close, starts at once'),
    'S_Cloth': (1.0, .8, .5, False, 'Somebody quickly puts on a jacket: fabric rustle and one short zipper, close, starts at once'),
    'S_RingWarn': (2.4, 2.2, .65, False, 'A deep ship-like horn with an electric shimmer, one long low warning blast that echoes over a city, no music'),
    'S_RingBurn': (4.0, 0, .55, True, 'Steady crackling electric field, buzzing energy close to the ear, even level, seamless, no music'),
    'S_Heart': (4.0, 0, .75, True, 'Slow heavy heartbeat of a tired person, dull and close, even beats, nothing else, seamless'),
    'S_Lose': (2.5, 2.3, .65, False, 'Short sad falling phrase of a cello and a low clock bell that winds down, game defeat'),
    'S_Champion': (4.0, 3.6, .75, False, 'Big triumphant fanfare of brass, timpani and bright clock tower bells, last one standing, game victory'),
    'S_Freeze': (2.6, 2.4, .8, False, 'A clock bomb goes off: a deep soft boom, all sound is sucked away, reversed bells and a frozen shimmer'),
    'S_Grass': (.7, .22, .4, False, 'One single footstep on short grass, soft and dry, close, then silence'),
    'S_Wood': (.7, .2, .45, False, 'One single footstep of a rubber sole on an old wooden floor indoors, dull knock, close, then silence'),
    'A_Hospital': (20.0, 0, .35, True, 'Inside a quiet hospital ward: a slow soft heart monitor beep, quiet ventilation, a trolley far away, no voices, no music'),
    'A_Station': (20.0, 0, .35, True, 'Inside a small police station: a police radio murmurs far away without clear words, a typewriter-like keyboard, a phone rings once softly, no music'),
    'A_Office': (20.0, 0, .3, True, 'Inside a quiet office lobby: soft air conditioning, distant keyboard typing, an elevator chime now and then, no voices, no music'),
    'A_Still': (20.0, 0, .4, True, 'A dead city in which all clocks have stopped: cold wind between high houses, a loose metal sign creaks, papers rustle, no voices, no traffic, no music'),
    'A_Hedge': (20.0, 0, .4, True, 'Inside a high hedge maze in a park: leaves in a light wind, a few distant birds, soft insects, no voices, no footsteps, no music'),
    'A_Steel': (20.0, 0, .4, True, 'Inside a maze of steel walls: low electric hum of transformers, now and then a distant metallic groan and a drop of water, no voices, no music'),
    'A_Deep': (20.0, 0, .4, True, 'Inside a maze of black volcanic glass deep below the ground: very low rumble, a slow glassy resonance, faint whispering air, no voices, no music'),
    # The air of the ten other maps (TTMapLogic.h), by their number.
    'A_Map1': (20.0, 0, .45, True, 'A snowy mountain town in winter: soft cold wind, snow falling quietly, a wooden sign creaks now and then, one small bell far away, no voices, no footsteps, no music'),
    'A_Map2': (20.0, 0, .45, True, 'A big city at night in steady rain: rain on asphalt and glass, water in the gutters, distant wet traffic, a faint buzz of neon signs, no voices, no thunder, no music'),
    'A_Map3': (20.0, 0, .45, True, 'A tropical island town: gentle sea waves on a beach, palm leaves in a warm breeze, a few seagulls and small birds, no voices, no music'),
    'A_Map4': (20.0, 0, .45, True, 'A hot desert town: dry wind that carries sand through empty streets, a loose shutter taps now and then, cicadas, no voices, no music'),
    'A_Map5': (20.0, 0, .45, True, 'An old town with canals in the early morning: water laps softly against stone walls and small boats, pigeons, one distant church bell, no voices, no music'),
    'A_Map6': (20.0, 0, .45, True, 'A park on a hill in spring: light wind in blossom trees, songbirds, a small bamboo water fountain that knocks now and then, bees, no voices, no music'),
    'A_Map7': (20.0, 0, .45, True, 'A city park in autumn: wind in dry leaves, leaves that blow over the path, crows and a squirrel, soft traffic far away, no voices, no music'),
    'A_Map8': (20.0, 0, .45, True, 'A foggy harbour: small waves against a quay, slow metallic creaking of cranes and chains, a deep ship horn far away, seagulls, light drizzle, no voices, no music'),
    'A_Map9': (20.0, 0, .45, True, 'A deep old forest: wind high in the trees, a woodpecker far away, an owl once, creaking trunks, small birds, soft insects, no voices, no footsteps, no music'),
    'A_Map10': (20.0, 0, .45, True, 'A city under falling volcanic ash: very low distant rumble of a volcano, hot dull wind, soft crackle of embers, now and then small stones fall, no voices, no music'),
    'A_Map11': (20.0, 0, .4, True, 'Close recording inside the helmet of a space suit: slow calm breathing in and out through a regulator, clearly heard, the steady hiss of the air supply, a small fan, a short radio beep now and then, no voices, no music'),
    'A_Map12': (20.0, 0, .45, True, 'A wide empty red desert planet: thin cold wind, fine sand that brushes over metal, the faint hum of an air pump, a metal hull that creaks far away, no voices, no music'),
    # Now and then something is heard from far away there.
    'S_Map1': (7.0, 6.9, .5, False, 'One big church bell far away in a snowy mountain valley, three slow soft strokes with a long echo, wind, no voices, no music'),
    'S_Map2': (7.0, 6.9, .5, False, 'Distant thunder that rolls slowly over a big city at night in the rain, deep and long, far away, no voices, no music'),
    'S_Map3': (7.0, 6.9, .5, False, 'A few seagulls call while they fly past over a beach, a wave breaks softly, no voices, no music'),
    'S_Map4': (7.0, 6.9, .5, False, 'A lone coyote howls far away in the desert, then another one answers faintly, dry wind, no voices, no music'),
    'S_Map5': (7.0, 6.9, .5, False, 'An old clock tower rings four gentle strokes far away over canals, pigeons fly up, no voices, no music'),
    'S_Map6': (7.0, 6.9, .5, False, 'One stroke of a deep temple bell far away on a hill, with a very long soft resonance, no voices, no music'),
    'S_Map7': (7.0, 6.9, .5, False, 'A flock of wild geese flies over high above, calling, slowly going away, no voices, no music'),
    'S_Map8': (7.0, 6.9, .5, False, 'One long deep horn of a big ship far away in a foggy harbour, with an echo, no voices, no music'),
    'S_Map9': (7.0, 6.9, .5, False, 'A wolf howls far away in a deep forest, an owl answers, quiet, no voices, no music'),
    'S_Map10': (7.0, 6.9, .5, False, 'A volcano booms far away, one deep eruption with a long low rumble, small stones fall, no voices, no music'),
    'S_Map11': (7.0, 6.9, .45, False, 'An old radio transmission from space: soft static, two clean beeps, a garbled far voice that cannot be understood, one last beep, no music'),
    'S_Map12': (7.0, 6.9, .5, False, 'A big rocket takes off very far away on a desert planet: a long low rolling rumble that slowly fades, thin wind, no voices, no music'),
    'Z_Seen3': (1.5, 1.3, .8, False, 'One short throaty roar of a zombie, aggressive, starts at once, no music'),
    'Z_Down1': (2.0, 1.6, .7, False, 'A zombie sinks down with one long relieved sigh and falls asleep, soft fall of a body on concrete, no music'),
    'Z_Down2': (2.0, 1.6, .7, False, 'One fading groan that ends in a peaceful breath out, soft fall of a body, no music'),
    'S_Claw': (.8, .5, .7, False, 'Quick swing of an arm through the air and a dull thump on a coat, starts at once'),
    'S_Pistol': (1.0, .6, .89, False, 'Single semi-automatic pistol gunshot, close, punchy and dry, short tail in a concrete corridor, starts at once'),
    'S_SMG': (1.0, .4, .89, False, 'One single 9 mm gunshot in a dry studio, short crisp crack, silence afterwards, not automatic fire'),
    'S_Shotgun': (1.5, 1.0, .89, False, 'One single 12 gauge gunshot, one deep heavy boom that fades quickly, silence afterwards, no pump, no second shot'),
    'S_Rifle': (1.0, .8, .89, False, 'One single assault rifle gunshot, close, hard crack and low thump, short tail, starts at once'),
    'S_Blast': (3.0, 2.6, .92, False, 'One single big explosion outdoors in a city street, very close, deep heavy boom with a hard crack at the start, debris falls on asphalt afterwards, starts at once, no voices, no music'),
    'S_Launch': (1.5, 1.2, .85, False, 'A rocket leaves a shoulder launcher: one short hard thump and a loud hissing whoosh that flies away quickly, starts at once, no explosion, no voices'),
    'S_Throw': (.8, .5, .5, False, 'A small metal safety pin is pulled with a tiny click and an arm throws something, short quick cloth swoosh, close, starts at once, no voices'),
    'S_Knock': (.6, .3, .6, False, 'One small heavy metal ball drops on concrete, a single short hard clink, close, dry, starts at once, then silence'),
    'S_Glass': (1.5, 1.2, .75, False, 'A window pane breaks at once, bright crash and many small pieces of glass fall on the floor, close, starts at once, no voices'),
    'S_Reload': (1.5, 1.4, .6, False, 'Loud clear pistol magazine change: click, metal slide and firm clack, three distinct mechanical sounds right after each other, close microphone'),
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
    'S_Bag': (1.0, .8, .55, False, 'The zipper of a small canvas shoulder bag is pulled open quickly and the flap is thrown back, cloth rustle, close, starts at once, no voices'),
    'S_Eat': (1.4, 1.2, .6, False, 'Somebody unwraps paper quickly and takes one crunchy bite of a fresh sandwich, close, dry, no voice'),
    'S_Bandage': (1.4, 1.2, .6, False, 'A metal first-aid box snaps open and a strip of medical tape is torn off and pressed on, close, dry, starts at once, no voices'),
    'S_Pills': (1.0, .8, .6, False, 'A small plastic bottle of pills is shaken once and two pills drop into a hand, light rattle, close, starts at once, no voices'),
    'S_Pour': (1.6, 1.4, .6, False, 'Lamp oil is poured quickly from a small metal can into a brass lamp, short gurgle, then a soft whoosh as the flame grows, close, no voices'),
    'S_Beep': (.6, .16, .6, False, 'One single short clear radio beep of a hidden transmitter, electronic, 900 hertz, dry, starts at once, then silence'),
    'S_Ticking': (4.0, 0, .6, True, 'Loud ticking of a big brass alarm clock with a low electric hum below it, close, even, two ticks per second, no bell, no voices'),
    'S_Paper': (1.0, .8, .6, False, 'A sheet of paper is picked up from a wooden floor and rustles, close, clean, starts at once, no voices'),
    'A_Cafe': (20.0, 0, .35, True, 'Inside a small quiet coffee shop: soft murmur of a few guests far away, cups and spoons now and then, a gentle espresso machine, no music, no clear words'),
    'A_Vault': (20.0, 0, .4, True, 'Inside a huge concrete maze: low airy room tone, faint distant ventilation, very soft electric hum, no voices, no music, no footsteps'),
    'A_City': (20.0, 0, .5, True, 'Calm city ambience by day: distant traffic, light wind, a few birds, no voices, no horns, no music'),
    # Walls that break, by what they are made of (TTBreachLogic.h).
    'S_HitBrick': (.8, .45, .6, False, 'One bullet hits a brick wall: sharp crack, a bit of brick chips off and crumbs trickle down, close, starts at once'),
    'S_HitHedge': (.7, .35, .5, False, 'One bullet tears through a dense hedge: short rustle and a snapping twig, close, dry, starts at once'),
    'S_HitMetal': (.8, .5, .6, False, 'One bullet hits a thick rusty steel plate: hard ringing clang with a short tail, close, starts at once'),
    'S_HitGlass': (.8, .5, .6, False, 'One bullet hits thick volcanic glass: hard bright crack and a few tiny splinters, close, starts at once'),
    'S_Crack': (.9, .6, .7, False, 'A concrete wall cracks: one deep dry crack that runs through stone, a little dust trickles, close, starts at once, no music'),
    'S_CrackBrick': (.9, .6, .7, False, 'A brick wall cracks: dry snapping of mortar, two bricks grind against each other, crumbs fall, close, starts at once'),
    'S_CrackMetal': (1.0, .7, .7, False, 'A steel wall bends: short groaning creak of metal and one popping rivet, close, starts at once'),
    'S_CrackGlass': (.9, .6, .7, False, 'Thick glass cracks: a fast branching crackle through a big pane that still holds, close, starts at once'),
    'S_CrackHedge': (.9, .6, .6, False, 'Thick branches of a hedge break one after the other, leaves rustle, close, dry, starts at once'),
    'S_Crumble': (2.2, 1.9, .85, False, 'A piece of a concrete wall collapses: heavy chunks fall on the ground, rubble rolls, dust settles, close, starts at once, no voices'),
    'S_CrumbleBrick': (2.2, 1.9, .85, False, 'A piece of a brick wall collapses: many bricks tumble down on stone, clatter, and the last ones roll, close, starts at once, no voices'),
    'S_CrumbleMetal': (2.2, 1.9, .85, False, 'A steel plate tears off a wall and crashes on the ground, ringing, small metal pieces rattle after it, close, starts at once, no voices'),
    'S_CrumbleGlass': (2.2, 1.9, .85, False, 'A wall of thick black glass shatters: deep burst, then heavy shards fall and ring on stone, close, starts at once, no voices'),
    'S_CrumbleHedge': (1.8, 1.5, .75, False, 'A big piece of a hedge is ripped out: loud rustling, breaking branches, leaves and twigs fall on the ground, close, starts at once, no voices'),
    # Every weapon is loaded in its own way; casings, bullets that pass or glance off, a blade.
    'S_ReloadSMG': (1.6, 1.3, .6, False, 'Submachine gun reload: magazine out, new magazine clicks in, short bolt snaps forward, three clear mechanical sounds, close microphone, dry'),
    'S_ReloadShotgun': (2.0, 1.8, .6, False, 'Pump-action shotgun reload: three shells pushed into the tube one after the other, then one firm pump, close microphone, dry'),
    'S_ReloadRifle': (1.8, 1.5, .6, False, 'Assault rifle reload: heavy magazine out, new one slaps in, charging handle pulled and released, close microphone, dry'),
    'S_ReloadGrenade': (.8, .6, .5, False, 'A hand takes a small metal grenade out of a cloth bag, light clink of the ring, close, dry'),
    'S_ReloadBazooka': (2.2, 2.0, .65, False, 'A rocket slides into a metal launcher tube, scraping, locks with a heavy clunk and one click, close microphone, dry'),
    'S_Sniper': (3.0, 2.4, .95, False, 'One single shot of a heavy bolt action sniper rifle outdoors in a city, very loud sharp crack at once, then the echo rolls away between tall buildings, no music'),
    'S_Bolt': (1.2, .75, .6, False, 'The bolt of a sniper rifle is pulled back and pushed forward again, two quick crisp metal clacks, an empty case is thrown out, close microphone, dry'),
    'S_ReloadSniper': (3.0, 2.7, .65, False, 'A magazine is pulled out of a sniper rifle, a new one clicks in, the bolt is worked back and forward with crisp metal clacks, close microphone, dry'),
    'S_Scope': (.7, .4, .5, False, 'A short soft click and a small glassy whoosh, somebody looks through the telescope of a rifle, close and quiet, dry'),
    'S_Shell': (.8, .5, .4, False, 'One small brass bullet casing falls on concrete, two bright tiny bounces, close, dry'),
    'S_ShellShot': (.8, .5, .4, False, 'One empty plastic shotgun shell falls on concrete, hollow light bounce and a short roll, close, dry'),
    'S_Ricochet': (.9, .7, .5, False, 'One bullet glances off steel: classic short ricochet whine that flies away, starts at once'),
    'S_Whizz': (.7, .4, .6, False, 'One bullet flies past the ear very close: short sharp whizz with a snap, from left to right, starts at once'),
    'S_Slash': (.7, .35, .6, False, 'One fast swing of a long knife through the air, sharp short whoosh, close, no hit'),
    # The ground, and cars.
    'S_Jump': (.7, .35, .4, False, 'Somebody jumps up from stone: short push of a rubber sole and rustling clothes, close, dry, no voice'),
    'S_Land': (.7, .35, .5, False, 'Somebody lands on both feet on stone after a jump, one firm soft thump of rubber soles, close, dry, no voice'),
    'S_Tile': (.7, .2, .42, False, 'One single footstep of a shoe on smooth tiles in a quiet hall, clean short tap with a hint of echo, then silence'),
    'S_Steel': (.7, .28, .42, False, 'One single footstep of a boot on a steel floor plate, short dull metallic knock, then silence'),
    'S_Snow': (.7, .3, .42, False, 'One single footstep in fresh snow, soft dry crunch, close, then silence'),
    'S_Sand': (.7, .28, .4, False, 'One single footstep in dry sand, soft grainy swish, close, then silence'),
    'S_Rubble': (.7, .32, .45, False, 'One single footstep on broken bricks and rubble, small stones shift and click, close, then silence'),
    'S_CarDoor': (1.0, .8, .6, False, 'One car door is opened and shut firmly, solid clunk, close, outside, no engine, no voices'),
    # Motorcycles, trucks and the rovers of the Moon and Mars (TTCarLogic.h).
    'S_EngineBike': (4.0, 0, .65, True, 'Steady motorcycle engine, single cylinder four stroke at constant low revs, warm and throbbing, no gear change, no acceleration, seamless constant sound'),
    'S_EngineTruck': (5.0, 0, .7, True, 'Steady heavy diesel truck engine at constant low revs, deep rumble with a light turbo whine, no gear change, no acceleration, no horn, seamless constant sound'),
    'S_EngineRover': (4.0, 0, .55, True, 'Steady electric motor of a planetary rover, soft whirring gears and a low hum, constant speed, clean science fiction vehicle, seamless constant sound'),
    'S_BikeStart': (1.6, 1.4, .6, False, 'A motorcycle engine is started: electric starter, then the engine catches with a short rev and settles, close, no voices'),
    'S_TruckStart': (2.2, 2.0, .65, False, 'A heavy diesel truck engine is started: slow starter motor, then a deep rumbling engine catches, close, no voices'),
    'S_RoverStart': (1.4, 1.2, .5, False, 'An electric planetary rover is switched on: two soft relay clicks, then motors hum up to a steady tone, close, no voices'),
    'S_HornTruck': (1.4, 1.2, .65, False, 'One short blast of a loud truck air horn, deep, two tones, close, starts at once'),
    'S_HornBike': (0.8, .6, .5, False, 'One short beep of a small motor scooter horn, thin and high, close, starts at once'),
    'S_AirBrake': (1.2, 1.0, .5, False, 'The air brake of a heavy truck lets off pressure: one short sharp hiss, close, outside, no engine, no voices'),
    'S_CarStart': (1.8, 1.6, .6, False, 'A car engine is started with the key: short starter motor, then the engine catches and settles, close, no voices'),
    # Now and then something is heard from far away in the city.
    'S_City1': (6.0, 6.0, .5, False, 'A dog barks four times a few streets away in a big city, echo between tall houses, quiet afternoon, far away, no traffic, no voices'),
    'S_City2': (7.0, 7.0, .5, False, 'The bell of an old clock tower strikes three times far away over the roofs of a city, soft echo, no voices, no music'),
    'S_City3': (7.0, 7.0, .5, False, 'An elevated train passes far away in a big city, wheels rattle over the rails and fade, no voices, no horn'),
    'S_City4': (7.0, 7.0, .5, False, 'A small plane flies high over a city, its engine hums and fades away, far away, no voices'),
    'S_City5': (6.0, 6.0, .5, False, 'Pigeons take off from a roof, many wings flap and fade between tall houses, a little echo, no voices, no traffic'),
    # Those who come after the player, and what they do to a room.
    'S_BotStep': (.8, .32, .5, False, 'One single step of a metal robot foot on tiles: bright hard clank of a steel plate with a tiny servo motor, close, dry, no bass, then silence'),
    'S_Drag': (1.0, .55, .42, False, 'One slow dragging footstep: a worn shoe scrapes over a stone floor and is put down, close, no voice, then silence'),
    'S_Smash': (2.0, 1.6, .85, False, 'A wooden shelf is knocked over: wood splinters, plates and small things crash on the floor, close, starts at once, no voices, no music'),
    'S_HitWood': (.8, .4, .6, False, 'One bullet hits a wooden cupboard: dry splintering knock, close, starts at once, then silence'),
    # Out of the window and up on the roof.
    'S_Fall': (2.4, 2.2, .55, False, 'Strong air rushes past a microphone, one steady broad hiss of wind that swells louder and louder without a pause, close, no whistle, no bass, no voice, no impact, no music'),
    'S_LandHard': (1.0, .7, .85, False, 'Somebody lands hard on asphalt after a deep fall: one heavy dull thud, clothes and gear rattle, close, starts at once, no voice'),
    'A_Roof': (20.0, 0, .45, True, 'On the flat roof of a high house: steady wind, a ventilation unit hums softly nearby, the traffic of the city far below, no voices, no music'),
    'S_Wet': (.7, .3, .42, False, 'One single footstep in a shallow puddle on asphalt, small wet splash, close, then silence'),
    # Small things.
    'S_Shutter': (.6, .3, .55, False, 'One shutter click of a camera: the mirror flips up and down, crisp, close, dry, starts at once'),
    'S_TorchLow': (1.4, 1.2, .5, False, 'A torch flame flutters in the wind and nearly goes out: three soft breathy flaps of fire, each weaker, close, no crackle, no voices'),
    'S_Drop': (.8, .5, .5, False, 'A small cloth bag with a few metal things is put down on stone, soft thump and a light clink, close, starts at once, no voices'),
    'S_No': (.6, .3, .4, False, 'Two very short muted marimba notes, the second one lower, game interface: this is not possible, dry, starts at once'),
    # From far away in the city in which the clocks have stopped.
    'S_Dead1': (7.0, 6.9, .5, False, 'Far away in a dead silent city a crowd of zombies moans, long and hollow, echo between tall houses, no words, no music'),
    'S_Dead2': (6.0, 5.9, .5, False, 'A big metal gate slams twice in the wind several streets away, muffled by distance, long dull echo in an empty city, no voices, no music'),
    'S_Dead3': (6.0, 5.9, .5, False, 'Several streets away one window breaks, muffled by distance, soft echo between the houses of an empty silent city, then only light wind, no voices, no music'),
    'S_Dead4': (6.0, 5.9, .5, False, 'One crow caws three times over an empty silent city and flies away, echo, light wind, no voices, no music'),
    'S_Dead5': (7.0, 6.9, .5, False, 'An old clock tower far away tries to strike: one broken stuttering stroke of a bell that dies away slowly, wind, no voices, no music'),
}
# More takes of what is heard most often: S_Step2, S_Step3... The game chooses one and never the same twice in a row.
TAKES = {'S_Blast': 2, 'S_Glass': 3, 'S_Knock': 2, 'S_Step': 4, 'S_Pistol': 3, 'S_SMG': 3, 'S_Shotgun': 3, 'S_Rifle': 3, 'S_Horn': 2, 'S_HitBot': 3, 'S_HitWall': 3, 'S_HitCoat': 2, 'S_Thud': 2, 'S_Grass': 3, 'S_Wood': 3,
         'S_HitBrick': 3, 'S_HitHedge': 3, 'S_HitMetal': 3, 'S_HitGlass': 2, 'S_Crack': 2, 'S_CrackBrick': 2, 'S_CrackMetal': 2, 'S_CrackGlass': 2, 'S_CrackHedge': 2,
         'S_Crumble': 2, 'S_CrumbleBrick': 3, 'S_CrumbleMetal': 2, 'S_CrumbleGlass': 2, 'S_CrumbleHedge': 2, 'S_Shell': 3, 'S_Ricochet': 3, 'S_Whizz': 3, 'S_Slash': 2,
         'S_Jump': 2, 'S_Land': 2, 'S_Tile': 3, 'S_Steel': 3, 'S_Snow': 3, 'S_Sand': 3, 'S_Rubble': 3,
         'S_BotStep': 3, 'S_Drag': 3, 'S_Smash': 3, 'S_HitWood': 3, 'S_LandHard': 2, 'S_Wet': 3, 'S_Sniper': 2}
EFFECTS.update({f'{name}{k}': EFFECTS[name] for name, count in TAKES.items() for k in range(2, count + 1)})
# Their rumble took all the level, and an ordinary speaker cannot play it: everything below so many Hz goes, and what one hears gets the level instead.
CLEAR = {**dict.fromkeys(('S_Grass', 'S_Grass2', 'S_Grass3', 'S_Wood3', 'S_Steel', 'S_BotStep', 'S_BotStep2', 'S_BotStep3'), 160), **dict.fromkeys(('A_Steel', 'A_Vault', 'A_Map10'), 110),
         **dict.fromkeys(('A_Roof', 'A_Office', 'A_Map9', 'S_Map10', 'S_Fall', 'S_Dead2', 'S_No'), 90)}
# One tiny peak decides how loud these are: it is rounded off, and the rest comes up.
FIRM = {*(f'{n}{k}' for n in ('S_Grass', 'S_Wood', 'S_Steel', 'S_Rubble', 'S_Wet', 'S_Drag') for k in ('', 2, 3)), 'S_HitGlass', 'S_HitGlass2', 'S_HitWall2', 'S_Shell3', 'S_Reload'}
# These come from some streets away.
DISTANT = {name: 'lowpass=f=1800,lowpass=f=3000,aecho=0.8:0.7:190|430:0.4|0.25' for name in ('S_Dead2', 'S_Dead3')}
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
    'M_Final': (90000, .72, 'Instrumental music for the last ten people of a last-one-standing match in a big modern city. 104 bpm, D minor. Driving taiko drums, a fast '
                'ticking clock, growling synth bass in eighth notes, rising string stabs, distant siren-like brass. Merciless and close, no melody on top. Even '
                'level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Wanted': (90000, .7, 'Instrumental music for a police chase through a sunny modern city. 126 bpm, E minor. Funky driving bass guitar, tight breakbeat drums, wah-wah '
                 'guitar, short brass hits, a cowbell that ticks like a clock. Cheeky, fast and dangerous like a heist film of the seventies, no melody on top. Even '
                 'level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Horde': (90000, .7, 'Instrumental music for being hunted by a crowd of sleepwalking zombies in a dead city. 100 bpm, A minor. Heavy slow dragging drums, a detuned music '
                'box that repeats three notes, scraping low cellos, a distorted sub bass, breathing-like noise swells. Dreadful and pushing, no jump scares, no melody '
                'on top. Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Title': (90000, .6, 'Instrumental main theme of a video game about a torch that slows down time and a heist in a maze. 84 bpm, A minor. A ticking pocket watch, warm felt '
                'piano with a simple memorable tune, soft strings, a low synth pad and a small golden bell. Mysterious, elegant and hopeful. Even level from the '
                'first to the last bar, no intro, no ending, made to loop.'),
    # The streets of the ten other maps (TTMapLogic.h), by their number.
    'M_Map1': (90000, 0.6, 'Instrumental background music of a heist game, for a snowy mountain town in deep winter. 76 bpm, E minor. Celesta and soft sleigh bells, warm low strings, a gentle harp, a distant horn and light brushed drums. Cold air outside, warm windows, a little mysterious. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map2': (90000, 0.64, 'Instrumental background music of a heist game, for a neon city at midnight in the rain. 98 bpm, F sharp minor. Dark synthwave: deep analogue bass, slow gated drums, glassy arpeggios, warm detuned pads and a lonely synth saxophone far away. Cool and dangerous. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map3': (90000, 0.6, 'Instrumental background music of a heist game, for a sunny island with white houses and palm trees. 100 bpm, C major. Bright ukulele, marimba, nylon guitar, light hand percussion, shaker and a round bass. Lazy, clever and cheerful, like the start of a holiday heist. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map4': (90000, 0.62, 'Instrumental background music of a heist game, for a dusty desert town at noon. 88 bpm, D minor. Twangy baritone guitar with tremolo, slow galloping hand drums, a lonely whistle, harmonica and hot shimmering strings. Dry, patient and proud like an old western. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map5': (90000, 0.6, 'Instrumental background music of a heist game, for an old quarter of canals and bridges in the early morning. 96 bpm, G minor in three four time. Accordion, plucked mandolin, pizzicato strings, upright bass and a soft clarinet. Elegant, playful and sly. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map6': (90000, 0.6, 'Instrumental background music of a heist game, for a hill of cherry trees in spring while the blossom falls. 80 bpm, D major pentatonic. Koto, bamboo flute, soft felt piano, warm pads and small wooden percussion. Light, floating and peaceful with a quiet pulse. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map7': (90000, 0.6, 'Instrumental background music of a heist game, for a big city park in autumn between tall towers. 90 bpm, B flat major. Mellow jazz: brushed drums, double bass, warm Rhodes piano, muted trumpet and soft vibraphone. Golden, nostalgic and a little sly. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map8': (90000, 0.64, 'Instrumental background music of a heist game, for a grey harbour with cranes, containers and fog. 86 bpm, C minor. Heavy industrial percussion of struck metal and chains, a slow growling bass, low brass like ship horns, a tense electric guitar drone. Rough, wet and suspicious. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map9': (90000, 0.58, 'Instrumental background music of a heist game, for a village deep in an old misty forest. 72 bpm, A dorian. Low wooden flute, nyckelharpa-like fiddle drone, soft frame drum, plucked lyre and airy choir pads without words. Ancient, green, quiet and watchful. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map10': (90000, 0.62, 'Instrumental background music of a heist game, for a city under the ash of a volcano. 70 bpm, C sharp minor. Slow deep taiko drums, low growling cellos, a dark choir pad without words, glowing metallic bells and a distant rumble. Grave, hot and beautiful. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map11': (90000, 0.58, 'Instrumental background music of a heist game, for a quiet base on the Moon under a black sky. 74 bpm, E major with a raised fourth. Weightless analogue synthesizer pads, a slow glassy arpeggio, a deep soft pulse, a warm lonely French horn far away and small radio beeps in rhythm. Vast, silent and full of wonder. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    'M_Map12': (90000, 0.62, 'Instrumental background music of a heist game, for the first colony on Mars. 94 bpm, D minor. A dusty electric guitar with long echo, a driving analogue synth bass, hand drums and struck metal, wide slow strings and a high shimmering tone like thin wind. Red, brave and restless, pioneers far from home. '
              'Even level from the first to the last bar, no intro, no build-up, no ending, made to loop.'),
    # Inside the houses, by what they are, and the musician in the street.
    'M_Hospital': (60000, .42, 'Instrumental background music of a calm hospital. 66 bpm. Soft felt piano, warm slow pads and a gentle harp. Comforting, clean and quiet. Even '
                   'level from the first to the last bar, no intro, no ending, made to loop.'),
    'M_Station': (60000, .46, 'Instrumental music from the small radio of a police station at night. 88 bpm. Smoky detective jazz: walking double bass, brushed drums, muted '
                  'trumpet far away, a little vibraphone. Dry and a bit ironic. Even level from the first to the last bar, no intro, no ending, made to loop.'),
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
    'P_HaltM1': (ADAM, PERSON, '[shouting] Police! Stop right there!'), 'P_HaltM2': (ADAM, PERSON, '[shouting] Hands where I can see them!'),
    'P_HaltM3': (ADAM, PERSON, "[shouting] Don't move!"),
    'C_FearW1': (JESSICA, PERSON, '[scared, shouting] Look out!'), 'C_FearM1': (ERIC, PERSON, '[scared, shouting] Somebody call the police!'),
    'C_FearW2': (JESSICA, PERSON, '[scared, shouting] Run!'), 'C_FearM2': (ERIC, PERSON, '[scared, shouting] Hey! Watch out!'),
    'P_HaltW1': (MATILDA, PERSON, '[shouting] Police! Get down on the ground!'), 'P_HaltW2': (MATILDA, PERSON, '[shouting] Stay where you are!'),
    'P_HaltW3': (MATILDA, PERSON, '[shouting] Suspect in sight!'), 'P_HaltM4': (ADAM, PERSON, '[shouting] Drop it! Now!'),
    'P_HaltM5': (ADAM, PERSON, '[shouting] We need backup over here!'), 'P_HaltW4': (MATILDA, PERSON, "[shouting] There's nowhere to run!"),
    'P_HaltM6': (ADAM, PERSON, "[shouting] You're under arrest!"),
    'C_FearW3': (LAURA, PERSON, '[scared, shouting] What is happening?'), 'C_FearW4': (LAURA, PERSON, '[scared, shouting] Get away from me!'),
    'C_FearW5': (LAURA, PERSON, '[scared, shouting] Oh no, oh no!'), 'C_FearM3': (LIAM, PERSON, '[scared, shouting] Get inside, quick!'),
    'C_FearM4': (LIAM, PERSON, "[scared, shouting] They're shooting!"), 'C_FearM5': (LIAM, PERSON, '[scared, shouting] Go, go, go!'),
    'C_FearM6': (GEORGE, PERSON, '[scared, shouting] Good heavens!'), 'C_FearM7': (GEORGE, PERSON, '[scared, shouting] Somebody do something!'),
    'C_FearW6': (MATILDA, PERSON, '[scared, shouting] Help! Over here!'), 'C_FearW7': (JESSICA, PERSON, '[scared, shouting] I want to go home!'),
    'C_FearM8': (ERIC, PERSON, '[scared, shouting] Is that a robot?'), 'C_FearM9': (GEORGE, PERSON, '[scared, shouting] Mind the road!'),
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
    # Who lives on the ten other maps; the words are those of TTMap::HeardOn.
    'N_Map1W': (LAURA, "[worried, friendly] Careful, it's slippery today!"), 'N_Map1M': (ROGER, '[cheerful] Best snow in ten years. My feet disagree.'),
    'N_Map2W': (LAURA, '[friendly] Do you have an umbrella? Nobody here does.'), 'N_Map2M': (ROGER, '[tired, friendly] This rain never stops. You get used to it.'),
    'N_Map3W': (LAURA, '[happy, relaxed] The water is lovely today. You should go in.'), 'N_Map3M': (ROGER, '[relaxed] Slow down. This is an island, nobody hurries.'),
    'N_Map4W': (LAURA, '[friendly, exhausted] Drink something. The heat gets everybody.'), 'N_Map4M': (ROGER, '[dry, amused] Dust in the morning, dust in the evening. Welcome.'),
    'N_Map5W': (LAURA, '[friendly] Mind the canal. It is cold!'), 'N_Map5M': (ROGER, '[amused] I have lived here all my life, and I still get lost.'),
    'N_Map6W': (LAURA, "[delighted] Isn't it beautiful? It only lasts a week."), 'N_Map6M': (ROGER, "[sighing, amused] I sweep the petals every morning. It's no use."),
    'N_Map7W': (LAURA, '[dreamy] I could walk here for hours.'), 'N_Map7M': (ROGER, '[amused] Watch the squirrels. They steal everything.'),
    'N_Map8W': (LAURA, "[suspicious, curious] You're not from the harbour, are you?"), 'N_Map8M': (ROGER, '[annoyed] The night ship is late again.'),
    'N_Map9W': (LAURA, "[quiet, serious] Don't leave the path after dark."), 'N_Map9M': (ROGER, '[thoughtful] The trees grow faster than we can count them.'),
    'N_Map10W': (LAURA, "[calm] It's only ash. We sweep it up and go on."), 'N_Map10M': (ROGER, '[grumpy, amused] The mountain grumbles every evening. So do I.'),
    'N_Map11W': (LAURA, '[serious, friendly] Check your seal before you go out. Then check it again.'), 'N_Map11M': (ROGER, '[amused] You get used to the hopping. The soup takes longer.'),
    'N_Map12W': (LAURA, '[proud, amused] We planted the first tree last year. It has its own guard.'), 'N_Map12M': (ROGER, '[dry, resigned] Dust in my suit again. Mars always wins.'),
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
# Every kind of machine has a voice and a speaker of its own. The ones with pistols speak like the player (B_, BM_), the others learned to speak from
# somebody else: with a shotgun (BS_) deep and slow, with a rifle (BR_) cool and exact, with a blade (BK_) quick and giddy, the vault guard (BG_) like a cellar.
HEAVY = ('asetrate=44100*0.76,aresample=44100,atempo=1.2,highpass=f=80,lowpass=f=4300,tremolo=f=34:d=0.25,aecho=0.8:0.7:19|37:0.45|0.3,'
         'acompressor=threshold=-20dB:ratio=4')
SHARP = ('asetrate=44100*0.96,aresample=44100,atempo=1.06,highpass=f=320,lowpass=f=6400,flanger=delay=2:depth=1.5:regen=45:speed=0.4,'
         'aecho=0.8:0.6:9|15:0.4|0.25,acompressor=threshold=-20dB:ratio=4')
QUICK = ('asetrate=44100*1.16,aresample=44100,atempo=1.0,highpass=f=280,lowpass=f=6800,acrusher=bits=7:mix=0.35:mode=log:aa=1,'
         'aecho=0.8:0.6:7|13:0.4|0.25,acompressor=threshold=-20dB:ratio=4')
GIANT = ('asetrate=44100*0.66,aresample=44100,atempo=1.32,highpass=f=55,lowpass=f=3900,tremolo=f=21:d=0.3,aecho=0.8:0.75:31|53:0.5|0.35,'
         'acompressor=threshold=-20dB:ratio=4')
# Moment: seen the player, lost, switched off, hit, shooting, on patrol, another machine fell. The number of lines is that of TTCallLogic.h.
BOTS = {
    'B': (EMBER, MACHINE, '[flat, cold]', dict(
        Hurt=('Armour damaged.', 'Impact registered.', 'Minor damage. Continuing.'), Fire=('Opening fire.', 'Do not run.', 'Aim corrected.'),
        Idle=('Sector clear.', 'Patrol on schedule.', 'The coin is safe.'), Kin=('Unit lost. Adapting.', 'One of us is down.'),
        Wall=('Wall breached. Closing in.', 'Structure damaged. Thief located.'))),
    'BS': (BRIAN, HEAVY, '[deep, slow, menacing]', dict(
        Seen=('There you are.', 'Wrong turn, thief.', 'Come closer.', 'Found something small.'), Lost=('Hiding. How cute.', 'I can wait.'),
        Down=('Heavy unit... down.', 'So... slow...'), Hurt=('That tickles.', 'Is that all?', 'Dent detected.'), Fire=('Step back!', 'Hold still.', 'Boom.'),
        Idle=('My turn to guard.', 'Nobody passes me.', 'These halls are mine.'), Kin=('You will pay for that one.', 'Broken. I will fix it later.'),
        Wall=('You break my walls? I break you.', 'Walls cost extra.'))),
    'BR': (ALICE, SHARP, '[cool, precise, quiet]', dict(
        Seen=('Contact. Distance measured.', 'I have a clear line.', 'Target marked.', 'Visual confirmed.'), Lost=('Line of sight broken.', 'Recalculating position.'),
        Down=('Optics... failing.', 'Signal... lost.'), Hurt=('Calibration off.', 'I am hit.', 'Shifting position.'), Fire=('Taking the shot.', 'Wind, zero. Firing.', 'Correcting two degrees.'),
        Idle=('Corridor empty.', 'I hear a clock.', 'Watching the long line.'), Kin=('We are one less.', 'Partner offline. I take over.'),
        Wall=('New opening detected.', 'Breach. Angle recalculated.'))),
    'BK': (HARRY, QUICK, '[giddy, fast, excited]', dict(
        Seen=('Run! Run, run, run!', 'I am faster than you!', 'Got you, got you!', 'Oh, a new one!'), Lost=('Where, where, where?', 'Come out and play!'),
        Down=('No fair...', 'Too fast... too...'), Hurt=('Ow! Rude!', 'Missed the good part!', 'Again, again!'), Fire=('Slice!', 'Catch me!', 'Tick, tock, chop!'),
        Idle=('Bored, bored, bored.', 'Left, right, left, right.', 'Anybody here?'), Kin=('He was slow anyway!', 'My turn now!'),
        Wall=('Ooh, a shortcut!', 'Boom! Do it again!'))),
    'BG': (CALLUM, GIANT, '[very deep, slow, commanding]', dict(
        Seen=('You stand in front of my vault.', 'No one leaves with the coin.', 'I am the last door.', 'Your time ends here.'), Lost=('I guard. You wait.', 'You will come back.'),
        Down=('The vault... is open.', 'My watch... is over.'), Hurt=('I do not feel that.', 'Stronger ones have tried.', 'Scratches.'), Fire=('Kneel.', 'Burn.', 'Every second costs you.'),
        Idle=('One coin. One guard.', 'I count the seconds.', 'Silence in my hall.'), Kin=('Then I do it alone.', 'They were only the first.'),
        Wall=('These walls are older than you.', 'Stone falls. I do not.'))),
}
SPEECH.update({f'{who}_{moment}{k}': (voice, sound, f'{how} {text}') for who, (voice, sound, how, moments) in BOTS.items() for moment, texts in moments.items() for k, text in enumerate(texts, 1)})
# Zombies are people whose time has stopped. Some still talk in their sleep, everybody with another voice.
def asleep(speed): return f'asetrate=44100*{speed},aresample=44100,highpass=f=70,lowpass=f=5600,aecho=0.8:0.5:43|71:0.22|0.14,acompressor=threshold=-22dB:ratio=3'
SLEEP = '[groaning, half asleep, hoarse, very slow]'
SPEECH.update({name: (voice, asleep(speed), text) for name, voice, speed, text in (
    ('Z_Moan6', GEORGE, .84, '[long tired groan] Uuuhhhh...'), ('Z_Moan7', ROGER, .8, '[raspy moan, exhausted] Hhhaaaahh...'), ('Z_Moan8', SEAN, .86, '[low growling groan] Rrruuuhh...'),
    ('ZW_Moan5', LILY, .84, '[long tired moan] Ooohhhh...'), ('ZW_Moan6', JESSICA, .8, '[whimpering, dazed] Mmmhhh... hhaah...'), ('ZW_Moan7', LAUREN, .86, '[raspy groan] Aaahhhh...'),
    ('ZW_Moan8', MATILDA, .78, '[elderly woman, breathy moan] Uuhhh... hhhh...'),
    ('Z_Say1', GEORGE, .86, SLEEP + ' What... time... is it?'), ('Z_Say2', ERIC, .84, SLEEP + ' Late... so late...'), ('Z_Say3', BRIAN, .9, SLEEP + ' Cold... so cold...'),
    ('Z_Say4', LIAM, .82, SLEEP + ' The clock... it stopped.'), ('Z_Say5', CALLUM, .88, SLEEP + ' Give me... the light.'), ('Z_Say6', CHRIS, .84, SLEEP + ' Wait... for me...'),
    ('Z_Say7', DANIEL, .86, SLEEP + ' I had... a meeting...'), ('Z_Say8', HARRY, .82, SLEEP + ' Stay... with us...'),
    ('ZW_Say1', LILY, .86, SLEEP + ' Is it... morning?'), ('ZW_Say2', JESSICA, .84, SLEEP + ' So... tired...'), ('ZW_Say3', ALICE, .88, SLEEP + ' That light... so warm...'),
    ('ZW_Say4', LAURA, .82, SLEEP + ' Where... is everyone?'), ('ZW_Say5', LAUREN, .86, SLEEP + " Don't... go..."), ('ZW_Say6', MATILDA, .82, SLEEP + ' One more... minute...'),
    ('ZW_Say7', BELLA, .84, SLEEP + " I can't... wake up..."), ('ZW_Say8', RIVER, .86, SLEEP + ' Time... give me time...'))})
# The player is hit, goes down, or is out of breath; the police lose somebody, make an arrest, or shoot.
SPEECH.update({f'{who}_{moment}{k}': (voice, PERSON, text) for who, voice in (('H', EMBER), ('HM', MAN)) for moment, texts in dict(
    Hurt=('[short pained grunt] Agh!', '[sharp gasp of pain] Ah!', '[grunts, hit] Ngh!', '[pained, through the teeth] Tss, ow!'),
    Down=('[pained, falling, breathless] Oh no...', '[weak, fading] Not... yet...'),
    Breath=('[panting, out of breath] Hah... hah... hah...', '[catching breath] Phew... okay...')).items() for k, text in enumerate(texts, 1)})
SPEECH.update({name: (voice, PERSON, text) for name, voice, text in (
    ('P_LostM1', ADAM, '[into the radio, out of breath] We lost them.'), ('P_LostW1', MATILDA, '[into the radio] No visual. Search the block.'),
    ('P_LostM2', ADAM, '[annoyed] Where did they go?'), ('P_LostW2', MATILDA, '[calm, into the radio] Suspect is gone. Stand down.'),
    ('P_GotM1', ADAM, "[firm] That's it. You're coming with us."), ('P_GotW1', MATILDA, '[firm] You have the right to remain silent.'), ('P_GotM2', ADAM, '[into the radio, satisfied] Suspect in custody.'),
    ('P_FireW1', MATILDA, '[shouting] Shots fired! Shots fired!'), ('P_FireM1', ADAM, '[shouting] Cover me!'), ('P_FireW2', MATILDA, '[shouting] Return fire!'))})
# The people among the 1500 of a battle royale (TTRoyaleLogic.h, Characters): twelve characters, each with a voice of their own.
PEOPLE = (
    (LIAM, '[young, nervous]', ('Whoa, somebody is here!', 'Please be a bad shot.'), ('Ow! Not fair!', 'Okay, okay, that hurt!'), ('I almost had it...', 'Mom will laugh at me.'), 'Did I hit something?', 'Wait, I won that?'),
    (JESSICA, '[sporty, cocky]', ('Try to keep up!', 'You look slow.'), ('Hey! I need that leg!', 'Lucky hit.'), ('Fine. Good race.', 'Next time I run faster.'), 'Too slow!', 'And another lap.'),
    (LAUREN, '[dry, practical]', ('Found a loose screw.', 'Hold still, this will not take long.'), ('That goes on the bill.', 'Watch the tools!'), ('Shift is over.', 'Send me the invoice.'), 'Fixing a problem.', 'Done. Next job.'),
    (SEAN, '[calm, gruff]', ('I saw you a minute ago.', 'Easy now. No sudden moves.'), ('Good shot, that.', 'Just a scratch.'), ('Well hunted.', 'Back to the cabin, then.'), 'Breathe out, and...', 'Clean.'),
    (ROGER, '[cheerful, confused]', ('Excuse me, is this the tour?', 'Oh! Are you with the group?'), ('That was not in the brochure!', 'Ouch, my camera!'), ('Best holiday ever, honestly.', 'I want a refund.'), 'Say cheese!', 'What a souvenir!'),
    (GEORGE, '[old, polite, dignified]', ('Ah, good afternoon. On guard.', 'Do forgive me, young friend.'), ('How very rude.', 'My good coat!'), ('Splendid game. Splendid.', 'Time for tea, I suppose.'), 'With all due respect!', 'Elementary.'),
    (MATILDA, '[elderly woman, sweet, sly]', ('Hello, dear. Bad luck.', 'Come to grandma.'), ('Mind your manners!', 'I have knitted worse.'), ('My knees gave up first.', 'Well played, dear.'), 'This is for your own good!', 'Somebody should call your mother.'),
    (RIVER, '[hurried, quick]', ('Special delivery!', 'You are on my route!'), ('Fragile! It says fragile!', 'No time for this!'), ('Return to sender...', 'Late again...'), 'Sign here!', 'Delivered.'),
    (DANIEL, '[arrogant, smooth]', ('I will buy you out.', 'You are a bad investment.'), ('Do you know what this suit costs?', 'My lawyers will hear of this.'), ('The market... crashed.', 'I demand a recount.'), 'Hostile takeover!', 'Profit.'),
    (LAURA, '[excited, like a live stream]', ('Chat, we have a visitor!', 'Oh, this is going to be a great clip!'), ('Did you see that, chat?', 'Clip that! Ow!'), ('Good game, everyone. Like and share.', 'And we are offline...'), 'Watch this one!', 'New high score!'),
    (CHRIS, '[warm, loud, like a cook]', ('Order up!', 'Somebody is hungry for trouble!'), ('Hot, hot, hot!', 'Not the apron!'), ('Kitchen is closed.', 'I left the oven on...'), 'Extra spicy!', 'Well done. Very well done.'),
    (LILY, '[caring, calm]', ('This will only sting a little.', 'You should lie down.'), ('I know how to treat that.', 'Bandage. I need a bandage.'), ('Doctor... I need a break.', 'See you at the ward.'), 'Take two of these!', 'Rest now.'),
)
SPEECH.update({f'R{who}_{moment}{k}': (voice, PERSON, f'{how} {text}') for who, (voice, how, seen, hurt, down, fire, won) in enumerate(PEOPLE)
               for moment, texts in (('Seen', seen), ('Hurt', hurt), ('Down', down), ('Fire', (fire,)), ('Won', (won,))) for k, text in enumerate(texts, 1)})
# Everybody in the streets reacts with a voice of their own: a fright (Fear), hit (Hurt), out of it (Down), something burst or a wall fell (Boom), and a word when
# the player passes (Pass). The groups are <Voice><W or M><Moment>, the voices those of FOLK.
STREET = {
    'N_CitizenW': (LAUREN, '', ('Not here! Please, not here!', 'Everybody, get down!'), ('Ow! What was that for?', 'Ah! My arm!'), 'I think... I need to sit down.', 'Did that wall just fall down?', ('Morning!', 'Nice jacket.')),
    'N_CitizenM': (ERIC, '', ('Not again! I just moved here!', 'Take cover!'), ('Agh! Are you crazy?', 'Ow! Easy!'), 'Oh... that is not good.', 'What was that? An earthquake?', ('Hey there.', 'Busy day, huh?')),
    'N_JoggerW': (JESSICA, 'out of breath, ', ('Okay, now I really run!', 'New record! New record!'), ('Ow! My knee!', 'Hey! I am in training!'), 'Out... of breath...', 'Whoa! Was that the starting gun?', ('On your left!', 'Good pace!')),
    'N_JoggerM': (LIAM, 'out of breath, ', ('Sprint! Sprint! Sprint!', 'Wrong street, wrong street!'), ('Argh! Cramp! No, worse!', 'Dude! Ow!'), 'Cooling down... now.', 'That was loud!', ('Morning, champ!', 'Coming by!')),
    'N_TouristW': (LAURA, '', ('This was not in the travel guide!', 'Where is the exit of this city?'), ('Ouch! I am only visiting!', 'Ah! My photo arm!'), 'Tell them... I saw the towers.', 'Is that part of the show?', ('What a lovely city!', 'Hello! Are you from here?')),
    'N_TouristM': (ROGER, '', ('Back to the bus! Back to the bus!', 'Which way is the hotel?'), ('Ow! I want my money back!', 'Agh! Who does that?'), 'One star... only one star.', 'Good grief, the building!', ('Good day to you!', 'Left at the clock, they said.')),
    'N_WorkerW': (LAUREN, 'rough, ', ('Everybody off the site!', 'Drop the tools and run!'), ('Ow! That is why we wear helmets!', 'Ah! Safety first, please!'), 'That is it... break time.', 'I painted that wall yesterday!', ('Watch your head.', 'Long day, huh?')),
    'N_WorkerM': (ADAM, 'rough, ', ('Clear the area! Move!', 'They do not pay me for this!'), ('Argh! My good shoulder!', 'Hey! Watch it!'), 'I am... on the clock.', 'Who is going to fix that? Me. Of course.', ('Mind the gap.', 'Morning, boss.')),
    'N_ElderW': (MATILDA, 'elderly woman, frail, ', ('Oh my goodness! Help!', 'Young people and their noise!'), ('Ow! Shame on you!', 'Oh! My poor hip!'), 'Oh dear... oh dear.', 'Heavens! My ears!', ('Good day, dear.', 'Stand up straight, dear.')),
    'N_ElderM': (GEORGE, 'elderly man, ', ('Run? At my age?', 'This is an outrage!'), ('Ow! I say!', 'Oof! My back!'), 'Ah... just a little nap.', 'That took me back forty years.', ('Good day.', 'Fine weather for a walk.')),
    'N_CourierW': (RIVER, 'hurried, ', ('Nope! Not paid enough!', 'New route! New route!'), ('Ow! Mind the parcels!', 'Hey! That is my delivery arm!'), 'Parcel... undeliverable.', 'Please tell me that was not my bike!', ('Beep beep!', 'Behind schedule, sorry!')),
    'N_CourierM': (HARRY, 'hurried, ', ('Abort delivery! Abort!', 'Go, go, other street!'), ('Argh! Fragile goods here!', 'Ow! Seriously?'), 'Leave it... at the door.', 'What was in that parcel?', ('Make way, make way!', 'Cheers, mate.')),
    'N_OfficeW': (MATILDA, 'businesslike, ', ('I am calling security!', 'Cancel my two o\'clock!'), ('Ow! You will hear from my lawyer!', 'Ah! This blouse is new!'), 'Put me... on hold.', 'That is going to cost somebody.', ('Excuse me.', 'I am late, sorry.')),
    'N_OfficeM': (DANIEL, 'businesslike, ', ('Meeting is over! Run!', 'I do not have time for this!'), ('Argh! Do you know who I am?', 'Ow! My suit!'), 'Clear... my calendar.', 'There goes the property value.', ('Good morning.', 'Yes, yes, I am on my way.')),
    'N_BuskerM': (CALLUM, '', ('Concert is over, folks!', 'Save the guitar!'), ('Ow! Everybody is a critic!', 'Agh! Not the hands!'), 'Last song... of the night.', 'That was not in the rhythm!', ('Evening, friend.', 'Sing along if you know it!')),
}
SPEECH.update({f'{who}{moment}{k}': (voice, PERSON, f'[{how}{mood}] {text}') for who, (voice, how, fear, hurt, down, boom, passing) in STREET.items() for moment, mood, texts in (
    ('Fear', 'scared, shouting', fear), ('Hurt', 'in pain, shocked', hurt), ('Down', 'weak, dazed', (down,)), ('Boom', 'shocked, shouting', (boom,)), ('Pass', 'friendly, in passing', passing)) for k, text in enumerate(texts, 1)})
# The keepers: the same, and what they say when a wall of their own house falls (Wall).
COUNTER = {
    'K_Shop': (BELLA, ('Please! Take the jackets, take them all!', 'Not in my shop! Please!'), ('Ow! I just fold shirts!', 'Ah! What did I do?'), 'We are... closed.', 'My shop window! My wall! Who pays for that?'),
    'K_Cafe': (CHRIS, ('Everybody behind the counter!', 'Easy! The coffee is on the house!'), ('Ow! Hot, hot!', 'Hey! I make your coffee!'), 'Somebody... turn off the machine.', 'I wanted a bigger window, but not like this!'),
    'K_Lobby': (ALICE, ('Security! Security, please!', 'This is highly irregular!'), ('Ah! That will be in the report.', 'Ow! How dare you!'), 'Please... leave a message.', 'That wall was under contract!'),
    'K_Store': (SEAN, ('Whoa! Put that thing down!', 'Not in my store, friend!'), ('Argh! That comes out of your change!', 'Ow! You will pay for that!'), 'Should have... retired.', 'My wall! I have bricks in aisle three, you know!'),
    'K_Hospital': (LILY, ('This is a hospital! Please!', 'Stay away from the patients!'), ('Ow! I am the one who helps you!', 'Ah! Careful!'), 'Nurse... I need a nurse.', 'We have patients behind that wall!'),
    'K_Station': (BRIAN, ('Officer needs assistance! At the desk!', 'You do this here? In a police station?'), ('Argh! That is another charge!', 'Ow! You are making it worse!'), 'Write... that down.', 'That wall belongs to the city!'),
}
SPEECH.update({f'{who}{moment}{k}': (voice, PERSON, f'[{mood}] {text}') for who, (voice, fear, hurt, down, wall) in COUNTER.items() for moment, mood, texts in (
    ('Fear', 'scared, shouting', fear), ('Hurt', 'in pain, shocked', hurt), ('Down', 'weak, dazed', (down,)), ('Wall', 'shocked, upset', (wall,))) for k, text in enumerate(texts, 1)})
SPEECH.update({name: (voice, PERSON, text) for name, voice, text in (
    ('P_GotW2', MATILDA, '[firm] It is over. Hands behind your back.'), ('P_FireM2', ADAM, '[shouting] Shots fired! Take cover!'),
    ('P_HurtM1', ADAM, '[in pain, shouting] I am hit!'), ('P_HurtM2', ADAM, '[in pain, through the teeth] Argh! Keep going!'),
    ('P_HurtW1', MATILDA, '[in pain] Agh! I am okay!'), ('P_HurtW2', MATILDA, '[in pain, shouting] They got my vest!'),
    ('P_DownM1', ADAM, '[weak, into the radio] Officer... down.'), ('P_DownW1', MATILDA, '[weak, into the radio] Need... a medic.'),
    ('P_BoomM1', ADAM, '[shouting, shocked] Explosives! Fall back!'), ('P_BoomW1', MATILDA, '[shouting] They are blowing up walls! Stay sharp!'),
    ('P_ChatM1', ADAM, '[calm, into the radio] All quiet on this block.'), ('P_ChatM2', ADAM, '[calm, a warning] Evening. Stay out of trouble.'), ('P_ChatM3', ADAM, '[bored] Twelve hours, and not one donut.'),
    ('P_ChatW1', MATILDA, '[calm, into the radio] Unit seven, nothing to report.'), ('P_ChatW2', MATILDA, '[friendly, firm] Keep that torch where I can see it.'), ('P_ChatW3', MATILDA, '[calm] Move along, please.'))})
SPEECH.update({f'{who}_{moment}{k}': (voice, PERSON, text) for who, voice in (('H', EMBER), ('HM', MAN)) for moment, texts in dict(
    Throw=('[shouting] Grenade out!', '[shouting] Heads down!', '[cocky] Catch!'), Break=('[satisfied] New door.', '[amused] Sorry, Wick. That was a wall.', '[determined] Straight through.'),
    Reload=('[under the breath] Reloading.', '[under the breath, tense] Come on, come on.')).items() for k, text in enumerate(texts, 1)})
SPEECH['B_Found'] = (EMBER, MACHINE, '[flat, cold] Disguise rejected. Engage.')
SPEECH.update({f'{group}{k}': (voice, PERSON, text) for group, (voice, *texts) in FOLK.items() for k, text in enumerate(texts, 1)})
# The people of the campaign THE SEVENTH FLOOR (TTTalkLogic.h). The machine in the coat and the old guard have the voice of the player, the guard forty years older.
OLD = 'asetrate=44100*0.9,aresample=44100,highpass=f=150,lowpass=f=6500,aecho=0.8:0.6:17|37:0.3|0.18,acompressor=threshold=-20dB:ratio=3'
SPEECH.update({name: (voice, sound, text) for name, voice, sound, text in (
    ('T_Rosa1a', LILY, PERSON, '[elderly woman, surprised, warm] ' 'Oh! So it is you. I heard steps above me all night. Up and down, up and down. Tea?'),
    ('T_Rosa1b', LILY, PERSON, '[elderly woman, gentle, a little worried] ' 'Just before seven. You carried a light, child, and you were crying. I did not want to ask.'),
    ('T_Rosa1c', LILY, PERSON, '[elderly woman, thoughtful, soft] ' 'Nobody. It has been empty for as long as I can remember. That is not very long, I am afraid.'),
    ('T_Rosa1d', LILY, PERSON, '[elderly woman, warm, teasing] ' 'Then take this with you. And tie your laces, or you will fall down seven floors.'),
    ('T_Rosa1e', LILY, PERSON, '[elderly woman, quiet, smiling] ' 'Rosa. I would ask for yours, but I have a feeling that I know it.'),
    ('T_Sam1', BRIAN, PERSON, '[tired, dry] ' 'The house with the seventh floor? I only do the nights. And this night has not ended yet.'),
    ('T_Sam2', BRIAN, PERSON, '[dry, confiding] ' 'At seven. You said good evening, and you paid me to forget it. I forgot to forget it.'),
    ('T_Sam3', BRIAN, PERSON, '[reading aloud, then friendly] ' 'Seven past seven, one name: yours. And you locked the door from the inside. Here, keep the page.'),
    ('T_Sam4', BRIAN, PERSON, '[low, confiding] ' 'An old man with oil on his fingers. He carried a clock up. He did not want to be in the book.'),
    ('T_Ida1', ALICE, PERSON, '[whispering, scared] ' 'Are they gone? I have been lying behind my tomatoes since seven past seven.'),
    ('T_Ida2', ALICE, PERSON, '[whispering, amazed] ' 'They watched that window over there, on the seventh floor. Not like guards. Like birds at a nest.'),
    ('T_Ida3', ALICE, PERSON, '[whispering, thoughtful] ' 'Somebody old, with hands of metal. They closed that door as if a child was asleep behind it.'),
    ('T_Ida4', ALICE, PERSON, '[whispering, slow] ' 'Only this: one more minute. The rest was wind.'),
    ('T_Joris1', SEAN, PERSON, '[old man, gruff, dry] ' 'You are late. No, wait. Nobody is late any more. My bell has not moved since seven past seven.'),
    ('T_Joris2', SEAN, PERSON, '[old man, surprised, amused] ' 'You do! You came last night at seven and paid for forty years, in cash. Have you forgotten that?'),
    ('T_Joris3', SEAN, PERSON, '[old man, low, serious] ' 'Somebody takes the hours out of the city and pours them into one room. And that room has a leak.'),
    ('T_Joris4', SEAN, PERSON, '[old man, slow, serious] ' 'To keep something. Or to forget something. People do not pay so much for anything else. Which one is it?'),
    ('T_Joris5', SEAN, PERSON, '[old man, warm, gruff] ' 'Then hold it tight, and look at it now and then. Most people only hold it tight.'),
    ('T_Joris6', SEAN, PERSON, '[old man, quiet, gruff] ' 'That has worked, it seems. Are you happier now? No. I thought so.'),
    ('T_Rosa2a', LILY, PERSON, '[elderly woman, pleased, amused] ' 'There you are again. Yesterday I had canals, and before that a park. My view changes more often than my curtains.'),
    ('T_Rosa2b', LILY, PERSON, '[elderly woman, soft, wistful] ' 'I remember the tea. It is always hot, child. I have not finished one cup since seven.'),
    ('T_Rosa2c', LILY, PERSON, '[elderly woman, tender, remembering] ' 'I sang it for somebody who was afraid of the dark. The light had to stay on. One more minute, they said.'),
    ('T_Rosa2d', LILY, PERSON, '[elderly woman, gentle, sad] ' 'An old one, all made of iron. Holds my hand and says nothing. I think that they are very tired.'),
    ('T_Rosa2e', LILY, PERSON, '[elderly woman, warm, resigned] ' 'I tried the door once. It is seven past seven out there, too. You go, child. I keep the kettle warm.'),
    ('T_Lind1', MATILDA, PERSON, '[curious, focused] ' 'You fight like somebody who has done all this before. Come, look through here. What do you see?'),
    ('T_Lind2', MATILDA, PERSON, '[fascinated] ' 'It is in every city that I look at. One room that stands in eleven places at once.'),
    ('T_Lind3', MATILDA, PERSON, '[puzzled, slow] ' 'From that room. And it is no order, really. It is one sentence: keep the minute. Keep the minute.'),
    ('T_Lind4', MATILDA, PERSON, '[quiet, curious] ' 'The clock in there stands one minute before something. I would ask what happens at eight past seven.'),
    ('T_Coat1', EMBER, MACHINE, '[gentle, puzzled] ' 'Please do not be afraid. I was cold. Machines are not cold. Explain that to me.'),
    ('T_Coat2', EMBER, MACHINE, '[calm, plain] ' 'You built us. You gave us what you had: a voice, and one order. Keep the minute.'),
    ('T_Coat3', EMBER, MACHINE, '[soft, almost happy] ' 'I have kept the same minute nine million times. It is a kind one. There is tea in it.'),
    ('T_Coat4', EMBER, MACHINE, '[slow, sad] ' 'Hers. The sixth floor. At eight past seven she falls asleep and does not wake up. So it never gets eight past seven.'),
    ('T_Coat5', EMBER, MACHINE, '[quiet, hopeful] ' 'Home. I will look that word up. When you climb the last roof, I will leave a door open.'),
    ('T_Coat6', EMBER, MACHINE, '[soft, at peace] ' 'That is all right. I would only have liked to see the end of the minute. Good night.'),
    ('T_Vera1', BELLA, PERSON, '[cool, surprised] ' 'The plans? But you signed them. You stood right there and said that the price does not matter.'),
    ('T_Vera2', BELLA, PERSON, '[precise, businesslike] ' 'A room that nobody finds, in eleven cities. And below it a flat where it is always seven past seven.'),
    ('T_Vera3', BELLA, PERSON, '[quiet, remembering] ' 'The man from the clock tower. He cried. He said, the whole city will be late. And you said, then let it be late.'),
    ('T_Vera4', BELLA, PERSON, '[plain, serious] ' 'Every hour that your friend has lost. The machines fetch them for that room. They are no thieves. They are your staff.'),
    ('T_Vera5', BELLA, PERSON, '[gentle, serious] ' 'Your mother. You asked him to make you forget it, because you could not have left her otherwise.'),
    ('T_Vera6', BELLA, PERSON, '[warm, encouraging] ' 'The door opens from the inside, with five hours in your hand. Take the plans. And finish that cup of tea with her.'),
    ('T_Rosa3a', LILY, PERSON, '[elderly woman, tender, happy] ' 'There you are, my child. You see, I know who you are now. It came back with the hours.'),
    ('T_Rosa3b', LILY, PERSON, '[elderly woman, tender, comforting] ' 'Don\'t cry. You did that all night long. Sit down. The tea is still hot.'),
    ('T_Rosa3c', LILY, PERSON, '[elderly woman, smiling, close to tears] ' 'My heart did. The head came later. You still tie your laces with my knot.'),
    ('T_Rosa3d', LILY, PERSON, '[elderly woman, tired, loving] ' 'For ever is a long time for one cup of tea, child. I have been tired since seven.'),
    ('T_Rosa3e', LILY, PERSON, '[elderly woman, calm, loving, sure] ' 'I want to finish my tea. And then I want you to go out there and be late for something.'),
    ('T_Rosa3f', LILY, PERSON, '[elderly woman, very tender, slow] ' 'You do not let go. You take it with you, and it gets lighter on the way. I know that. I had a mother, too.'),
    ('T_Rosa4a', LILY, PERSON, '[elderly woman, happy, warm] ' 'There you are. And you have brought somebody. Come in, all of you. The tea is still hot. This time I will finish it.'),
    ('T_Rosa4b', LILY, PERSON, '[elderly woman, gentle, amused] ' 'Of eight past seven? No. Only that you would stay up here with me for ever, and never be late for anything.'),
    ('T_Rosa4c', LILY, PERSON, '[elderly woman, tender, smiling] ' 'You stopped a whole city because you did not want to say good night. That is not a fault, child. It is only very loud.'),
    ('T_Rosa4d', LILY, PERSON, '[elderly woman, quiet, tired, warm] ' 'I know. Give me your hand. And you, the iron one, give me yours. So. Now tell me what time it is.'),
    ('T_Rosa4e', LILY, PERSON, '[elderly woman, very soft, sleepy] ' 'Then let it get later. Good night, child. You may leave the light on.'),
    ('T_Rosa5a', LILY, PERSON, '[elderly woman, a little out of breath, cheeky] ' 'You asked me to come with you. So I put on my shoes and came up here. Only the view, I told myself. I am a bad liar, too.'),
    ('T_Elder1', EMBER, OLD, '[elderly, frail, tired, proud] ' 'Forty years in that maze, little flame. For one minute with her. Was it worth it? Yes. Every time.'),
    ('T_Elder2', EMBER, OLD, '[elderly, frail, quiet, ashamed] ' 'I know. She tells me every time, and I pretend not to hear it.'),
    ('T_Elder3', EMBER, OLD, '[elderly, frail, tired, bitter smile] ' 'My hands are iron, and they still shake when she pours the tea. Does that answer it?'),
    ('T_Elder4', EMBER, OLD, '[elderly, frail, solemn] ' 'So. You bring the hours, and I hold the door. What shall we do with them?'),
    ('T_Elder5', EMBER, OLD, '[elderly, frail, moved, slow] ' 'Together. I never thought of that. I always went down there alone.'),
    ('T_Elder6', EMBER, OLD, '[elderly, frail, amazed, moved] ' 'An hour. A whole one. The city will be late, and nobody will ever know why.'),
)})
SPEECH.update({name + 'M': (MAN, *line[1:]) for name, line in [*SPEECH.items()] if name.startswith(('T_Coat', 'T_Elder'))})
# What people in the streets answer: what is new, the machines, the house with the seventh floor. The same words for a woman and a man.
ANSWERS = {
    'Citizen': ('[friendly] ' 'The stores have a new wick for those torches. It burns longer, they say.', '[warning, serious] ' 'They look up now. If you shoot from a window, do not stay at that window.', '[amazed, quiet] ' 'My cousin took a cake up there. It was seven past seven. When she came down again, it still was.'),
    'Tourist': ('[cheerful] ' 'There is music at the parks. And some people in the street pay you for a little help.', '[scared, amused] ' 'One of them carried a big shield! I walked around it. It did not turn very fast.', '[puzzled] ' 'It is not in my guide. But I have a picture of that window, from four different cities.'),
    'Worker': ('[gruff, proud] ' 'Walls break now, if you hit them hard enough. I know it, because I am the one who mends them.', '[dry] ' 'One of them mends the others. If I had to pull one plug, I would pull that one.', '[suspicious] ' 'We never got a plan for that floor. The lift does not stop there, and the water bill is zero.'),
    'Elder': ('[warm, frail] ' 'When it gets loud, dear, get down behind something. That is how I got so old.', '[frail, amused] ' 'They were polite once, those machines. One of them used to carry my shopping.', '[frail, kind] ' 'Somebody with a light moved in there. And below lives a nice lady. She makes tea at seven.'),
    'Office': ('[businesslike] ' 'The police station sells better vests now. Tax deductible, I suppose.', '[annoyed] ' 'They steal hours, not money. I have checked it. My whole Tuesday is gone.', '[puzzled, cool] ' 'Rented for forty years, and paid in advance. I have never seen a contract like that.'),
    'Busker': ('[dreamy, friendly] ' 'In other cities they play other songs. Go and listen. The world is bigger than this park.', '[quiet, sure] ' 'They stop when I play the slow one. I swear that they listen.', '[quiet, dreamy] ' 'At seven past seven somebody up there opens the window and hums along.'),
}
SPEECH.update({f'{group}Ask{k}': (voice, PERSON, text) for group, (voice, *_) in FOLK.items() for k, text in enumerate(ANSWERS.get(group[2:-1], ()) if group.startswith('N_') else (), 1)})
# The scripts of everybody (TTScriptLogic.h, where the words are): a story in two parts and a word for those who know it. Here is only how they say it.
SCRIPT = open(os.path.join(ROOT, 'Source', 'TimeTorch', 'TTScriptLogic.h'), encoding='utf8').read()
STORY_TONES = {
    'N_CitizenW': ('[friendly]', '[thoughtful]', '[smiling]'), 'N_CitizenM': ('[friendly, amused]', '[warm]', '[amused]'),
    'N_JoggerW': ('[out of breath, quick]', '[out of breath, unsure]', '[out of breath, happy]'), 'N_JoggerM': ('[out of breath]', '[out of breath, proud]', '[out of breath, happy]'),
    'N_TouristW': ('[cheerful, counting]', '[puzzled]', '[cheerful]'), 'N_TouristM': ('[proud]', '[quiet, amazed]', '[amused]'),
    'N_WorkerW': ('[practical]', '[softer]', '[dry]'), 'N_WorkerM': ('[gruff]', '[gruff, quiet]', '[gruff, friendly]'),
    'N_ElderW': ('[elderly woman, frail, warm]', '[elderly woman, frail, dreamy]', '[elderly woman, warm]'), 'N_ElderM': ('[elderly man, slow]', '[elderly man, amused]', '[elderly man, strict, amused]'),
    'N_CourierW': ('[hurried]', '[quiet, curious]', '[hurried]'), 'N_CourierM': ('[hurried, proud]', '[surprised, slowing down, then hurried]', '[hurried, happy]'),
    'N_OfficeW': ('[businesslike]', '[quiet, sad]', '[cool, then kind]'), 'N_OfficeM': ('[proud]', '[delighted, then embarrassed]', '[resigned]'),
    'N_BuskerM': ('[mysterious, friendly]', '[quiet, dreamy]', '[friendly]'),
    'K_Shop': ('[friendly]', '[dreamy]', '[amused]'), 'K_Cafe': ('[warm]', '[quiet, amazed]', '[warm]'), 'K_Lobby': ('[cool, polite]', '[dry, proud]', '[cool, amused]'),
    'K_Store': ('[gruff]', '[gruff, chuckling]', '[gruff]'), 'K_Hospital': ('[calm]', '[gentle, urgent at the end]', '[gentle]'), 'K_Station': ('[calm, tired]', '[quiet, dreamy]', '[calm]'),
    'P_W': ('[calm, low voice]', '[quiet, remembering]', '[dry]'), 'P_M': ('[friendly, bored]', '[warm, proud]', '[amused]'),
}
for group, _, first, _, second, again in re.findall(r'\{"([NKP]_\w+)", "([^"]+)", "([^"]+)", "([^"]+)",\s*"([^"]+)", "([^"]+)"\}', SCRIPT):
    voice = MATILDA if group == 'P_W' else ADAM if group == 'P_M' else FOLK[group if group in FOLK else group + 'Hi'][0]
    SPEECH.update({f'{group}Who{k}': (voice, PERSON, f'{how} {text}') for k, (how, text) in enumerate(zip(STORY_TONES[group], (first, second, again)), 1)})
# The first words of the people of a battle royale, and what machines say to each other: TalkA<number> asks, TalkB<number> answers.
SPEECH.update({f'R{who}_Intro1': (PEOPLE[who][0], PERSON, f'{PEOPLE[who][1]} {text}') for who, text in enumerate(re.findall(r'"([^"]+)"', re.search(r'IntroOf.*?\{(.*?)\};', SCRIPT.replace('IntroOf(int Who)\n\t{', 'IntroOf'), re.S).group(1)))})
for k, (one, other, says, answer) in enumerate(re.findall(r'\{(\d), (\d), "([^"]+)", "([^"]+)"\}', SCRIPT), 1):
    for kind, part, text in ((one, 'A', says), (other, 'B', answer)):
        voice, treat, _ = SPEECH[('B_', 'BS_', 'BR_', 'BK_', 'BG_')[int(kind)] + 'Idle1']
        SPEECH[f"{('B_', 'BS_', 'BR_', 'BK_', 'BG_')[int(kind)]}Talk{part}{k}"] = (voice, treat, f'[calm, flat] {text}')
# The machines have the voice of the player: with a man as the player it is the voice of a man (BM_).
SPEECH.update({'BM' + name[1:]: (MAN, *line[1:]) for name, line in [*SPEECH.items()] if name.startswith('B_')})


# With the usual seed the model says some words of these twice.
SEEDS = {'N_JoggerMPass1': 7, 'BR_Wall1': 11, 'BR_Wall2': 11, 'N_JoggerMHurt2': 11, 'P_DownM1': 11, 'P_DownW1': 11, 'N_ElderMFear1': 42, 'N_ElderWHurt1': 42, 'N_ElderWPass1': 42,
         'N_ElderMHurt1': 314, 'N_ElderMHurt2': 314, 'N_ElderMPass2': 314, 'N_ElderWBoom1': 314, 'N_ElderWFear2': 314, 'T_Rosa4e': 42, 'T_Rosa5a': 42}


def order(name):
    if name in SPEECH:
        voice, _, text = SPEECH[name]
        path, body = f'text-to-speech/{voice}?output_format=mp3_44100_128', {'text': text, 'model_id': 'eleven_v4', 'seed': SEEDS.get(name, 2026)}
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
    _, keep, peak, loop, _ = (0, 0, MUSIC[name][1], True, '') if music else (0, 14 if name.startswith(('E_', 'T_')) or 'Ask' in name or 'Who' in name else 6 if '_Say' in name or '_Talk' in name or '_Intro' in name else 4, .8, False, '') if speech else EFFECTS[name]
    treat = SPEECH[name][1] if speech else ','.join([*([f'highpass=f={CLEAR[name]}'] * 3 if name in CLEAR else []), *([DISTANT[name]] if name in DISTANT else [])])
    data = subprocess.run(['ffmpeg', '-v', 'error', '-i', raw(name), *(['-af', treat] if treat else []), '-f', 'f32le', '-ar', str(rate), '-ac', str(channels), '-'], check=True, capture_output=True).stdout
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
        if name in FIRM:
            top = max(map(abs, x))
            x = array.array('f', (math.tanh(2.6 * v / top) for v in x))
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
    for name in names if args.cut or args.only else missing:   # what is there already stays as it is
        if os.path.exists(raw(name)):
            print(cut(name), flush=True)


if __name__ == '__main__':
    main()
