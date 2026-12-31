# Architecture

```
 rules (plain C++, no engine)          game (Unreal C++)                         generated at build time
 ─────────────────────────────         ──────────────────────────────            ────────────────────────
 TTCoreLogic.h    roads, wanted,  ──►  TTCityGenerator, TTTrafficManager,   ◄──  Scripts/art/meshes.py
                  tyre physics,        TTVehicle, TTWantedSystem,                Scripts/art/materials.py
                  picture quality      TTStoryDirector
 TTMapLogic.h     thirteen cities ──►  TTCityGenerator, TTCityMaps.cpp,
                                       TTEnvironment, TTMenu, TTHUD
 TTMazeLogic.h    maze, weapons,  ──►  TTMazeMission, TTRobber, TTPickup         Scripts/art/heads.py
                  guard machines                                                 Scripts/art/audio.py
 TTHeroLogic.h    name, takes     ──►  TTProfile, TTMenu
 TTQuestLogic.h   side quest      ──►  TTHeistQuest, TTPoliceOfficer
 TTWardrobeLogic.h  clothes       ──►  TTProfile, TTStoryDirector, TTPickup
 TTRoyaleLogic.h  battle royale   ──►  TTRoyale
 TTShareLogic.h   text, links     ──►  TTMenu, TTHUD
 TTPhotoLogic.h   poses, stamp    ──►  TTMenu, TTHUD, TTHumanAnim, TTStoryDirector
 TTStreetLogic.h  signs, posters, ──►  TTCityGenerator, TTHUD                     Scripts/pictures.py
                  icons
 TTHouseLogic.h   all floors      ──►  TTCityGenerator, TTHouses, TTHumanBase
 TTMindLogic.h    who looks for   ──►  TTProwl, TTRobber, TTZombie, TTRoyale
                  you, and how
 TTTrimLogic.h    fronts, rugs,   ──►  TTCityGenerator
                  pictures
 TTFolkLogic.h    people, shops,  ──►  TTFolk, TTPedestrian, TTMenu
                  money
 TTBagLogic.h     goods, room     ──►  TTBag, TTPickup, TTFolk, TTMenu, TTHUD
 TTErrandLogic.h  side jobs       ──►  TTErrands, TTHUD, TTHeistQuest
 TTStoryLogic.h   torch, levels,  ──►  TTStoryDirector, TTMenu, TTProfile,
                  ranks, lessons,      TTHUD
                  age regions
 TTLessonLogic.h  tutorial parts  ──►  TTStoryDirector, TTMenu, TTHUD
 TTZombieLogic.h  zombie mode     ──►  TTZombie, TTTrafficManager
 TTKindLogic.h    special kinds   ──►  TTKinds, TTRobber, TTZombie
 TTCoverLogic.h   crouching,      ──►  TTPlayerCharacter, TTMazeMission,
                  barriers             TTRobber
 TTRuleLogic.h    a rule for each ──►  TTStoryDirector and whoever it is
                  map                  about
 TTFeatLogic.h    achievements    ──►  TTProfile, TTStoryDirector, TTHUD
 TTKeyLogic.h     keys            ──►  TTProfile, TTPlayerController, TTMenu
 TTTaleLogic.h    the campaign    ──►  TTTale, TTStoryDirector, TTMenu, TTHUD
 TTTalkLogic.h    conversations   ──►  TTTalks, TTTale, TTFolk
 TTScriptLogic.h  stories, first  ──►  TTFolk, TTTalks, TTRoyale, TTMenu
                  words
 TTCarLogic.h     vehicles        ──►  TTVehicle, TTTrafficManager            Scripts/art/meshes.py
 TTFaceLogic.h    faces, moods    ──►  TTHumanBase, TTHUD                      Scripts/art/heads.py
      │                                     │
 Tests/Offline (seconds)               Tests/TTPlayTest.cpp (plays the game with key presses)
```

**Rules first.** Everything that can be decided without a world is a pure function in one of 33 headers. They compile with
any C++ compiler, so a full check of the rules takes seconds. The engine classes only apply them.

**Nothing is placed by hand.** `TTGameMode` builds the city when the game starts. Roads, buildings and props are instanced
meshes (about 200,000 instances). Rooms behind windows exist only in the shader.

