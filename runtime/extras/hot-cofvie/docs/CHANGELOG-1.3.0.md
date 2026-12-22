# Hot CofVIe 1.3.0: what is new

Every detail of what 1.3.0 brings after 1.2.0. 1.3.0 is released: the tag `v1.3.0` on `main`, 2026-12-15 (the work
of 2026-12-14 and 15). [RELEASE-NOTES-1.3.0.md](RELEASE-NOTES-1.3.0.md) is the summary. What has not been seen in the
game is marked so.

## Scenes in cars

- **Four scenes in a car's front seats**: Car: on his lap, Car: oral, Car: on his lap, facing away, and Car: her
  hand. Sit at the wheel of a standing car with your partner in the front passenger's seat; the Hot coffee page then
  offers these, and only these. Each of you plays from your own seat, with the undress, the beats and the finish of
  any scene; at the end both of you sit as before.
- **Built for the car you sit in** (the Windsor from its measured seats since 2026-12-14): each scene is built per
  measured car (a sedan, and the Buckingham Windsor Drop with its lower roof and farther wheel) by
  `tools/car_build.py`; setup builds them. In any other car the sedan's build plays.
- **The cabin camera**: C cycles three views (from the windscreen, from her window, from the back seat) and the free
  camera.
- **The cabin camera keeps out of the bodies and the wheel** (2026-12-15): the windscreen's view stood 15 cm from the
  wheel's rim and inside whoever leaned over it. Each view now has several places and takes the first that is clear
  of both bodies and the wheel, looked at again twice a second; with a head at a lap (oral) the windscreen's view is
  from over the wheel. Seen in the Windsor (all four scenes) and the sedan. For tests: `carscene cam N` in a page
  scene, `carscene place N`, `carscene camfit 0|1`.
- **Close, Wide and Orbit step out of the bodies** when they would stand in them (the pair on the floor where they
  stood): a turn, a rise or a step, the least that clears them with no wall in the way (`camfit 0|1`). In the open it
  changes nothing (seen); its moves between walls have not been seen in this version.
- **A Hot coffee line at the wheel**: with your partner beside you in a standing car, one line offers a car scene.
- **Getting into a car together**: a street pickup you paid, a meetup's person or a companion gets into your car's
  front passenger's seat when you sit at its wheel, and out when you get out, by the game's own moves. Never during a
  scene or within 20 s after one.
- **A street pickup's scene in your car**: if you sit at a car's wheel as she reaches you, or get in within 10 s (a car
  standing within 10 m), her scene waits until you both sit and the car stands, then plays in the car. Paid once it
  has started, as before.
- **Meetups from the driver's seat**: booked while you sit in a car, she appears beside it, comes over and gets in.

## Aim

- **Aim poses him after the game's own pose pass** (VISE 0.6): any angle in front of him, aimed at the partner in any
  direction, eased in and out, and a size while raised (Aim length and Aim girth, 80 to 150 %, 110 % by default, on the Hot coffee
  page's Dev). A scene can name what Toward the partner aims at (`aim = pelvis`, `head` or `hand` in hotcoffee.ini;
  Car: her hand aims at her left hand, its variants take their base's). Aim angle's Low, Medium and High are about 50, 105 and 120 degrees from straight down. On an older VISE
  Aim sets the game's physics as before (25 to 68 degrees forward, no size).
- **Aim's target on her**: toward her pelvis it aims at her opening, 14 cm below her pelvis bone and 4 cm to her
  front (read in the game), and the chain may grow to 1.6 times its length to reach her.
- **The scenes lined up with the game's bodies**: her opening 6 to 7 cm from his chain's base at the deepest and
  within 14 cm at the top (the cowgirls 15, a shorter ride), so the chain goes into her and not through her; she is
  moved, the poses kept. The lotus scenes are as near as their poses allow. docs/ALIGNMENT.md has each
  scene before and after. Seen in both cowgirl scenes: the chain goes up into her (before, it showed behind her).
- **The clipping left over, fixed in the builder** (seen in the game 2026-12-15: Doggy1, Spooning1, both cowgirls with
  Lucia, the Windsor's facing away with Valeria): in doggy his hands now reach her hips
  (they stopped 3 to 4 cm short) and his fingers stay out of them; spooning is posed anew (her hips tipped back and
  her top leg lifted, his hips forward under her) and comes into the chain's reach, 6.8 to 11.5 cm (16 to 23
  before); in both cowgirl scenes his hips no longer go into her knees; in the Windsor's Car: on his lap, facing
  away, her hands rest on the dashboard either side of the wheel, so her forearm no longer goes through its rim.
- **Partners of other sizes line up too**: measured in the game (thigh and calf, `legs`), Valeria and Vicki have 1.06
  of Lucia's leg, Pricilla Pace 1.03, Nicole and Malena 0.97. A partner's pelvis lands where the clip puts it, whatever
  her size, so her opening stays within about a centimetre of Lucia's and the scenes need no correction (seen:
  StandingDoggy1 with Valeria, her hips on his line). Her feet and knees can be a few centimetres off the surface.

