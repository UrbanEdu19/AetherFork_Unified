# Hot CofVIe 1.3.1: release notes

Hot CofVIe 1.3.1 (2026-12-15, the tag `v1.3.1` on `main`) follows 1.3.0 (the tag `v1.3.0` on `main`, 2026-12-15). It is
fixes and small changes. The mod is for adults only: every partner goes through its adult check.
Tested with: the release check on vodka v0.7.5 with VISE v0.6.0 (every item passed, its pictures looked over), the battery on LarpCity v1.3.1 with VISE v0.6.0 (22 of 22 in one game), and a real install and game start on a runner whose vise.ini is VISE v0.6's own (the case 1.3.0's setup stopped on), all on 2026-12-15.

## What you get

- **Setup works on a fresh VISE v0.6.x.** VISE v0.6.0's own `vise.ini` no longer lists `enable_overlay` (VISE's
  default is on), and setup took the missing line as off and stopped. Setup also takes a dragged `vodka.exe`, a path
  in quotes of either kind or with `& ` in front, a line copied from its own list, and a `%` in a folder name. It
  checks that the plugins folder it installs into is the one VISE reads, and its last lines say where the mod went
  and how to see that VISE lists it.
- **Clean updates.** Setup keeps a list of what it installed (`plugins\hotcofvie\installed.txt`). An update takes out
  what the new version no longer ships, and `setup.cmd uninstall` takes the mod out after showing the list. Your own
  files and anything you changed stay.
- **Fixes from players' reports:**
  - The controller works again after an alt-tab.
  - "Nobody to pair with" no longer happens while a marker stands over a person. The marker of the person numpad 9
    would take is a white outline.
  - Body detail styles no longer vanish one by one. The Body details page has **Try all styles again**.
  - Put back and clothes changes no longer crash on someone who has left or died meanwhile.
- **Aim goes in.** Aim points past her opening (**Aim depth** on the Dev page, 6 cm by default), into her mouth (5 cm
  at most) and through her grip.
- **Body details on every adult partner.** A partner without genitals or nipples gets them when a scene undresses
  her, and a man gets Jason's own shape. A meetup's olive, deep brown and fair tones get their own vulva. They come
  off with her look when the scene ends.
- **LarpCity's keys.** The mod reads LarpCity's `controls.ini` for a scene's keys, and a key the scene acts on has one
  meaning only.
- **Smaller changes:**
  - **Bonuses after a finish** are off by default; a choice you saved keeps its value.
  - The Dev page can hide the Hot coffee prompt.
  - A satisfied finish with the other story character, Auto play off, raises your relationship one step.
  - LarpCity's link points to its mirror.

Every detail: [CHANGELOG-1.3.1.md](CHANGELOG-1.3.1.md).

## Known issues

- Taller or shorter partners can have their feet and knees a few centimetres off the surface.
- Car scenes are in the front seats only, and her hands in Car: oral and Car: her hand are not placed well yet.
- As Lucia: car scenes are refused, and the men for the apps are not in yet.
- Light and tan tones keep the game's own vulva; random partners and men keep fixed parts (not matched to their skin
  yet).
- A face lost after changing a street person's clothes was fixed in 1.3.0. If you still see it, send the line
  "core loaded: Hot CofVIe ..." from `plugins\hotcofvie\hotcofvie.log` with your report.
- The club item of the release check died about one run in two on earlier builds (the cause is unknown). If the game
  closes in a club, say so in your report.

## Install / update

- **You need:** GTA VI, Xbox Series build 1.0.2.1, running under vodka or LarpCity; Python 3.12 or newer; Visual
  Studio 2022 or newer with "Desktop development with C++"; VISE installed beside your runner (tested with v0.6.0).
- **Install or update:** download the release's zip, unzip it anywhere outside the game, vodka and Larp folders, and
  double-click `setup.cmd`. Wait for **Installed**. Your outfits and options are kept.
