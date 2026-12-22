# Hot CofVIe 1.3.1: what is new

Every change of 1.3.1, by part; each says whether it was seen in the game. The summary: [RELEASE-NOTES-1.3.1.md](RELEASE-NOTES-1.3.1.md).

## Fixes (from players' reports)

- **Body detail styles no longer vanish one by one** (`fix/body-details-watch`): a style that was not on yet 1.5 s
  after the pick was left out for that character; now it is checked again at 4 s first, and a new pick waits until
  the last one is checked. The Body details page has **Try all styles again** (the styles left out this session are
  offered again). Not seen in the game yet.
- **Put back and clothes changes no longer crash on someone who is gone** (`fix/look-guards`): a change waited up to
  6 seconds for her clothes to load and kept handing the game a person who had left the world or died meanwhile; it
  now gives up with a line in the log, and Put back checks first that she is still there. A fault in the game's own
  outfit builder is caught: the game's lock is let go (it could hang the game) and that person is not built again
  this session. A change that drops pieces of a street person's look the mod cannot name logs them ("dropping N
  unnamed item(s)"), to find the pieces behind a reported missing face. A face lost after changing a street person's
  clothes in 1.2.0 or older is fixed since 1.3.0. Not seen in the game yet.
- **The controller works again after an alt-tab** (`fix/pad-after-alt-tab`): Alt's key-up went to the window that
  took the focus, so the mod kept Alt as held and took every controller press for the keyboard's echo, in the menu
  and in scenes, until Alt was pressed again in the game. A key now counts as held only while it really is down and
  the game is in front. Not seen in the game yet.
- **"Nobody to pair with" while a marker stood over a person** (`fix/select-marker`): on the Select page the marker of
  the person Look at (numpad 9) would take looked like the selection's. It is now a white outline (the selection stays
  pink and filled), and when nobody is selected the message says to press numpad 9 to select the person in the middle
  of the screen. That person is never the partner without being selected. Not seen in the game yet.

## Aim

- **Aim goes in** (`fix/aim-insert`): the chain was aimed at her opening itself, and the pose pass stops a chain at
  what it points at, so its tip stayed at the entrance. It is now aimed through the opening, along the line from his
  chain's base, to a point **Aim depth** past it (the Dev page, beside Aim length and girth: 0 to 10 cm, 6 by
  default), and may grow to get there: toward her pelvis as far as 1.3.0 let it grow to reach her opening (1.6 times
  its length), in her mouth and hand 1.3 times: the stroke slides it in and out. The log names the depth used (her
  mouth at most 5 cm, her hand 3) and "her lips" when it goes in by them. In oral scenes
  through her lips into her mouth (5 cm at most); in hand scenes into her palm and 3 cm through her grip (it was
  aimed at her wrist). `aimdepth <cm>` for tests. Not seen in the game yet.

## Body details

- **Other skin tones' parts hold** (`fix/followups`): the game takes a vulva other than Lucia's, or a penis other than
  Jason's, only while its content tag for the lower layers is on, and its look capture drops such a part while the tag
  is off (why the apps' people's tone vulvas were refused). The tag is now switched on while such a part is put on or
  worn by someone the mod gave it to, and off when nobody wears one, when the core unloads or reloads, and at the
  core's start if its last copy left it on; never put off when the game or another mod had it on first. Each change
  is in the log ("the game's content tag on/off"). The Dev page's **Body parts: the game's content tag** off keeps
  1.3.0's way (never touched); the choice is kept across restarts (`bodytag` in `hotcoffee_options.ini`). The game's functions are tested byte by byte first (another game build: never
  called). Seen in the game: the tag goes on and off as it should.
- **Every adult partner gets body details in a scene** (`fix/npc-body-details`): a partner who is not a
  story character and wears no genitals or nipples (a selected person, a street pickup, a club dancer, an app's person
  made without her profile's body) gets the details a profile has when the scene undresses her: Olive nipples, Warm
  areolas and the game's own vulva, one a build, each checked, left out on a model that refuses or resets them. Only
  after the adult check (and the body-details way checks again); they come off with her look at the scene's end,
  and a scene that ends before they are all on stops them there (nothing is built on her dressed). The scripts hold
  the olive tone's source model first, as a meetup does (the Olive nipples were refused without it); a style refused
  here is not left out for that model for the rest of the session. A model that resets the look gets back what she
  wore just before that style, still undressed, never her clothes in the middle of the scene. A man
  without genitals gets Jason's own penis shape (the one the game's genital whitelist allows), in Jason's tone. Her
  skin tone is not read yet. Not seen in the game yet.
