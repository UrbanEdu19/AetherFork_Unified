# Pull request: release/1.3.4 into main

**Title:** Hot CofVIe 1.3.4: the pages in the phone, people you know, against the wall, scenes without a stall

**This pull request CONTAINS 1.3.3 and 1.3.2** (pull request #14, release/1.3.3 at 19c86b7, closed into this one; it
contained #13, release/1.3.2 at 94137e5). There is one release and one tag, `v1.3.4`; 1.3.2 and 1.3.3 were checked
but are not released on their own and get no tag.

This pull request brings 1.3.4: the `stage` branch at 7f2832b (rc/1.3.3 merged in, then each piece below merged one
by one from its own branch) and the release commits on top that set the version and write the changelog, the release
notes, the README's status and this text. What is not in 1.3.4 stays on the development branch: the Active and Resist
play modes, natural motion, the tone tables, the club's doubles on the made people, the research branches.
In full: [docs/CHANGELOG-1.3.4.md](CHANGELOG-1.3.4.md); the summary: [docs/RELEASE-NOTES-1.3.4.md](RELEASE-NOTES-1.3.4.md).

## What it brings

- **The phone pages in the phone** (on by default): our tile opens our pages as an app of the phone, drawn by the game
  on the handset (the way is bbc-mods' and VISF's, the screen format vicerpf's: CREDITS.md); the phone's own Select
  and Back, the game's BACK prompt, the launcher back on its row, only the two changed rows drawn on a move, all of it
  off the game's thread. An older host, another game build or an opening that never reaches the phone: the pages over
  the glass as before; `script phone native off` keeps that way.
- **People you know**: the Relationships page lists everyone the character has a card with (hearts out of five and the
  mood), and each one's card; the People events on VISE's bus as `hotcofvie.people` (docs/COMPAT.md).
- **Against the wall** (`packs/wall_positions`): three standing positions built against a wall plane; `wall = on`
  makes the core find a real wall within two steps at the start (twelve probes, a few a frame) and put the scene's
  origin on it, or refuse the scene. An older core leaves these scenes out (`patch = needs/wall`); setup installs the
  pack with exactly its files.
- **Furniture with anyone** (off by default): a partner who is not a story character uses the bed, sofa, bench and
  wall by the story partner's own placement, with the pin, the staged start and the 20 s rule.
- **The staged scene start**: the dictionaries and the undress asked for and checked once a frame, the start refused
  with one line after 12 s; the dress-back and the undress again the same way; a stop while it gets ready ends it.
- **Fit to partner** (off by default): her hand onto his chain in the hand scenes, after the game's pose pass.
- **Three people, a first version** (off by default): "Both" for two hookers of one spot; the second waits beside the
  pair and the swap key changes who is with him; every person checked (adult, consent) at the start and every swap.
- **The street**: nobody made while the player is indoors by his room too; no making in a scene or the 20 s after it,
  the ones let go counted until they have walked off; the place finder for **Hookers round the map** (still off).
- **Fixes after the first candidate's checks** (2949adc failed them: see Checked): with nobody selected a start takes the
  story partner only within 15 m (it fetched Lucia 66.6 m for the person item); the scene's end writes one result
  line ("dressed again: N of M ...") and a progress line while items load (the club and street items read "0 of 2");
  `option changed`.
- **The pair parted at the let-go** (seen): a pair's no-collision with each other is cleared once both are free, and
  the game parts them (0.50 m at a wall, 0.51 m on a bed in the lead's look); `hcapart 0|1`. The scene's watch for the
  game dressing someone again runs through the finish, and a pulse of the finish effect waits for it (not seen).
- **The phone's BACK prompt in a car** (the pages there seen; the prompt was missing): asked for in a vehicle too.
- **A quick restart keeps the looks** (the second candidate's check): a start that finds the last scene's dress-back
  still loading takes it over (the look from before the first scene kept, no "not accepted" line, the start ready at
  once); the let-go's read is dropped when the next scene starts.
- **For contributors**: the bed test (`bedtest`, dev builds only); the battery's `wall` item and person item fixed,
  its options set per item (Street hookers for the street, Furniture with anyone for the wall) whatever the runner's
  options file says.

## Checked

- **The three checks, on the release commit 7556788 (2026-12-16 08:51 to 09:18):** The release check on vodka v0.7.5 with VISE v0.6.0 (both games, 21 and 24 items passed, none failed, its pictures looked over: PASSED), the battery on LarpCity v1.3.1 with VISE v0.6.0 (24 of 24 in one game), and a real install and game start on a runner whose vise.ini is VISE v0.6's own (7 of 7, a clean log), all on the release commit 7556788, 2026-12-16.
- **The third candidate.** The first (2949adc) failed four items: a scene with nobody selected brought the story partner from 66 m (now refused beyond 15 m), the positions walk swapped into a wall scene (the wall scenes have their own item at a wall now), two items read the "still loading" line as a result (reworded, and they wait for the result), one item was skipped on a runner left with an option off (each item sets its options now). The second (7e53a8a) failed one: a scene started 0.3 s after a stop waited on the last dress-back, said "not accepted (items did not load in 12 s)" and left the pair undressed (a start now takes the dress-back over and keeps the first look). Each has its selftest and its battery check.
- **Seen by hand** on the development build (the lead, 2026-12-16): the pages in the phone (Space selects, Ctrl goes
  back, the BACK prompt, row moves no longer slow); People you know (then its words shortened); the three wall
  positions with a made partner at a plain wall, the swap between them, a second start finding the same wall; Furniture
  with anyone on a bed (12 of 12) and a sofa; the staged start, with no stale "not accepted (12 s)" line after the fix
  of the wait's time; the fit item (0.2 cm mean, 0.5 cm worst); the street finder at the open place (8 of 10 on
  pavements); the indoor rule; Three people with `script street test both keep` (the walk, the wait, two swaps).
- **The first candidate (2949adc) failed these checks** and was fixed before this one: vodka game 1, `positions` (the
  wall scenes walked with the floor scenes: they need a wall: now the `wall` item, at the save's wall place) and
  `person` (the selected made person removed, then Lucia fetched 66.6 m); vodka game 2 and the Larp battery, `club`
  and `street` ("0 of 2 dressed again": the first of the end's two lines read as the result); the Larp battery's
  street not tried (a runner left with Street hookers off: the items now set their options). Each has its fix and an
  offline test (the core selftests; the battery's stand-in).
- **The second candidate (7e53a8a) failed vodka game 1's `log`** ("Hot coffee: not accepted (items did not load in
  12 s)": the positions walk's stop and start 0.27 s apart; the start waited on the dress-back, which failed, and the
  undress then kept the bare look as the one before the scene; since the staged start, in 2949adc too) and left `wall`
  not tried (the battery read only the open and home places). Both fixed, with a core selftest and stand-in checks.
- Offline on stage and on the release commit: the core selftest in both orders, the host selftest, the tools'
  selftests (the Luau syntax of every script), the scripts' selftests run with Luau, the battery against its stand-in,
  the repository check, the changelog check, the native ids' check.

## Not seen yet

- The pages in the phone during a call, the BACK prompt in a car; Furniture with anyone on a bench; the wall scenes with Lucia or
  indoors; the street finder away from the open place.

## Known issues

- Once, the game dressed the player in clothes not his own just after his finish: the fix (watched through the
  finish) is in, not seen in the game.

## Credits

New in CREDITS.md with the phone pages: **bbc-mods** and **VISF** by fxceless (GPL-3.0-or-later): the way the pages
are drawn by the game on the phone's screen, with the UI root's registration and four parser layouts TRANSLATED from
custom-radio's `phone_app.rs` into C++ under the same licence as ours; **vicerpf** by 0x000NULL: the screens' RBF0
format (written anew); **VISE** (MIT): the pictures, the hooks and its phone research. docs/COMPAT.md gains the
`hotcofvie.people` events.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