**Thirteen maps.** `TTMapLogic.h` holds every city as a plan of 17 lines with 17 letters (blocks, crossings and what lies between them: a street, a way for walkers, a lawn or a canal) and as a look: walls, trees,
light, sky, mist, what falls and what lies around it. All other rules ask the plan: where a car may turn, where a signal stands, where a house has a door, where a musician finds listeners. The map is chosen before the
city is built (`TTMap::Use`), so another one means a new world (`UTTProfile::Travel`). The materials read ground, leaves, snow and rain from one parameter collection (`MPC_Map`), whose defaults are the first city; what
falls is one mesh whose quads the material moves around the camera, and nothing falls inside the houses close to it. `maps.mjs` is the same table for the browser, written by the C++ program, and one number for every map
proves that both editions build the same city. The offline tests look at all maps for streets that lead nowhere, houses in the way and side jobs that nobody can reach; `TimeTorch.Maps.Tour` visits them all.

**The houses.** `TTHouse` decides from the number of a house where its doors are, what kind of rooms it has, what stands in them and where things lie. The city generator
builds the walls with holes for the doors; each piece of the front carries the numbers of the whole house, so that `M_Facade` draws it as if it were one box. The rooms have light of
their own in `M_Interior`, because 202 lit rooms would be too much for the graphics card. `ATTHouses` turns the doors and puts things only into the houses around the player.
Everybody who walks asks it for the next point of the way (`TTHouse::Room`: a grid of 25 cm with the distance to every door), so police, zombies and rivals come in through the door.
Cars see every house as one closed box. The browser edition has the same rules in `houses.mjs`, and `Tests/Web/houses.test.mjs` and `floors.test.mjs` walk to every place on the first two floors and up to the last floor of every house and back.

**All floors.** The stairs (`TTHouse::Flight`) are pieces of furniture in two lanes along a wall without a door; they go up in turns to one end and to the other, so that who comes up one stands beside the
foot of the next. The floor above has an opening of the same size. `TTHouse::Home` joins the grids of all floors, each made when somebody asks for it: who wants to go to somebody upstairs is sent to the foot
of the stairs, up, and on. A place in a house is therefore always a point and a height. Towers step back once, and their upper floors are smaller (`PartOf`).

The city has more than 2,000 floors with some 27 pieces of furniture each, too many to keep. The first two of every house are always there. Those above are built when the player comes in, two in every picture,
into one of two sets of instances (`ATTCityGenerator::BuildFloor`); a third house takes the place of the one that was left first, and who is still up there goes on at the foot of the stairs. The front of a
house is a shell of walls and roofs with the windows of the whole house, so nobody sees from outside which floors are there. The browser edition keeps only the two floors above and below the player.

**People with a task.** `TTFolk` holds everything that is said and sold: who stands behind which counter, what is on it, what it costs, the clothes and the pace of every character, and where musicians stand.
`ATTFolk` puts keepers and guests only into the houses around the player, those upstairs only on the floors around the player, plays one voice at a time and hands over what is bought. `folk.mjs` is the port
for the browser; one number in `Tests/Web/city.json` proves that both editions sell the same things at the same prices.

**The bag.** `TTBagLogic` keeps what the player carries in one number, four bits for each of the six goods, and decides in one place what happens to something new (`WhatWith`): who is hurt uses it at once,
otherwise it goes into the bag, and a full bag leaves it on the ground or, at a counter, uses it when it helps. `FTTBag` is the only class that changes the number: pickups, counters, the key H and the window
(`ETTScreen::Bag`) all go through it. The one of the city is saved in the profile; a battle royale has its own, empty at the start. `bag.mjs` is the port, and both are tested with the same cases.

**Side jobs.** `TTErrand::Board` decides when somebody needs help, which of the six jobs it is (all six before one comes again) and how long there is; the functions beside it choose the places from the plan of
the city, so that every parcel can be delivered in time. `ATTErrands` is the only class that knows about them: it borrows its people from `ATTFolk`, the machine in disguise from `ATTHeistQuest`, and the
music from `ATTStoryDirector`. The lost song is one recording taken apart into its instruments; four mixes of it run in step, and with every page another one is heard. `errands.mjs` is the port.

**Who calls out what.** `TTCalls` (`TTCallLogic.h`) lists the groups of recordings: whose voice, at which moment, how many takes and how many seconds until the next one. `ATTRobber::Cry` asks for a moment,
`ATTEffects::Call` chooses a take that was not the last one. Passers-by, keepers and officers say through `CallOf` which voice is theirs, and `ATTFolk::Remark` lets whom the player passes have a word. Machines, people and police speak one at a time, zombies and the player beside them, and nobody speaks over the radio.
`ATTStoryDirector::UpdateMusic` chooses the piece of music and, beside it, the air of the place: a room, the stopped city, the walls of a level, the edge of the ring, the own heart. `TTStepLogic.h` knows the ground under the feet, and how others are heard walking: with which step, how loud, how far and through a ceiling (`ATTHumanBase::Tread`, `treads` in `game.mjs`). Never more than one such step in 85 ms, so a horde does not use up the voices of the mixer. The browser reads the same list from `data.mjs`.