- **A meetup's olive, deep brown and fair tones get their tone's own vulva**: with three things true at once (her
  tone's source model held in memory, the content tag on, the part's plain type), 2B55A578, CDA1A082 and F4E0C036
  held on Valeria in the game. Light and tan are not proven yet: those people keep their own. A source model is now held with every outfit of it the
  people data lists (up to 16): a model's parts may sit in different outfits. `bodydetails outfits <model>` reads the
  game's outfit list for a model (read only, adult models only); not trusted yet: three models gave the same list.

## LarpCity's keys

- **LarpCity's `controls.ini` is read** (`feature/larp-controls`): the mod reads the keys LarpCity gives each pad
  button (its `controls.ini` where LarpCity looks for it, or its Classic PC layout when there is none), so a scene's
  keys are your LarpCity keys and the game's own prompts, which name them, are used on its keyboard too. A name or
  key the mod does not know in it, or `LARP_CONTROLS=native` / `pad`: as in 1.3.0 (vodka's default keys, the mod's
  own rows), with a line in the mod's log saying why. Not seen in the game yet.
- **One press, one meaning**: a key your runner gives a pad button that the scene acts on is no longer also one of
  the mod's own scene keys (E finish, C camera, Esc stop, the numpad's). With vodka's default keys nothing changes
  (their E, C and Esc are buttons no scene acts on: the d-pad's right, the right stick, Menu). On LarpCity's Classic
  layout E is its Y (the next position), so E no longer also finishes there; C and Esc stay. Not seen in the game
  yet.

## Defaults and small changes

- **Bonuses after a finish are off by default** (`small/defaults`): a satisfied finish fills health, stamina and focus
  only when **Bonuses after a finish** is switched on (the Hot coffee page); a choice you saved keeps its value. Not
  seen in the game yet.
- **The Hot coffee prompt can be hidden** (`small/defaults`): the Dev page's **Hot coffee prompt** (`coffeeprompt`, on
  by default) hides the Hot coffee line at a person and in a car. Not seen in the game yet.
- **A finish with the other story character counts** (`small/defaults`): a satisfied finish with the other story
  character, Auto play off, raises your relationship one step (kept per player character); Auto play, a stopped scene
  or another partner change nothing. Not seen in the game yet.

## Setup

- **An install list, and setup.cmd uninstall** (`feature/install-manifest`): setup lists what it installs in
  `plugins\hotcofvie\installed.txt` and takes out what a later version no longer ships; `setup.cmd uninstall` shows
  the list and asks. Your own files and any file you changed stay. Tested on a made-up game folder; not seen in the
  game yet (one real update over a 1.3.0 install is still to be run).
- **LarpCity's link is its mirror** (`fix/review-1`): LarpCity's GitHub repository is gone; README, CREDITS and the
  dependency review link https://git.larpcity.xyz/larpcity/larp/releases.
- **The tools' own tests in one run** (`feature/selftests`): `python -I tools/selftest.py`; the release check runs it
  after setup builds. Not seen in the game yet (not run in a release check yet).
- **Setup with VISE's folders on another drive** (`fix/review-1`): when vise.ini's plugins or scripts folder is on
  another drive than the runner, the install no longer stops at its install list: those files are left out of it
  (setup and uninstall never take them out), with a line saying so.
