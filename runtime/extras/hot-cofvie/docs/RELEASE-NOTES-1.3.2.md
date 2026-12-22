# Hot CofVIe 1.3.2: release notes

Hot CofVIe 1.3.2 (2026-12-16; never released on its own and without a tag: it shipped inside 1.3.3) follows 1.3.1 (the tag `v1.3.1` on `main`, 2026-12-15). It
brings street services on foot and smaller changes. The mod is for adults only: every partner goes through its adult
check.
Tested with: the release check on vodka v0.7.5 with VISE v0.6.0 (both games played, 19 and 22 items passed, none
failed, its pictures looked over), the battery on LarpCity v1.3.1 with VISE v0.6.0 (22 of 22 in one game one commit
before the release, whose last change was one script; at the release the scene, person, street, tidy and log items
again: 6 of 6), and a real install and game start on a runner whose vise.ini is VISE v0.6's own (7 of 7, a clean log),
all on 2026-12-16.

## What you get

- **Street services on foot.** Hold the focus key on one of the game's vagrants (any hour, anywhere) or on a hooker,
  and the prompt line offers **Hand**, **Oral** or **Sex** for a price (vagrants $50, $100, $200; hookers $60, $120,
  $250). Let the focus go and hold it on the same person again to go to the next service; the line's button pays. You
  are charged once the scene has started. At night (22:00 to 05:00) up to two hookers stand at each of six street
  spots. **Street hookers** on the Hot coffee page turns them off. This replaces the phone's Street pickups page.
- **Two positions on foot** for it, in a new scene pack: **Standing, hand** and **Kneeling, oral**.
- **The Hot coffee line only for the person you focus.** The line on a person, the street's and the club's lines now
  show only while you hold the focus key on someone, not for whoever passes by. The Dev page can bring back the old way.
- **A quick fade between positions.** Changing position fades to black and back in about half a second.
  **Fade between positions** on the Hot coffee page turns it off.
- **Bed edge positions fit your bed.** The four bed edge scenes have builds for several bed heights, and the scene
  plays the one nearest your bed's surface. Before, the man ended up inside the apartment's bed.
- **Fixes:**
  - Setup works again after you move or rename the mod's folder.
  - The first undress of a session waits once more for the game to load the clothes, instead of giving up.
  - A street hooker is never removed in the middle of a scene.

Every detail: [CHANGELOG-1.3.2.md](CHANGELOG-1.3.2.md).

## Known issues

- Not seen in the game yet: a vagrant by day, the street services with Lucia as the player (the men), the street's
  refusals, and the bed edge missionary's knee depth.
- Taller or shorter partners can have their feet and knees a few centimetres off the surface.
- Car scenes are in the front seats only, and her hands in Car: oral and Car: her hand are not placed well yet.
- As Lucia: car scenes are refused, and the men for the apps are not in yet.
- Light and tan tones keep the game's own vulva; random partners and men keep fixed parts (not matched to their skin
  yet).
- The club item of the release check died about one run in two on earlier builds (the cause is unknown). If the game
  closes in a club, say so in your report.

## Install / update

- **You need:** GTA VI, Xbox Series build 1.0.2.1, running under vodka or LarpCity; Python 3.12 or newer; Visual
  Studio 2022 or newer with "Desktop development with C++"; VISE installed beside your runner (tested with v0.6.0).
- **Install or update:** download the release's zip, unzip it anywhere outside the game, vodka and Larp folders, and
  double-click `setup.cmd`. Wait for **Installed**. Your outfits and options are kept.