**The city behind the windows.** From the second floor on the walls of a room are drawn with `M_InteriorWall`: the same code as `M_Interior`, but the panes are holes. Behind them would stand the inner side of the
front, so `M_Facade` draws the inner sides of all fronts together into one point. What one sees is the real street with its cars. On the ground floor the windows are shop windows with a picture of the street, as before.

**Roofs, windows and falls.** The roof is one more floor of `TTHouse::Home`, with a hut over the stairs and a rim one can look over. `LeapAt` finds the pane somebody would jump through, `FallShare` says what a fall costs: nothing up to 3 m, then more
with every floor. Landing on a head or on a car does not end a fall. `WindowsOn` gives the windows as ways, so others use them too.

**Monsters in the houses.** `TTMindLogic.h` holds one row of numbers for each level (how long they look for somebody, how far they think ahead, when they take cover, how many floors of a house they go through) and the order of the places they visit.
`FTTProwl` carries it out for machines, zombies and rivals; `mind.mjs` and `prowl.mjs` do the same in the browser.

**How they see, aim and strike.** Nobody rolls dice for a hit any more: `TTMind::HandFor` says for each level what eyes and hands can do, from the first day to a tournament, and a shot goes where that hand points. Whoever comes back into view has to be found again (0.65 to 0.24 s).
They turn 200 to 560 degrees a second and shoot only when they look there. They follow what they saw 0.3 to 0.15 s ago and need a moment to read a movement, so somebody who keeps changing direction is missed (`ReadOn`, `Beside`). The first shots are wide, a burst climbs, and running makes both worse (`WanderFor`).
A blow lands 0.5 to 0.22 s after the arm went up, if somebody is still there. A shot or a call tells them only roughly where to go (`Guess`), an empty weapon is loaded around a corner, and from Normal on two or three wait for each other before they come (`Team`).
`ATTRobber` (`Watch`, `FaceTowards`, `Attack`, `Land`, `Gathers`) carries it out for all of them, `game.mjs` in the browser. `Tests/Web/hands.test.mjs` checks what it feels like, `rules.test.mjs` that both editions calculate the same.

**Shots from above.** The row of a level in `TTMindLogic.h` (`Trace`, `Astray`, `Storm`, `Many`) also says how long somebody needs to find out from which window a shot came, how exactly, and whether they come in. `FTTProwl::Chase` leads them through the door and up
the stairs to that floor; in the maze and in the battle royale the same numbers count. `siege.test.mjs` and `TimeTorch.Siege.World` wait on a roof until somebody arrives.

**Special kinds.** `FTTKind` (`TTKinds.h`) belongs to every machine and zombie and does what only this one can: the beam and the shot of the sniper, the bow of a grenade, the shield that breaks, the hands of the medic, the scream, the spittle and the burst.
Every one of them announces itself, and every one has a weak side. The numbers are in `TTKindLogic.h`, `kinds.mjs` is the port.

**Cover.** Barriers stand on one side of every seventh straight corridor (`TTCover::Barriers`). Seeing is a line to two heights of a body, and crouching lowers both, so any desk or sill that is high enough hides somebody without a list of places.
Lying down is a third height (`Flat…`) with its own speed, spread and distance of being noticed. On the way there and back everybody passes the knees. No animation was recorded for it: `FTTHumanAnimProxy::PlantFeet` and `pose()` in `bodies.mjs` put the hips on the ground,
prop up the chest, let the hands keep the weapon and pull one leg and the other arm in turn by the way that was crawled. The body follows a slope and moves back from a wall in front of the head.

**The picture.** Both editions calculate their light every frame; nothing is baked. The browser edition has a second look at its shadow map to find out how far away the thing is that throws a shadow, and makes the edge as soft as that. Behind it follow half-size passes: corners, sun rays, reflections of what is on the screen on
wet upward faces outside, and one pixel that remembers how bright the picture was, so that the eye gets used to it. `adapt()` in `render.mjs` leaves out the fine parts first when a picture takes too long. In the engine `ATTEnvironment` does the same with Lumen, contact shadows, volumetric fog on the two better qualities and a colour of its own
for the shadows and the lights of every map; the title and the photos have a depth of field (`ATTStoryDirector::Focus`).

