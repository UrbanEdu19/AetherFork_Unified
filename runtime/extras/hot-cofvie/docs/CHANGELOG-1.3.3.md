# Hot CofVIe 1.3.3: what is new

Every change of 1.3.3, by part; each says whether it was seen in the game. The summary: [RELEASE-NOTES-1.3.3.md](RELEASE-NOTES-1.3.3.md).

## Body details

- **Body shape** (`feature/body-shape`): fuller or slimmer proportions for a character, from the Body details page's
  **Body shape** (None, Fuller chest, Fuller hips and butt, Fuller chest, hips and butt, Slimmer, and a strength 50
  to 150 %). A choice is saved at once and kept across restarts, per story character and per person model
  (`body_shapes.ini`; the page says what is saved for that person, `bodyshape saved` lists them all), and shown
  whenever such a person is near, eased in over half a second; presets are small files in `body_presets\` (copy one under another
  name to make your own; each factor 0.7 to 1.4). Off by default (**Body shape** on that page, saved as `bodyshape`);
  adults only. Only a whole skeleton is shaped: a person far off, on the game's low-detail skeleton, is left as she is
  until she is near. Needs VISE 0.6 with its pose hook. Known: clothes do not follow a scaled body (a fuller chest can show
  through a top), and a scene's hands and contacts meet the body as it was. Seen in the game on a made partner (2026-12-16); its three
  fixes (the line said once, only whole skeletons shaped, a bare `who`) not seen yet.

## Defaults and small changes

- **A scene keeps the partner it started with** (the release check, 2026-12-16): when the game took a selected person
  away while her scene was starting, the start used to carry on with the other story character instead, from wherever
  she was (once 67 m away), the first person left undressed until that scene ended. Now the start keeps the person it
  began with; if she is gone, the scene is not started and whoever was undressed for it is dressed again at once
  ("hotcoffee: <scene>: not started (the partner left during the start)"). The club's paid partner's captions show her
  name alone (they showed a code after it), and the wet look after a finish reads what was there before again (two of
  its game functions had no id in this build). Not seen in the game yet.
- **A car scene's controls are the on-foot ones** (`feature/car-controls`): checked button by button, a scene in a car
  already reads the same buttons and keys as on foot (the beat, Auto play, faster, the intensity, the camera, the next
  and previous position, the finish, the end, and moving away to stop), and Hot coffee starts on the same prompt button.
  One thing differed: the rows on screen followed the camera mode chosen on foot, not the car's view. Now the car's
  free view shows the free camera's rows (turn, move, zoom, reset) as on foot, and a cabin view shows none of another
  mode's. In a car the rows are still the mod's own, with the real buttons and keys, because the game hides its own
  prompts in a vehicle. Not seen in the game yet.
- **Contact shots: the Director shows where you meet** (`feature/contact-shots`; the owner: "show genitals more often
  ... both in scene when possible ... should help with addressing and posing problems"). A contact shot shows the two
  parts that meet, close: his chain and her opening, her mouth or her palm, or his mouth and her opening, as the
  scene's new `contact =` key says (every shipped scene has one; Sixty-nine shows its two in turn; without the key, from
  the scene's `aim`). It is taken from a view round them (every 30 degrees; 0, 8, 25 and 45 degrees up and from below;
  1.1 m first, then 1.4 and 0.8) where the camera stands clear of both bodies and its lines of sight to his part, the
  middle and her part pass outside both bodies, arms, hands and legs included, with no wall, window or prop in the
  way; the scene's preferred side wins (its `shot = ... contact` line). When no view sees all of it, one that sees her
  part and the chain's tip half, or her part alone, is taken and called partial; only when none, the Director's own
  shot. **Contact shots** on the Hot coffee page: Off, Sometimes (every fourth shot), Often (the default: every second
  shot). `contact hold [k]` holds the best view (or view k) whatever the camera choice and logs the views weighed;
  `contact next` steps through them and says which the hold picks; `contact shot` holds and says "ready" when the
  camera has settled, for pictures; `contact off` lets go. In a car only a cabin view that sees both is used. The
  release check's positions item takes its picture of each scene from a contact shot when one sees it. Seen in the
  game (2026-12-16: twelve positions, a whole view found in each; Cowgirl1 and Cunnilingus1 right in this form).
- **A finish effect** (`feature/finish-effect`; the owner's wish, proven by the lead in the game with the research
  commands): at his finish, 4 to 6 short white pulses of the game's own water jet from his tip (0.4 s falling to
  0.25 s, 0.35 s apart, each smaller than the one before), following him as he is posed and hidden by itself when he
  is inside her; then both look wet and sweaty for the afterglow (the game's wetness and sweat at 0.5, drying over
  30 s, then each put back as it was). The effect's asset is asked for at the scene's start and never waited for (not
  loaded at the finish: no pulses, said); the pulses stop at once when the scene is stopped, when he is gone, when the
  game refuses one and when the core unloads; after a finish they run out by themselves. Only on someone the adult
  check passes whose skeleton has the tip. **Finish effect** and **Wet look after** on the Hot coffee page (on by
  default; saved as `finishfx` and `wetafter`); `finishfx [play | off]` for tests. Shows: the pulses and the wet look;
  says one log line a finish ("finish effect: 5 pulses from Jason's tip (asset loaded), wet look 30 s"). Seen in the
  game (2026-12-16: six pulses and the wet look, playing Jason); not seen playing Lucia.
- **Hooker levels: cheap, street and upscale, made round you in range** (`feature/hooker-tiers`): hookers are no longer only at the six street spots. While the option **Hookers round the map** is on (new, **off by default** in 1.3.3: saved `hookersmap`) and **Street hookers** is on, the hours of the level fit and no spot is within 90 m, up to three cheap or two street or upscale hookers of the level of the area you are in (outside every area: one, now and then; four at most in all) are made 25 to 60 m from you, behind you and off the road, each checked on level ground like every made person, and removed again 150 m away. None is made during a scene or in the 20 s after one, in a mission, or with the phone or the menu up, and no hooker is removed or moved on while a scene plays or just after it. Three levels in the people data's `hooker_levels` (models, prices, hours, how many near): **cheap** (plainly dressed, Hand $30, Oral $60, Sex $120, 20:00 to 06:00), **street** (the spots' models and prices as before, $60 / $120 / $250, 22:00 to 05:00) and **upscale** (well dressed, $150 / $300 / $600, 22:00 to 05:00); each model goes through the adult check at load as before. Which level stands where is the people data's `hooker_areas` (named circles on the map; the game's zone natives are gone, so the places are ours): `script street here <level> [radius]` logs the player's place as a line to paste there (a first table of 34 areas: 15 cheap where trailers, pawn shops, payday loans, liquor stores and motels cluster, 15 upscale round the towers and condos, 4 suburbs with none; gas stations and the six spots' own circles keep the middle level, and the smallest circle you are in decides). A hooker keeps her level: the focus line, the charge and the log use it ("hooker, upscale"); `script street hookers` lists the levels and counts, `script street scan` says the nearest and her level. Looks were chosen from the models' names only. Seen in the game (2026-12-16, after the making fix): a hooker of each
  level made in its area (upscale at Ocean Beach, two cheap ones at Port Gellhorn by a fence and trailers, street
  outside every area); before the indoor check below one was made in a shop's stockroom, so the map's hookers ship off.
- **Nobody is made indoors** (`fix/street-indoors`; the lead's look: a street hooker was made in a shop's stockroom 32 m
  off, every other check passed): a person made while the player is outside is removed when the game puts her in an
  interior or a room (both read: the interior read 0 for that stockroom), at once, again once the scripts have her and
  once more 2 s after she stands; the next place is tried, and a try that fails everywhere says "the last: indoors".
- **People say things: scene captions, the lines file, the game's voice at social moments** (`feature/lines`; the
  owner: "let's look up appropriate dialogue to use"; the research: DESIGN-dialogue.md). A scene's moments now have a
  short line at the top right, said by whoever has the moment ("Lucia: Come here."): the start, near the peak (once),
  his or her finish and the afterglow (with the split meters also Together and too early), in Jason's, Lucia's, a made
  partner's or a paid partner's words, never the same line twice in a row; **Scene captions** on the Hot coffee page
  (on by default; saved `captions`). The lines live in one file per language (`lines\en.ini` in the mod folder,
  `config/lines/en.ini` here; `lines reload` reads it again): edit it to change what people say. The game's own voice
  greets, thanks, says goodbye and cheers at social moments only when the person's voice has that line (the game is
  asked first; silent otherwise, and off for the session if asking fails); **Partner voice lines** (on by default;
  saved `voicelines`); `voiceline <line> partner|me|<lo> <hi>` for tests. The scene's own sounds are as before. Every
  new feature now answers the "Dialogue check" (CONTRIBUTING.md). Shows: the captions; says: the game's greet, thanks,
  bye and cheer where the voice has them. Seen in the game (2026-12-16: the captions at a scene's moments with Lucia, from
  the start to the afterglow; the game asked for the story pair's voice lines, which their voices lack: silent); the
  voice lines on a made partner not seen yet.
- **The scripts say their lines from the same file** (`feature/lines-scripts`): the phone's Relationships answers, the
  street's refusals and why its line is not up, the club's tip messages and the meetups' messages and texts are now
  keys of `lines\en.ini` (their wording unchanged; the scripts read the core's table at load); a hooker's level says
  its offer once when her line first shows ("Looking for a good time?"); her voice greets at the offer and when a
  meetup arrives, thanks at the payment and the tip and says goodbye when she walks off, when it has the line; the
  scene's captions use a paid partner's or a meetup's words (`lines partner`). `script lines <key> [kind]` says a line
  now. Shows: the offers; says: greet, thanks and bye. Not seen in the game yet.
- **A scene's result grows her card** (`feature/meters-cards`, with the split pleasure meters and the people cards):
  at a scene's end each partner's satisfaction (0 to 100: finished, extra finishes, Together, clean play, a scene of
  60 s, you finishing too early) goes into her card: scenes +1, satisfied +1 at 50 or more, the last quality, the
  position marked as done; Affection + (satisfaction - 50) / 10 with Auto play off and no forced finish, Mood +
  (satisfaction - 50) / 5, Trust +2 for a Together. Her card is found as a contact's is (a named person by her model,
  the story partner by name, someone of this session by handle). The story partner's bond now comes with her
  satisfaction (50 or more) and is not counted twice. The log says it: "people: Lucia after Missionary1: satisfaction
  82 (loved it), affection +3, mood +6, trust +2 (together), scenes 3, satisfied 2". Seen in the game (2026-12-16:
  "people: Lucia after Cowgirl1: satisfaction 75 ... scenes 2, satisfied 2").
- **Split pleasure meters** (`feature/meters`; the owner: "Split pleasure meters for player and partners"; the design's
  section 1 with the lead's four decisions for the first build): a meter for you and one for your partner, a row each
  top left in the game's style (you amber with the heart, her pink with her initial; the 90 % mark, the pulse when ready,
  a white square per finish, the names for a few seconds). Each stroke on the beat fills whoever receives (the scene's
  `receiver`, now also `a` / `b`): her by today's numbers, you by your intensity (x0.70 at 1 to x1.45 at 5), less for her
  when the intensity is far from the one she wants (manual play); the one who only gives gets a quarter, up to 70 %.
  Ready at 90 %: the Finish press on the beat finishes everyone ready (never in the first 10 s); she finishes by herself
  at 100 % (up to three times, then 35 %; option **Partners finish at 100 %**); you at 100 % finish at once. Within 1.5 s
  of each other is Together. Finishing before every partner who can is too early: a 10 s pause with your meter empty and
  hers cooling (option **Finishing too early**: or the scene ends). Auto play holds you 5 points behind her and finishes
  Together when she is ready, as today's length (her 90 % at 37.7 s on a 6-beat loop, 40.6 s on 5, as the one meter
  before). The pad's A is the plain Finish press in manual play (option **Pad A forces the finish**: as before); on
  Auto play it still brings Together. Faces and voices follow each one's own meter; each finish plays that person's
  finish face and sound. At the end: her satisfaction (0 to 100, "loved it" to "disappointed") in the log and a line to
  the scripts for her People card. **Split pleasure meters** off: one meter, today's game. The numbers in
  `config/meters.ini`; `meters` (cmd.txt: `set`, `classic`, `early`, `trace`). Seen in the game (2026-12-16: with a made
  partner and with Lucia on Auto play, two bars, Together at 38 to 41 s); not seen: played by hand, the too-early
  pause, a partner's second finish, the One meter switch.
- **Oral faces** (`feature/oral-faces`): in an oral scene (the blowjobs, Cunnilingus, Sixty-nine, the edge blowjobs, Car: oral) the one performing now holds the scene's own face for the whole loop instead of the usual mood, hit and peak faces: an open mouth for her (`lu_mouthopen_01_m`), an open mouth for him in Cunnilingus (`gm_mouthopen_01_long`: the tongue-out clip showed nothing on him standing; the Tongue option puts the tongue out between his lips), an open mouth for both in Sixty-nine. A scene sets it with `face lucia = <dict> <clip> [seconds]` and `face jason = ...` in hotcoffee.ini (played again every `seconds`, the clip's length); the other person keeps the usual faces, and at the finish everything is usual again. Each scene face is logged at its first play (who, dictionary, clip, seconds, whether the game took the call), a missing dictionary is logged once and the usual faces stay, and a scene face left out because Oral faces is off says so. The `face` command's second number is the body's animation read, which does not see facial clips (it read 0 while the mouth opened): it is now named so. New option `oralfaces` (the Hot coffee page's "Oral faces", on by default). Seen in the game by its log lines (2026-12-16).
- **People now have a card** (`people/cards`): everyone you know keeps their affection (as before), plus trust and mood.
  The Relationships page shows how they feel right now (Cold to Glowing) and "Trust n"; chatting and spending time
  together lift them. Nobody says yes or no differently yet. Old saves load as they are; a card is saved without its
  default fields (the game keeps a saved value small), and a save that is refused is said once in VISE's log. Not seen in the game yet.
- **The phone tile wears an icon of our own** (`feature/phone-tiles`): the one "Hot CofVIe" tile on the phone's home
  screen now has a round icon of ours (a bold letter on a shaded circle, made by `tools/make_phone_icons.py`, nothing from
  the game; setup makes the three icons into the runner's `scripts\hotcofvie\icons` and lists them in its install
  list) instead of the game's Palmline icon; `script tile game` puts the game's icon back and `script tile on|off` as
  before; a file that cannot load falls back to the game's icon with a log line. Each app can have its own tile, Palmline
  and the market, each opening its page straight from the home screen (`script tile two`), behind that switch: the
  stock phone has one free place, so the second tile may not land, which `script phone tiles` and VISE's log tell (the
  icons' files loading; on VISE v0.6.2 also the free places and where each tile landed). The release check's load item
  checks the three files, and its scripts item that each loads. Seen in the game (2026-12-16: the tile with our round icon on
  the home grid, Select opened the launcher and its pages).
- **Only the one receiving is heard** (`feature/voice-receiver`): in an oral or hand scene the one performing no longer
  moans; the voice is the receiver's. A scene says whose with `receiver = jason | lucia | both` in hotcoffee.ini (or a
  scene pack's pack.ini); without it, a scene that aims at her head or hand (`aim = head | hand`) is his and any other
  both's. Blowjob, the edge blowjobs and Car: oral are Jason's, Cunnilingus is Lucia's, Sixty-nine both's. The log
  says whose at each scene's start ("voice: lucia (its receiver =)"). Seen in the game by its log lines (2026-12-16).

## Under the hood

- **`hcpleasure` with split meters** (the release check): `hcauto 1` + `hcpleasure 95` finishes on the next beat again
  with split meters, at any time in the scene (it sets every meter that can finish, his too: Together; the result says
  "forced"), as docs/COMPAT.md promises the bridges that use it. The core selftest drives it on a fake clock, and
  `tools/native_ids.py --check` now follows functions that pass a native's name on (two ids were missing unseen).
- **The load's adult check in a few questions** (`feature/hooker-tiers`; the owner: "a better more efficient low
  impact way to do adult check?"): the scripts asked the core about every model at load one at a time (about ninety
  questions with the hooker levels). They now ask in lists of up to 40 (`adultcheck list <key> ...`, one answer line
  with a verdict per model, each exactly what `adultcheck model` answers), a model once however many people and roles
  carry it: three questions. A model with no verdict, or no answer, is refused as before; nothing is kept between game
  sessions; the check of each person at every action is unchanged. An older core is asked one model at a time.
- **The adult check's 10 s memory checks the model too** (`feature/adult-refused-list`, from the performance review):
  a person's answer was kept 10 s by the game's handle alone. Now every ask first sees that the handle is still a
  human ped of the same model, and checks the whole again when anything differs, so a handle the game gives to
  someone else within the 10 s is never taken for the person checked before.
- **A refused list of children's model names, by key** (`feature/adult-refused-list`, defence in depth): a check of
  other mods' child lists against this game build (2026-12-16) found no minor that passes the adult check: the
  game's nine flagged models are refused by the flag and the children's rig, and the other names those lists hold
  (cs_cousin_00 to 02, cs_kats_kid, cs_thomas_kid, cs_thomas_toddler, cs_thomas_baby, cs_rafa, and cs_rauls_son) are
  not in this build at all. These nine are now refused by key whatever the game's data says, should a later build add
  them. The release check's adults item asks each of them.
- **The scripts' bridge sends a few commands at a time** (`feature/hooker-tiers`): VISE gives a script 64 timers and
  the core keeps 64 commands waiting, and every command to the core held one timer until its answer. With the hooker
  levels' models the load's adult checks passed that and the scripts stopped at load. Now at most 24 commands are out
  at once and the rest wait their turn; a command that cannot be sent is answered as "no answer" (fail closed), and an
  error in the load's checks no longer stops the scripts' tick.
- **What other mods rely on** (`feature/compat`, `docs/COMPAT.md`): the
  [Hot-CofVIe ViceNet Bridge](https://github.com/trevaun23/Hot-CofVIe-ViceNet-Bridge) (trevaun23, MIT) drives the mod
  through cmd.txt and reads its log. The commands, log lines and files it uses are listed, every line it reads is
  logged through a named constant (`plugin/core_loglines.inl`), and the core selftest `compat` matches each against
  the bridge's own pattern, with the cmd.txt poll (250 ms) and hotcoffee.ini's order as the scene numbers. The swap
  queue's waiting line no longer reads to it as a refused change. Shows and says nothing new.
- **One place for the people the mod makes** (`feature/made-people`, `scripts/lib/hotcofvie_made.luau`): making a
  person, the core's adult check of that very person (refused or no answer: removed at once), holding her, letting
  her go (she walks off 20 s after a scene, then is removed out of sight, never from a car) and removing her, with the
  scene hold built in (nobody of ours is removed while a scene plays or in the 20 s after it). The street's hookers
  use it first: each made hooker is now checked as a person too, not only her model at load. `script made` says how
  many each part of the mod has made, holds, let go and removed. The meetups' people use it too (her sex from the
  same answer; she leaves his car first, as before); the club's doubles follow. Every making ends in exactly one
  answer (made, or why not, within its own time limit), and each try of the street's says so in one line. Seen in the
  game (2026-12-16: the street's makings and their lines, "1 of 3 near", "no place ... (5 tried)").
- **Tongue movement in oral scenes** (`feature/tongue`): a scene's position can name whose jaw and tongue move
  (`tongue = jason`, `lucia` or both names in `hotcoffee.ini`; Cunnilingus1 has Jason's, SixtyNine1 both). While it
  plays, the jaw opens (12 degrees by default) and the tongue is pushed out (3 cm) and licked up and down (a sweep of
  22 degrees over a 10 degree curl), two licks to each beat of the scene, in step with the clip and closing at the loop's
  wrap; eased in and out over 0.4 s; every amount has a hard cap. It poses the face bones (`FB_Jaw`, `FB_Tongue00` to
  `03`) after the game's own pose pass, as Aim does the body's. A new option **Tongue movement** (on by default) on the
  Hot coffee page's options. `tongue test <jason|lucia|player> [jaw] [out] [sweep] [licks per second]`, `tongue set
  <jaw|out|sweep|curl|lps|lpb> <value>`, `tongue proof` and `tongue off` try and tune it without a scene. Seen in the
  game by its log lines (2026-12-16, the jaw at 0); it is not known whether the game lets its facial bones be posed this way (they may not be among the
  posed slots, or a later facial pass may overwrite them): the log says which ("tongue: not possible: ...", and "tongue:
  FB_Tongue02 local rotation after our write: ours kept | overwritten (a later pass owns it)"). The jaw bone is not turned by default (the lips' skin does not follow it: the tongue showed below the
  chin); the mouth opens with the scene's face clip.

## For contributors

- **`perf`: what the mod's tick costs** (`feature/perf`; the performance review of 2026-12-16: measure first). `perf on`
  times each part of the core's tick (the polled commands, the bridge, the key loop, the pad, the prompts, the scene,
  the camera, Aim, body details, the menu, the HUD ...) and the costly helpers (the wall test, the ray, bone reads,
  the player's ped, the people near, a whole adult check, the menu's rebuild), counts every native by name, and every
  10 s logs one line per part (ms a frame, the worst, calls a frame), the natives' count and time a frame with the 15
  most called and the 15 costliest, and the frames and log lines. Each report also gives the frame time (the time between two ticks: its average and its worst), the scene's states in the window (idle, starting, playing, finishing) and the pose pass's writers (every skeleton counted, one in 64 timed). `perf dump` reports now, `perf off` stops. Off (the
  default) it costs a bool's test per part. Measured in the game (2026-12-16): idle under 0.4 ms a frame (the core and the
  scripts together), a scene 0.8 to 2 ms.
- **Less work when nothing of ours runs** (`feature/perf`, the review's two safe idle fixes, before any measuring): the
  sweep over every key (it told the keyboard was in use: 247 reads a frame while no key came in) runs at most every
  30 ms; and with no menu, scene, cuddle, typing or prompt of ours up, the pad's buttons are read in turn (the menu's
  LB, RB and Menu and the prompt's button every frame, the others every fourth frame) and the stick not at all.
- **`script perf`: what the scripts' tick costs** (`feature/script-perf`). `script perf on` times each section of the
  scripts' tick (the prompt's read and draw, the status, the scene rows, the people and the page, the made people, the
  club, the meetups, the street, the phone, the lines ...) and counts the scripts' natives by name; every 10 s one line
  in VISE's own log (not through the bridge): the tick's average and worst, VISE's own count for the script (its
  timers against the 64 a script may hold, its memory and how it grew), the costliest sections, the natives a tick with
  the 15 most called and the 5 costliest, storage writes, the bridge's commands a second, out and waiting, and the
  table sizes (people met this session, street hookers, club dancers, made people). `script perf` says it now,
  `script perf off` stops. Off (the default) a section costs a flag's test. Shows and says nothing to the player.
