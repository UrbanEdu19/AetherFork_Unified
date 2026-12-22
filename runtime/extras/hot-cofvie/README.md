<p align="center"><img src="HotCofVIe.png" alt="Hot CofVIe" width="360"></p>

# Hot CofVIe

An adult-content mod for GTA VI: an interactive "hot coffee" minigame for Jason and Lucia (or anyone you select),
a [VISE](https://github.com/letilav0/VISE) plugin, with the clothing and animation tools it grew out of.

**18+ only.** Read [COMMUNITY_RULES.md](COMMUNITY_RULES.md) before using, sharing or contributing.

**Community:** help, bug reports, screenshots and scene sharing on Fluxer (18+): https://fluxer.gg/6NJXYZz2

| On the couch | On the bed | Anyone, on a bench |
|:---:|:---:|:---:|
| <img src="images/couch.jpg" alt="A scene on the apartment's couch, with the game-style HUD and prompts" width="280"> | <img src="images/bed.jpg" alt="Cowgirl on the apartment's bed" width="280"> | <img src="images/bench.jpg" alt="A selected street ped and Jason on a park bench" width="280"> |

**This repository contains no game files.** Everything the mod needs from GTA VI is read from *your own* copy by the
tools here, on your machine.

## Quick start

About ten minutes, most of it setup working on its own.

**1. Have these first**
- GTA VI, Xbox Series build **1.0.2.1** (no other build), running under **[vodka](https://github.com/skuza-oss/vodka)**
  (v0.7.0, v0.7.1 or v0.7.5; v0.7.5's first start builds shaders for more than 5 minutes) or
  **[LarpCity](https://git.larpcity.xyz/larpcity/larp/releases)**, already working on its own.
- **[Python 3.12 or newer](https://www.python.org/downloads/)**: when installing, tick **"Add python.exe to PATH"**.
- **[Visual Studio](https://visualstudio.microsoft.com/vs/) 2022 or newer** (Community is free): pick **"Desktop
  development with C++"**. Setup builds with the newest one it finds (Visual Studio 2026 has not built the mod in
  testing yet; if it fails, [Visual Studio 2022 Community](https://aka.ms/vs/17/release/vs_community.exe) installs
  beside it). Keep its **Windows SDK** (Windows 11 or 10 SDK) ticked: setup checks for it.

**2. Install VISE** as [VISE's own instructions](https://github.com/letilav0/VISE#install-30-seconds) say: its runner
  bundle and **`Install-VISE.cmd`** (it finds your vodka folder, or LarpCity's `bin` folder with `larp.exe`), or
  vodka's own **Mods → VISE** tab (vodka 0.7.0 and newer), or Ignition's **Mods** tab. Take the
  **[latest VISE](https://github.com/letilav0/VISE/releases/latest)** (`VISE-Runner-Bundle-<version>-windows-x64.zip`);
  this release is tested with **VISE v0.6.0**, and setup says when yours is newer or older. On a VISE older than
  v0.6.0 everything but Aim's pose way and the people's pictures runs too.
- VISE's trainer (VISE Menu, F4) is optional: Hot CofVIe does not need it, and the two work side by side.
- Keep the rest of VISE's install as it comes, its Luau plugin (`plugins\vise-luau.asi`) included: the phone pages
  (Relationships, Club VIP, Palmline, After Dark) are scripts that it runs.

**3. Install Hot CofVIe**
- Download the zip from the [latest release](https://git.gtahub.st/Oselot/Hot-CofVIe/releases/latest) and unzip it
  anywhere **outside** the game, vodka and Larp folders (your Desktop is fine).
- Double-click **`setup.cmd`**. It finds your game and your vodka or Larp folder by itself, and asks only what it
  cannot tell:
  - your game folder, if it does not find the one with `game_scarlett_master.exe` (or finds several);
  - your vodka or Larp folder, if it finds more than one (Enter: the first, one with VISE).
  The menu opens with a key free on your runner (**F11** on vodka, **F5** on LarpCity); `setup.cmd settings` chooses
  another.
- Wait for **Installed** (a minute or two: it builds the scenes from your game, several at once, and the plugin).
  That's all: nothing to download, copy or rename. Setup then reads the furniture names (about 3 minutes) and the
  animation library for the Animations page (under a minute; the first time only); you can already play. Run it
  again after an update: it builds only what changed.

**4. Play:** start the game as usual: vodka's launcher, **Play** (it lists Hot CofVIe under **Mods**, VISE, where you
can switch it off), or LarpCity's `series-x.cmd` / `series-s.cmd`. Or **`setup.cmd launch`**: it finds vodka's
launcher or LarpCity's `series-x.cmd` by itself. Press your menu key (**F11** on vodka, **F5** on LarpCity, unless
you chose another): Hot coffee is the menu's first page.

**vodka or LarpCity: what differs.** Setup finds either by itself (the same `setup.cmd` for both; `setup.cmd --runner
<folder>` names one when you have several).

| | vodka | LarpCity |
|---|---|---|
| VISE and Hot CofVIe go | beside `vodka.exe` | beside `larp.exe`, in the Larp folder's `bin\` |
| VISE's install | `Install-VISE.cmd`, or vodka's Mods → VISE tab | `Install-VISE.cmd` (it finds `bin\`) |
| Start the game | vodka's launcher, or `setup.cmd launch` | `series-x.cmd` / `series-s.cmd`, or `setup.cmd launch` (Series X) |
| Keyboard keys | `bindings.ini` beside `vodka.exe` (keys for pad buttons) | `controls.ini` in the Larp folder (keys for actions) |
| A scene's keys and rows | your `bindings.ini`'s keys; on foot the game's own prompts name them | your `controls.ini`'s keys (or LarpCity's Classic PC layout when there is none: Space / Enter, Ctrl / Backspace, B, F / E, the arrows); on foot the game's own prompts name them. A name or key in it the mod does not know, or `LARP_CONTROLS=native` / `pad`: vodka's default keys, named by the mod's own rows. With a controller: the game's own prompts, as on vodka |
| The mod's keys (setup's defaults) | menu **F11**, phone launcher **F12** | menu **F5**, phone launcher **F8** (as before) |
| Keys the runner takes | F5 on-foot mode, F6 cursor lock, F8 auto-center, F10 settings (F5 to F10 are kept for its hotkeys) | F7 first person, F9 performance panel, F10 settings |

VISE takes Insert (VISE Menu on fresh installs; F4 after an upgrade, and Kerosene's F4) and `~` (its console, when
turned on); the game takes no keys of its own (under both runners it sees a pad). Setup picks the mod's keys from the
ones left free, moves a menu key you saved that the runner uses to the free one (vodka players who had F5; it says
so), and writes them into `plugins\hotcofvie\keys.ini` (`menu =`, `launcher =`). `setup.cmd settings` changes the
menu key, `setup.cmd --launcher-key <key>` the launcher's (F1 to F12, Insert, Home or End).

The prompt lines' button, D-pad down, is the Down arrow on both runners' default keys.

**Coming from Hot CofVIe 1.0.x (ScriptHook VI)?** Install VISE (step 2) and run the new `setup.cmd` (step 3) as
above. Setup finds the old copy in ScriptHook VI's folder, switches it off (its `hotcofvie.asi` is renamed
`hotcofvie.asi.off`, nothing is deleted) so the two never run together, and brings your `outfits.ini`,
`categories.ini` and hot coffee options over. Hot CofVIe no longer needs ScriptHook VI.

**Update:** download the new release, unzip it, run `setup.cmd` again (your outfits and options are kept). Setup
lists what it installs in `plugins\hotcofvie\installed.txt` (from 1.3.1 on) and takes out what a new version no
longer ships, one line each; a file you changed since setup installed it stays.

**Uninstall:** `setup.cmd uninstall` shows what setup installed and asks before taking it out. Your own files stay:
`keys.ini`, `outfits.ini`, `categories.ini`, `ui.ini`, `hotcoffee_options.ini`, your own packs and any file you
changed, and the menu's fonts (copies of Windows' own, in VISE's `scripts\hotcofvie\fonts\`: delete that folder
by hand if you like). An install made before 1.3.1 has no list yet: run `setup.cmd` once first.

**Change the key:** `setup.cmd settings`.

<details>
<summary>Where VISE and Hot CofVIe go</summary>

Everything sits next to the runner, not in the game folder: beside `vodka.exe` in your vodka folder, or beside
`larp.exe` in your Larp folder's `bin\` (the same files and folders as below, inside `bin\`):

```
<your vodka folder>  vodka.exe
  vodka-launcher.exe
  xinput1_4.dll              <- VISE (its installer puts these here)
  vise_core.dll
  vise.ini                   <- enable_overlay = true (the installer sets it: the menu and the HUD need it)
  profiles  plugins    hotcofvie.asi            <- setup puts the mod here
    hotcofvie\               <- and its files here (your options, outfits, the scenes, ui.ini: the fonts)
    vise-luau.asi            <- VISE's Luau plugin (its installer puts it here)
  scripts    hotcofvie\fonts\   <- the menu's fonts (setup copies Windows' own Segoe UI and Bahnschrift here)
    hotcofvie.luau           <- the phone pages (setup puts the scripts here, VISE's Luau plugin runs them)
    lib\hotcofvie_*.luau
    hotcofvie\portraits\     <- the people's pictures for the phone pages
```

Hot CofVIe itself can be anywhere, for example `Mods\Hot-CofVIe\setup.cmd`; setup installs from there.

</details>

<details>
<summary>What setup does</summary>

1. checks what is needed (Python, Visual Studio 2022 or newer with C++, CMake, the game files, VISE beside your runner with
   its overlay on);
2. makes the scene data from your game (the two skeletons, the bed animation the scenes replace, the 20 scenes and
   the 4 in a car: seconds);
3. builds the plugin and runs its selftests;
4. installs it into VISE's `plugins\` (`hotcofvie.asi` and `hotcofvie\`; your own `outfits.ini`,
   `categories.ini` and `ui.ini` are kept), and the menu's fonts (Windows' own Segoe UI, Segoe UI Bold and
   Bahnschrift, copied from your PC's Fonts folder) into VISE's `scripts\hotcofvie\fonts\`, and the phone pages'
   scripts and pictures into VISE's `scripts\`;
5. reads the model names from the game's archives (the map's archive is 76 GB with an encrypted table of contents,
   so it is read whole, in parts at once) and installs them. Only Where = bed / sofa / bench needs them; a running
   game picks them up by itself.

The clothing tools need nothing from setup (they read the game's item database while it runs). Setup also makes
the library for the **Animations** page (every game animation, about 45,000). Later runs redo only what
changed. `setup.cmd launch` starts vodka's launcher or LarpCity's `series-x.cmd` (or a command you give it once). `python setup.py --help` lists
the single steps (`check`, `data`, `build`, `install`, `names`, `animations`), `--runner`, `--jobs` and `--force`.

</details>

## What it does

Open the menu with your menu key (**F11** on vodka, **F5** on LarpCity, or the one you chose in setup), also when you
play with a controller (a controller's own
way to open it is for later). Numpad 8/2 (or the arrows, the d-pad) move, 4/6 (left / right) change a value, 5 or
Enter (the game's **A**: Shift on vodka's keys) selects, 0 or Backspace (the game's **B**: R on vodka's keys) goes
back. The line under the title shows the page's quick keys (numpad 1, 7, 3 and 9). The menu's text is drawn in the
fonts `plugins\hotcofvie\ui.ini` names (any `.ttf` or `.otf` you put in `scripts\hotcofvie\fonts\`).

- **Hot coffee** (the first entry): pick a scene: ten positions (cowgirl, missionary, doggy, spooning, reverse
  cowgirl, blowjob, cunnilingus, 69, lotus, standing doggy), two of them also in another pose, and edge scenes on a
  bed, sofa or bench. You and your partner undress and start; you keep the rhythm.
  The partner is the selected ped, else the other story character, else the nearest person.
  - **On a controller** (the owner's layout): **RB** held goes faster, **LB** changes the camera, **X** / **B** the
    next / previous position, **Y** ends, **A** finishes (from 10 seconds on, on the next beat); RT strokes when auto
    play is off, the d-pad's up and down still set the intensity. On foot the rows bottom right are the game's own
    prompts: the game draws them with the controller's buttons once you use it, and with your keys on the keyboard;
    in a car the mod draws its own rows.
  - **On the keyboard** the scene's controls are the keys your runner binds to the game's buttons (vodka's
    `bindings.ini`, LarpCity's `controls.ini`; the prompts on screen name your keys). The mod's own keys (the
    numpad's, E, C, Esc) work besides, unless your runner gives that key a button the scene acts on (then it is
    only that button: on LarpCity's Classic layout E is its Y, the next position). With vodka's default keys:
  - **A** (Shift or Enter, left click, numpad 5; RT on a controller) on the beat builds pleasure (perfect and good
    windows, combos).
  - **Up / Down** (the d-pad; numpad 8 / 2) change the intensity. Higher intensity builds faster and costs the game's
    own stamina.
  - **LT** (right click) on a beat at 90% or more finishes; E or numpad 9 too.
  - **X** (Space, X or C) changes the camera; **Y** (F) changes to the next position that fits where you are, the
    pleasure kept.
  - **B** (R or Backspace; numpad 0, Esc) stops, and so does walking away (the left stick or W / A / S / D held for
    half a second). A scene that undressed you puts you both back as you were when it ends, however it ends; a stop
    (and Leave after the end) goes out as a finish does with Cinematic on: the screen goes black, you both stand up
    and dress behind it, then it clears.
  - **Split pleasure meters** (1.3.3; the hot coffee page, on by default in this build): a meter for you and one for your
    partner, top left in the game's style. Every stroke on the beat fills whoever receives (the scene's `receiver`): her
    by today's numbers, you by your intensity (gentle play lasts, all out brings you there faster than her); the one who
    only gives gets a quarter, up to 70 %. Ready at 90 %: the Finish press on the beat finishes everyone ready; she also
    finishes by herself at 100 % (up to three times a scene); you at 100 % finish at once. Within 1.5 s of each other is
    **Together**. Finishing before her is too early: a 10 s pause and go on (or, an option, the scene ends). Auto play
    holds you back and finishes Together. The scene ends when everyone has finished; her satisfaction goes to her card.
    Off: one meter, as before. The numbers are in `meters.ini`; `meters` (cmd.txt) shows every meter.
  - **Finish effect** (1.3.3; the hot coffee page, on by default): at his finish a few short white pulses come from
    the tip, each a little smaller (they follow him as he is posed, hidden when he is inside her); then both look wet
    and sweaty for the afterglow, drying over 30 s (**Wet look after**, on by default). `finishfx` (cmd.txt) says the
    state, `finishfx play` shows it now, `finishfx off` stops it.
  - **Scene captions** (1.3.3; the hot coffee page, on by default): a short line at the top right at the scene's
    moments (the start, near the peak, a finish, the afterglow), said by whoever has the moment, in Jason's, Lucia's or
    another partner's words. What people say is in `lines\en.ini` in the mod folder: edit it, then `lines reload`.
    **Partner voice lines** (on by default): people greet, thank and say goodbye in the game's own voice when theirs
    has the line.
  - **Fit to partner** (1.3.4; the hot coffee page, OFF by default): a scene made for it brings a hand onto the
    partner's body where the clip misses it. Now the hand scenes ("Standing, hand" and "Car: her hand"): her left hand
    is slid onto his shaft and closed round it each frame, the stroke along it kept, eased in when the loop starts and
    out when the scene ends or changes position (a scene's `fit = hand-on-chain` in hotcoffee.ini or a scene pack; a
    scene without it is never touched). `fit` (cmd.txt) says what it does; `contact shot at <phase>` takes a contact
    shot's picture at that point of the loop, for a before and after. `fit = auto` is EXPERIMENTAL (the contacts
    searched over one loop, kept in `fit_anchors.ini`) and used by no shipped scene.
  - **Auto play** (on the hot coffee page, on by default): the scene plays itself, a stroke on every beat, building
    up speed as the pleasure rises (easing off when stamina runs low), and finishes. In a scene the d-pad's left
    (the Left key) switches it.
  - The camera (X): the game's, close, wide, a slow orbit, free, portrait (the faces close up with a
    long lens and the background soft, as the game looks coming out of a cutscene), or director (cuts between shots
    every 4 to 6 seconds as the game's cutscenes do: the two faces, over one shoulder and the other, the bodies from
    the side, now and then a wide one; kept on one side of the pair, close in so it stays in a room; the default).
    **Contact shots** (the hot coffee page: Off, Sometimes, Often, the default): every second Director shot looks at
    where you meet (his chain and her opening, mouth or palm, or his mouth and her opening: the scene's `contact =`),
    from a view that sees both past the bodies and no wall; `contact hold [k]` / `next` / `shot` / `off` (cmd.txt) hold
    one and log the views weighed, for posing work. Free: it turns as the game's camera
    turns (the mouse, with truekeys or without), Page Up / Down zooms, the middle mouse button (or Shift) while
    turning moves it left / right / up / down, Home puts it back. Its controls show on screen while it is on. The hot coffee page sets the camera to start with, **scene lights** (a warm key and a
    cool rim light; on by default) and **lens blur** (the pair sharp, the background soft, as in cutscenes; on by default).
  - **Where** (the hot coffee page): **Nearest** (the default): the nearest bed, sofa or bench within 15 m, else
    here, on the floor in front of you; or only beds, sofas or benches, or always here. On furniture the scene is laid along it at its seat or mattress; when it ends the pair stands up where they are (moving
    them back froze the game).
    "Heads the other way" turns it round. Needs `prop_names.tsv` (setup makes it). Tried in game on a park bench
    and the apartment's bed. Standing scenes, and a partner who is not a story character, play where you stand, not
    on the furniture. A partner the game pulls a little way off is put back by the scene's clip; one it takes farther
    away ends the scene (moving them back froze the game).
  - The hot coffee page keeps the scenes and the options most players set (Cinematic, Where, Camera, Auto play,
    Bonuses after a finish);
    **Dev** under it has the rest: Force cuddle and Cuddle now, the voice and its volume, Where's heads the other way,
    Aim with its angle, length and girth, scene lights, lens blur, the HUD style, the IK test and Reload
    hotcoffee.ini.
  - **Cuddle** (Dev): the two of you lie together on the nearest bed, spooning, still with slow breaths and
    contented faces, your partner held there (the other story character only), framed by the scene camera; move or
    press Backspace to get up. The pose is built as the scenes are (the game's own bed loops floated a metre over
    the bed from a scene's hold). **Force cuddle** (off by default): a scene on the bed that finishes or is stopped goes straight into a
    cuddle, so your partner stays instead of wandering off; a lying scene started from it goes on from the same
    spot. Nobody is moved at either change (moving a ped just out of a scene froze the game).
  - **Faces**: both faces follow the scene with the game's own facial clips: flirty, heated, breathless (her mouth
    opening and closing), tired, contented after; the beats bring open-mouthed reactions, lip bites, breaths and
    eyes squeezed shut, more often as the pleasure builds, and the peak and the finish their own.
  - **Voice** (Dev, on by default): moans and breaths with the face reactions during a scene, from the game's own
    numbered vocal sounds, picked by ear: soft moans early (2), stronger toward the peak and at the finish (7), one
    to mix in (1); Jason has a few too, less often. Only the one receiving is heard: in an oral or hand scene the one
    performing makes no sound (a scene's `receiver = jason`, `lucia` or `both` in hotcoffee.ini; without it, a scene
    that aims at her head or hand is his, any other both's). Each sound brings the game's pained face with it, so the scene's
    own face is played again over it; the finish has the long, strong version (7 at strength 100). **Voice volume**:
    the game's level, louder or loudest. **Voice audition** (partner / me) plays 16 of the game's vocal sounds one
    every 3 s, each named on screen; **Voice sound** and "play it now" play one number. The game takes numbers 0-13
    only, and a strength above 0 makes more of them play and some longer. `voice <n> [strength] [flag] [me]`,
    `voiceaudition [me]` and `voicecheck` (research) from the command file.
  - The hot coffee page's options (camera, lights, blur, Where, bonuses, aim and its angle, auto play, force cuddle)
    are remembered across game restarts in `plugins\hotcofvie\hotcoffee_options.ini`.
  - **Bonuses after a finish** (off by default): a satisfied finish fills health and stamina for both, and for 10
    minutes (15 with no misses) stamina drains at half its rate and health recharges twice as fast, as the game's food
    and drink do. The player's focus (the special ability) is filled too. Tried in game 2026-12-10.
  - **Aim** (on by default): while a scene plays his genitals are raised, put back when it ends. On VISE 0.6 (its
    pose hook) they are posed right after the game's own pose pass each frame: any angle in front of him, aimed at
    the partner in any direction, eased in and out, with **Aim length** and **Aim girth** (80 to 150 % of his own, 110 % by default,
    while raised). **Aim angle**: **Toward the partner** (the default: aimed at her pelvis, or her mouth when that is
    nearer, through the animation; a scene can name its own target with `aim = pelvis`, `head` or `hand` in
    hotcoffee.ini, as Car: her hand aims at her left hand), Low, Medium, High (about 50, 105 and 120 degrees from straight down), or **Rises
    with pleasure**. On an older VISE the game's physics owns them and Aim falls back to setting its springs: the
    direction only, about 25 to 68 degrees forward of hanging, no size.
  - **People can say no** (the hot coffee page, off by default). Off: whoever you pick is your partner. On: a
    scene, a pair or a cuddle with anyone but the other story character starts only after that person has said yes.
    You ask on the Relationships page (below).
  - **Hot coffee on focus** (the hot coffee page, on by default): hold the aim on a partner within 3 m (the right
    mouse button, or the left trigger, as for the game's own Greet) and a **Hot coffee** line shows on the mod's prompt
    button (D-pad down; on the keyboard the key your runner gives it): its press starts one of the lying scenes with
    them, on the nearest bed by Where for the other story character, where you stand with anyone else. A partner here
    is the other story character, someone who has said yes, or someone with you (a companion, a meetup's person) while
    People can say no is off; never a stranger (the street's own line is for them). Not in a car (the car's own line),
    nor with the menu or the phone up.
  - **Prompts** (the hot coffee page; The game's own by default): on foot a scene's button rows and the mod's prompt
    lines (Hot coffee, Pay for services) are the game's own prompts, drawn by the game in its font, with the
    controller's buttons or, on the keyboard, the key your runner shows for that button. The mod draws its own
    rows and line, as before, in a vehicle (the car scenes, the Hot coffee line at the wheel), for Tip for more in
    the club's VIP booth, on LarpCity's keyboard (its rows name the keys the mod reads there: vodka's defaults; with
    a controller the game's prompts show on LarpCity too), with the free and first person cameras (their mouse
    rows), on a game build the mod does not know, or with this option set to **The mod's**.
  - The HUD is drawn in the game's own meter style. Faces follow the mood.
- **Select a ped**: the person in the middle of the screen (**numpad 9** while the menu is open), the nearest, or
  the next one nearby. A marker shows who is selected. The selected ped is the partner for hot coffee and the pairs,
  and a choice for the clothing tools and the animation player.
- **Animations**: browse and play the game's own animations (alone, or as a pair with the
  partner). Includes a search. The first category, **Intimate**, gathers GTA VI's own adult sets: the strip club's pole dancer and lap
  dance, the VIP rooms, the lewd couples, Jason & Lucia's kisses.
- **Clothing tools**: for the player, Lucia, Jason or the selected ped. Remove items by body area, put on saved
  outfits, browse every clothing item that fits the character, save the current look (other people's outfits are
  saved by their model).
- **Adults only.** Before anyone becomes a partner, is undressed or gets body details, the mod asks the game whether
  that person is an adult: their model's own data, and the game's age filter. If the game says no, or does not
  answer, the mod refuses. No option turns this off.
- **The phone pages** (they need VISE's Luau plugin). Take out the phone and choose the **Hot CofVIe** app on its home
  screen, or press the launcher key (**F12** on vodka, **F8** on LarpCity: `launcher` in `keys.ini`): a launcher with
  five pages. Up and Down move, Enter chooses, Backspace goes back, the launcher key closes. With the phone up, a page lies in the handset's screen along its slanted edges, as an app in the phone, where the mod knows
  where that is on your window (measured for 16:9, for Jason and Lucia, on foot and at a car's wheel; other window
  shapes use the same places scaled; `script phone quad <8 numbers>` sets the screen's corners for where you are,
  `clear` forgets them, `off` shows the upright rectangle as before); otherwise it is drawn beside the phone. A call
  ringing does not count as the phone up. The page is drawn over the picture, not into the game's own phone screen,
  so a page opened by command during one of the game's calls (the handset at your ear) hangs in the air.
  - **Relationships**: the adults within 15 m of you. **Chat** and **Spend time together** raise how well a person
    knows you (5 and 10 points of 100, with a short wait between), and **Ask** asks them for a scene. **Come
    along with me** (from 30 points) has them join you and follow you (**Go back to your plans** lets them go), and
    **Ask to date** (from 50) makes you a couple (**Just friends** undoes it). With "People
    can say no" off the answer is yes. With it on: the other story character always says yes, someone you pay says
    yes once paid, and anyone else once they know you a little (15 points). How a date should build that is not
    settled yet; the numbers are a first guess.
  - **Club VIP**: at Jack of Hearts, NINE1NINE and Delights, at night (the dancers are there only at night, and
    only once you are inside). In a club the mod shows nothing over the game's own flow but one thing in the game's
    **VIP**. Get the VIP the game's way: walk the floor by the bar until a dancer comes up and asks you for a dance,
    then hold F on "VIP $1,000"; she leads you to a booth. 45 s in, with her focused (hold the right mouse button),
    **TIP FOR MORE ($500)** shows as the mod's own line, on the mod's button (D-pad down on a
    controller, the key your runner's `bindings.ini` gives it on the keyboard: Down on vodka's; `tip_key` in
    `keys.ini`): it starts a scene
    there, from the seat you sit on, paid once it has started. The scene is played by her double (made when the tip is
    offered, dressed as her, out of sight until then) while she is hidden: the game's VIP keeps its own dancer busy and
    would pull her out of the scene. After it she is back, the double is gone and you are dressed as before; the game
    then ends its VIP with its goodbye. While the tip is offered the menu has the same row at the top. The **Club
    VIP** page (Club visit before) says where you are, how to get the game's VIP, how it stands and the tip's row;
    **Undress some dancers near you** is an option on it, off by default.
  - **Palmline**: profiles, one at a time. **Like** one, then choose where to meet: her usual place, Jason's place,
    where you stand, your map pin, or a venue. Go there on foot and put the phone away: she arrives and walks up to
    you. With her beside you the page has Chat, Spend time together, Ask, A scene and Send home.
  - **After Dark** (called Night Market before; `market_name` in `scripts\lib\hotcofvie_people.luau` names it): the
    same for escorts, each with her price. You need the price in your wallet to book, and you
    pay when she has joined you.
  - On both, when she joins you her profile's **body details** go on where her model takes them (the game refuses
    some styles on some models), once her own look has settled (a person the game has just made is still getting her
    look for a few seconds, and what is put on her then is lost). If the game resets her look after them, she is put
    back as she was and her model is left without them for the session.
  - **Street services** (1.3.2, on foot only, no phone page): hold the focus key (the right mouse button) on one of the
    game's vagrants, anywhere, at any hour, or on one of the hookers who stand by the road at night (22:00 to 05:00,
    two at most at each street spot: the clubs' doors, two gas stations, a cafe; the Hot coffee page's **Street
    hookers** turns them off; no marker on the map). The prompt line reads **Hand $50**; the vagrants' prices are Hand
    $50, Oral $100 and Sex $200, the hookers' $60, $120 and $250. To pick the service let the focus go for a second and
    hold it on the same person again within about three seconds: Hand, Oral, Sex, and round. The line's button (the
    D-pad down by default) pays: you need the price in your wallet, the scene of that service starts where you stand,
    and you are charged once it has started, not before. As Lucia the people offered are men. Not in a mission. The
    hand and oral scenes are the `street_services` pack's; without the pack only Sex is offered.
  - **Hooker levels** (1.3.3, not seen in the game yet): hookers are also made along the road round you while you are
    in range, not only at the street spots: **cheap** ones (plainly dressed, Hand $30, Oral $60, Sex $120, from 20:00
    to 06:00), **street** ones (as the spots', $60 / $120 / $250) and **upscale** ones (well dressed, $150 / $300 /
    $600). Which level stands near you depends on the area of the map you are in (`hooker_areas` in
    `scripts/lib/hotcofvie_people.luau`: named circles you can add to with `script street here <level> [radius]`, which
    logs the line to paste); outside every area only the street level, one at a time and now and then. They are made 25
    to 60 m from you, behind you and off the road, up to four at once, and removed 150 m away; the option Street
    hookers turns all of them off.

Scenes are listed in `hotcoffee.ini`: ten positions (cowgirl, missionary, doggy, spooning, reverse cowgirl, oral
both ways, 69, lotus, standing from behind). Each is built from a description of the position
(`tools/pose_builder.py`: where the bodies are, how they move, where hands and heads go), posed on GTA VI's own
skeletons at Jason's and Lucia's sizes, and put in place of a GTA VI animation while the game runs (in memory only).
The first scenes were GTA V's animations, converted from the player's own GTA V; those tools are kept as legacy, for
development and testing only (see "Making the scene data by hand", Legacy).

### Scene packs

A scene pack is a set of scenes someone else made: a folder in `packs\` of this repository. Four come with the mod:
`packs\example\` (two variations of the built positions), `packs\more_positions\` (five more positions: a standing
carry, lying side by side face to face, prone from behind (on a bed), on his lap facing away (at a sofa's edge) and
standing face to face) and `packs\street_services\` (two on foot: a hand job standing at his side and oral with her
kneeling in front of him; the street's Hand and Oral services; not seen in the game yet) and `packs\wall_positions\` (three
standing against a wall: her back to it, she facing it, lifted against it; the scene finds a wall within two steps of you; not seen in the game yet). It holds only a description of each scene; setup
builds the scenes from your own GTA VI the way it builds the mod's own, and puts each pack in
`plugins\hotcofvie\packs\<its id>\`. The Hot coffee page lists the mod's scenes first, then each pack under its
name; Y (next position) moves through the packs' scenes too.

- **A new pack**: put its folder in `packs\` (or update the repository) and run `setup.cmd` again. A pack whose
  scenes do not build is left out, with one line saying why; the others install.
- **Taking a pack out**: delete its folder in `packs\` and run setup again (it takes the pack out of the game too),
  or delete `plugins\hotcofvie\packs\<its id>\`.
- **Your own motion capture** (a pair of BVH files of one scene, which you have the right to use): after setup has
  run once,
  ```
  python -I tools/scene_pack.py bvh my_mocap "Slow and close" data\mocap\his.bvh data\mocap\her.bvh --runner <your runner folder>
  ```
  builds it into a local pack, `plugins\hotcofvie\packs\my_mocap\`, listed on the Hot coffee page under its name
  (`--name "<name>"`; the first scene's label by default). The same id again adds a scene to it. The files are
  only read: nothing goes into the repository, and setup leaves local packs alone. The importer's options (see
  "Optional: motion capture" below) pass through: `--bvh-ground`, `--bvh-up`, `--bvh-b-offset`, `--bvh-b-turn`,
  `--start`.
- Making a pack for others: CONTRIBUTING.md, "Contributing a scene".

## Status

Version **1.3.4** (the tag `v1.3.4` on `main`, 2026-12-16), after 1.3.1 (the tag `v1.3.1` on `main`,
2026-12-15); it contains 1.3.2 and 1.3.3, which were never released on their
own. Tested with: the release check on vodka v0.7.5 with VISE v0.6.0 (both games, 21 and 24 items passed, none failed, its pictures looked over: PASSED), the battery on LarpCity v1.3.1 with VISE v0.6.0 (24 of 24 in one game), and a real install and game start on a runner whose vise.ini is VISE v0.6's own (7 of 7, a clean log), all on the release commit 7556788, 2026-12-16. Read the known
issues: one of them is a crash. What is new: [docs/RELEASE-NOTES-1.3.4.md](docs/RELEASE-NOTES-1.3.4.md).

It works with **one game build only**: Xbox Series 1.0.2.1
(PE timestamp 1794606036). The plugin reads game structures at fixed places of that build, and the tools find
skeletons at fixed places in its archives.

## Requirements

| What | Why |
|---|---|
| Your own GTA VI (build 1.0.2.1) | the game; all GTA VI data is read from it |
| [vodka](https://github.com/skuza-oss/vodka) v0.7.0 or v0.7.1 (both ran the release check's battery; v0.7.1 with VISE v0.6.0, and once with VISE v0.6.2, 2026-12-15) or v0.7.5 (the release check after a full shader build, with VISE v0.6.0), or LarpCity v1.3.0 (the release check, with VISE v0.6.0; v1.3.1 is not tried) | runs the game on PC. Hot CofVIe does not ship or host it. |
| [VISE v0.6.0](https://github.com/letilav0/VISE/releases/tag/v0.6.0) (the tested release), beside the runner, its overlay on | the plugin loader: the plugin runs inside it (its script fiber, natives, keys, the overlay it draws the menu and the HUD on). Hot CofVIe does not ship or host it. |
| Python 3.12 (standard library only) | the setup and the tools |
| Visual Studio 2022 or newer (Desktop development with C++) and CMake 3.24+ | to build the plugin |

Only for the legacy GTA V scenes (development and testing): your own GTA V (PC, Legacy),
[OpenRAGE](https://github.com/Two-Play/openRAGE) and Rust (to build `tools/legacy/ycd2json`).

[docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) lists every dependency, its license and why it is needed.

## Build and install by hand

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64     # Visual Studio 2026: -G "Visual Studio 18 2026"
cmake --build build --config Release
ctest --test-dir build -C Release
```

The build writes `build/plugins/hotcofvie.asi` and `hotcofvie_core.dll`. `-DHOTCOFVIE_DEV=ON` adds research
commands that read and write game memory, and reads the legacy GTA V scene list: for development only. Never ship a
build made with it.

`<plugins>` is VISE's plugins folder beside the runner (`<vodka folder>/plugins`).

1. Copy `hotcofvie.asi` to `<plugins>/`.
2. Copy `hotcofvie_core.dll` and `config/*.ini` to `<plugins>/hotcofvie/`.
3. Make the scene data (below) and copy `data/animations.tsv` and the scene patches (`data/*.viap`) there too.
4. The name tables, the scripts and the fonts: step 5 below has the whole list.

The core (`hotcofvie_core.dll`) reloads by itself when the file changes while the game runs (or on Ctrl+F5).

<details>
<summary><b>Making the scene data by hand</b> (what setup.py runs, step by step; and the legacy GTA V steps)</summary>

Hot CofVIe ships no game data. These steps read your copy of GTA VI and write everything the mod needs into `data/`,
which is git-ignored, and from there into your game folder. GTA V is not needed: the scenes are built from a
description of each position (step 4). The steps that convert GTA V's scenes are kept at the end, under **Legacy**,
for development and testing only. Run them from the repository root.

Placeholders used below:
- `<game>`: your GTA VI folder (with `packs.rpf`, `anim.rpf` and `pack/story000/story000.rpf`);
- `<gtav>` and `<openrage>` appear in the Legacy section only.

All tools are Python 3.12 with the standard library only (`python -I` keeps your environment out). The heavy ones
run at low priority and can run while you play.

#### 1. GTA VI skeletons

```
python -I tools/vi_skeleton.py <game> data
```
This writes `data/vi_skeleton_male.json` (560 joints) and `data/vi_skeleton_female.json` (596 joints).

#### 2. The animation library (for the Animations menu and the scenes)

```
python -I tools/anim_catalogue.py <game>/anim.rpf data/anim_catalogue.tsv --jobs 8
python -I tools/anim_catalogue.py <game>/pack/story000/story000.rpf data/anim_catalogue.story000.tsv --jobs 8
python -I tools/anim_library.py data/anim_catalogue.tsv data/anim_catalogue.story000.tsv data/animations.tsv
python -I tools/anim_list_html.py data/animations.tsv data/animations.html
```
Copy `data/animations.tsv` (and `animations.html` if you want the browsable list) to `<plugins>/hotcofvie/`.

The library's first category, **Intimate**, gathers GTA VI's own adult sets (the strip club, the VIP rooms, the lewd
couples, Jason & Lucia's kisses). A hot coffee scene can also play one of its loops as it is, with no patches (none
of the shipped scenes do: these loops do not line up for the action). Its beats come from the clip itself:

```
python -I tools/anim_extract.py <game>/anim.rpf data/vi_dicts scripted@non_interactive_events@interaction@couples@lewd@stand
python -I tools/vi_beats.py data/vi_dicts/scripted_non_interactive_events_interaction_couples_lewd_stand.bin stand_loop_ped_01 stand_loop_ped_00
```
It prints the loop's length (`seconds =`) and its beats (`beats =`), ready for a `[scene]` of `hotcoffee.ini`.

#### 3. The template clips the scenes replace

```
python -I tools/anim_extract.py <game>/pack/story000/story000.rpf data/templates scripted@safehouse@partner_interactions@ch1@bed@jason
```
This writes `data/templates/scripted_safehouse_partner_interactions_ch1_bed_jason.bin`.

#### 4. The scene patches

Each hot coffee scene is a pair of patches, one per character (`<name>_a.viap` for Jason, `_b.viap` for Lucia).

```
set T=data/templates/scripted_safehouse_partner_interactions_ch1_bed_jason.bin
set VM=data/vi_skeleton_male.json
set VF=data/vi_skeleton_female.json
```
A position described in code (`tools/pose_builder.py`), both bodies posed from that description,
with no recording behind it. First a stick-figure preview (front, side and top views at the bottom, middle and top
of a stroke) and a report of every contact (hands, knees and feet against their targets, the bodies against the
surface, her against him, each wrist against a wrist's range), then the patches:
```
python -I tools/pose_builder.py %VM% %VF% cowgirl --preview data/cowgirl.png
for %S in (cowgirl missionary doggy spooning reversecowgirl blowjob cunnilingus sixtynine lotus standingdoggy) do python -I tools/gtav_pair.py %T% - data/%S1 --a b_makeout_loop_jason pose:%S - %VM% --b b_makeout_loop_lucia pose:%S - %VF% --beats b-pelvis --check
```
Parameters go after the name, for example `pose:cowgirl,surface=0.55,head=right` for a bed with his head to your
right; the module's docstring lists each scene's parameters.

Each run prints the scene's `beats` line for `hotcoffee.ini` and checks its patches (`check: worst rotation
error`: under 1 degree is good). Copy `data/*.viap` to `<plugins>/hotcofvie/`.

##### Optional: motion capture

From motion capture: a pair of BVH files of one scene (or one file with both skeletons: `file.bvh#1`,
`file.bvh#2`). Put them in `data/mocap/`; they stay out of git (someone else's work, under its own license). First
see what the importer makes of them, then build as above with the files in place of the GTA V clips and `-` for the
GTA V skeleton and JSON:
```
python -I tools/bvh_retarget.py data/mocap/his.bvh data/mocap/her.bvh
python -I tools/gtav_pair.py %T% - data/hcb_NAME --a b_makeout_loop_jason data/mocap/his.bvh - %VM% --b b_makeout_loop_lucia data/mocap/her.bvh - %VF% --hands partner --check
```
The first command prints each file's skeleton (the joints it uses, units, up axis, frames), where she stands from
him, and hints:
- joint names it does not recognise: name them in a JSON map (`--map` / `--bvh-map`);
- a floor not at 0: `--bvh-ground auto`;
- Second Life's reference pose on frame 0: `--start` one frame in;
- a world up other than the rest pose's: `--bvh-up`.

Second Life couples come as two files, each placed by its furniture, so they are not in one world. Place her by
hand: `--bvh-b-offset X Y Z` and `--bvh-b-turn DEG` (he faces +y, x is his right). A loop's last frame should match
its first, because the scene repeats it. `tools/test_bvh.py` checks the importer against GTA V's scenes, written as
BVH the ways six exporters write it.

#### 5. Install

`<plugins>/hotcofvie.asi`, and in `<plugins>/hotcofvie/`:
- `hotcofvie_core.dll`;
- `config/*.ini` (not `config/legacy/`) and `config/catalogues/*.tsv` (the wardrobe and outfit names);
- `animations.tsv`;
- the `.viap` patches;
- each scene pack: `python -I tools/scene_pack.py build packs/<id>` builds it into `data/packs/<id>/` (its patches
  and `scenes.ini`); that folder goes to `<plugins>/hotcofvie/packs/<id>/`.

And in VISE's scripts folder beside the runner (`<vodka folder>/scripts`), as setup lays them out (the tree under
"Where VISE and Hot CofVIe go"): `scripts/hotcofvie.luau`, `scripts/lib/hotcofvie_*.luau` into `lib/` and
`scripts/hotcofvie/portraits/` into `hotcofvie/portraits/` (the phone pages and the prompt lines; VISE's Luau plugin
runs them), and the menu's fonts, Windows' own `segoeui.ttf`, `segoeuib.ttf` and `bahnschrift.ttf`, into
`hotcofvie/fonts/` (without them the menu draws in VISE's built-in font). Setup also writes
`<plugins>/hotcofvie/keys.ini`; without one the menu opens with F5 and the phone launcher with F8.

#### Legacy: scenes from GTA V (development and testing only)

The first scenes were GTA V's, converted from the player's own GTA V. The built scenes replace them, so they are
not part of the default install. The steps stay here for development and testing: a development build of the core
(`cmake -DHOTCOFVIE_DEV=ON`) reads their scene list, `config/legacy/hotcoffee_legacy.ini`, when it is copied to
`<plugins>/hotcofvie/hotcoffee_legacy.ini`.

Placeholders: `<gtav>`: your GTA V (PC, Legacy) folder; `<openrage>`: the `openrage` program of
[OpenRAGE](https://github.com/Two-Play/openRAGE). `tools/legacy/ycd2json` needs Rust.

##### GTA V source animations and skeletons

OpenRAGE needs your GTA V's keys. If your `GTA5.exe` does not hold them in plain form, `--download-magic` fetches
CodeWalker's key data from the internet. Decide for yourself whether you want that.

```
<openrage> keys --game <gtav> [--download-magic]
<openrage> extract -o data/gtav/ycd "<gtav>/x64c.rpf/anim/ingame/clip_rcm.rpf/rcmpaparazzo_2.ycd" "<gtav>/x64c.rpf/anim/ingame/clip_miss.rpf/misscarsteal2pimpsex.ycd" "<gtav>/x64c.rpf/anim/ingame/clip_mini@.rpf/mini@prostitutes@sexnorm_veh.ycd"
<openrage> export-openformats -o data/gtav/skel "<gtav>/x64v.rpf/models/cdimages/componentpeds_s_f_y.rpf/s_f_y_hooker_01.yft" "<gtav>/x64v.rpf/models/cdimages/componentpeds_a_m_y.rpf/a_m_y_business_01.yft"
cargo build --release --manifest-path tools/legacy/ycd2json/Cargo.toml
tools/legacy/ycd2json/target/release/ycd2json data/gtav/ycd/rcmpaparazzo_2.ycd data/gtav/json/rcmpaparazzo_2.json
tools/legacy/ycd2json/target/release/ycd2json data/gtav/ycd/misscarsteal2pimpsex.ycd data/gtav/json/misscarsteal2pimpsex.json
tools/legacy/ycd2json/target/release/ycd2json "data/gtav/ycd/mini@prostitutes@sexnorm_veh.ycd" "data/gtav/json/mini@prostitutes@sexnorm_veh.json"
```

##### The GTA V scene patches

Each scene is a pair of patches, one per character, plus two for the finish where the scene has one.

```
set T=data/templates/scripted_safehouse_partner_interactions_ch1_bed_jason.bin
set M=data/gtav/skel/a_m_y_business_01/a_m_y_business_01.skel
set F=data/gtav/skel/s_f_y_hooker_01/s_f_y_hooker_01.skel
set FIN=d_ending_04_jason shag_action_a d_ending_04_lucia shag_action_poppy 50.43 57.4

python -I tools/gtav_pair.py %T% data/gtav/json/rcmpaparazzo_2.json data/hcs_knees --a b_makeout_loop_jason shag_loop_a %M% %VM% --b b_makeout_loop_lucia shag_loop_poppy %F% %VF% --hands knees --finish %FIN% --check
python -I tools/gtav_pair.py %T% data/gtav/json/rcmpaparazzo_2.json data/hcs_lean --a b_makeout_loop_jason shag_loop_a %M% %VM% --b b_makeout_loop_lucia shag_loop_poppy %F% %VF% --hands lean --finish %FIN% --check
python -I tools/gtav_pair.py %T% data/gtav/json/misscarsteal2pimpsex.json data/hc_ftf --a b_makeout_loop_jason shagloop_pimp %M% %VM% --b b_makeout_loop_lucia shagloop_hooker %F% %VF% --hands partner --repeat 3 --check
```
The seated scenes come from GTA V's car scenes, placed for a couch or a bed edge (`--seat 0.55`: his pelvis 0.55 m
above the ground, his feet on it). Their beats come from her motion (`--beats`); the oral loop is the 4.233 s of
GTA V's 14.5 s loop whose end meets its start best:
```
set J=data/gtav/json/mini@prostitutes@sexnorm_veh.json
python -I tools/gtav_pair.py %T% %J% data/hcc_ride --a b_makeout_loop_jason sex_loop_male %M% %VM% --b b_makeout_loop_lucia sex_loop_prostitute %F% %VF% --hands partner --seat 0.55 --beats b-pelvis --check
python -I tools/gtav_pair.py %T% %J% data/hcc_oral --a b_makeout_loop_jason bj_loop_male %M% %VM% --b b_makeout_loop_lucia bj_loop_prostitute %F% %VF% --start 5.333 --end 9.567 --hands partner --seat 0.55 --beats b-head --check
```

To look at a scene frame by frame before playing it (contacts, pops, the hand-over to the finish):
```
python -I tools/legacy/anim_qa.py data/gtav/json/rcmpaparazzo_2.json --a shag_loop_a %M% %VM% --b shag_loop_poppy %F% %VF% --hands knees --finish shag_action_a shag_action_poppy 50.43 57.4 --beats "0.090 0.287 0.492 0.689 0.885"
```

</details>

## Known issues

**The phone pages**
- **Pay for services is not one of Greet and Taunt's choices.** The game builds its own interaction choices from
  data the mod cannot read yet, so Pay for services is a prompt of its own (one of the game's prompts, drawn by the
  game) while you focus her.
- **Scenes in cars are new and only in the front seats**, with you (as Jason) at the wheel of a standing car and your
  partner beside you. They are built on two measured cars (a sedan and the Buckingham Windsor Drop); other cars play
  the sedan's build and may sit a little off. No
  enter or exit clips in a car yet, no scenes with you as the passenger or on the back seat.
- **The people's pictures need VISE v0.6.0.** On an older VISE the overlay breaks all its text once a picture is
  drawn after a font was loaded, so there the pages leave the portraits out. v0.6.0 has the fix (ours, taken into
  VISE); the pictures on it were seen in the game (After Dark's page with a portrait).
- **One app on the phone's home screen.** The phone's grid has room for one more app: the mod's one tile, Hot CofVIe,
  with its own round icon (setup makes it; `script tile game` puts the game's icon back), opens the launcher. If another
  mod takes that place first the tile does not appear; the launcher key always opens the launcher. A tile for each app
  (`script tile two`) stays behind a switch: the stock phone has that one free place. VISE v0.6.2's `home_status` and
  `home_apps` would let the mod read the free places and where its tile landed (`script phone tiles` says them when that
  VISE is installed); on v0.6.0 only VISE's own log says whether a tile landed.
- **In the game's VIP** the phone does not come up, so the tip is a prompt and the menu's top row. The booth's own
  prompts hid the prompts mods made another way, so the tip is the mod's own line, drawn above them; it has not
  been seen in the booth since the prompts changed. After the tip's scene you stand, and the
  game ends its VIP with its goodbye soon after: one tip a VIP. The booth's seat is about 10 cm higher than the
  seated scenes are built for. Leaving the VIP with the game's Exit VIP has not been tried with real keys yet.
- **Restore look on someone the mod changed before it could hold her model's outfit** (a person changed first by a
  command, or first seen in no outfit of her model's) can leave her without her face, hair or skin for good: the game
  no longer holds those parts loaded. Use Put back on them. On everyone else the mod holds her outfit from before its
  first change, and Restore look puts her back whole.
- **A full club**: the mod sees only the 16 people nearest you, so dancers farther off are not seen (no blip) until
  you come nearer.
- **Getting into a car together is new**: someone with you gets in when you sit at a car's wheel (the front
  passenger's seat must be free) and gets out when you do; if the game's task does not bring her to the seat within
  25 s she follows on foot again.
- **The game can crash on entering a club after a long session with the mod** ("host GPU failure: device removed"
  in the runner's crash log). In testing, a long automated run (about forty scenes, the clothing tools, the body
  details, a mod reload, then a teleport into Jack of Hearts at night) died at that club entry about one time in two,
  on vodka v0.7.0 and v0.7.1 alike. The cause is not known. What did not cause it when tried alone: a plain club
  entry (34 of them), scenes in the club (20 in a row), undressed people left behind by a teleport, 40 rebuilds of
  the player's look, video memory (steady at 14 of 24 GB). Normal play is not known to be affected, but it has not
  been ruled out.

**Hot coffee and the pairs**
- **Genitals:** the shape is the game's own mesh (no erect model), posed and sized by Aim on VISE 0.6. On an older
  VISE (the spring way) Aim raises them only 25 to 68 degrees forward of hanging: more does not hold (the physics
  wraps round past about 120 degrees of joint turn), so in most positions they point short of the partner, and when
  the scene's clip restarts (a speed change) the chain can drop for a moment.
- **Scripted events take the partner over.** The game's own events and idle interactions can pull a partner away:
  at home Lucia walks off to the room's props, and she can teleport while doing them. During a scene she is brought
  back and the scene goes on (it can jump for a moment, mostly in its first seconds); outside a scene the mod does not
  stop them. Sending her out (her "head out" choice) before a scene helps. The game also sends the character you
  are not playing off on their own: it walks them away and takes them off the map (2026-12-12). They are then not
  there to pair with, and the nearest person becomes the partner. Playing as the character who should stay keeps
  them in place. At home the game can call the partner
  away again and again (2026-12-11: Jason at the sofa, every 0.4 s): the scene now stops with a message after 8
  calls in 6 s instead of stuttering; `hcflags`, `hcflag` and `hcdecision` are there to find a way to hold them.
  At home Lucia is often taken away a few seconds into a scene that moved her onto the sofa or the bed (2026-12-13:
  three of four such scenes, 7 to 9 s in); the scene then stops with "the game took your partner away", and she is
  back after the game is loaded again. Holding her through the game's own ownership of her is planned.
- **Clothing can reappear.** Now and then an item the scene took off comes back on during or after it (the game
  re-dresses the character, e.g. Jason's cap).
- **Camera views and walls.** Every scene view but the free one now checks the game's line of sight from the pair to
  the camera: a Cinematic shot turns or comes closer, Director takes the pair's other side, and any view moves in
  toward the pair while a wall, floor or ceiling is in the way. In a very small room a view can still end up close
  on the pair. The free view is yours and is not moved. Map props and vehicles next to the pair can still block a
  shot (loose objects are avoided).
- **Misalignment.** Placement is approximate. Furniture that is an object gets a usual seat or mattress height
  (0.45 m, 0.55 m) because the game's ground probe does not see props; a bed built into a room is placed by the
  game's own marker for it. With Where = Here on or next to furniture, the game's physics nudges the pair off it (use
  Where = Nearest bed / sofa / bench there). Hands and feet can sink into or float over cushions.
- **After a lot of re-patching in one game session, a scene can play wrong until the game restarts** (2026-12-09:
  Lucia bounced in a scene whose fixed patch played cleanly after a restart).

**Controllers**
- **Open the menu with your menu key** (F11 on vodka, F5 on LarpCity), also when you play with a controller: a
  controller's own way to open it is for later (on foot the game's weapon wheel takes LB). In the menu and in a scene the controller's buttons work.
- A scene on a controller was seen working by the owner on 2026-12-15 (RB faster, LB the camera, X / B the
  positions, A finish, Y end, RT the beat with Auto play off, D-pad left for Auto play).

**People in the street**
- **Their clothes have no names.** The game dresses people in the street with items its item database does not
  know, so the mod cannot tell a shirt from trousers. It does tell their clothes from their body, so **Everything** and
  **One item** work, and hot coffee takes all of their clothes off; removing by body area does not.
- **They do not stay put.** A person chosen with Select a ped goes back to what the game had them doing once nothing
  is playing on them, and the crowd system can remove them like anyone else.
- **Bystanders react** to a scene in the street (they shout and run).

## Roadmap

**Work still to do from pull request #8 and this round** (2026-12-13):
- [ ] Find the cause of the club-entry crash (above, a known issue). The hunt ended 2026-12-14: a bisect of the long
  run had no death, so it no longer holds a release back.
- [x] This build through the release check, and the move to VISE v0.5.2 (2026-12-14). vodka v0.7.0 and v0.7.1 both
  run it.
- [x] The people's pictures on the phone pages: on from VISE v0.6.0 (the overlay fix is in it), seen in the game.
- [x] Street services on foot: the game's vagrant models and made hookers, Hand / Oral / Sex, paid (1.3.2; the pickups of 2026-12-14 became this).
- [x] **Scenes in cars** (2026-12-14): four in the front seats, and people with you get into your car with you; still
  to do: the back seat (its bench is to be measured), more cars, enter and exit clips.
- [ ] Hookers among the game's own nightlife women (so far they are made at the street spots); the men's models for
  when Lucia plays (the street's are in, 2026-12-15; the apps' are not).
- [x] Scene packs: a scene contributed as one small text file per pack, built and checked like the mod's own
  (2026-12-14). New poses are still code in `tools/pose_builder.py`; a pack varies the poses that exist.
- [ ] How a date builds trust (the numbers are a first guess); Jason and Lucia's own romance as a gate.
- [ ] Body details on people met through the apps (their skin tones do not match yet); gifts; the profile photo.
- [x] The pages on the handset's screen while the phone is up (2026-12-14; measured for 16:9).
- [ ] Scenes on any seat the player sits on (the club's booth works from his own seat; elsewhere the furniture search).
- [ ] A way to bring in certain people on demand (a spawning system); portraits made from the game's own art.
- [ ] The last two game-made tables (item and outfit names) built by setup instead of kept in the repository.
- [x] LarpCity: the release check passed on LarpCity v1.3.0 (2026-12-15). The check now starts LarpCity with its own
  data and cache folders, as its launcher does. Still open: LarpCity v1.3.1, and its own key choices (`controls.ini`).

1. **Any ped** (built 2026-12-09): select, dress, start a scene. Next: the body area of street people's unnamed
   items; keeping a selected person in place; faces for partners who are not story characters; later an
   interaction system where a ped must like you first (the game's attitude between peds is readable).
2. **More animations:** bed versions of the built scenes (`surface=0.55`), finishes that end in an embrace, more
   facial moods; motion capture through the BVH importer (`tools/bvh_retarget.py`) as files turn up.

   **Next (to do):**
   - [x] Pose variations of the positions: Cowgirl2 (upright), StandingDoggy2 (bent low). Speed-only variations
     dropped (the owner, 2026-12-11: the speed is controlled in the scene).
   - [x] Edge scenes, bed and sofa / bench heights: lotus, missionary, bent over, blowjob; Where at the furniture's
     front edge. They play (2026-12-11, Here, no furniture near). **To try in the game:** the placement at objects and
     at a room bed (`hcedge`), heights, hands.
   - [ ] More edge scenes: doggy on the edge (she kneels at it, he stands), cunnilingus at the edge (she sits or lies,
     he kneels), standing against a counter or wall.
   - [x] The cinematic flow: an **enter** (one slow first stroke), an **ending** (the strokes speeding up, a deep hold
     with the climax's pulses, an afterglow) and an **exit** (pulling back) round every scene's loop, built for every
     scene and played in order by the core. Smoke-tested in the game 2026-12-11 (cowgirl, a forced finish): every
     stage in order, the scene ended and cleaned up. **To look at closely:** how the stages look and feel.
   - [x] **Fades to black** over the cuts no animation can make (placing and undressing before the enter, putting
     back after the exit), drawn by the mod itself (the game's fade natives are renamed in VI and not known yet), with
     a guard that always clears the screen. Works in the game (fully black, then clear).
   - [x] **Camera cuts** at each stage: a wide shot on the enter, the player's view in the loop, close as the ending
     builds, tight and low on the climax, high and wide on the afterglow. They cut on time in the game; **tune the
     shots.**
   - [x] Shots turn away from props: each cinematic shot takes the first angle (its own, then 35, 70, 110, 150 and 180
     degrees either way) with no nearby object's box between the camera and the pair (the object pool, as Where
     reads it). **Limit:** map geometry and vehicles are not in that pool (2026-12-11: a parking meter of the map and
     a parked truck beside the pair still blocked the shots; `objscan` saw neither); the game's ray tests crash
     plugins. Next: vehicles from the vehicle pool, or a shot that keeps to the player's own camera side.
   - [x] A **Cinematic** option on the Hot coffee page (on by default; off: the plain loop).
   - [ ] Per-position endings: she collapses onto him (cowgirl), he sinks onto her (missionary), spooning close; an
     afterglow cuddle (the game's own `ending_bed_sleep_cuddle` slot, 17.5 s) after the exit.
   - [ ] Release check: play the Cinematic flow (the enter, a finish's ending and exit) and check its log lines.
3. **Placement, where and when:** private places and the surfaces a scene needs (bed, couch, counter, wall), the pair
   walking there; not with a wanted level or witnesses; clean interruptions with clothes put back.
4. **The camera** (built 2026-12-10): presets, free camera, scene lights, lens blur. Next: moves timed to the beat
   and the finish, the cutscene colour grade (timecycle modifiers, names not known yet).
5. **The genitals** (Aim built 2026-12-10; aimed toward the partner 2026-12-12; posed after the game's pose pass, any
   angle and a size, 2026-12-14 on VISE 0.6): the shape (an erect variant of the mesh) is not available. Next: the
   shape, perhaps a mesh replacement the mod drives.

<details>
<summary><b>Development notes</b> (what was found out, for whoever continues)</summary>

- **Built scenes** (`tools/pose_builder.py`): each position is code: the pelvis, chest and head turns, the hips'
  place, hands and feet targets with the way knees and elbows point, as functions of the stroke's phase. The stroke
  has `punch` (a slower pull-back and a harder drive at the same tempo) and impact jolts; hands curl their fingers
  (`grip`) and are placed by the palm where they hold a body; heads look at the partner. Every build reports contacts,
  clipping between the two bodies (capsules), the surface, and each wrist against a wrist's range.
- **Animation patches:** VI clips play windows of long shared animations; a patch re-encodes the window into the
  template clip's own animations in memory. Hard-won details: list padding, the mover table, block layout, quantised
  channels (see `tools/vi_anim.py`).
- **Street people's looks:** the game's look copier (0x141AD8E10) has three modes: 0 the persistent items (the
  body), 1 what the ped wears, 2 both. The game frees items nobody wears, so the look before the first change is
  held as a request until Put back wears it.
- **The scene camera:** `CREATE_CAMERA_WITH_PARAMS` registers the camera with the current script's handler without a
  null check, so it runs as one of the game's own scripts. Making and showing script cameras also needs a byte
  (0x14AB7F998) that the game sets only during its script phase (about 1 % of each frame); the core holds it at 1
  around its own camera calls. Lens blur: `_SET_CAM_DOF_PARAMS(cam, &settings)` takes a packed struct (floats at +0,
  +4, +8, focal lengths at +0xC..+0x14, five flags at +0x18 that turn the depth of field on).
- **Cutscene models:** Jason and Lucia have no separate high-detail meshes. The `cs_lucia_*` / `cs_jason_*` parts
  are story variants (older and younger heads, cutscene hair, beard, jackets, low-poly stubs) with the same levels of
  detail as the play heads. The cutscene look is the camera (close enough for the top level of detail), lights and
  lens.
- **The genitals:** the drawable adds ten local bones (`MH_C_PenisBase` ... `MH_R_Testicle`) that no VI clip
  animates; a physics rig simulates them. Its joints for P01 and P02 each hold a frame quaternion (+0x20) and four
  cos/sin limit pairs (+0x30: min a, min b, max a, max b; a sideways, b forward). Frames turned 80 degrees about z
  with a forward range of +25..+35 hold the chain about 60 degrees forward (`plugin/core_aim.inl`); renaming tracks,
  the rest records and the link strengths change nothing. That is the spring way. The pose way (`plugin/core_pose.inl`,
  VISE 0.6's `register_hook` in the host): right after the game's forward-kinematics pass, for his skeleton, the
  chain's base is turned so base to tip points where Aim wants, the chain posed again from it, and its bones scaled;
  the slots are read from the pass's own slot table by the game's bone indices, and nothing is written when the
  posed bone count is not the one they were read for (a look rebuild renumbers the bones).
- **Furniture** (`plugin/core_places.inl`): objects are read straight from the game's object pool in memory (position,
  heading, model archetype, its box, and its name's hash at +0x68), with each address checked against the game's code
  first. NOT a `world_get_all` listing of objects: it makes a script reference per object, and thousands of
  them fill the game's reference pool and crash it. Names come from `prop_names.tsv` (joaat of the archives' model
  names; `tools/prop_names.py`). The ground probe (`GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD`) sees the map, not props, so
  seats use a usual height (0.45 m, a mattress 0.55 m). The game keeps peds on the floor whatever the animation
  origin's height, so the pair is put at the origin, raised and frozen (`FREEZE_ENTITY_POSITION`) before the clip
  starts (moving a ped once its clip plays ends the clip). Beds built into a room are not objects: the game marks
  each with an 8 cm `prop_am_code_ib_bed_*` object at the middle of its mattress, facing the pillows, which the mod
  uses (the pillows confirm the middle across). Lucia at home: `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS`,
  `SET_PED_CAN_PLAY_AMBIENT_ANIMS` and `SET_PED_KEEP_TASK` do not stop her idle events, so a watchdog brings her back
  (`HcKeepPartner`). The game's own sit and lie points (`GET_SCENARIO_POINTS_IN_AREA`) would be better placed, but that native
  builds a managed script array, and shape tests register with a manager: both kinds crash a plugin. A built floor
  scene becomes a bed scene by moving the pair's origin: its middle on the furniture's middle, along the long side,
  the floor at the surface. `objscan [radius] [text]` lists what is round the player.
  A scene against a wall (`wall = on`, the `wall_positions` pack) finds its wall the same way a camera finds one: the game's
  synchronous line probes from the player's chest (12 round him, then 5 to check the nearest hit: upright, 1.2 m wide, 1.8 m
  high, nothing in front), a few a frame; the origin goes 0.45 m out from it and `wallfind` shows what it would pick.
- **Rules learned the hard way:** never call natives that build script objects from a plugin (they crash); never do
  long work in the tick (a 20 s stall makes the game crash itself); search game memory from outside the process.

</details>

## Changelog

**1.3.4** (2026-12-16; the pages in the phone, people you know, against the wall, scenes without a stall)
- **The pages in the phone**: our tile opens the Hot CofVIe pages as an app drawn by the game on the handset, with the
  phone's own Select and Back (on by default; over the glass where the game build or VISE cannot).
- **People you know**: a list of everyone you have met on the Relationships page, and each one's card.
- **Against the wall**: three standing positions that find a wall near you; **Furniture with anyone** (off by
  default) lets a partner who is not Lucia or Jason use the furniture and the wall too.
- **Scenes start without a stall**; **Fit to partner** (off by default) keeps her hand on him in the hand scenes;
  **Three people**, a first version (off by default): "Both" for two hookers of one spot.
- **Hookers**: none made while you are indoors (a room too), none right after a scene; a better place finder for
  **Hookers round the map** (still off).
- **Fixes**: the pair parts after a scene at a wall or on a bed; with nobody selected your partner is not fetched
  from across the map.
- The summary: [docs/RELEASE-NOTES-1.3.4.md](docs/RELEASE-NOTES-1.3.4.md). Every detail:
  [docs/CHANGELOG-1.3.4.md](docs/CHANGELOG-1.3.4.md).

**1.3.3** (2026-12-16; split meters, people's cards, a finish effect, captions, hooker levels)
- **Split pleasure meters**: a meter for you and one for your partner; she can finish by herself, finishing together
  is **Together**, finishing first a short pause. The single meter stays an option.
- **People remember**: affection, trust and mood on a card for everyone you know, and a scene's result on it.
- **A finish effect** and a wet look after; **scene captions** in each one's words (one file of lines you can edit);
  the game's own greet, thanks and goodbye when the voice has them.
- **Contact shots** that show where the pair meet; **hooker levels** (cheap, street, upscale) by the map's areas,
  the hookers round the map off for now; **body shape**; open mouths and the tongue in oral scenes; only the one
  receiving moans; the phone tile with our own icon; a car scene's controls as on foot.
- **Fixes**: quick position changes no longer lose presses; street hookers are made again; nobody is made indoors.
- The summary: [docs/RELEASE-NOTES-1.3.3.md](docs/RELEASE-NOTES-1.3.3.md). Every detail:
  [docs/CHANGELOG-1.3.3.md](docs/CHANGELOG-1.3.3.md).

**1.3.2** (2026-12-16; street services and small changes after 1.3.1)
- **Street services on foot**: hold the focus key on a vagrant (any hour) or a hooker (at night, two at each of six
  street spots) for Hand, Oral or Sex at a price, paid once the scene has started; it replaces the phone's Street
  pickups page. Two positions on foot for it: Standing, hand and Kneeling, oral.
- **The Hot coffee line only for the person you focus**, and **a quick fade between positions**.
- **Bed edge positions fit your bed**: builds for several bed heights, the nearest one played.
- **Fixes**: setup after the mod's folder was moved; the first undress of a session waits once more; a street hooker
  is never removed during a scene.
- The summary: [docs/RELEASE-NOTES-1.3.2.md](docs/RELEASE-NOTES-1.3.2.md). Every detail:
  [docs/CHANGELOG-1.3.2.md](docs/CHANGELOG-1.3.2.md).

**1.3.1** (2026-12-15; fixes and small changes after 1.3.0)
- **Setup works with VISE v0.6.0's own vise.ini** (it stopped there: "enable_overlay"), takes a dragged vodka.exe,
  quotes and a copied list line as a folder, a `%` in a path, and VISE folders on another drive; it checks that the
  plugins folder it installs into is the one VISE reads, and says where it put the mod. `setup.cmd uninstall` and an
  install list: an update takes out what the new version no longer ships.
- **Fixes from players' reports**: the controller after an alt-tab, "Nobody to pair with" under a marker, body detail
  styles vanishing, and Put back or a clothes change crashing on someone who had left.
- **Aim goes in**: through her opening (Aim depth, 6 cm by default), into her mouth, and through her grip.
- **Body details on every adult partner** in a scene; men get Jason's own shape; a meetup's olive, deep brown and fair
  tones get their own vulva.
- **LarpCity's controls.ini is read** for a scene's keys; one key, one meaning.
- **Smaller**: bonuses after a finish are off by default; a Dev switch hides the Hot coffee prompt; a finish with the
  other story character, Auto play off, raises your relationship. LarpCity's link is its mirror.
- The summary: [docs/RELEASE-NOTES-1.3.1.md](docs/RELEASE-NOTES-1.3.1.md). Every detail:
  [docs/CHANGELOG-1.3.1.md](docs/CHANGELOG-1.3.1.md).

**1.3.0** (2026-12-15; the tag `v1.3.0` on `main`, after `vise/port`'s 1.2.0)
- **The game's own prompts** on foot: a scene's button rows and the prompt lines, with your runner's keys or a
  controller's buttons. In a vehicle and in the club's VIP booth the mod draws its own, as before.
- **A controller plays a scene**; Auto play has its own switch (D-pad left, the Left key).
- **The phone pages** sit in the handset's screen (measured at 16:9).
- **Scenes in cars**: four in the front seats, built for a sedan and the Buckingham Windsor Drop, with a cabin camera.
- **Aim by posing** (VISE v0.6.0): any angle in front of him, toward the partner, with a length and a girth.
- **Scenes lined up with the game's bodies**; Doggy, Spooning and the cowgirl scenes posed anew against clipping.
- **Five more positions** as a pack ("More positions" on the Hot coffee page).
- **Playing as Lucia**, and **street pickups** from the game's nightlife people (men when Lucia plays).
- **Keys per runner**: on vodka the menu is F11 and the phone launcher F12; LarpCity keeps F5 and F8.
- The summary: [docs/RELEASE-NOTES-1.3.0.md](docs/RELEASE-NOTES-1.3.0.md). Every detail:
  [docs/CHANGELOG-1.3.0.md](docs/CHANGELOG-1.3.0.md).

**1.2.0** (in development on `vise/port`; the tag `v1.2.0-unstable` is its state of 2026-12-13)
- **Street pickups** (after the tag): at night near the street spots, someone to pick up for $200, on foot; paid when
  the scene has started. The fifth phone page.
- **VISE v0.5.2** is now the tested VISE release (v0.5.0 before); vodka v0.7.0 and v0.7.1 both run the release check.
- People the mod makes (meetups, pickups) are placed on your level beside you: the game put some on roofs and ledges
  over the street.
- **Scene packs** (after the tag): a scene as one small text file in `packs\<id>\`, built and checked like the mod's
  own; the Hot coffee page lists each pack under its name. An example pack with two scenes is in the repository. See
  "Scene packs" above and CONTRIBUTING's "Contributing a scene".
- One phone tile, "Hot CofVIe", that opens the launcher, in place of the two app tiles (`script tile off` asks nothing
  of the phone; in 1.3.3 it wears a round icon of ours by default, `script tile two` gives a tile for each app: see
  docs/changes/phone-tiles.md). A held person in or just out of a scene is kept over a mod reload and let go after it. The body
  details' names are built by setup from your own game files, and two of the four game-made tables are gone from the
  repository.
- The release check now plays in two game starts (the long part; then the club and the phone items in a fresh game),
  because the single long run died in the club about one time in two (see the known issues).
- **Adults only**: every partner, undress and body detail is checked against the game's own data first, and refused
  when the game says no or does not answer.
- **Body details** (the menu): the game's own body styles for the selected adult.
- **People can say no** (the hot coffee page, off by default), and the **Relationships** page.
- **The phone pages** (F8 with the phone out): Relationships, **Club VIP** (how to get the game's VIP at the three clubs, the
  tip's row, the dancers' undress option), **Palmline** and **Night Market** (meet someone from the phone). They are VISE Luau scripts that
  talk to the plugin; payments use the game's wallet.
- **Where:** furniture counts only on the floor you stand on. The nearest sofa from the apartment's bedroom was one
  in the room below.
- A person one of the game's scripts owns can be held and given back after: the club's dancers during a visit. For
  Lucia away from home it is a command for now (`partner hold`).
- The body details, the relationships, the club visit, the phone apps and the people's pictures come from
  **Encrypted**'s pull request #8, rebuilt piece by piece to run on a stock VISE.

**1.1.0** (test pre-release, 2026-12-13)
- **Select a ped** works on VISE: the peds near you come from the game (`GET_PED_NEARBY_PEDS`, as VISE's own menu
  lists them), for Look at, the nearest and the next one.
- **Cinematic:** the fades are eased; the picture comes back only after the scene camera's first shot is up and the
  pair have blended into the scene (and at the end, once they stand), then clears more slowly.
- **Voice:** Lucia's moans come more often, and much more toward the top of the pleasure meter; Jason's a bit more,
  only toward the end.
- **New defaults** on the Hot coffee page: Where = Nearest (bed, sofa or bench within 15 m, else here), Camera =
  Director, Auto play and Scene lights on (Cinematic and Lens blur stay on). Your saved options still win.
- **VISE in place of ScriptHook VI.** Hot CofVIe is a [VISE](https://github.com/letilav0/VISE) plugin, tested with
  VISE v0.5.0 on [vodka](https://github.com/skuza-oss/vodka) v0.7.0. ScriptHook VI is no longer supported or needed.
  Setup finds your vodka (or LarpCity) folder, checks VISE is installed beside it with its overlay on, and installs
  into VISE's `plugins\` (`hotcofvie.asi`, `hotcofvie\`); vodka's launcher lists it under Mods, VISE. Install VISE
  with its own `Install-VISE.cmd` first. Not yet on VISE: the in-game `shot` command (VISE keeps the present hook).
- **The menu's fonts** are back: Segoe UI, Segoe UI Bold and Bahnschrift, as on ScriptHook VI, drawn through VISE's
  UI bridge (on VISE 0.5.0 that needs VISE's Luau plugin, which its installer puts in). `ui.ini` picks other fonts;
  text a font draws wider than the menu planned is narrowed to fit. Without the fonts the menu draws in VISE's
  built-in font as before.
- **The game's controls drive the scene**, so a controller plays it and a runner's key bindings carry over (vodka:
  Shift / Enter = A, R / Backspace = B, Space = X, F = Y, the arrows = the d-pad): A the beat, Up / Down the
  intensity, X the camera, **Y the next position** (mid-scene, the pleasure kept), B stops, and **walking away stops**
  the scene. The prompts name your runner's keys (or the controller's buttons once you use one). The scene's own keys
  (numpad, C, E, Esc) still work; W / S and Space no longer change the intensity or stroke.
- The menu takes a controller's A and B (they were blocked while it was open); with it open, and for a moment after
  it closes, the game's own actions on the controller's buttons (sprint, jump, enter, reload, cover, a light attack,
  the camera and the like) are held instead. VISE is told while the menu has the keys. Open it with F5 also on a
  controller for now.
- Under VISE's plugin hot reload the mod keeps its own folder, and the game's code it hooks is put back on unload.
- **Upgrading from 1.0.x:** setup switches the old ScriptHook VI copy off (renames its `hotcofvie.asi`) and carries
  your outfits, categories and hot coffee options over.
- Checked for release (`tools/release_check.py`) on vodka v0.7.0 with VISE v0.5.0. LarpCity installs the same way
  (VISE and the mod in its `bin\`) and the check supports it; it was not run on LarpCity for this release.
- The status line no longer reads "Hot CofVIe: Hot coffee: ...".
- The scene HUD's round badges and heart draw again (they showed "?": VISE's fonts hold Latin letters only).
- While a scene plays, the game's own actions on its buttons are held (a sofa's "sit", X's light attack, the
  character switch, the weapon wheel), so the scene's X and Y do only the camera and the next position.
- A sofa with a lamp, plant or window frame standing behind or beside it is used for lying scenes again (it was
  passed over as if something stood on its seat).
- A cuddle with the camera on First person is framed by Director (first person sat in her hair).
- From encrypted studios' PR #5 (by hand): body parts are never taken off by undressing (KLVS and Z-ROX's component
  tables), Page Up / Page Down page the menu, Jump and Sprint are blocked while the menu is open.
- A core reload ends a cuddle (the pair get up instead of floating); the voice says when it has no one to play on.
- **Director shots per scene**: each scene has its own shots in hotcoffee.ini (`shot = angle pitch distance fov
  [look] [move] [seconds] [sig]`), with a slow push or drift; the shot is turned or brought in when a wall or a prop
  is in the way, and a scene on a sofa or bench is shot from its open side (`mirror = no` keeps a scene's side).
  **Signature shots** open the scene and come back every third cut, and the shots get closer and the cuts quicker as
  the pleasure builds. `hcreload` reads hotcoffee.ini again.
- **Bonuses after a finish** moved from Dev to the Hot coffee page.
- **Scenes reworked** (from the owner's notes and a clipping check of every scene): Edge blowjob, his hands round
  the sides of her head (they came over the top), hers flat on his thighs; Lotus, her hands on his shoulders (they
  sank in); Cowgirl 2, her hands on her own thighs (they sat high on his chest); Edge lotus and Edge blowjob on a
  higher seat, his thighs on it, not in it; Edge missionary, his fingers on her thighs, not in them; Sixty-nine and
  Bent over, wrists no longer bent past their range; the cuddle, his chest out of her back.
- **Voice**: one sound that sounded like gagging is out; a sound waits for the one before it to end, and near the top
  Lucia's moans are sometimes long.
- A scene played Here brings the partner to you first (a clip dragging a partner the game was walking froze the
  game); a person from the street sitting on a bench gets up for the scene instead of playing it where they sat.
- Undressing for a scene works when the game dressed the character again behind the mod's back (it went by an old
  record of the look and took nothing off), and they are undressed again if the game dresses them while it plays.
- **First person** (a Camera choice; C cycles to it): the scene from your character's eyes, looking at your partner;
  the mouse looks around and the view comes back to them after a moment, the wheel or Page Up / Down zooms, Home
  looks at them again. (vodka's own F7 view has no say while the mod's camera shows a scene.)
- **Cameras keep out of windows**: the wall check uses the game's own collision test, which sees glass (shots ended
  outside the pool lobby's window).
- **Lying on furniture**: a sofa or bench too small for a lying scene is passed over for the next one (a one-seat sofa
  put his head in its armrest; a narrow bench with a back put the pair in the wall), and so is one with something
  standing on its seat (the pool lobby's sofa has a bin bag and a side table on it); on a sofa they lie on the seat,
  facing the room, not the backrest. A room's bed is no longer measured from a player on another floor (the pair
  floated half a metre over it).
- **Bring** and a scene's start leave someone who has just got up from a scene alone for 20 s (moving them right
  away froze the game).

**1.0.5** (2026-12-12)
- **Aim angle** (the Hot coffee page): Toward the partner (the default), Low, Medium, High, Rises with pleasure,
  live while a scene plays. Measured on Jason: 24, 34, 45 and 68 degrees from hanging over the range (the game's
  own: 11). Aim starts with the window high and picks the chain up, and again when a replay of the clip drops it.
  `aimlevel <0..100> | toward | off` holds it without a scene (him as the player); `aimmeasure`, `aimframe`,
  `aimdump` for research.
- The partner is never moved back when the game pulls them away (that froze the game twice): nearby the clip puts
  them back, farther off the scene ends. A story partner's tasks are cleared as the scene starts (the pulls in its
  first seconds went from up to 5 to about 1 in 5 scenes).
- **Cameras keep out of walls**: the game's own line of sight from the pair is checked for each shot and view (the
  Cinematic shots had ended up outside the apartment). The scene camera cuts in and out instead of sliding from the
  game's camera, which came down through the roof on a bed. `camlos` (read only) shows the game's line of sight
  round the player.
- **Dev** submenu under Hot coffee (the options left as they are by default, tests), so the page stays about the
  scenes. **Cuddle** and **Force cuddle** (the partner held on the bed in a cuddle after a scene instead of
  wandering off), **Voice (test)** (the game's vocal sounds by number, to find the ones that fit), more
  open-mouthed faces (Lucia's mouth opening and closing when breathless; open mouth with the brows up, breaths) and
  more often as the pleasure builds; **Voice**: moans and breaths from the game's own vocal sounds, chosen by ear,
  softer early and stronger at the peak, Jason's too, with a volume choice. `cuddle`, `voice` and `where` commands.
- **Heads and hands**: a head that looks at the other body keeps to an easy nod (the chin at most 40 degrees toward
  the chest, the face at most 60 below level): they had looked too far down, up to 84 degrees. Lucia's hands in
  both Cowgirls lie flat on his chest, fingers up toward his shoulders (they hovered over it, only the curled
  fingertips touching, the wrists bent back 110 degrees). `pairmeasure` (read only) reads her bones in his body's
  frame.
- **Lens blur** keeps the pair sharp (it had softened them in close views: the lens is f/4 now, not f/1.4). The
  first shot frames the pair at once (it had looked at the wall over them while the camera found them). Director
  leaves out the over-the-shoulder shots where the faces are not toward each other (`shoulders = off` in
  `hotcoffee.ini`: Reverse cowgirl, the doggy scenes, Sixty-nine), and with no clear shot in a small room takes a
  usual one, moved in toward the pair.
- A Cinematic stage's next clip starts 0.4 s before the one before it ends: in the gap the game could take Lucia
  away (all 16 bed scenes then ran their whole Cinematic flow in one go, nobody pulled away).
- The pair is no longer put back where they stood when a scene on furniture ends: they stand up where they are (on a
  bed, on it). Moving them back froze the game (once with Lucia and Jason, once with a man from the street).
- People from the street are not raised onto furniture (a man on the room's bed took the game down twice);
  `floor = on` in `hotcoffee.ini` keeps a standing scene on the floor (both StandingDoggy scenes).
- The Cinematic shots keep to one side of the pair: the side the camera was on when the flow took over. The ending's
  close and climax no longer cut across into the light (silhouettes).
- Two pose variations: Cowgirl2 (upright: she rides leaning 30 degrees, not 45) and StandingDoggy2 (bent low: 85
  degrees, not 70). Variations that only changed the speed or the stroke's depth are left out: the speed is yours in
  the scene.
- Edge scenes, on the edge of a bed, sofa or bench, the pair on the floor in front of it: Edge: lotus (he sits on the
  edge, she in his lap), Edge: missionary (she lies across it, her hips at the edge, he stands), Bent over (she
  stands bent over it, hands on it, he stands behind), Edge: blowjob (he sits, she kneels on the floor); each for a
  bed (0.55 m) and for a sofa or bench (0.45 m). `edge = <top> <y>` in `hotcoffee.ini`: Where = Nearest bed / sofa /
  bench puts the pair at the middle of the furniture's long side nearest you (flip: the far side), on the floor;
  Here plays in front of you. `hcedge` tunes it at a room bed (its marker has no size).
- **Cinematic** (a Hot coffee page option, on by default): the screen fades to black while the pair is placed and
  undressed; each scene opens with its **enter** (one slow first stroke) seen wide; a finish plays the scene's
  **ending** (the strokes speeding up, a deep hold while the climax's pulses run through both, the afterglow) with
  camera cuts (close as it builds, tight and low on the climax, high and wide after), then its **exit** (pulling
  back); black again while the pair is put back. The black is the mod's own drawing, cleared by a guard after 5 s
  whatever happens. Letterbox bars slide in while the enter, ending and exit play, and the shots sit at eye level,
  as the game's cutscenes do (measured with `camgrab`: pitch 0, black bars about 5.5 % of the screen each, no colour
  grade). Off: the plain loop as before. `cinema 0|1`, `hcfade` for tests.
- **Portrait** camera (C, or the Camera choice): the game's own close look as it leaves a cutscene, measured with the
  new `camgrab` command (1.3 m from the face, eye level, a 33 degree lens, no colour grade, the background soft): the
  two faces, lens blur focused on them. The Cinematic close and climax shots use the same lens.
- The pose builder: `head=front` / `back` (bodies facing you or away), edge scenes (the surface behind an edge, the
  floor in front, in every check); `mode=enter / ending / exit` and `gtav_pair.py --stages` build a scene's enter,
  ending and exit clips beside its loop; setup builds them for every scene (`hotcoffee.ini`: `enter`, `ending`,
  `exit`).

**1.0.2** (unreleased)
- Setup is simpler: it finds ScriptHook VI in larp folders by itself (and asks which one when there are several),
  says where files are misplaced and shows where they go, and adds the 71 natives Hot CofVIe calls that ScriptHook
  VI's default native table lacks, from its own copy of their entries in ScriptHook VI's full table
  (`third_party/scripthook-vi/natives_1794606036.json`, made by `tools/native_ids.py`): nothing asked, downloaded,
  copied or renamed. The default table is kept as `1794606036.default.json`.
- Each release names the ScriptHook VI release it was tested with (1.0.2: v0.4.0), linked from "First you need";
  setup says it too.
- `setup.cmd` chooses one Python once (it no longer runs `python` after a failed setup, which on Windows can be the
  Microsoft Store's placeholder: "Python was not found").
- A failed selftest no longer stops the install: its output is shown (please report it) and the mod is installed;
  the host selftest works beside the build and waits longer for a reload (it failed on some PCs).
- Setup asks which key opens the menu (F1 to F12, F5 unless chosen; kept in `hotcofvie\keys.ini`) and whether to
  make a quick build (hot coffee and the clothing tools) or a full build (also the Animations page). `setup.cmd
  settings` asks again.
- `outfits.ini` ships empty (no example outfits): "Save current look" fills it.
- Natives are found by their permanent id: ScriptHook VI binds natives by name only and its native table renames
  them (0.2.0 named three outfit natives). When the table no longer has a name the plugin calls, the plugin finds the
  native under its new name by its id (`plugin/core_native_ids.inl`, made by `tools/native_ids.py`), and logs a native
  the table does not have at all once, by name. Setup's native-table check counts a native found by its id.

**1.0.1** (2026-12-11)
- Setup works with ScriptHook VI 0.2.0: it finds ScriptHook VI wherever its zips put it (larp's runner in
  `<Larp>\bin\shvi`, the darner / VIctory mods folder, the game folder), under either core name (`ScriptHookVI.dll`,
  or `shvi_core.dll` before 0.2.0), and installs the mod there. With the runner it asks once for your Larp folder
  (`--shvi` gives it too). Before, only `<game>\shvi\shvi_core.dll` passed the check.
- ScriptHook VI 0.2.0's default native table binds only checked names (43); the mod calls 77. Setup checks the table
  and puts in the full one from ScriptHook VI's zip (`extras\native_table_full.json`, asked for, or
  `--native-table <zip>`), keeping the default as `1794606036.default.json`. Without it the story characters were
  "not around" and scenes could not play.
- Hot coffee works without the animation library: the built scenes name their two clips in `hotcoffee.ini`
  (`jason =` / `lucia =`). In 1.0.0 the default setup (without `full`) left hot coffee saying "no pair in the library
  matches".

**1.0.0** (2026-12-11)
- Hot coffee: **Where**: on the nearest bed, sofa or bench within 8 m. Furniture is read straight from the game's
  object pool (no script references: listing every object through ScriptHook VI filled the game's reference pool);
  beds built into a room are found by the game's own marker for them. The pair is lifted to the seat or mattress and
  held there, laid along it, and put back where they stood when the scene ends.
- The partner stays in the scene: when the game's own events pull her away (Lucia's idle events at home), she is
  brought back and the scene goes on from the same point.
- **Bonuses after a satisfied finish** (a toggle, off by default): health, stamina and focus filled; for 10 minutes
  (15 with no misses) stamina drains at half its rate and health recharges twice as fast.
- The hot coffee page's options are remembered across game restarts (`hotcoffee_options.ini`).
- Setup: about a minute to a working mod (was about 15 minutes, then up to an hour for the furniture names). The
  furniture names come after the install, read in parallel parts (about 3 minutes); a running game picks them up.
  The animation library (the Animations page) is made by `setup.cmd full` only; the archives are walked in parallel
  parts (story000.rpf in 2.5 minutes, was 10), and the bed animation the scenes replace is read where the game build
  keeps it (checked, else found by a walk). The ten scenes build at once.
- README: the logo, screenshots, known issues brought up to date.

**0.9.2** (2026-12-10)
- Hot coffee: **Aim**, his genitals pointed forward while a scene plays (the physics rig's joints, found on a
  worker thread at the scene's start, put back at its end, on a reload and when turned off; a watchdog undoes it if
  the chain misbehaves).
- The scene camera is shown as the game script that made it, and asked again if the game drops it.
- The free camera turns as the game's own camera turns: under truekeys the look controls read nothing, so the mouse
  did nothing before.
- HUD: drawn on the back buffer's own pixel grid (the striped rings), discs and the heart as anti-aliased glyphs (one
  draw each, about a third of the draw calls), the button prompts in the game's own badge (a grey ring) with truekeys'
  pictures (Kenney's CC0 "Input Prompts": the mouse with its button in red, key caps), labels heavier and at the
  game's size. `hotcofvie_core_selftest --hud <folder>` writes the HUD's draw list without the game, for
  `tools/render_hud.ps1` (which now sets text and fills pixels as the overlay does).

**0.9.1** (2026-12-10)
- Setup: `setup.cmd` / `setup.py` check, make the data, build, test and install in one go; `setup.cmd launch`.
- Hot coffee: **Auto play** (off by default); the scene camera (C: close, wide, orbit, free with mouse, wheel and
  arrows), scene lights and lens blur.
- Built scenes: hands checked wrist by wrist; cunnilingus hands the right way round; standing doggy: his palms on
  her hips, hers flat on her thighs.
- The docs are in this README (known issues, roadmap, changelog, the manual steps).
- HUD: the meters cleaned up to match the game's stamina meter (anti-aliased rings and heart, its navy outline, no
  light stroke); the button prompts in the game's style (bold edged labels, a mouse badge or a key cap), with the
  free camera's controls shown while it is on.

**0.9.0** (2026-12-10)
- The first numbered version. No GTA V needed: ten built scenes (cowgirl, missionary, doggy, spooning, reverse
  cowgirl, blowjob, cunnilingus, 69, lotus, standing doggy) with gripping hands, punch in each stroke, heads that look
  at the partner, stronger pleasure faces. GTA V's scenes and tools moved to legacy (development builds only).

## Credits and license

Hot CofVIe stands on other people's work. [CREDITS.md](CREDITS.md) names every project, author and license.
The body-component tables are by **KLVS and Z-ROX** ([notice](third_party/zrox/NOTICE.md)).
Body details and wardrobe names, the relationships, the club's data and names, the phone apps (Palmline, Night
Market) with their meetups, the people and their pictures are by **Encrypted** (encrypted studios, pull request #8;
its club visit with the private dance was taken out in favour of the game's own VIP), rebuilt here
to run on a stock VISE with their authorship kept. The body details are adapted in part from
viper-mods/mod-appearance-menu and VISF (both GPL-3.0-or-later).

GPL-3.0-or-later: see [LICENSE](LICENSE). Third-party code in `third_party/` keeps its own license; the legacy
`tools/legacy/ycd2json` links OpenRAGE's GPL-3.0-only crates.

Grand Theft Auto, GTA VI and GTA V are trademarks of Take-Two Interactive and Rockstar Games. This project is not
affiliated with or endorsed by them, and no license here gives any right to their games or files.