**A rule for each map.** `TTRule::Now()` is one row of factors (sight, noise, aim, torch, pace, health, prices) that the places where these numbers are used multiply in. The first city has only ones, so the measured balance stays what it is there.

**The campaign.** `TTTaleLogic.h` holds the five acts as data: 25 scenes with a goal (take, beat, hold, leave, talk, vault), who comes, who waits, and what is said at the start, in the middle and at the end. `TTTale::Run` is the referee of one scene and knows neither
engine nor browser. `ATTTale` finds the house with a seventh floor next to the gate, opens it to the top, puts things and people there, sends the machines (`ATTHeistQuest` lends them) and lets the ordinary vault rules do the last scene of every act. When the player goes down, only the scene begins again.
The last vault has something after it: `Run::Reach` leads from the open gate to a conversation, `ATTTale::GoHome` puts the player back into the room of the beginning, and `WhoIn`, `CompanyOf` and `ClockAfter` read from the remembered words where Rosa waits, who stands next to her and what the clock shows. `IsUnsaid` keeps the ordinary lines of a vault away where the story has moved on.
Each act has a city and a level of its own; the journey is the same as for another map, and the profile remembers the next scene, the finished acts and four things that were said.
`Tests/Web/tale.test.mjs` plays all 25 scenes in both modes, `TimeTorch.Tale.World` does it in the engine.

**Conversations.** `TTTalk::Chat` walks through a small graph: a line, up to five answers, where each leads, and what it leaves behind. The same class serves the twelve talks of the campaign and those with everybody in the street (`CityTalk`), whose first line is the one they always had.
`FTTTalks` speaks the lines and ends a talk when somebody walks away; the world does not stop for it.
`TTScript` adds a story of three parts for every kind of passer-by, every keeper and the police. The first one who is asked becomes its teller (`ATTFolk::Tells`), one bit for each story in the profile fills the page *People of the city*, and the same file holds the first words of the rivals (`ATTRoyale::Introduce`) and what machines on their rounds say to each other (`ATTFolk::Banter`).

**Vehicles.** `TTCarLogic.h` is a table: size, axles, push, brakes, weight, where the driver sits, how far away the camera is, and how likely each kind is on Earth and in space. A trailer is a second body behind a joint that folds only so far; traffic leaves it more room at corners. The shapes are data in `site/play/cars.mjs`, and `Scripts/art/meshes.py` builds those of the Windows edition from the same file.

**Faces.** `TTFaceLogic.h` makes a face from one number (age, skin, eyes, brows, hair, beard, freckles, make-up) and chooses the mood from what somebody goes through. The shader of the head moves lids, brows and mouth by it; machines show the same moods on their visors, and every kind of zombie has a face of its own.

**Space.** On the Moon and on Mars `NeedsSpaceSuit()` dresses everybody who breathes; machines, zombies and whoever tries on clothes go without. `TTRule` holds the gravity, and jumps, falls, grenades and vehicles read it.

**Houses in space.** `House::bBase` marks a house on the Moon or on Mars. It keeps its plan, rooms, doors and health, so every rule about houses holds there too; only what one sees is another: windows have round corners (`GlassOf`, `PaneOf`), the fronts carry what a base needs (`BaseTrimsOf`), and `HullOf` says what the hull is made of. The 52 shapes come from `Scripts/art/base_shapes.py`, which writes `site/play/base.mjs`; the browser edition builds them when the page loads and `bases()` in `meshes.py` makes `SM_Base_*` of them, each in the place of an ordinary shape of the same size (`TTArt::HouseMesh`). The hull, the rooms and the decks are drawn by the shaders of the fronts and rooms in both editions, switched by the number `Space` of the map.

**Records.** Whoever does something worth counting tells the director (`ATTStoryDirector::Count`), which adds it to the profile and shows a new achievement once. The table in `TTFeatLogic.h` is all that has to change for another one.

**What hangs on the houses and in the rooms.** `TTTrimLogic.h` decides from the number of a house which of sixteen parts its front gets (sills, hoods, flowers, awnings, blinds, a porch, pipes, coolers, lamps, fire escapes, fins, belts, pillars, dishes, vents,
spots) and which rugs, pictures and clocks the rooms have. Whatever hangs on a panel falls with it. Furniture and people have a soft shadow on the floor, one quad each (`M_Shade`), because the light of the rooms casts none. `trims.mjs` is the port, and one number proves that both agree.

