# Hot CofVIe 1.3.3: release notes

Hot CofVIe 1.3.3 (2026-12-16; never released on its own and without a tag: it shipped inside 1.3.4) follows 1.3.1 (the tag `v1.3.1` on `main`,
2026-12-15). It contains 1.3.2, which was checked but never released on its own and has no tag:
[RELEASE-NOTES-1.3.2.md](RELEASE-NOTES-1.3.2.md). It brings
split pleasure meters, people's cards, a finish effect, captions and the street's hooker levels. The mod is for adults
only: every partner goes through its adult check.
Tested with: the release check on vodka v0.7.5 with VISE v0.6.0 (both games, 19 and 22 items passed, none failed, its pictures looked over: PASSED), the battery on LarpCity v1.3.1 with VISE v0.6.0 (22 of 22 in one game), and a real install and game start on a runner whose vise.ini is VISE v0.6's own (7 of 7, a clean log), all on the release commit dfb5917, 2026-12-16

## What you get

- **Split pleasure meters.** You and your partner each have a meter, top left in the game's style. Strokes on the
  beat fill whoever receives. She can finish by herself at 100 %. Finishing within 1.5 s of each other is **Together**.
  Finishing before her gives a short pause (or, an option, ends the scene). Auto play holds you back and finishes
  Together. **Split pleasure meters** off on the Hot coffee page brings back the single meter.
- **People remember.** Everyone you know has a card: affection, trust and mood. Chatting and time together lift
  them, and a scene's result is added (how satisfied she was, the positions you played).
- **A finish effect.** At his finish, a few short white pulses; then both look wet and sweaty for the afterglow,
  drying over 30 s. **Finish effect** and **Wet look after** turn them off.
- **Scene captions.** A short line at the top right at a scene's moments (the start, near the peak, a finish,
  Together, the afterglow), in Jason's, Lucia's or the partner's words. What people say is in one file you can edit
  (`lines\en.ini` in the mod's folder). **Partner voice lines**: people greet, thank and say goodbye in the game's own
  voice when theirs has the line.
- **Contact shots.** The Director camera now finds a view that shows where the pair meet, in every position.
- **Hooker levels.** Cheap, street and upscale hookers, each with its own prices, hours and look, by the area of the
  map (34 areas: the poorer streets cheap, the towers upscale, none in the suburbs). The six street spots keep theirs.
  **Hookers round the map** makes them round you anywhere at night: it is **off** in 1.3.3 while its indoor check
  waits to be seen in the game.
- **Body shape.** Fuller or slimmer proportions for a character, from the Body details page (off until you pick one).
- **Faces and voices.** Open mouths in the oral scenes and tongue movement; only the one receiving moans.
- **The phone tile has our own round icon**, and opens the Hot CofVIe pages.
- **A car scene's controls are the on-foot ones.**
- **Fixes:**
  - Changing position several times quickly no longer loses presses: each plays through its own fade.
  - Street hookers are made again after a fault that stopped them (every attempt now says what happened).
  - Nobody is made inside a building while you are outside.
- **Under the hood:** a faster and stricter adult check at load (a list of children's models is refused by name too),
  one place for the people the mod makes, `perf` and `script perf` to measure what the mod costs, and a list of what
  other mods rely on ([COMPAT.md](COMPAT.md)).

Every detail: [CHANGELOG-1.3.3.md](CHANGELOG-1.3.3.md).

## Known issues

- Not seen in the game yet: the split meters played by hand, the too-early pause, a partner's second finish, the single
  meter (the option off); the refused-model list; the car controls; the indoor check; the cards after a chat; the voice lines on
  a made partner; the finish effect playing Lucia; the body shape's three fixes; a start refused when the selected
  person leaves during it.
- With **Hookers round the map** on, a hooker can be made where she is hard to see (behind planting by a building):
  the place finder takes a point off the road, which is not always a pavement. A better finder is being tested.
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
