# Hot CofVIe 1.3.4: release notes

Hot CofVIe 1.3.4 (2026-12-16, the tag `v1.3.4` on `main`) follows 1.3.1 (the tag `v1.3.1` on `main`, 2026-12-15).
It contains 1.3.2 and 1.3.3, which were checked but never
released on their own and have no tag: [RELEASE-NOTES-1.3.2.md](RELEASE-NOTES-1.3.2.md),
[RELEASE-NOTES-1.3.3.md](RELEASE-NOTES-1.3.3.md). It brings the phone pages drawn in the phone itself, a list of the
people you know, three positions against a wall and scenes that start without a stall. The mod is for adults only:
every partner goes through its adult check.
Tested with: the release check on vodka v0.7.5 with VISE v0.6.0 (both games, 21 and 24 items passed, none failed, its pictures looked over: PASSED), the battery on LarpCity v1.3.1 with VISE v0.6.0 (24 of 24 in one game), and a real install and game start on a runner whose vise.ini is VISE v0.6's own (7 of 7, a clean log), all on the release commit 7556788, 2026-12-16

## What you get

- **The pages in the phone.** Our tile on the phone's home screen opens the Hot CofVIe pages as an app of the phone
  itself, drawn by the game on the handset's screen: a header in the app's colour, rounded rows, portraits, the
  game's clock. Up and Down choose, the phone's Select picks, Back goes up a page and, on the launcher, back to the
  phone's home screen. On by default; where your game build or VISE cannot do it, the pages open over the glass as
  before (`script phone native off` keeps that way).
- **People you know.** A new row on the Relationships page lists everyone your character has met, the closest first,
  with their hearts out of five and their mood; pick one for her card (trust, the last scene, the scenes together,
  how often you met, dating).
- **Against the wall.** A scene pack with three standing positions: her back to the wall, facing it, and lifted
  against it. The scene finds a wall within two steps of you and puts the pair on it; with none near, it says so.
  With Lucia or Jason, and with anyone else when **Furniture with anyone** is on.
- **Furniture with anyone** (off by default): a scene with someone who is not Lucia or Jason (a made partner, an app
  date) plays on the bed, sofa or bench, and at a wall, the way it does with your partner.
- **Scenes start without a stall.** What a scene needs (its clips, the undress) is loaded while the game goes on; the
  line at the top says "getting ... ready" meanwhile.
- **Fit to partner** (off by default): in the hand scenes her hand is kept on him where the clip misses.
- **Three people, a first version** (off by default, **Three people** on the Hot coffee page): when two hookers of one
  spot stand together, the offer gains **Both**. One plays with you, the other waits beside you; hold the swap key to
  change who is with you.
- **Hookers:** none is made while you are indoors (a room counts too), and none right after a scene while the one you
  were with still stands there. **Hookers round the map** (still off) gets a better place to stand.
- **Fixes:** after a scene against a wall or on a bed the two no longer stand inside each other (the game parts them);
  with nobody selected a scene no longer fetches your partner from across the map (only within 15 m: else "nobody
  near"); a scene started right after another no longer leaves the pair undressed (nor says "not accepted"); the
  scene's watch for the game dressing someone again runs through the finish too.

Every detail: [CHANGELOG-1.3.4.md](CHANGELOG-1.3.4.md).

## Known issues

- Seen once after a wall scene: the game dressed the player, in clothes not his own, just after his finish while the
  finish effect still played. A fix is in (the scene now undoes such a dress through its finish too); not seen in the
  game yet.
- Three people is a first version: the one waiting stands close behind you, in the camera's line, and has no bar of her
  own yet.
- Not seen in the game yet: the pages in the phone during a call, and the BACK prompt over them in a car; Furniture with anyone on a bench; the
  wall scenes with Lucia or indoors (the flat's walls are skipped); the street's new place finder away from the open
  place (so **Hookers round the map** stays off).
- The tongue: it is not yet known whether the game lets the face's bones be posed for every scene.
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