**Walls that break.** `TTBreachLogic.h` divides every front and every wall of the maze into panels, three rows high, and says how much each endures and what each weapon does to it. `ATTBreach` keeps only the walls
that were hit. The city and the maze leave a hole in their own instances where a panel is gone (`M_Facade` cuts it out of the picture, the boxes of the collision become smaller ones around it); `ATTBreach` adds the broken edges, the cracks and the
rubble. A hole of two rows is a way: machines take it into account when they look for the shortest one (`AddGap`). Upper floors exist only while somebody is there, so a panel up there falls when the rooms behind it have been built, and closes when they go.
`breach.mjs` is the port, `Tests/Web` compares both.

**The telescope.** `TTWeapons::ZoomOf` says which weapon has one and how much closer it brings everything. While it is open (`ATTPlayerCharacter::MoveScope`, `Game.scoped`) the camera is the eye of the player, the view is narrower by that number,
looking around is slower by it, and the shot begins at the eye and has no spread. `ATTCityGenerator::SeeFar` draws small things further away for that time, and a battle royale gives bodies to rivals in that direction up to 190 m away instead of 110.

**Two clocks.** The torch sets the global time dilation to 0.32 and gives the player a time of their own, so they run at 0.8.
Weapons, reloads and recovery of the player use their own clock (`OwnTime()`), the vault clock uses the world's.

**People.** One skeletal body, one code-driven animation instance, one shader that dresses it (shirt, open jacket, suit), and a
static head on the head bone. The mannequin's own head is cut off in the shader. Hiding the bone instead breaks the motion vectors and smears the face.

**The tutorial.** The first vault has its own eleven steps (`TTStory::Lesson`), because it is a story. The other parts are lists of steps in `TTLesson`: words for keys, gamepad and touch, the line Wick says, and one
function `IsDone` that looks at what the player did since the step began (`Deeds`). Whoever does something for the player only counts it (`ATTStoryDirector::Note`), so no lesson is known outside the director. The profile keeps
one bit for every finished and one for every skipped part. While somebody practises with the weapons, the machines at the vault sleep (`IsPractice`). `lessons.mjs` reads the same steps from `data.mjs`.

**The guard machines** (`TTRobber`) patrol, see in a cone of 150 degrees blocked by walls, hear shots, call others by radio and follow
the shortest way through the maze. From Hard on they share every sighting, and every second one walks to a crossing ahead of the player
instead of behind them. Only a few may shoot at the same time (`TTMazeMission::ClaimShot`), so a fight against twenty machines stays a fight.

**Three modes, one city.** HEIST, ZOMBIES and BATTLE ROYALE are values in the profile. The managers ask the story director
(`IsZombies()`, `IsRoyale()`, `IsCityEmpty()`) and clear or fill the streets; the vault stays shut during a battle royale.
Explorer mode comes before all of them.

**The battle royale is a simulation without the engine.** `TTRoyale::Match` moves all 50 to 1500 rivals along the pavements, lets them see, choose
a target, shoot and fall, and closes the ring, in steps of 0.1 s. `ATTRoyale` gives a body (`ATTRival`) only to the nearest 26 within
110 m, among a thousand to the nearest 40 and among 1500 to the nearest 48. A thousand are two crowds: 500 machines and 500 zombies (`ATTStoppedRival`), which go for everybody but each other;
500 people (`ATTPersonRival`, twelve characters in `TTRoyale::CharacterFor`) come to them in the largest match. `Match::Tilt` keeps the zombies and the others about equal until the end. A body walks by the physics of the engine and reports its place and what it really sees back to the rules; all the others exist as
numbers. Shots between rivals are decided by the rules, shots at the player by the world. How fast the rivals beat each other follows a
plan, so no match ends at once and none takes forever. The browser runs a port of the same class, and `Tests/Web/royale_rules.test.mjs` compares 56 whole
matches step by step.

**The maze** is made by `TTMaze::Generate` from a seed, a size, the share of side ways and the share of walls opened again. The gate is
always at the same place in the city; larger mazes grow behind it. `TTStory::LevelFor` holds the numbers of
the first step of each tier in one row and mixes the steps between them, so 25 levels need six rows.

**Five kinds of walls.** `TTStory::WallsFor` gives each tier its material, its line of light and its top; `ATTMazeMission::DressWalls` and `dress()` in `render.mjs` put them on.
Both editions use the same surfaces, made by `Scripts/walls.py`.