- **Setup stopped on VISE v0.6.0's own vise.ini, and took paths badly** (`fix/setup-paths`): reproduced offline, not
  yet seen on the player's machine. (1) VISE v0.6.0's bundle `vise.ini` no longer lists `enable_overlay` (VISE's
  default is on); setup read a missing key as off, failed its check "VISE's overlay is on" and stopped before it
  installed anything, so VISE listed none of Hot CofVIe: a missing key now counts as on. (2) Setup's questions refused
  a path to `vodka.exe` itself (a dragged exe), a line copied from setup's own list (`1. X:\...  (VISE installed)`),
  `'single quotes'` and PowerShell's `& 'path'`; all are taken now (the same for the game folder). (3) A `%` in a
  folder name made setup.ini raise an error. (4) The check now fails, with the reason, when vise.ini's `plugins_dir`
  names a folder VISE refuses (a drive letter, `..`: VISE then reads `plugins\` and would not list the mod); the end
  of an install says the exact folder it installed into and how to check that VISE sees it. Only suspected: a stale
  saved runner in setup.ini, two VISE installs, or the mod refusing to start in VISE (its log, `hotcofvie.log`, says).

## Under the hood

- **The game's locks let go after a fault** (`fix/review-1`): a fault inside the game's content tag switch or a
  prompt's text no longer leaves the game's clothing or UI lock held (the game would have hung until its stall
  watchdog ended it). Tested with a stand-in lock and a work that faults.

## For contributors

- **Animation files, tooling only** (`feature/anim-files`): `tools/hcs.py` compiles a hand-written text keyframe file
  (`.hcs`: pelvis place, turns and per-bone rotations at phases of a loop) and `tools/hcm.py` reads and writes the
  binary intermediate (`.hcm`, "HCM1"); `tools/hcm_from_pose.py` exports any built scene to one. Nothing in the game
  reads these files yet (no encoder to the game's patches, no player), so nothing changes in play. Tested offline
  (`tools/test_hcm.py`, part of `tools/selftest.py`); see CONTRIBUTING.md.
- **Tests and changelog entries in files of their own** (`org/parallel`): the core selftest's checks live in
  `plugin/selftests/<module>.inl` (one function per module; each file registers itself; one sorted include line per
  file in `plugin/selftests/all.inl`) and the run prints one line per module (`--reverse` runs them the other way
  round); the changelog is one file per change in `docs/changes/`, assembled by `tools/changelog.py` at release time
  (not kept in the tree before: branches never touch one shared file); `tools/check_repo.py` checks the fragments.
  See CONTRIBUTING.md.
- **The positions are one file each** (`org/poses`): `tools/pose_builder.py` held every position (4,280 lines), so every
  feature that added or tuned one edited the same file and parallel work collided. Each position is now a class in its
  own file in `tools/poses/` (`cowgirl.py`, `missionary.py`, `prone.py`, ...; the car scenes in `carlap.py`, ...),
  registered by name with `@register("<name>")`; `tools/poses/__init__.py` imports every module in the folder in
  sorted order, so a new position is only a new file. What the positions share is in `tools/poses/common.py` (the
  rig, the pose builder, the contact and gaze helpers, `Scene`) and `tools/poses/common_car.py` (the cabin and
  `CarScene`). `tools/pose_builder.py` keeps the scene parsing, the gaze and head pass, the report, the preview and
  the command line, and everything it defined is still importable from it. No pose, number or formula changed: all
  47 scene builds (setup's scenes, every position's defaults, the example pack's) are the same bytes before and
  after. Setup's stamps now count the files of `tools/poses/` as build inputs, so the first setup after this
  rebuilds the scenes once.
- **Commands in a table** (`org/registries`): each command (cmd.txt, the scripts' bridge) is registered by the module
  that owns it (`HC_COMMAND`, `plugin/commands/<module>.inl`); the dispatcher looks the name up, and `help [text]`
  lists every command with its first line of use. The same commands as before, the same log lines.
  The saved options are registered beside their variables (`HC_OPTION`) and written in name order; the same names.
  The Hot coffee page's option rows and its Dev rows are registered by their modules with a place (`HC_PAGE_ROW`,
  `plugin/rows/<module>.inl`); the same rows in the same order.
  The scripts' commands are a table too (`Commands.add`, `scripts/lib/hotcofvie_commands.luau`), run in the same order.
- **Tests that set options and run anywhere** (`fix/review-1`): `option <name> [value]` reads or sets any saved
  option by its saved name (`option coffeeprompt 0`); the battery's Cinematic item switches the bonus on for its
  finish and puts it back, and the edge item finishes a scene with it at its default (off) and checks no bonus
  comes; the core's key tests no longer read a bindings.ini that happens to sit above the temp folder, and the
  scripts' story bond test keeps its stand-in record out of the player's stored ones.
