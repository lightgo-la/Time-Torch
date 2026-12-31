# Time Torch

**Burn a little time. Bring the coin home.**

A third-person city heist in Unreal Engine 5 (C++). The Hourglass Crew slips in from some other year, steals a
Bitcoin and locks it in a maze that never stays the same, guarded by machines. You carry the Time Torch: while it burns, the world slows
to a third and you hardly do. Get in, get the coin, get out, and beat the clock on 25 difficulty levels.

![JetBrains Rider](https://img.shields.io/badge/JetBrains_Rider-000000.svg?style=for-the-badge&logo=rider&logoColor=white)
![JetBrains Air](https://img.shields.io/badge/JetBrains_Air-000000.svg?style=for-the-badge&logo=jetbrains&logoColor=white)
![Claude Opus 5.6](https://img.shields.io/badge/Claude_Opus_5.6-D97706.svg?style=for-the-badge&logo=anthropic&logoColor=white)
![ElevenLabs AI](https://img.shields.io/badge/ElevenLabs_AI-111827.svg?style=for-the-badge&logo=elevenlabs&logoColor=white)

**[Play in the browser](https://lightgo-la.github.io/Time-Torch/play/)** | **[Website](https://lightgo-la.github.io/Time-Torch/)** | **[Download for Windows, Mac or Ubuntu](https://github.com/lightgo-la/Time-Torch/releases/latest)**


![In cover behind a low barrier in the steel maze: the player rises and aims down the corridor.](docs/img/gameplay.jpg)

▶️ Watch the Demo Video: https://youtu.be/kKTn01BvBHQ

**On this page:** [What it is](#what-makes-it-worth-one-more-run) · [Story](#a-story-campaign-the-seventh-floor) · [Thirteen cities](#thirteen-cities-up-to-mars) · [Fights](#fights) · [Controls](#controls) · [Run it](#run-it) · [How AI was used](#how-ai-was-used) · [Tests](#tests) · [Licences](#assets-and-licences)

**Developer:** [lightgo-la](https://github.com/lightgo-la). Made for the [Ultimate AI Game Hackathon](https://starfieldlabs.ai/ai-hackathons/ultimate-ai-game-hackathon), held online by Starfield Labs
(before: lablab.ai) with ElevenLabs as a partner, from 30 November 2026 to 31 January 2027. One developer directed one AI agent.

## What makes it worth one more run

All pictures on this page are from the Windows edition, photographed by its automatic tests while the game was running. Only the names on the sheets were added.

### The torch, the maze and the clock

| ![The torch burns at a crossing in the evening: golden light around the player, and the world has slowed down.](docs/img/torch.jpg) | ![The gate of the maze: a long corridor between riveted walls of steel.](docs/img/gate.jpg) |
|---|---|
| The torch burns, and the world slows to a third | Through the gate, into a maze nobody has seen before |

- **The torch works on the clock as well.** The vault clock counts *world* time, so every second spent in torch light
  is worth about two. It burns for 5 seconds and then has to refill: when to light it is the whole game.
- **The maze is new every time**, and so are the posts of its guard machines. Vault after vault there are more of them.
  A beam of light and a marker show where the box is; the way through the walls is yours to find.
- **Every vault asks for something else**: find the coin, find two key cards first, get out before the gate closes, put a coin
  together from three pieces, and at last a key card and a closing gate together.
- **A rank for every vault** (C to S). Going down rewinds you to the gate of the same maze, but costs the S.
- **25 levels**: five tiers (Beginner, Normal, Hard, Very Hard, Master) of five steps. Every step has a larger maze, from 13 x 13
  to 61 x 61 cells, and more machines that are also bigger, tougher and faster, while you have less health yourself: from 200 on Beginner 1 to 130 on Master 5. From Hard on they share what they see and cut off your way;
  from Very Hard on they close in while they shoot. There a machine you have switched off stays off when the torch rewinds you, and the others keep their damage;
  on the lower levels this starts with the third try.

| Tier | Maze | Machines, first vault to ninth | Size of the machines | Vault guards |
|---|---|---|---|---|
| Beginner 1-5 | 13 x 13 to 21 x 21 | 3-6 to 5-9 | 92 to 98% of a person | 1 |
| Normal 1-5 | 23 x 23 to 31 x 31 | 6-10 to 12-18 | 100 to 111% | 1 |
| Hard 1-5 | 33 x 33 to 41 x 41 | 13-20 to 22-31 | 114 to 125% | 1 |
| Very Hard 1-5 | 43 x 43 to 51 x 51 | 24-34 to 36-47 | 128 to 139% | 2 |
| Master 1-5 | 53 x 53 to 61 x 61 | 39-50 to 54-70 | 142 to 155% | 3 to 5 |

- **Every tier has its own walls**: a hedge maze for beginners, brick, mossy stone, riveted steel, and black obsidian with veins of gold for masters.
- **A map that remembers**: it shows your character from above, where you look and the corridors you have walked. The rest of the maze stays dark.

### A story campaign: THE SEVENTH FLOOR

| ![A machine has come up the stairs to the seventh floor and raises its arm.](docs/img/campaign_fight.jpg) | ![A talk with Rosa on the sixth floor; three answers to choose from.](docs/img/campaign_talk.jpg) |
|---|---|
| Somebody knocks from below | Rosa, sixth floor: what you say is remembered |

- **A story campaign, THE SEVENTH FLOOR**: five acts in five cities, one for each tier from Beginner to Master, with 25 scenes. You wake up on the seventh floor of a house. It is seven past seven, an hour is missing, and somebody knocks from below.
  Search rooms, hold a floor, pull time fuses, clear a roof, run before a house stops, and end every act in its vault. Nine people meet you, from the neighbour with her tea to a machine in a coat. What you say to them is remembered. After the last vault you go home to the neighbour once more, and what you told people on the way decides where the two of you meet, who else comes and how late it gets. There are two endings.
  Every scene has a star for a special way to play it, ten tapes with an unknown voice lie hidden in the houses, a case file collects what you know, and the last guard can turn back time as well as you can. Scenes you have seen can be played again.
- **Talk to people**: whoever waits for you or walks by has time for a talk with questions and answers of your choice, spoken by actors made with ElevenLabs. Keys 1 to 5, or the wheel and F; the city goes on meanwhile.
- **Twenty-three people with a name and a story**: ask "Who are you?" in the street, at a counter or of an officer on patrol. Whoever tells you theirs remembers you, and *Records > People of the city* keeps all of them, to be heard again. In a battle royale the rivals introduce themselves, and two machines on their rounds talk about you when they think they are alone.

### Thirteen cities, up to Mars

![Twelve pictures of twelve maps: a city by the sea, snow, a bay in the rain, a palm island, a desert, canals, cherry trees, an autumn park, docks, a forest, a town below a volcano, and Mars.](docs/img/maps.jpg)

- **Thirteen maps to choose from**: the city by the sea, a mountain town in the snow, a neon bay at night in the rain, a palm island, a desert town, a quarter with four canals, a hill of cherry blossom, towers around
  an autumn park, docks with cranes and containers, a village deep in the forest, a town below a volcano, a base on the Moon and a colony on Mars. Each has its own plan with squares, ponds, woods and streets for walkers only, its own houses, trees,
  light, weather and horizon, and its own music, air and voices made with ElevenLabs. All modes and levels work on all of them.
  There every building is part of a base: hulls of riveted plates with round windows, gates instead of shop doors, solar wings, tanks and greenhouses on the roofs, and inside panels, lines of light, beds, tables and plants of a space station.
  On the Moon and on Mars people wear space suits, machines and zombies need none, everybody jumps higher and falls slower, and buggies, rovers and ore haulers drive in the streets.
- **A rule for every map**: snow swallows noise, rain and night hide you, the desert lets the torch burn longer, embers refill it twice as fast, and on the Moon you jump more than twice as high. Thirteen cities, thirteen ways to play.

| ![A corner of the base on the Moon: white houses of riveted hulls with round windows under a black sky.](docs/img/moon.jpg) | ![A corner of the colony on Mars in dusty orange light.](docs/img/mars.jpg) |
|---|---|
| The Moon | Mars |

### A living city

- **A living city around it**: traffic that stops at red lights, pedestrians, seventeen kinds of vehicles to take and to dent, from a scooter and a motorcycle to a one-ton truck, a dump truck and a freight truck with a trailer that swings, suburbs, and police with
  three wanted levels. People and patrols are spread evenly over the map.

![Twelve of the seventeen kinds of vehicles, from a taxi, a motorcycle and a scooter to a dump truck, a freight truck, a tanker, a Moon buggy and an ore hauler.](docs/img/vehicles.jpg)

- **Every house is open**: all 202 houses of the first city and between 106 and 222 on every other map, also the hospital and the police station, can be climbed to the last floor: more than 2,000 floors, up to 34 in one tower, with
  doors that open by themselves and stairs from floor to floor. Shops, cafes, lobbies, offices, homes and storerooms are furnished, and ammo, medkits, clothes and cash lie inside, more of them upstairs and always some on the last floor. What you take stays away for some minutes. On harder levels there is less to find, in the battle royale more. Who is after you comes in as well.
- **Shops, and people with something to say**: somebody stands behind every counter and sells: clothes that you try on first, coffee that makes you faster, first aid, rounds, oil for the torch, a lawyer who
  calls the police off. The money comes from vaults, stopped robberies and switched off machines; it is part of the game and cannot be bought. Guests walk about on every floor, and joggers, tourists,
  couriers, workers and musicians in the streets. They answer when you talk to them, with a voice made with ElevenLabs for each, and every kind of house has its own music.

| ![Inside a cafe: red chairs and tables, lamps, a carpet, and the keeper behind the counter.](docs/img/cafe.jpg) | ![The player climbs the stairs of a house between iron rails.](docs/img/stairs.jpg) |
|---|---|
| Every house is open | Stairs up to the last floor |

- **Faces of their own**: nobody in the street looks like the next one. Age, skin, eyes, hair, beard, freckles and make-up differ, and people smile, frown, shout, flinch and blink. Machines show what they think on their visors, and each kind of zombie has its own face.

![Four pictures of faces: people of different age, hair and skin, machines with expressions on their visors, and zombies.](docs/img/faces.jpg)

- **A side quest that chance decides**: machines rob a shop, at any time, anywhere in the city, often on the way from one vault to the next, and each time with other machines.
  You are asked whether to help; say yes and you have two minutes to stop them together with the police. It refills health, torch and ammo, and they leave something to wear behind.
- **Six kinds of side jobs**: somebody in the street needs help, and a green mark shows where. Bring a parcel to an upper floor, take two pictures for a tourist, find a hidden transmitter by its beeping,
  ask witnesses which passer-by is a machine in disguise, stop four clock bombs, or bring a musician the lost pages of a song: with every page one more instrument joins in, and from then on the
  musicians of the city play it. Every job pays money for the shops, and those sell two things that last: a longer wick for the torch and a better vest.

### Fights

| ![The player stands on a roof and looks over the rim into the street.](docs/img/roof.jpg) | ![Through the telescope of the sniper rifle: a street far away, with the distance.](docs/img/scope.jpg) |
|---|---|
| Up to the roofs | The sniper rifle, five times closer |
| ![The player lies flat on the ground and aims.](docs/img/crawl.jpg) | ![The player has fired the bazooka: the rocket bursts down the street, and the wanted level is at three.](docs/img/bazooka.jpg) |
| Crouch, crawl and take cover | A bazooka, and three wanted levels for it |

- **They play like people**: machines, zombies and rivals have to find you before they can shoot, turn only as fast as a person, fall behind when you change direction, and their first shots go wide. An arm goes up before the blow, so you can step back.
  On Beginner they play as if it were their first day. With every level they see, aim and turn better, up to a tournament on Master 5: short bursts, loading behind a corner, waiting for each other before they come. A hit counts for more in return.
- **They come after you**: machines, zombies and rivals walk into the houses, rage there from floor to floor, look for you where they saw you last and leave through a window when that is shorter. On higher levels they look longer, aim ahead of you, step out of the line of fire and cut off your way; beginners meet simple ones. You hear who is near, also through the ceiling: machines have iron feet, zombies drag theirs, and rooms are smashed audibly.
- **They find the window you shoot from**: whoever is hit from a roof or an upper floor learns where it came from, sooner on higher levels, shoots back or takes cover, and comes into the house and up the stairs. The railings of the stairs are low enough to shoot over, or to jump across.
- **Seven special enemies, each with another answer**: a sniper whose beam shows where the shot will go, a grenadier who throws at whoever hides, a shield to walk around, a medic to find first; and among the zombies a screamer who calls the others, a spitter who stays away and a bloater who bursts.
- **Up to the roofs and out of the windows**: the stairs of every house lead to its roof. Look over the rim and shoot down, or lean out of any window on any floor; who shoots back can hit you there. Run at a window and jump, and you are outside through the breaking glass.
  From the second floor on a fall hurts, more with every floor, and nobody survives six; the screen tells you before you jump.
- **Crouch, crawl and take cover** (X, Z): crouched you are lower, slower, quieter and steadier, and hidden behind every desk, sill and barrier. Aim, and you rise for the shot. Flat on the ground a kerb is enough, hardly anybody notices you from far away, and the weapon lies still; but you only crawl. The machines hide behind the same barriers.
- **Windows are open to both sides**: you can shoot from the street into a room and out of a room into the street, and so can everybody else. The glass breaks.
- **Grenades and a bazooka** lie in houses, mazes and the battle royale. Hold the aim button and dots show the way of a grenade; it bounces, lies there for a moment and bursts. A rocket bursts where it hits. A wall that stands protects from both, a window does not, and your own ones hurt you as well.
- **A sniper rifle** with a telescope (key 7) lies in the same places, and every other store sells rounds for it. Taking aim opens the telescope: everything is five times closer, it shows the distance, and the shot goes exactly where the lines cross, up to 300 m. One shot is enough for most machines, but every round needs the bolt, from the hip it hardly hits, and the shot is heard further away than any other. On a touch screen, hold FIRE to look through it, drag to aim and let go to shoot.
- **Walls break**: every front of every house, on every floor, and every wall of a maze takes damage, shows cracks and falls, and you, the machines and everybody else can go through the hole. Every weapon has its own way with them:
  a grenade or a rocket makes a hole at once, the shotgun needs a few shots, the bullets of the two rifles go through one wall and hit, weaker, who stands behind it, and pistol and SMG only scratch for a long time.
  Hedges are the softest, obsidian is the hardest; corners stay. When time rewinds, the maze is whole again.

### Three ways to play the same cities

| ![A zombie strikes at the player in the dark city.](docs/img/zombies.jpg) | ![The menu with the battle royale chosen: a ring of light around the city.](docs/img/royale.jpg) |
|---|---|
| Zombies: the clock has stopped | Battle royale: up to 1500 rivals |

- **Three game modes**: the heist, and two more in the same cities, each on all 25 levels.
  - **Zombies**: the clock has stopped and the city has fallen asleep on its feet. A horde without weapons comes to noise and to the light of the torch.
  - **Battle royale**: you against 50 to 1500 rivals that also fight each other: machines, from a thousand on 500 zombies as well, and in the largest match 500 people – twelve characters with clothes, a weapon and a voice of their own. A ring of light closes, and the higher the level, the more cleverly they play. One life, no Time Torch: find better weapons, be the last one standing.
- **Explorer mode** without weapons, guard machines or police. Younger players always get it ([age rating](docs/AGE_RATING.md)).

### Your character, your things, your keys

| ![In the clothes shop: the player in front of the counter and the keeper behind it.](docs/img/shop.jpg) | ![The wardrobe: face, hair, skin, outfit and colours, and the player in a blue suit in the street.](docs/img/wardrobe.jpg) |
|---|---|
| Somebody behind every counter | The wardrobe |

- **You choose who carries the torch**: a woman or a man, with a name of your own (Latin or Korean letters). Your friend in the clock tower
  uses it in the subtitles, and the voices fit.
- **A wardrobe**: face, hair, skin, eight outfits, colours for clothes and weapons. Four outfits and three weapon colours are earned: vaults, ranks and the battle royale open them.
- **Clothes lie around**: 22 hats, glasses, scarves, bags, vests, gloves and shoes in the streets, in the vaults and on some machines. Walk over one to put it on, press G to put it down again.
- **A character window**: press C in the street or in the maze. The game waits, the player turns to you, and every item is one click: on, off, or on the ground. What is not found yet can be tried on.
- **A bag with room for some things**: first-aid kits, sandwiches, painkillers, coffee, vitamins and torch oil from the shops, the houses and the ground go into your bag when you do not need them at once.
  There is room for three of each kind, and for five with the backpack on. Press I to look at them, use them or put them down, and to choose a weapon; press H to patch yourself up in the middle of a fight. A battle royale begins with an empty bag.
- **Take a photo**: press V anywhere on foot, also in the maze or with the coin in your hands. A selfie, the whole body or the place around you, seven poses, and a stamp that proves it: vault, level, date and time. Your name is not on it.
- **Share a result**: after a vault or a battle royale, make a picture of it and open a post on X, Threads or Facebook with the text filled in. The game posts nothing by itself.
- **Records and 27 achievements**: what you did in all your games, how well you hit, and what is still open.
- **Your keys, your colours**: every action can have another key, and three filters help with red, green and blue weakness. What matters is never told by colour alone: marks on the map have shapes as well.

> **Flashing lights:** muzzle flashes and police lights can trigger seizures in people with photosensitive epilepsy.
> *Settings > Calm effects* switches both off and keeps the camera still when you shoot, are hit or crash.

## Controls

| | Keyboard and mouse | Gamepad |
|---|---|---|
| Walk, look | W A S D, mouse | Left stick, right stick |
| Run, jump | Shift, Space | Click left stick, A |
| Crouch, up again | X or left Ctrl | D-pad down |
| Lie down and crawl, up again | Z | hold D-pad down |
| Talk: choose an answer | 1-5, or mouse wheel and F | D-pad up, down, then A |
| **Time Torch** | **hold Q** | **hold B** |
| Get in / out of a car | F | Y |
| Drive | W S A D, Space: handbrake | RT, LT, left stick, A |
| Aim, fire | Right, left mouse button | LT, RT |
| Reload, weapon | R, 1-7 or mouse wheel | X, LB / RB |
| Side quest: yes, no | Y, N | D-pad up, down |
| Character: clothes and bags | C | View |
| Your items | I | View, then RB |
| Use a first-aid kit | H | D-pad up |
| Put down a clothing item | G | D-pad left |
| Take a photo | V | Click right stick |
| Share the last result | T | D-pad right |
| Menu | Esc or P | Start |

The first vault is a tutorial that teaches one thing at a time. After it come four more parts: THE CITY (houses, stairs, things, people, shops, your items, clothes, photos), WEAPONS, ZOMBIES and BATTLE ROYALE. A step ends when you have really done it, and a pale blue marker shows where. TUTORIAL in the title and pause menus begins any part again; every part pays $50 for the shops once. It can be skipped in the pause menu.

## Run it

**In the browser:** <https://lightgo-la.github.io/Time-Torch/play/>. The browser edition (`site/play`) has the same game: the open city with cars, people and police,
all 25 levels, the three game modes, the five kinds of vaults, the side jobs, armed guard machines and the torch. It is a separate program in plain JavaScript and WebGL 2 with no library
and nothing from Unreal Engine; its only picture files are the five wall surfaces and what is drawn (signs, posters, icons). Its picture is simpler than the one of the Windows version, but it has soft shadows, lit clouds and sun rays, wet streets that mirror windows and signals, blades of grass in the wind and an eye that gets used to the dark; on a slow graphics card it leaves these out by itself. It needs a current browser with a graphics card; keyboard and mouse, gamepad and touch work.

**Download:** unpack the Windows build from the [Releases page](https://github.com/lightgo-la/Time-Torch/releases/latest) and start `TimeTorch.exe`. It needs Windows 10/11 and a
graphics card with DirectX 12. The full lighting needs Shader Model 6;
older cards fall back to a simpler picture. In the first seconds the game chooses one of four picture qualities that your computer can keep fluent;
*Settings > Picture* changes it. Tested on an RTX 4060 Ti only. No account, no payment, no internet connection.
The program is not signed, so Windows may show "Windows protected your PC" at the first start: choose *More info*, then *Run anyway*.

**On a Mac:** `TimeTorch-...-Mac.zip` on the same page is the browser edition in an app of its own, for Apple and Intel processors with macOS 13 or newer. It plays without a network. It is not the Unreal version, whose build needs
a Mac with Xcode. The app is not registered with Apple: open it once, then choose *Open Anyway* under *System Settings > Privacy & Security*. GitHub builds it for every release and plays both halves of it, the one for Intel processors through Rosetta (`Mac/`, `.github/workflows/mac.yml`).

**On Ubuntu:** `TimeTorch-...-Ubuntu.deb` on the same page is the same app for Ubuntu 22.04, 24.04 and 26.04 on a 64-bit PC. Install it with `sudo apt install ./TimeTorch-...-Ubuntu.deb` and start *Time Torch* from the list of apps;
`sudo apt remove time-torch` removes it. It brings an AppArmor profile that lets it build its sandbox. GitHub builds it for every release, installs it on all three versions and plays it there without a graphics card
(`Linux/`, `.github/workflows/linux.yml`). It has not been tried on a real Ubuntu desktop yet.

**Build it yourself:** you need Windows, Unreal Engine 5.9 from the Epic Games Launcher (with the option *Templates and
Feature Packs*) and Visual Studio with the workload *Game development with C++*.

```powershell
powershell -ExecutionPolicy Bypass -File Scripts\build_editor.ps1 -Open    # compile, generate the assets, open the editor
powershell -ExecutionPolicy Bypass -File Scripts\package_windows.ps1 -Release   # a zip to give away, in Release\
powershell -ExecutionPolicy Bypass -File Web\start_web.ps1                 # stream the Windows game to a browser (Pixel Streaming)
```

There is no Content folder in this repository. The build generates it, see below.

## How AI was used

| Tool | Model | What it did |
|---|---|---|
| Claude Code | Claude Opus 5.5 and 5.6 (Anthropic) | Wrote the C++ code, the shaders, the Python that models every mesh and synthesises sounds, the story, the texts, the tests and these documents, following the author's directions. It ran the game without a window, looked at the screenshots and fixed what it saw. |
| ElevenLabs | Eleven v4 (`eleven_v4`), voices Bill, Sarah and Will | Spoke the 259 lines of the story, the campaign, the tutorial and the two other modes, once, before the build: Wick, the player and the vault guard, who is the player forty years older and has the same voice. 72 more takes are for a man as the player and for names other than Ember. The game plays the recordings and never calls ElevenLabs. |
| ElevenLabs | Eleven v4, twenty voices | 361 short calls in the world. Every kind of guard machine has a voice and a speaker of its own; the ones with pistols speak like the player, who built them: a woman or a man. They call out what they see, complain when they are hit, talk to themselves on patrol and notice when another one falls. Zombies moan and talk in their sleep, the player groans and pants, calls out before a grenade and grumbles when the weapon is empty, the police are women and men with voices to match, and the twelve characters of the largest battle royale each have a voice, a manner of speaking and first words of their own. Machines on their rounds have eight short conversations. 294 more lines belong to the people in shops and streets, who also ask you something back: each of the fifteen kinds of passers-by and each of the six keepers has words of their own for a greeting, a fright, a hit, an explosion or a wall that has just fallen into the shop. 31 are for the side jobs. Seven people of the campaign and two old acquaintances have 58 lines for the conversations with them, and twenty-three people of the city tell their story in 69 recordings. |
| ElevenLabs | Music v2 (`music_v2`) and the sound effects model | Thirty pieces of music, one of them for each of the twelve new maps. Three for the vaults (calm, chase, escape) play in step, so the music changes with what happens; others belong to the title, the city, the city with stopped clocks, a police chase, a horde, a battle royale and its last ten, to every kind of house and to the guitar of the street musicians. The lost song was taken apart into its instruments, so that they can join in one by one. 216 recordings of effects, from the clicks of the menu to car doors, air brakes, horns and the engines of motorcycles, trucks and Moon rovers; steps on stone, wet streets, grass, wood, tiles, steel, snow, sand and rubble, the iron feet of machines and the dragging ones of zombies; furniture that splinters, the wind of a fall and the hard ground after it; bullets that sound different on iron, coats, brick, leaves, metal, wood and glass, whizz past your head or glance off; walls that crack and crumble; every weapon has its own way to be loaded, and its shells ring on the ground. Twenty-three airs of places from the hedge maze to the roofs and the base on the Moon; 39 sounds of the zombies. Most have several takes. |

No image or 3D generator was used for the game. (The demo video is narrated by Wick, the ElevenLabs voice Bill, and plays the sounds of the game.) Nothing was trained on or copied from another game.

**The asset pipeline is code.** `Scripts/art` holds about 1,900 lines of Python that build everything the game shows or plays:

- `heads.py` sculpts the faces as distance fields: skull, jaw, lids, lips, ears, six heads. No photo or scan was used.
- `meshes.py` models cars, houses, trees, street furniture, props and the armour of the machines with Geometry Script.
- `materials.py` writes the shaders. Windows have rooms behind them, shops have shelves, roads have puddles, mended patches, oil and drain lids. Only the walls of the maze and what is drawn use texture files.
- `Scripts/walls_drawn.py` calculates those five surfaces: some thousand leaves painted one over the other, bricks, stones, rivets and rust. `Scripts/walls.py` cuts them so that they repeat, makes the relief,
  and can take a generated picture instead.
- `Scripts/drawings` draws shop signs, billboards, posters, icons and the pictures of the game modes as vector graphics, `Scripts/pictures.py` prints them for both editions.
- `audio.py` synthesises 27 sounds, two pieces of music and a hum for the radio. They are heard only where a recording is missing.

`Scripts/voices.py` lets ElevenLabs speak the radio lines, gives them the sound of a radio link and saves them in `Voices/` (Windows) and `site/play/voice/` (browser).
`Scripts/sounds.py` does the same for effects, calls and music (`Sounds/`, `site/play/sound/`): it cuts them, sets their level and joins the loops on the beat.
The recordings are part of this repository, so building and playing need no key.

**Inside the game** the characters are driven by written rules, not by a language model: the machines patrol, see, hear,
call for help by radio and hunt through the maze; the rivals of the battle royale choose whom to fight, look for the ring and leave weapons behind; traffic follows lanes and lights; police search, chase and arrest.
So the game needs no key, no server and no internet. Details: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Tests

```powershell
Tests\Offline\run_tests.bat                                                # the rules, without the engine
powershell -ExecutionPolicy Bypass -File Scripts\play_test.ps1             # plays the real game with key presses
powershell -ExecutionPolicy Bypass -File Scripts\soak_test.ps1             # one hour of city life
powershell -ExecutionPolicy Bypass -File Scripts\sessions.ps1 -Qc          # 1000 checks of floors, counters, cars, scenes, mazes and matches in the engine
powershell -ExecutionPolicy Bypass -File Scripts\sessions.ps1              # 1000 short games in the engine by somebody who does everything at the wrong time
powershell -ExecutionPolicy Bypass -File Scripts\balance_test.ps1          # an automatic player tries every vault on 6 of the 25 levels
node --test "Tests/Web/*.test.mjs"                                         # the browser edition: same rules as the C++, an automatic player
node Tests/Web/soak.mjs qc 1000; node Tests/Web/soak.mjs qa 1000           # the same thousand checks and games for the browser edition
node --test Web/gate.test.mjs                                              # access code and waiting line of the streamed game
```

## Assets and licences

- Code, scripts, texts and everything they generate: [Apache License 2.0](LICENSE).
- The voices, sound effects and music in `Voices/`, `Sounds/`, `site/play/voice/` and `site/play/sound/` were made with ElevenLabs. They are not under the Apache licence; the [terms of ElevenLabs](https://elevenlabs.io/terms-of-use) apply.
- The **Windows download** contains parts with other owners. Its `LICENSE.txt` and `THIRD_PARTY_NOTICES.txt` name them; only the part made here is under the Apache licence.
- The body, its animations and the weapons (except the SMG, the grenade, the bazooka and the sniper rifle) come from the templates of Unreal Engine. The build copies them from *your*
  engine installation. They are covered by the [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal) and are not part of this repository.
- The complete list with sources: [docs/ASSETS.md](docs/ASSETS.md).

Time Torch uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America
and elsewhere. Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved. Epic Games did not make or sponsor this game.

## Known limits

- Single player. The browser edition has a simpler picture than the Windows version. There some guard machines stand in front of the gate; in the Windows version all of them are inside.
- People blink and move their mouths, but not in time with words.
- Cars get dents, scratches and smoke, but do not lose parts.
- Tested with a virtual gamepad only, not with a real one.
- The streamed game (`Web/`) needs one graphics card per player: one plays, the others wait in line. The access code travels
  unencrypted unless you put HTTPS in front.