**What hangs in the streets.** `Scripts/drawings` holds 18 shop signs, 4 billboards, 12 posters, 26 icons and 3 pictures of the game modes as vector graphics; `Scripts/pictures.py` prints them on
four sheets. `TTStreetLogic.h` and its port `street.mjs` choose from the number of a house what hangs there and know the place of each drawing on its sheet, so both editions show the same street and the
same icons. In the game a sign is one instance of a flat board with five numbers of its own: which part of the sheet, and how much light. Everything together needs four textures and five layers.

**Nobody crosses an empty maze.** `TTMaze::PlaceRobbers` puts one machine on the way soon after the gate and one half-way; the others are
spread out. A beam of light over the box, a marker and the map tell where things are, never how to get there. The map draws
only corridors the player has walked (`TTMazeMission::WasSeen`).

**Balance is measured.** `Tests/TTBalanceTest.cpp` is an automatic player with a reaction time and an unsteady hand that plays all vaults
on 6 of the 25 levels with key presses. `Scripts/balance_test.ps1` prints how often it gets out.
It showed that nobody beats forty machines in one go, so on Very Hard and Master a machine that was switched off stays off after a
rewind (`Level::bStaysHome`, `TTMazeMission::SentHome`). On Hard 1 it needed one try in nine of fifteen vaults, but seven and more in two unlucky mazes:
it wore the vault guard down again and again, and every rewind made it whole. So the others keep their damage as well (`TTMazeMission::Worn`), and on the lower
levels both start with the third try (`TTStory::StaysHome`). A restarted vault has its whole crew again.
Its last results, tries per vault on average: 1.1 on Normal 1, 1.7 on Hard 1, 2.2 on Very Hard 1 (ten vaults each), 3.5 on Master 1 (eight) and 4.3 on Master 5 (only three).
The browser edition has a quicker one, `Tests/Web/heist_bot.mjs`, with five kinds of players from the first day to a tournament (reaction, aim, speed of the hand). The numbers of the levels in `TTStoryLogic.h` come from its results.

**Light.** Lumen and virtual shadow maps need Shader Model 6, so `DefaultEngine.ini` asks for it. Without that line the engine silently
falls back to distance field shadows, which leave streaks behind fast cars.

**The picture fits the computer.** `TTPicture` holds four qualities and what each costs, measured by the test `TimeTorch.Picture`. With *Picture: Auto*
`TTStoryDirector::UpdatePicture` reads the time of the graphics card, takes the median of a few seconds and lets `TTPicture::Fitting` choose the finest quality that
stays within the frame limit. The choice is kept for the next start, and a player can always set the quality. Trees and hedges have two simpler shapes for far away
(`far_shapes` in `meshes.py`): of 40 million triangles most were leaves of woods outside the city.

**The level belongs to a run.** `TTMazeMission` keeps the level it was opened with, so changing it in the middle cannot turn an easy
run into a Master score.

**Profile.** Settings, progress and the age group are one `USaveGame`. All values are limited when it is loaded, so a damaged
file cannot break the game. Tests use `-SkipIntro` or `-NewProfile`, which never touch the real profile.

**Assets.** `Scripts/make_assets.ps1` copies the template body from the installed engine and runs the generators in the
editor without a window. A hash of the scripts decides whether anything has to be made again.

**Browser edition.** `site/play` is a second, small program in plain JavaScript: `rules.mjs` and `city.mjs` are ports of the mazes, levels, ranks, the torch,
the street plan and the rules of the police. `game.mjs`, `walls.mjs`, `traffic.mjs`, `zombies.mjs` and `royale.mjs` are the simulation without any graphics. `render.mjs` with `shaders.mjs` and `figures.mjs` draws
in WebGL 2; `bodies.mjs` calculates the people and machines from distance fields, with bones, and `shapes.mjs` the cars, trees, weapons and street furniture. `audio.mjs` makes the sounds.
`Tests/Web/run_dump.bat` writes its tables, 100 sample mazes and samples of the city rules from the C++ headers. `Tests/Web` compares both, lets an automatic driver cross the city
and lets an automatic player finish vaults.

**Streamed version.** `Web/start_web.ps1` starts Epic's signalling server and the packaged game, which sends video by WebRTC.
`Web/gate.mjs` stands in front of it: it asks for the access code, lets one visitor play, keeps the others in line and asks for a new game
for each of them. The server behind it listens on this computer only.
