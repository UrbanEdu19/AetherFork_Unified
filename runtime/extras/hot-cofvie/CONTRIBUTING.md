# Contributing

Read [COMMUNITY_RULES.md](COMMUNITY_RULES.md) first. It covers content limits, game files and credit, and ends with
the checklist every change must pass.

## Layout

| Folder or file | What |
|---|---|
| `setup.py`, `setup.cmd` | the one setup: the checks, the scene data, the build, the install into the runner (the README's quick start says what goes where) |
| `CMakeLists.txt` | the plugin's build and its two selftests |
| `plugin/` | the VISE plugin: `hotcofvie_host.cpp` (the host, `hotcofvie.asi`; its VISE side in `host_vise.inl`, the scripts' bridge in `bridge_host.inl`) and `hotcofvie_core.cpp` with its parts `core_*.inl` (the hot-reloaded core: menu, hot coffee, clothing, animations); `plugin/sdk/` is the host-core API and the menu library, copied code with its own README and license |
| `scripts/` | the VISE Luau scripts setup installs into the runner's scripts folder: `hotcofvie.luau` (the bridge to the core, the phone pages, the prompt lines), the modules it loads (`lib/hotcofvie_*.luau`), and the people's pictures in `hotcofvie/portraits/` |
| `tools/` | the Python pipeline (`setup.py` runs it; the steps are in the README), the animation encoder (`vi_anim.py`), the retargeting (`gtav_retarget.py`, `gtav_pair.py`), the built scenes (`pose_builder.py`, with its contact, clipping and wrist report; the positions themselves one file each in `tools/poses/`), the checks (`check_repo.py`, `battery.py` with its own test `battery_selftest.py`, `release_check.py`; `test_*.py` are single tools' tests), and in `tools/legacy/` the GTA V-only tools kept for development and testing (`anim_qa.py`, `ycd2json` in Rust) |
| `config/` | what setup installs beside the core: the default `hotcoffee.ini` (the scenes), `categories.ini`, `outfits.ini`, `ui.ini` (the menu's fonts), and the wardrobe and outfit name tables in `catalogues/`; `legacy/` holds the GTA V scene list only a development build reads (not installed) |
| `packs/` | scene packs: each `packs/<id>/pack.ini` describes scenes that setup builds like the mod's own (`tools/scene_pack.py`; see "Contributing a scene") |
| `third_party/` | copied code, each folder with its license and a README naming the source commit |
| `images/`, `HotCofVIe.png` | the README's screenshots and the logo: with the portraits, the only pictures in git (`tools/check_repo.py` allows them by place and name) |
| `docs/` | the dependency review (`DEPENDENCIES.md`), the scenes' alignment with the game's bodies (`ALIGNMENT.md`), and a version's changes in short (`CHANGELOG-<version>.md`, made at release time from the fragments in `docs/changes/` by `tools/changelog.py`; every version is in the README's changelog) |

## Working on the plugin

- Build with CMake (see README) and run the selftests; `python -I tools/selftest.py` runs the tools' own tests (the
  scene packs, the survey table, the car scenes' cabin, two builds giving the same bytes; `--battery` adds the
  battery's), as the release check does after setup's data step.
- The VISE scripts (`scripts/`) have no build of their own: the game's loader is the first to parse them. To have
  `tools/selftest.py` compile each one first, give it a Luau compiler: build `luau-compile` from the Luau source VISE's
  own build fetched (no download): `cmake -S <VISE>\<its build folder>\_deps\vise_luau-src -B <a folder>\luau-build
  -DLUAU_BUILD_CLI=ON -DLUAU_BUILD_TESTS=OFF`, then `cmake --build <a folder>\luau-build --config Release --target
  Luau.Compile.CLI`, and set `HOTCOFVIE_LUAU_COMPILE=<a folder>\luau-build\Release\luau-compile.exe` (or put it on PATH).
  Without it the step says "not tried". Never commit the binary.
- While the game runs, copying a new `hotcofvie_core.dll` into `<plugins>/hotcofvie/` (VISE's plugins folder beside the runner: see the README) reloads it in a second. The
  host (`hotcofvie.asi`) needs a game restart.
- The core keeps a log in `<plugins>/hotcofvie/hotcofvie.log`. Commands can be sent through `cmd.txt` in the same
  folder (write `cmd.tmp`, then rename it). See `plugin/core_commands.inl` and `core_debug.inl`.
- Keep the per-frame tick short. The game's own stall watchdog ends the game when a frame takes more than about
  20 seconds. Long work, such as searching memory, belongs in a separate process.
- Natives that build script objects (UI data, some tasks) crash the game when called from a plugin. Don't.
- Calling a new native: run `python -I tools/native_ids.py <VISE's profiles/natives.1.0.2.1.json>` to record its
  permanent id in `plugin/core_native_ids.inl` (the host calls VISE by that id); `tools/check_repo.py` says when one
  is missing.

## Adding a test or a changelog entry

Several branches are worked on side by side, so each test and each changelog entry lives in a file of its own:

- **A test for the core** goes at the end of its module's function in `plugin/selftests/<module>.inl` (`static int
  SelftestXxx()`, returning its fail count: one `std::printf("FAIL ...")` and `++fails` per check). A new module is a
  new file that ends with `HC_SELFTEST("<module>", SelftestXxx)`, plus one `#include "<module>.inl"` line in its place
  in the sorted `plugin/selftests/all.inl`. The run prints one line per module and `SELFTEST PASSED` at the end;
  `hotcofvie_core_selftest --reverse` runs the modules the other way round (no module may lean on another's state).
- **A test for the tools** is a file `tools/test_<what>.py` that runs with no arguments and prints "... test: passed"
  (or "not tried ..." when it needs setup's data): `tools/selftest.py` finds it by its name. A line `# selftest:
  <label>` in it names it in the run; `# selftest: no (why)` leaves it out (a test that needs arguments).
- **A command** (cmd.txt and the scripts' bridge) is a handler `void Cmd_x(std::string c, std::string arg, std::string
  line)` and one line `HC_COMMAND("x", "x <args>: what it does", Cmd_x)` in its module's `plugin/commands/<module>.inl`
  (a new module: a new file and one sorted line in `plugin/commands/all.inl`). `help [text]` lists the table.
- **A saved option** (hotcoffee_options.ini) is one line beside its variable: `HC_OPTION("name", g_variable)` (an int or
  a bool); `option <name> [value]` reads or sets it. Never rename a saved name (the selftest `options` keeps them).
- **A row on the Hot coffee page or its Dev page** is one `HC_PAGE_ROW(kHcRowsOptions or kHcRowsDev, <place>, "Label",
  [](hcv::ui::Page& page) { page.Toggle(...).Hint(...); })` in its module's `plugin/rows/<module>.inl`; the place
  orders the rows (today's are 100, 200, ...: take a number between two). The selftest `pages` keeps today's order.
- **A script command** (a "hotcofvie.script" event, `script <text>` from cmd.txt) is `Commands.add("<name>",
  function(payload) ... end)` in the lib that owns it (`scripts/lib/hotcofvie_commands.luau`; `Commands.ctx.later`
  runs natives on the next tick); a new lib is one `require` line in its place in hotcofvie.luau's sorted list.
- **A changelog entry** is a new file `docs/changes/<topic>.md`: the first line `section: <name>` (a section listed in
  `docs/changes/_head.md`), the second `version: <x.y.z>` (the dot it is planned for), then the entry as a Markdown list item (`- **What changed** (`branch`): ... Not seen in the
  game yet.`). That is all: the assembled `docs/CHANGELOG-<version>.md` is not kept in the tree while the version is
  worked on (`python -I tools/changelog.py [--version x.y.z]` prints it to read; `--write` makes it at release time).
  `tools/check_repo.py` checks every fragment's `section:` and form. The entry of a new feature says in one line what
  it speaks or shows ("Shows: ...; says: ..."; "Shows and says nothing new." when that is so).
- **A line someone says** (a caption, a reply, a message) is a key in `config/lines/en.ini`
  (`<feature>.<moment>[.<kind>] = a variant | another`), read by the core with `LineText(key, kind, {{"name", ...}})`
  (`plugin/core_lines.inl`) and by the scripts from the core's table. No sentence of dialogue is left in code.
  `tools/test_lines.py` checks the file.

## Dialogue check for every new feature

Answer these before a feature is called done, and paste them in the pull request (the owner, 2026-12-16: "Have a rule
to go check what kind of dialogue may be needed for each new feature"; the research: `DESIGN-dialogue.md`).

1. **Moments:** list every moment of the feature where a person would speak: the start, a success, a failure, a
   refusal, a payment, leaving, the end. Mark each as voice, text or none.
2. **Voice or text:** for each, say whether the game can say it (a context the person's voice has: greet_friendly,
   thanks, bye, cheer ... asked with `voiceline` and checked on Jason's and Lucia's side and on one made partner) or
   whether it is text. If text, say where it shows: the mod's line at the top right, the phone, or a prompt. Never the
   game's hint box or notifications.
3. **Keys:** the lines are in `config/lines/<lang>.ini` under `<feature>.<moment>[.<kind>]`, with three variants where
   a moment repeats and a kind for each speaker who can have it: `jason`, `lucia`, `made`, `paid`.
4. **Both player characters:** the lines read right whether the player is Jason or Lucia, and for a made or a paid
   partner (no pet names only the story pair use; the street's people are men when Lucia plays).
5. **Refusals:** every "no" is respected on the spot: no pleading line, no second ask, no penalty text; nobody who
   said no is made to say yes by a later line.
6. **Tone and limits:** 60 characters at most; the game's crude humour is fine; no real names or brands; no coercion
   or threat; everyone involved passes the adult check; nothing that reads as a minor.
7. **Fallback:** when the voice is not there (the voice lacks the line, the call fails, "Partner voice lines" is off)
   the feature falls back to text or silence, without an error and without waiting.
8. **Test line:** `tools/test_lines.py` knows the feature's moments, and the feature logs one line when it speaks
   (`dialogue: <key> -> "<text>" voice=<context or none>`), so a game's log shows what was said.

## Working on animations

- Measure before and after: for built scenes, the report of `tools/pose_builder.py` (contacts, clipping, wrists); for
  the legacy GTA V scenes, `tools/legacy/anim_qa.py`: pelvis gap and height against GTA V, hand and foot contacts,
  pops, the loop seam, and the hand-over to the finish.
- Patches are checked when built (`--check`); keep the worst rotation error under 1 degree.
- In the game, `bonetrace <who> <frames> <bones...>` logs bones every frame, which is what finds shaking.

## Adding a position

A position (a new `pose = <name>` for scenes and packs) is one new file in `tools/poses/`, nothing else to edit:
a class that subclasses `Scene` (from `.common`; a car scene `CarScene` from `.common_car`) with the position's
`extra` parameters and its methods (see a short one such as `tools/poses/cunnilingus.py`), decorated with
`@register("<name>")` (`from . import register`), the name being what `pose = <name>` takes. The package imports every
module in the folder in sorted order, so the file is found by itself; constants only your position uses stay in its
file, and what two positions share goes in `common.py`. Describe the position in `pose_builder.py`'s docstring (its
parameters) and check it with the report (`pose_builder.py <skeletons> <name> --preview out.png`).

## Contributing a scene

A new scene comes as a scene pack: a folder `packs/<id>/` with a `pack.ini` that describes each scene (a position
of `tools/pose_builder.py` and its parameters, and the scene's settings as in `config/hotcoffee.ini`), a
`README.md`, and a `LICENSE` file when the pack is not under GPL-3.0-or-later. Nothing else: no patches, no motion
capture, no pictures (`tools/check_repo.py` refuses them). Setup builds every pack from each player's own game. The
format is in `tools/scene_pack.py`'s docstring; `packs/example/` is a pattern.

1. `python -I tools/scene_pack.py new <id> "<name>"`: a skeleton `packs/<id>/` (the id: `[a-z0-9_]`, up to 32).
2. Edit `pack.ini`: one `[scene <its menu name>]` per scene, `pose = <position>,<key>=<value>,...`. The positions
   and their parameters are in `tools/pose_builder.py`'s docstring; `pose_builder.py <skeletons> <pose> --preview
   out.png` draws one. Leave out shots and settings to take the stock scene's of the same position; the edge of an
   edge position comes from the build. Make each scene clearly different from the mod's own (its name may not be
   one of theirs).
3. `python -I tools/scene_pack.py build packs/<id>`: the scenes built into `data/packs/<id>/`, with each scene's
   report: hands, knees and feet against their targets, the bodies against the surface, the touch, each wrist
   against a wrist's range, and the clipping. Fix what it flags: a wrist `PAST A WRIST'S RANGE`, clipping deeper
   than 15 mm that is not a contact the position means (`contact` rows are, `pair` rows are not), a hand or foot
   off its target by more than a few centimetres. Keep the stock scene's numbers in view: a variation should not be
   worse than the position it varies.
4. `python setup.py install`: the pack goes into the game (`plugins\hotcofvie\packs\<id>\`); a running game picks
   it up at the next scene start. Try it from the menu, then with the battery, standing at an open place:
   `python -I tools/battery.py --runner <your runner> --attach --only positions` plays every scene, yours too,
   each started or swapped to, and keeps a picture of each (`<work>\shots.html`). Look yours over.
5. `python -I tools/scene_pack.py check packs/<id>` and `python -I tools/check_repo.py`: both must be clean.

The pull request shows, for each scene, the report's lines from step 3 (the contact, clipping and wrist lines) and
the battery's line for it from step 4 (played, its patches whole, the picture taken), and says that you looked the
pictures over and what you saw, in words. The pictures themselves stay with you: no explicit images in issues or
pull requests (COMMUNITY_RULES.md, section 1).

## Animation files (.hcs and .hcm): tooling only

Two formats for authoring a paired animation as a file; **nothing in the game reads them yet** (no encoder to the
game's patches, no runtime player): they are tooling for what comes next.

- `.hcs`: text keyframes written by hand (`tools/hcs.py`; the syntax is in its docstring, a sample in
  `docs/examples/sample_scene.hcs`): a header (label, seconds, beats, performer, aim, surface, edge), then per actor
  `key <phase> pelvis x y z`, `turn yaw [pitch [roll]]` or `bone <NAME> x y z` lines (Euler degrees). Rotations
  slerp, positions follow a Catmull-Rom curve, and a loop wraps from phase 1 to 0. Errors name their line; an unknown
  bone lists the nearest names. Hand, foot and look targets are not supported yet. Needs `data/`'s skeletons.
  `python -I tools/hcs.py in.hcs out.hcm`.
- `.hcm` ("HCM1", `tools/hcm.py`; the byte layout is in its docstring): 30 fps, two actors, bones as joaat hashes,
  per frame per bone a smallest-three quaternion (error at most 3e-5) and the root's position, markers (beats,
  contacts, stage bounds) and a meta block. `python -I tools/hcm_from_pose.py <scene> out.hcm` exports any built
  scene (`tools/hcm_from_pose.py` lists what it cannot carry).

`python -I tools/test_hcm.py` tests both (part of `tools/selftest.py`).

## Commits

One change per commit, with a message that says what changed and why. Credit any outside source in the message
and in [CREDITS.md](CREDITS.md).

Before committing, run `python -I tools/check_repo.py`. It refuses game files and anything made from them, binaries,
files over 512 KB, machine-specific paths and e-mail addresses, and `third_party/` folders without their license and
source. To run it on every commit, put that line in `.git/hooks/pre-commit`.

## Releasing

`main` is protected: every change is a pull request, merged by the owner or a collaborator. A release is tagged only
after the release check passes for what will be tagged (`tools/release_check.py`): one fresh clone, built as a player
builds it (both setups), and two starts of the game in which everything the mod does is tried (`tools/battery.py`:
the club and what follows in the second, step 4 says why), on a stock runner with the VISE release the mod names (`VISE_TESTED` in `setup.py`, linked from README's quick start).
To move to a newer VISE: run the check with `--latest`; when it passes, set `VISE_TESTED` and the README links to it.
The release's changelog: `python -I tools/changelog.py --version <x.y.z> --write` makes `docs/CHANGELOG-<x.y.z>.md`
from the fragments marked `version: <x.y.z>`; commit it with the release, take those fragments out and set `version:`
in `docs/changes/_head.md` to the next dot.

**The battery first, while you work.** It needs no build and no restart: with the game running in your own folder,
`python -I tools/battery.py --runner <your runner> --attach` tries every item (about three minutes), and
`--attach --only cameras,edge` only those. It plays where you stand; `--open "x y z"` and `--home "x y z"`, or
`--save <a saves copy with a battery.ini>`, move the pair first (see the fixture below). Fix what it found, let the
core reload, run the failed items again. A release check then mostly confirms what you have already seen pass.
`python -I tools/battery.py --selftest` checks the battery's own script against a stand-in for the game (no game
needed): run it after changing the battery.

**The check** (about a quarter of an hour, two game starts; `all` runs steps 2 to 4 unattended):

1. Keep the check's fixture: a stock vodka folder (its release zip, no settings, no other mods), and beside it a copy
   of a saves folder (`data\7952987A\saves`) made when the other story character was near the player at home
   (`pos` in `cmd.txt` says where both are). `--save <that copy>` puts it back before every start: the game saves by
   itself while it runs, so the save it would continue drifts (the partner leaves, and the next start finds them
   gone; the battery says so at once).
   A `battery.ini` in that copy names the two places the battery plays in with that save, as `x y z [heading]` (z:
   the floor's height, the "ground" the `where` command gives):
   `open = ...` is level ground with nothing round it (a plaza, a car park), for the scenes where the pair stand and
   for every camera view; `home = ...` is beside the bed, for the furniture scenes and the cuddle. The battery puts
   the pair there (the mod's `goto` and `bring`). Away from home the game puts the story partner back within half a
   minute, so before leaving for the open place the battery holds them with the mod's `partner hold` and gives them
   back at the end (`partner hold 0`); with a mod that has no such command it plays the open place's scenes with
   someone from the street. Without the file it plays where the save starts, and a save made on
   a balcony or in a doorway shows faults that are the place's, not the mod's: the pair squeezed between walls, the
   cameras inside them.
2. `python -I tools/release_check.py --game <game folder> --runner <test runner> --ref <branch> --data <folder> --save
   <saves copy> prepare`: the named VISE release's runner bundle (checked against the release's SHA-256) replaces the
   test runner's VISE as VISE's own installer lays it out, without its optional trainer; the mod's last install there
   goes; one fresh clone of the branch. `--data` keeps what the tools read out of the game's archives (model names,
   the animation catalogues) between checks, for as long as those tools and the archives are unchanged.
3. `... build`: in that clone `setup.cmd` with its defaults, as a player runs it: the one build setup makes (the mod,
   its scenes and packs, the furniture names and the animation library), its install checked.
4. `... play`: two starts of the game (without its intro video: the title's `-skipToIIS`, as the runners'
   launchers pass it), the battery in two parts. The first game plays everything up to and including the positions,
   then its own tidy and log; the second, a fresh game, plays where, the club, the apps, the street services, tidy and log. Why two: the
   whole battery in one game died at the club about one time in two (a GPU device removal whose cause is not known;
   each game's runner stderr keeps what the runner said, `vodka-stderr-*.log` in the work folder), and a fresh game
   for the club passes. `play --one-game` plays it all in one game, for when we want to look at that crash. The two
   games' results and pictures go into the one work folder, and the report says it was two games. Every item waits
   for the mod's own log line, says why when it did not come, tries again when the game itself broke in (it calls
   the story partner away), and keeps a picture. An item that failed for a reason you then fixed: `... play --attach --only <items>` in
   a game left running (`play --keep`).
5. Look the pictures over: `<work>\shots.html`, or the `sheet_*.jpg` there (nine to an image). The log cannot see a
   letter drawn as "?", a pair in the air, a camera in a wall, a message that is not for players; you can, in a
   minute. Then `... looked --ok`, or `... looked --bad "what is wrong"`.
6. `... report`: `<work>\report.md` says PASSED or NOT PASSED, with each item's reason. Tag and publish only when it
   says PASSED, with the report's VISE version in the release notes, in `setup.py`'s `VISE_TESTED` and in README's
   "Install VISE" link (`prepare` says when they differ from the latest). `report --waive item="why"` is the owner's
   call to let one item be; the report says so.

The check stands for a payload: every file a player builds and runs. A commit after it that changes only the README,
the docs or the check itself needs no new run: `... --ref <branch> status` says whether the last report still stands.

A second runner (LarpCity) costs one more game start, not another build: the same steps with `--runner <the LarpCity
folder>`, its own `--work`, `--from <the first work folder>` and `--cache <your LarpCity's cache>`.
