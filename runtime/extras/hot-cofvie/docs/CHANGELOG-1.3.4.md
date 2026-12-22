# Hot CofVIe 1.3.4: what is new

Every change of 1.3.4, by part; each says whether it was seen in the game. The summary: [RELEASE-NOTES-1.3.4.md](RELEASE-NOTES-1.3.4.md).

## Aim

- **Fit to partner** (`feature/fit`; the owner: "a default way we could handle collision between limbs and position
  relative to partner locations so the animations can maybe just adjust to partner"): a new option on the Hot coffee
  page, OFF by default. On, a scene made for it brings her hand onto his body where the clip misses it: in "Standing,
  hand" (the street's services) and in both builds of "Car: her hand", her left hand is slid onto his shaft each frame
  (the stroke along it kept, the fingers closed round it), eased in when the loop starts and out when the scene ends or
  changes position. Aim meanwhile points his chain at her hand as the clip has it, so the two do not chase each other.
  The writer runs after the game's pose pass (order 250: after Aim and the body shape, before the tongue); it calls no
  game function there, allocates nothing and takes no lock, and a fault turns it off until the game restarts. A scene
  says what it fits with `fit = hand-on-chain` (hotcoffee.ini and scene packs); a scene without it is never touched.
  `fit` says what it does now (the line a second: how far the hand is from the chain, mean and worst, and the pass's
  time); `contact shot at <phase>` waits for that point of the loop before its picture, for a before and after of the
  same stroke. EXPERIMENTAL and used by no shipped scene: `fit = auto` (the contacts searched over one loop of the
  scene and kept in fit_anchors.ini). Shows: the option's row; nothing else on screen. Says nothing: no caption and no
  voice line (the dialogue check: the fit has no moment to speak). Seen in the game (the lead, 2026-12-16, the release
  check's fit item on "Standing, hand": the hand from his chain 0.2 cm on the mean, 0.5 cm at worst, the pass 9.3
  microseconds a skeleton).

## Defaults and small changes

- **Furniture with anyone** (`feature/furniture-anyone`; the Hot coffee page, OFF by default until it has soaked;
  `madefurniture 0|1` too): a scene with someone who is not Lucia or Jason (a made partner, an app date, a street
  partner) plays on the bed, sofa or bench as Where says, by the story partner's own placement, with every guard the
  scenes have (the partner kept for the whole start, the staged start, nobody moved during a scene or within 20 s of
  its end); each use is said in the log. Off: such a scene plays where the player stands, as before. The bed test (12
  rounds with a made partner on the flat's bed, 2026-12-16) passed: placed on the bed each time, her clip playing,
  stopped and dressed again, the game up. As with the story partner, the pair is let go where they are when the scene
  ends: on a bed, standing on the mattress (they are never moved back: that froze the game in 2026-12-12's tests).
  The same option lets such a partner play the wall scenes (the wall positions). Says nothing new (the dialogue check).
  Seen in the game on the bed (12 of 12), on a sofa and at a wall (the lead, 2026-12-16); not yet on a bench.
- **People you know** (`feature/people-list`): the Relationships page has a new row that opens everyone the player
  character has a card with, the closest first: the name and kind, then the hearts for affection out of five and the
  mood's word ("3/5 · Warm"). Choosing one opens her card: hearts, mood, trust, the last scene's quality ("loved it" to
  "disappointed"), the scenes together and how many were satisfied, how often you met ("once", "4 times"), and whether
  you are dating. Read only: the cards change by what you do with people. Says nothing (no caption or voice line: the
  dialogue check). Seen in the game (the lead, 2026-12-16), then the list's words shortened to fit its column.
- **The people events for other mods** (docs/COMPAT.md): every event of the People cards (met, changed, scene, asked,
  answered) is also sent on VISE's event bus as `hotcofvie.people`, one flat table (the person's name, kind,
  affection, trust and mood, and the event's own fields). Read only; no adult or consent verdict in it.
- **The phone pages drawn by the game, in the phone** (`feature/phone-native`, ON by default since the release; `script phone
  native off` keeps the pages over the glass, and is kept): our home tile opens our pages as an app of the phone itself, drawn by the game on the phone's own screen
  (tilted, lit and held with the handset, Jason or Lucia, on foot or at the wheel) instead of a picture over the glass.
  What they show: a status line with the game's clock; a header in the app's own colour with its round logo and name
  ("Hot CofVIe", "Relationships", "Club VIP", "Palmline", the market's name: "After Dark" by default) and the count
  ("1 / 19"); the rows as rounded cards, the chosen one in the app's colour; the launcher's rows each with their app's
  logo; Palmline's and the market's profiles with the person's portrait across the top, her name, place and price;
  Relationships' person and the answers ("Chat", "Spend time together", "Ask", "Come along with me", "Ask to date",
  "Next nearby person"); Club VIP's club, the tip and the option; a scroll bar when a list is longer than the page; the
  page's message (a meetup's, an answer) in a dark card at the foot. What they say is what the overlay pages say: the same
  rows, words and messages, from the same page data. Up and Down choose, Enter selects, Back goes up a page and, on the
  launcher, back to the phone's home screen; a call that rings takes the phone and the page waits; the phone put away
  closes it. With the option off, or when the game build or VISE cannot do it, the pages open over the glass as before.
  Game build 1.0.2.1 only (every address in one table, checked before use); the way is bbc-mods' and VISF's (fxceless,
  GPL-3.0-or-later), the screen format vicerpf's (0x000NULL), the pictures VISE's. Seen in the game (2026-12-16, the
  lead): the launcher and Palmline with a portrait drawn by the game in the handset, the chosen row moving with Up and
  Down, Back up a page; the look of 1.3.4, Back to the home screen, calls, Lucia and a car not yet.
  The review before it shipped (2026-12-16): each page is drawn off the game's thread (a page took 15 to 31 ms; the
  frame no longer waits for it), only the newest of quick changes is drawn, and a line is logged only for a slow or
  failed page; our screen is armed only from our own tile, for one read of the Weather screen within 3 s (another app
  opening is left alone); the mod's game module stays loaded once the phone holds our page's data; portraits only from
  our own folder; an opening that never reaches the phone shows the page over the glass instead (once said in the log).
  The research tools (the scene probe and its dumps, any other screen or binding, test pages, the transitions watch)
  stay on the research branch.
  After the first look in the game (2026-12-16, Jason and Lucia on foot: the four pages drawn on the handset, Back to
  the home grid, 16 open-and-back rounds without a fault): the pages take the game's own phone Select and Back (the
  runner's keys for them: Space and Ctrl on LarpCity) besides Enter and Backspace, and show the game's own BACK prompt;
  the launcher comes back on the row you opened, and a page opened again while the phone is up on its row; a row move
  draws only the two rows that changed (about 3 ms of drawing, off the game's thread, and a small file written);
  Club VIP's help fits its card. Seen in the game (the lead, 2026-12-16): Space selects, Ctrl goes back (a page to the
  launcher on its row, the launcher to the home grid), the game's BACK prompt in its corner, row moves no longer slow.
  Seen in a car too (the lead, 2026-12-16: Jason at the wheel, first person: the home grid, the launcher, Palmline,
  Select, Back); the game's BACK prompt, missing there, is now asked for in a car as well (not seen yet). Not seen
  yet: a call while a page is up.
- **Hookers round the map: a better place to stand** (`feature/street-finder`; the lead's place test at four places,
  2026-12-16): a hooker made round the player now asks the game for a safe place for a person near each point of the
  ring (a pavement) and takes it only when it moved the point less than 12 m, lies within 2.5 m of the player's
  ground, is not on a road and is 20 to 70 m from him; otherwise the next point; when the game has none, the off-road
  ring as before. The made line says where the place came from. The first time the player comes within 25 m of her she
  must be in clear sight (not inside planting or a wall), else she is removed while unseen and made again elsewhere.
  **Hookers round the map** stays off by default until ten makings in a row have landed on pavements at the test
  places. For that look: `script street place try [n]` makes n, one at a time, each line with where she stands (a
  `goto` line for a picture), each removed after 20 s; `safecoord <x> <y> <z> pick` is the core's one-line answer the
  finder reads. Says nothing new (no caption or voice line: the dialogue check). Seen in the game at the open place
  (the lead, 2026-12-16): 10 tries, 8 made on pavements at street level 24 to 60 m away, 2 found no place; other areas
  not yet. Hookers round the map stays off.
- **No street hooker is made while you are indoors** (the lead's look, 2026-12-16): the street already made none while
  the game said the player was in an interior; inside Jack of Hearts it made one 2 m away all the same (and removed her
  2 s later, as she stood indoors). Now the player's room counts too, as it does for her (an interior or a room: indoors).
  Says nothing new. Seen in the game (the lead, 2026-12-16).
- **Three people: "Both of you", a first version** (`feature/three-turns`, behind the option **Three people**, OFF by
  default; DESIGN-film-group-meters.md section 2, steps (a) and (b)): when the other hooker of her street spot stands
  within 10 m of her and 12 m of you, the offer gains "Both $X" (the two Sex prices less 10 %, offered only with the
  money for it). Each of them is asked on her own (the adult check and her yes); any no and "Both" is refused, the
  single services stay. The one in focus is the partner (selected again before the start: each one's check selects
  her); the other walks (the game's own walk, never moved by us) to a spot beside the pair and waits with a game clip
  (arms crossed; `three wait kneel`: kneeling), her own meter climbing a little while she watches. Hold the swap key
  (0.7 s) or `hcnextpartner`: behind the swap fade she takes the partner's part in the same position and the other
  waits at the spot; each keeps her own meter. Both are checked again at every swap (a refusal ends it for her: she is
  let go where she is). The cameras, the contact shots, Aim and the captions follow the pair. At the end both are
  dressed again and let go as after any street scene. `three` says the state; `hcthird <lo> <hi>` names the third for
  the next scene (refused for the one selected: the partner), and the log says why a named third does not join;
  `script street test both [keep]` plays it with the nearest hooker and the other of her spot (`keep`: until
  `hcstop`). Says nothing new (no caption or voice line of its own: the dialogue check). Seen in the game (the lead,
  2026-12-16, at Jack of Hearts): the second walked to her spot in about 3.5 s and waited there, her meter climbing; two
  swaps each brought the right woman to him; both were let go by the street at the end. Not yet: she waits 1 to 2 m
  behind the player, in the game camera's line (a spot to the side is planned); no third bar on the HUD.
- **No new street hooker right after a scene** (the lead's look, 2026-12-16): a spot could make one 1 s after a scene's
  end while the one let go still stood there (four at one spot for 20 s). The spots' maker now holds while any scene
  plays and for 20 s after it (as the makings round the map did), and the ones let go count at their spot until they
  are 25 m off or removed. Says nothing new. Seen in the game (the lead, 2026-12-16: none made in the 20 s after).
- **Against the wall, a scene pack with three standing positions** (`feature/wall-positions`, `packs\wall_positions\`): "Wall: her back to it" (she stands with her back and bottom on the wall, one leg round his hip, her arms round his neck; his right hand under her thigh, his left palm flat on the wall beside her head), "Wall: facing it" (she faces the wall with her forearms and palms flat on it, her back arched, her feet apart; he stands behind her, his hands on her hips) and "Wall: lifted" (he holds her up with her back on the wall, both her legs round his waist, his hands under her thighs, her arms round his neck). Three new positions of the builder (`wallback`, `wallface`, `walllift`), each with Aim on the pelvis and the chain-and-opening contact shot, six beats a loop, and camera shots on the open side only. The builder's report gains a **wall check**: every part's surface on the open side of the wall plane (the plane lies 0.45 m in front of the scene's origin), what should touch it (her back and bottom, her palms, his hand) within 1 cm, and a position that breaks it does not build. A scene key `wall = on` (pack.ini and hotcoffee.ini; `tools/scene_pack.py` takes it) tells the core to find a wall when the scene starts: twelve line probes from the player's chest, 2.5 m out, the nearest surface that is upright, 1.2 m wide and 1.8 m high and clear of props (four more probes, taken a few at a frame), the origin put 0.45 m out from it and the pair placed there as an edge scene's are (put on the origin, held, let go where they are); with no such wall within two steps the scene is refused with "No wall close enough: stand within two steps of one". The scenes use the existing scene captions and voice, no new lines. A new command `wallfind` logs the twelve probes (distance, hit, the game's normal), the wall it would choose and the origin and heading it would set, and changes nothing. An older core never plays them where the player stands: each wall scene's lines carry `patch = needs/wall`, which a core before 1.3.4 refuses (a pack's patch must be a plain file name: the scene is left out) and this one takes as a requirement it meets; setup takes the line as a need, not a file (it once left the whole pack out for it), and nothing is shipped for it. The street's services do not pick these scenes yet, nor `hotcoffee pick floor`. Who is put at the wall: the story partner always; anyone else (a made person, someone selected) only with the option **Furniture with anyone** on, the same option and the same placement as on a bed or sofa; with it off the scene is refused with "against a wall only with your partner, or switch on Furniture with anyone". Seen in the game (the lead, 2026-12-16, with a made partner and Furniture with anyone on, at a plain wall outside Jack of Hearts): each of the three placed on the wall the finder chose (0.26 m away), nothing through the wall, the swap key going from one wall scene to the next, a second start 60 s later finding the same wall. At a wall the contact shot finds no clear view (a wall, a window or a prop in the way) and the Director's own shots play. Not yet seen with Lucia, nor indoors (the flat's walls are skipped for props and gaps).
- **The pair no longer stands inside each other after a scene** (the lead's look, 2026-12-16: after a wall scene, and on
  the bed, the two stood on one spot with her head and arm through his body, unchanged at 6 and 18 s): a pair starts
  with no collision between the two, and the game kept it after the scene. At the let-go, once both are unfrozen and
  their own collision is back, it is cleared, and the game's own physics parts them; nobody is moved by the mod. Not in
  a car, not when a cuddle follows, not for the third person. `hcapart 0|1` turns it off and on (on by default). 2 s
  after the let-go the log says how far apart they stand and whether either is in ragdoll or falling ("parted" at
  0.3 m or more with nobody down; a scene started within those 2 s drops the read). Seen in the game (the lead, 2026-12-16): after a wall scene and a bed scene with a made
  partner the two stood 0.50 and 0.51 m apart, standing, nobody through the wall or off the bed.
- **Undressed through the finish** (the same look: the game dressed the player in clothes not his own 0.5 s after his
  finish, outside Jack of Hearts, twice): the scene's watch for the game dressing someone again now runs through the
  finish's last seconds too (4 times a scene at most, as before), and a pulse of the finish effect due while he is
  being undressed again is skipped. Says nothing new (no caption or voice line: the dialogue check). Not seen in the
  game yet.
- **Your partner is no longer fetched from across the map** (the release check, 2026-12-16): with nobody selected, a
  scene took Lucia (or Jason) wherever they were and brought them to you, 66 m in that run (1.3.3 did the same). Now the
  other story character is taken only within 15 m of you; farther, the scene is not started ("Hot coffee: nobody near:
  select someone, or go to your partner") and nobody is moved. Someone you selected plays as before; the menu's Bring
  still fetches your partner from anywhere. A start that gets ready over a few frames checks again once ready: a
  partner gone or walked off meanwhile ends it, and anyone undressed for it is dressed again.
- **The scene's end says when everyone is dressed again** (the release check read the wrong line): while their items
  still load the log says "hotcoffee: dressing again: N still loading ...", and the one result is "hotcoffee: dressed
  again: N of M as before the scene (...)".
- **A quick stop and start no longer leaves the pair undressed** (the release check, 2026-12-16): a scene started
  0.3 s after the last one stopped waited on that scene's dress-back; when its items did not come in 12 s the player saw
  "Hot coffee: not accepted (items did not load in 12 s)" and the new undress took the bare look for the one "before
  the scene", so both stayed naked for the rest of the session. A start now takes such a dress-back over: it is let go
  at once (no failure line), the look from before the first scene stays the one to dress back into, and the start is
  ready at once. Says nothing new. Not seen in the game yet.

## Under the hood

- **A scene starts and ends without waiting on the mod's fiber** (`feature/scene-start`; the lead's measure: one 0.93 s
  stall of the mod's tick at a start): the clips' dictionaries (the pair's, the patches', the stage clips', the
  finish's, the faces') and the undress of both are asked for and checked once a frame; the start goes on when all are
  in (at once, in the same call, when they already are: the usual case after a first scene), and is refused with one
  line after 12 s ("hotcoffee: <name> not started: ..."; anyone undressed is dressed again). Meanwhile the mod's line
  says "getting <name> ready", the Cinematic flow keeps its black, and the scripts' starts (the street, the club, the
  meetups) wait for the core's word. The dress-back at a scene's end, and an undress again when the game dresses someone during a scene, are put on the same way (one in flight per person, let go when the scene ends); the Cinematic flow clears
  its black once both are dressed, and a new start waits for it. `perf` shows the two new parts (HcPrepTick,
  HcDressBackTick). A stop while a start gets ready (the stop keys, `hcstop`) ends that start (its undress let go,
  anyone undressed dressed again); an undress still loading is let go when the scene ends. Shows: "Hot coffee: getting
  <name> ready" while it loads. Seen in the game (the lead, 2026-12-16); no stale "not accepted (12 s)" line since
  the fix of the wait's time, which this start's first dev builds had.

## For contributors

- **The bed test** (`feature/made-furniture`, dev builds only: `-DHOTCOFVIE_DEV=ON`): whether a scene with a made person
  may use the furniture as one with the story partner does (the gate for the film job and for threesomes). Today
  someone who is not a story character plays where the player stands (a person raised onto furniture took the game
  down twice on 2026-12-12). `madefurniture 1` (or the Dev page's "Made people on furniture (test)", off at every
  start, never saved) lets such a scene take the bed, sofa or bench by the story partner's own placement, with the
  partner pinned for the start, the staged start and the 20 s rule; each use is said in the log. `bedtest <n>` runs n
  rounds with the selected person: a lying scene on the nearest bed, 12 s of play, the stop, 25 s of rest, one line a
  round (where she was placed, her clip's task state at 2 s, a refusal or an early end) and a summary; `bedtest off`
  ends it, Where, Cinematic and the switch put back. Not in a player's build. Says nothing (the dialogue check: no
  caption or voice line). Run in the game (2026-12-16): 12 rounds of 12 passed with a made partner on the flat's bed.
- **The battery's wall item, and its person item fixed** (`tools/battery.py`): the positions item leaves the wall scenes
  out (they need a wall) and a new `wall` item plays them at the save's wall place (`wall = x y z heading` in its
  battery.ini; none: not tried), with a made partner (`script meet make valeria body`) and Furniture with anyone on for
  the item only; `wallfind` must say a wall, each wall scene is started or swapped to and pictured. The person item no
  longer picks someone the scripts made (a named profile's model of the people data, or a mission entity) nor someone gone by `select
  info`. The scene's end is judged by the core's result line ("dressed again: N of M"), waited for up to 14 s.
- **The battery no longer depends on a runner's saved options** (the lead's Larp run, 2026-12-16: `hookers 0` left from
  looks had the street item not tried): Three people, Furniture with anyone, Hookers round the map and the fit are set
  off for the run and put back at its end as the options file had them; an item's own (the street: Street hookers on;
  the wall: Furniture with anyone on) are set for that item and put back after it. The where item notes the options
  that differ from their defaults (the core's new `option changed`).
- **The battery reads the save's wall place** (`wall =` in battery.ini was dropped, so the wall item was not tried),
  and the positions item checks that the player wears as many items after its walk as before it.