## More positions

- **A scene pack with five new positions** (`packs\more_positions\`, "More positions" on the Hot coffee page): a
  standing carry (he holds her up by the waist, her legs round him), lying side by side, face to face (the hips
  together, the chests apart, her top leg over his), prone from behind (on a bed), on his lap facing away (at a sofa's
  edge, her feet on the floor) and standing face to face (her leg lifted round his hip, his hand under her thigh;
  seen in the game 2026-12-15, with the prone and the sofa scenes). A pack's scene may now set `aim`. All five are
  lined up with the game's bodies from the start, and each has its own camera shots. Not in the mod's own scene list,
  so the release check's scenes stay the same. All five seen in the game (2026-12-15): the carry with a made partner
  in the open, side by side there and on the bed with Lucia, and the three above.
- Scene packs can name only the positions the mod's own scenes or its own packs use (new ones, the car poses, once
  they are real in the game).
- Left out: kneeling from behind with her upright. The builder's arms cannot go round her (two joints went through
  her chest and arms), and with her hands behind her head his chest stayed about 8 cm from her back; it is kept for
  a later version.

## The phone pages in the phone

- **With the phone up, a page lies in the handset's screen** (2026-12-15). It was an upright box over a handset that
  is held tilted: it covered the bezel and stood out past it. The page is now laid out along the screen's own slanted
  edges, so it reads as an app on the handset. Measured and seen in the game at 16:9 for Jason and for Lucia, each on
  foot and at a car's wheel (the same in the sedan and the Windsor). Other window shapes use the same places scaled (not seen
  yet). `script phone quad <8 numbers>` sets the screen's corners for where you are, `clear` forgets them, `off` shows
  the rectangle as before.
- It is drawn over the picture, not into the game's own phone screen (that needs a patched runner, as in pull request
  #8). The page is on the handset only while the game's own handset state says it is held up (9: read for Jason and
  Lucia on foot and at a wheel); while one of the game's calls only rings (15) a page shows as the panel beside, not
  in the middle of the picture (the release check's apps pictures showed that, 2026-12-15).
- **A page closes when a scene starts** (it stood over the scene's button rows), and the scene's rows can no longer
  be drawn twice for a moment (both from the release check's pictures, 2026-12-15).

## Hot coffee on focus

- **Hot coffee from the game's own focus**, as Greet and Taunt work: hold the aim on a partner within 3 m and a
  **Hot coffee** line shows on the mod's prompt button; its press starts one of the lying scenes with them (on the
  nearest bed by Where for the other story character, where you stand with anyone else). A partner: the other story
  character, someone who has said yes, or someone with you (a companion, a meetup's person) while People can say no is
  off; never a stranger. "Hot coffee on focus" on the hot coffee page turns it off. Not seen in the game yet.

## Playing as Lucia

- **The player takes the woman's part** of a pair as Lucia, and also as a woman who is not a story character, with a
  man as the partner. The apps' people, the street pickups and the club's dancers are women, so with them she plays
  the man's part. Car scenes are refused as Lucia (play them as Jason). Seen: a bed scene with Jason has the roles
  right, with Aim on him; with a made woman she takes his part.
- `script swap lucia|jason` (tests) makes her or him the player when that person is in the world, in the mod's own
  script (the way of VISE's example protagonist switcher, which need not be installed). Not in a scene or within 20 s
  of one.

## Controls on every device

- **Leaving a scene dresses you both and stands you up**: a scene that undressed the pair puts both back as they were
  when it ends, however it ends (a cuddle that follows keeps them as they are). Stop (the keyboard's stop keys, Y on a
  controller, Leave after the end) now goes out as a finish does with Cinematic on: black, both stand up and dress
  behind it, then the picture clears; before, they stood up in view and stayed undressed. A stop after a finish keeps
  the finish's bonus. Seen (2026-12-15): Missionary1 with Lucia stopped, both dressed as before it, a cap taken off
  with the clothing tools still off ("2 of 2 dressed again as before the scene"); the stop going out through black
  with Cinematic on seen too.
- **Night Market is now "After Dark"** on the phone (the name only: its page, files and settings stay as they were;
  `market_name` in the people data turns it back). Palmline keeps its name.
- **Club visit is now "Club VIP"** on the phone: since its own visit was taken out it is the help for the game's VIP
  (where the clubs are, how a dancer offers it, when Tip for more comes), how the VIP stands, the tip's row when
  offered and the dancers' undress option.
- **Clubs**: nothing of the mod's over the game's own flow any more (no prompts, message boxes or stage names in the
  world). In the game's own **VIP**, **Tip for more ($500)**: the mod's line on its button (`tip_key` in `keys.ini`),
  and the menu's top row; a scene from the seat you sit on, paid once it has started, played by the dancer's double
  while she is hidden (the game's VIP pulled her out of our scenes every few seconds); after it she is back and you
  are dressed as before. The page's own visit (talk to a dancer, the private dance and its scene, from pull request
  #8) was taken out in favour of the game's own VIP, which the game offers itself (a dancer by the bar asks you for a
  dance).
- **A controller plays a scene**: RB held goes faster, LB changes the camera, X / B the next / previous position,
  Y ends, A finishes (from 10 s on), RT hits the beat with Auto play off. The keyboard keeps its keys. On foot the
  scene's button rows are the game's own prompts (below). Seen working by the owner on 2026-12-15.
- **Auto play has its own switch in a scene**: D-pad left on a controller, the Left key on the keyboard; its row says
  (ON) or (OFF).
- **The mod's messages stay its own small line at the top right** (seen). They are not shown through the game's
  hint box or notifications (tried for one evening and taken out: they stay too long and take too much of the screen).
- **Keys that clash with nothing**: vodka keeps F5 to F10 for its own hotkeys (F5 on-foot mode, F6 cursor lock, F8
  auto-center, F10 settings), and the mod's F5 menu and F8 phone launcher pressed them too. Setup now picks keys free
  on your runner: on vodka the menu is **F11** and the phone launcher **F12** (seen); LarpCity keeps F5 and F8. A vodka
  player with F5 saved is asked once. The launcher's key is now `launcher =` in `keys.ini` (F1 to F12, Insert, Home
  or End).
- **The mod's prompt lines** (Tip for more, Pay for services, Hot coffee in a car) use one button: D-pad down on a
  controller; on the keyboard, the key your runner's `bindings.ini` gives that button (Down on vodka's defaults, read
  again when you save that file). On foot the line is one of the game's own prompts (below); at a car's wheel and
  in the club's VIP booth the mod draws it, as before. `tip_key` in `keys.ini` names the button; an old key such as
  T still works. The lines hide while the phone is up (the game takes it out by itself now and then, about every
  6 minutes in testing) or the menu is open; each press near one says in the mod's log whether it was taken, and if
  not, why (`prompt: DOWN pressed (the key) on "Hot coffee"`, or `... "Hot coffee" not taken: the phone is up`).
- **The game's own prompts, on foot**: on foot a scene's button rows and the prompt lines (Hot coffee, Pay for
  services) are prompts the mod registers with the game, one per row on the game's menu action of its pad button, so
  the game draws them in its own font and order, with a controller's buttons and, on the keyboard, the key your runner
  shows for that button. They follow a rebind in the runner and the device used last. Intensity is one prompt with
  both arrows. Seen on the keyboard (vodka v0.7.1): Missionary1's six rows, gone at the scene's end, and the Hot
  coffee line; on a controller, a scene seen working by the owner (2026-12-15). LarpCity v1.3.0, keyboard: the mod's
  own rows, seen in the release check's pictures.
  On LarpCity's keyboard the game's prompts are not used (with a controller they are): the game would name
  LarpCity's key for each button, which the mod does not read there.
- **The mod's own rows and line, as before, where the game's prompts are not used**: in a vehicle (the car scenes'
  rows, the Hot coffee line at the wheel), for the Tip for more line in the club's VIP booth, with the free and first
  person cameras (their mouse rows), on LarpCity's keyboard (the rows name the keys the mod reads there, vodka's
  defaults), on a game build the mod does not know (it checks the game's code before the
  first prompt; a fault turns the game's prompts off until the game restarts), and with the new option **Prompts** on
  the hot coffee page set to **The mod's** (The game's own by default; saved as `gameprompts` in
  `hotcoffee_options.ini`).

## People

- **People keep all of their own look**: before the mod first changes someone's look (a scene's undress, the clothing
  tools, a meetup's body details, the club's double), it holds her model's own outfit, so the game keeps its parts
  loaded. A rebuild no longer loses the small items only that outfit kept (Pricilla Pace lost 13, body parts and her
  areola, for the rest of the visit before), and Restore look puts her back whole. The outfit is let go when she is
  gone.
- **No rebuild of a person's look is worn when it would leave her without her own skin, head or hair** (the game can
  stop holding them loaded on a person it made): the look is not changed, and she is put back as she was when the mod
  holds that look. Put back on people from the street can be used again (her look from before the mod's first change
  stays held while she is around).
- **People who come along stay with you**: a street pickup with you, a meetup's person and a companion join your
  group as allies, ignore what goes on round them, and are put back into your group if the game takes them out of it
  (checked every 2 s);
  one who starts walking off is called back. They step out of your group for a scene and back in after. Not done to
  anyone a game script owns. A companion keeps up on foot (seen: about 2 m behind after a walk, 8 m just after a run,
  5 m five seconds later).
- **Body details one style at a time**: a meetup's profile puts on nipples, then areolas, then the vulva, each checked
  on its own; one she wears already is not rebuilt.
- **Profiles' body details**: every profile's vulva is now the game's own (5BA5864B; the five the profiles named are
  not in this game, and the build refused them on every body), and Chloe's nipple is Mandy's (the old one was
  refused); Vicki has her own model's again (C4F3ABEA, see the fixes); a profile can name a variant
  (`item:variant`). Surveyed on 28 people with a settled look.
- **Meetups**: her profile's body details wait until her own look has settled (a person just made is still getting
  it; what was put on her before was lost: that, not her model, is why the profiles' details failed). They go on
  where her model takes them; if the game resets her look after them she is put back as she was (a defect: it could
  leave her without some of her clothes). The survey says when a later build takes an earlier style off.
- **Body details by skin tone** (being tested): each person of the apps has a tone (light, tan, deep brown, olive,
  fair). Before her body details go on, the models that own her tone's parts have one of their outfits held, so the
  game has those parts loaded, and her tone's nipples go on. Her tone's own vulva stays refused by the game even with
  its model loaded and the right variant (seen 2026-12-14: 2B55A578 v4 on an olive person; it fits the game's list of
  allowed genitals, which holds only Jason's and Lucia's, by VISF's account), so she keeps the game's own vulva item
  (5BA5864B) as before. Seen with the apps' test on After Dark (then Night Market)'s
  Pricilla Pace (light): her tone's sources held before the build and let go after.
- **Street pickups as Lucia are men** (2026-12-15): eight of the game's own nightlife men's models (each through the
  adult check, its vagrants as the fallback), the same flow and price; the role follows who plays. Seen at Jack of
  Hearts' door (`street test`: ok). The street's men have no chain bones, so Aim has nothing to pose on them.
- **Street pickups are the game's young women of the night**: the one who comes out near a spot is one of eight of
  the game's nightlife, glam and promoter models (each checked by the adult check at load); its vagrants, one of whom
  was the pickup at a club's door before, only when none of those passes. A vagrant you focus is still offered,
  anywhere, as before. Seen in the game at a spot (2026-12-15).
- **Street pickups**: offered at the spot you stand at; a person who does not appear is tried at the next place; twelve
  places round you instead of a line.
- **Street pickups**: Pay for services goes straight to the scene: she comes along, and the scene starts where you
  stand once she is with you, paid once started. She stays after it (pay again for another) and leaves 45 s later;
  each scene's end dresses you both as you were before it.
- **Street pickups**: Pay for services on one of the game's vagrant women you focus now shows (the focus never
  reached the scripts before). No one is made while you are inside a building; someone the game puts in another
  building than yours is placed again.

## Fixes

- A car standing on a slope or up a kerb is read in its own axes (its seats no longer read skewed); its pitch and roll
  are given in degrees.
- The checks of a person's look read what she really wears (her equipped state), not only the game's copy of it.
- A look that could not be put back after a meetup's body details is said so (and the release check fails it).
- Someone getting into your car waits until you are seated.
- In a car, your partner is the person beside you: the other story character somewhere else in the world was taken
  before, and the car scene then did not start.
- Vicki's body details go on at a meetup again (her model's outfit held, her look no longer resets), with her own
  nipple style (C4F3ABEA; the one she had been given in its place was refused on her).
- The people's pictures on the phone pages are back on VISE v0.6.0: they had stayed off because of a wrong version
  test (the Luau plugin's own version was read; now VISE's ABI). Seen: After Dark's page with Pricilla Pace's portrait.
- The cuddle's camera never shoots from the far side, where the nearer back hid the other person (seen).
- Scenes with people from the street, the apps and the clubs keep their animation through every speed change and
  from the first frame: before, each change of speed left her waiting about a second without it (and the game could
  give her a task of its own then: what looked like the club's VIP taking its dancer back). A scene starts in 0.1 s
  instead of 1.3 s.
- A prompt line is no longer drawn over a scene's button rows.

## For testing and research

`script swap lucia|jason` (makes her or him the player when that ped is in the world near you; the way of VISE's
example protagonist switcher, which need not be installed), `aimoff <down cm> <front cm> <stretch>` (where Aim's
target is on her, and how far the chain may grow), `aimway springs|pose` (Aim's way: the springs even with the pose
hook, or back), `aimsize <length %> <girth %>`, `pose hook|target|find|verify|scale|lift|clear` (the pose pass,
research), `bodydetails look pelvis|chest [m] [degrees round]` (the look camera, from any side), `keeplook` /
`restorelook` (the kept look is on disk too: `runtime\keptlook.txt`, it outlives a core swap), `hotcoffee pick car`
(a car scene), `ride <lo> <hi> in|out`, `carnear [m]`, `script car make <model> at <x> <y> <z> <heading>` (a car at a
known flat place; `script car make <model> [m]`: beside you, metres to your right, negative to your left; `script car
make <model> road`: on the nearest road node, along the road; the car made last is removed by the next `car make` or
by `script car remove`, unless someone sits in it), `carscene cam 3` (the back seat's view), `carscene place N`,
`carscene camfit 0|1` and `camfit 0|1` (the cameras' places clear of the bodies; on by default); `carseats` reads a
car in its own axes with its full rotation (a car standing tilted reads as on the flat; pitch and roll in degrees).

`seat` (with the scene's place), `hotcoffee pick seat [n]`, `putback player | <lo> <hi>`, `bodydetails survey`,
`bodydetails forget` (the session's models that reset the look and refused styles forgotten: a model tried again
without a restart), `lookcheck player|<lo> <hi>` (the reads of what someone wears side by side: the mod's record, the
game's copy, and whether each item is in use on her), `script outfit hold|release <lo> <hi>` (her model's own outfit
held or let go by hand; `script outfit release all`), `script outfit probe <model>` (one person of that model made,
her outfit read, removed), `speech <context> [me] [force]` (one of the game's speech contexts on your partner or you,
e.g. moan_intimate, kiss, laugh_intimate, sigh_low, sigh_high; the game's native refuses every one of these on a made
woman, in both hash forms, forced or not, as VISE's notes say, so the scenes' voice stays as it is: research only),
`tipkey` and `carpair` (what the scripts ask the core: the prompt lines' button and its key; whether a car scene
could start), `script source hold <lo> <hi> <tone>` (a tone's source models held for her), `looklike`, `hide`,
`show`, `lookitems`, `posof`, `script club vip test` (the release check's club item runs it; the nearest dancer
stands in for the VIP's), `script club tip [n]`, `script club double look`, `script money give <n>` (the test
wallet).

The game's own prompts: `nprompt on|off`, `nprompt add <INPUT_NAME|hash>[+<second>] <words>`, `nprompt clear`,
`nprompt state`; `nline <button> <words> | off` (the scripts' line as a game prompt).

Tools: `tools/car_build.py` (`--car`, `--from-log`, `--name`, `--report-only`), `tools/survey_table.py`.

## Known issues

- The back seat has no scenes yet (its bench is still to be measured).
- As Lucia, the men for the apps are not in yet (the street's are); the club as Lucia is not seen yet.
- A partner taller or shorter than Lucia (up to 6 % in the people seen) keeps her feet and knees a few centimetres off
  the surface she is planted on (no correction: the game's leg IK on her is not tried yet).
- The prompt line's button, D-pad down: on foot the game only shows its HUD with it, and at the wheel it starts the
  car scene (both seen); in the VIP booth it is still to be confirmed. The tip there is the mod's own line, drawn
  above the booth's own prompts (they hid the prompts mods made another way); Tip for more has not been seen in the
  booth since the prompts changed.
- On a PlayStation controller the mod's own rows show the Xbox button's picture (the game's art they draw from is the
  Xbox set; the d-pad looks the same); what the game's own prompts show there is not seen yet.
- On LarpCity's keyboard the scene keys are vodka's defaults (Shift / Enter, R / Backspace, Space, F, the arrows),
  and the mod's own rows name them: LarpCity's own key choices in `controls.ini` (keys per action, not per pad
  button) are not read yet. A controller plays as on vodka, with the game's own prompts.
- The tones' own vulva items are refused by the game (its list of allowed genitals); lifting that would need a direct
  call into the game or a VISE native, not decided.

## Setup

- **One build for everyone**: setup always makes the animation library too, so the Animations page is there for
  every player (under a minute more, the first time only; the game can already run). There is no quick or full
  question any more; `setup.cmd full` still works and does the same. The release check builds once (run that way on
  2026-12-15: 19 + 22 items passed, none failed or untried).
- Setup finds LarpCity's `series-x.cmd` for `setup.cmd launch`, says when VISE's Luau plugin (the phone pages, the
  prompt lines) is missing, and builds with Visual Studio 2022 or newer.

### Setup and build (the final build, 2026-12-15)

- **Faster**: every scene build (the 21 scenes, the 8 car scenes, the packs' scenes) goes through one pool, `--jobs`
  at a time; the car scenes and the packs ran one after another before. The plugin's projects build in parallel, and
  the animation library's two catalogues at once. On a clean copy (32 threads): the scene data 409 s → about 75 s,
  the plugin 56 s → 17 s, the animation library 96 s → 32 s (the furniture names as before, about 3 minutes).
- **Only what changed is built again**: each build's inputs (its command with the scene's settings, the bytes of the
  tools it runs, the template clip, the skeletons) are stamped in `data/stamps.json`. Fixes a bug: a scene whose
  settings changed in `setup.py` with no tool changed kept its old patches; and a `git pull` rebuilt everything.
- **The same inputs give the same bytes**: the animation blocks' signatures (a cache key in the game) came from a
  random number; now from the block's own bytes and the patch's name. `tools/test_build_repeat.py` builds a scene
  twice and compares, or compares two builds' data.
- **A failed CMake configure no longer sticks**: its half-written cache was trusted by the next run ("could not find
  CMAKE_PROJECT_NAME in Cache" until the build folder was deleted by hand); now it is made again.
- **The Windows SDK is checked**: without one CMake stopped with "No CMAKE_C_COMPILER could be found"; setup now says
  what to tick in the Visual Studio Installer.
- **Fewer questions**: setup finds the game folder by itself (the usual places, or a Larp folder's `game-dir.txt`)
  and asks only when it finds none or several; the menu key is a key free on your runner (F11 on vodka, F5 on
  LarpCity) without asking (`setup.cmd settings` chooses one; a saved key the runner uses moves to the free one, and
  setup says so). The runner is asked only when several are found.
- **The latest VISE**: setup's hint links VISE's latest release; the one installed is read from its
  `vise-bundle.json`, and setup says when it is newer than the tested v0.6.0 (it should work) or older (update it).
- `setup.cmd launch` opens LarpCity's `series-x.cmd` in its own window.

## VISE

**Tested with the release check on vodka v0.7.1, on vodka v0.7.5 (after a full shader build) and on LarpCity v1.3.0,
with VISE v0.6.0, on 2026-12-15** (vodka v0.7.5 one commit before Aim's new default size, LarpCity with it). The controller's presses on the game's own
prompts and Auto play's switch were seen in the game, not run through the check.

LarpCity: the release check passed on LarpCity v1.3.0 with VISE v0.6.0 (2026-12-15, keyboard; 41 items, its pictures looked over); LarpCity v1.3.1 is not tried. The check's battery now starts
LarpCity with its own data and cache folders, as LarpCity's launcher does (started bare, larp.exe used a new profile
in AppData: the game's first-run screens and a new game).

**VISE v0.6.0 is now the tested release** (setup.py's `VISE_TESTED`; v0.5.2 before). Two things need it: **Aim's
pose way** (its pose hook, `register_hook`, ABI 1.6; on v0.5.2 Aim falls back to the physics' springs) and **the
people's pictures** on the phone pages (its overlay fix, ours; on v0.5.2 the pages go without them). Everything
else runs on v0.5.2: the UI kit's game atlas, the model outfit request and the controller input are all there. On
v0.6.0 scripts tick on every frame; the mod's waits are in seconds, so that changes nothing.
