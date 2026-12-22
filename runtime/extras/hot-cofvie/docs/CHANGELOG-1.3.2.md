# Hot CofVIe 1.3.2: what is new

Every change of 1.3.2, by part; each says whether it was seen in the game. The summary: [RELEASE-NOTES-1.3.2.md](RELEASE-NOTES-1.3.2.md).

## Fixes (from players' reports)

- **Bed edge positions no longer sink into the bed** (`fix/bed-edge`; "all the bed edge positions look off, Jason always inside
  bed"): the four bed edge scenes (Edge: lotus, Edge: missionary, Bent over, Edge: blowjob) were all built for a bed top 0.55 m
  up, and the apartment's bed is 0.66 m: the body on it sank 11 cm, the man's pelvis too, and the standing man's thighs and
  knees went into the bed's side. Each now has several builds (0.45, 0.55 and 0.66 m; lotus and bent over also 0.75 m; the
  man's legs cannot reach the floor any higher in missionary and blowjob), and the start measures the bed's surface and plays
  the build nearest it (the log says which and how far apart). A difference over 2 cm is shared: the pair is raised or lowered
  by half of it, at most 4 cm, so the body on the bed sinks half and the one on the floor floats half, not one of them all.
  Two more faults found on the way: the bed's lotus and blowjob said in `hotcoffee.ini` that the bed's edge is 0.50 m in
  front of the pair, their build 0.62 m (the edge moves with a seat's height), so a seated man sat 12 cm too far onto the bed
  (the new `tools/test_edge_ini.py` reads both and fails when they differ); and the standing man's legs in Edge: missionary
  came within 3 cm of the bed's side at the wrong height, so the scene has a new `clear = 0.06` key (the pair stands 6 cm
  farther out from the edge). New `hotcoffee.ini` keys: `variant = <top> <y> <patch name>` and `clear = <m>`. Setup builds six
  more scenes (36 patch files, about 40 s on a many-core PC). Not seen in the game yet.
- **A street hooker is never removed during a scene** (`fix/street-scene-hold`): a hooker you picked by hand for a scene
  (not through the street's own offer) could be removed or told to stand again in the middle of it, out of hours or
  with Street hookers switched off, when the scene's camera left her off screen. Now nothing of the street's touches
  any of its hookers while a scene plays and for 20 s after it ends. Not seen in the game yet.
- **The first undress of a session waits longer** (`fix/undress-wait`): the game can take more than 6 seconds to load a
  look's items the first time (the release check on a fresh folder: the player's first undress gave up, "not accepted
  (items did not load in 6 s)", and the game's own redress put it right a moment later). A change that runs out of
  time now says it is still waiting and tries once more with the same build (6 s at most), and only then gives up.
  Not seen in the game yet (the first round was enough in the checks of 2026-12-16).

## Defaults and small changes

- **Lines only for the person you focus** (`feature/focus-gate`): the Hot coffee line on a person, the street's Pay for
  services and the club's lines came up on whoever the game took as your interaction target, passing by included. Now
  someone counts as your focus only while you hold the focus / aim key on them with no weapon in hand; the street's
  "standing close and facing her" offer for the people the mod makes goes too (the Street pickups page still offers
  them within 8 m). The Dev page's **Focus: only while the focus key is held** off (saved as `focushold`) keeps
  1.3.0's way. Seen in the game (2026-12-16).
- **Street services, a scene pack with two positions on foot** (`feature/street-poses`, `packs\street_services\`): "Standing, hand" (he stands, she stands at his right side turned toward him, her left hand strokes along his shaft, her right hand on his chest, his right hand on her shoulder; Aim points at her hand) and "Kneeling, oral" (she kneels in front of him, hands on his thighs, her head moving along his shaft, his hand on the back of her head; Aim points at her head). Each is a new position of the builder (`standinghand`, `kneelingoral`) with the builder's report clean (no clipping deeper than 15 mm, wrists in range, her palm or mouth inside the game's window). A scene may carry `service = hand`, `oral` or `sex` in `pack.ini` and `hotcoffee.ini` (the core reads it: see the street-services entry). Both seen in the game (2026-12-16; "Standing, hand" with six beats a loop).
- **Street services on foot: Hand, Oral or Sex for a price, and hookers by the road** (`feature/street-services`): the street pickups (the phone's Street pickups page, the person who came along, the ride in your car and the car scene after it) are gone. Hold the focus key on one of the game's vagrants (any hour, anywhere) or on a hooker and our prompt line reads **Hand $50** (vagrants: Hand $50, Oral $100, Sex $200; hookers $60, $120, $250; the people data's `street_service` and `hooker` roles with their `services` prices); the line's button pays. The prompt machinery has one line on one button, so the service is cycled by letting the focus go for a moment and holding it on the same person again within about three seconds (Hand, Oral, Sex, round; after longer it starts at Hand again). You are charged only once the scene has started (the same adult check, consent and partner path as every start; the person is selected for it and let go at its end). The core reads a new scene key `service = hand|oral|sex` (a scene without it is offered for none; the `street_services` pack's two scenes and the four standing ones carry it) and `hotcoffee pick service <hand|oral|sex>` starts a scene of that service standing on level ground (Hand: "Standing, hand"; Oral: "Kneeling, oral"; Sex: the standing scenes, StandingDoggy1, StandingDoggy2 (bent low), the more_positions pack's "Standing carry" and "Standing, face to face"); without the pack only Sex is offered. At night (22:00 to 05:00) up to two hookers stand still at each street spot (four nightlife models of the game for Jason's player, four for Lucia's, each through the adult check at load, no map marker); the Hot coffee page's **Street hookers** (saved `hookers`, on by default) turns them off and `script street hookers` says how many stand where. A new command `say <text>` shows a script's line as the mod's own status line. `street scan` and `street test` stay for the release check. Seen in the game end to end (2026-12-16: the price row, the cycle from Hand to Oral, the pay, the adult check, the scene, the charge, the walk-off); not seen yet: a vagrant by day, Lucia's player with men, the refusals.
- **A quick fade between positions** (`feature/swap-fade`): changing position during a scene (the next or the
  previous one: X and B on the pad, the keys, the prompt) was an instant jump. The screen now fades to black quickly
  (0.18 s), the change happens behind the black, a moment is held (0.12 s) for the new pose to settle, and the picture
  fades back in (0.26 s). It is the Cinematic flow's own black, so it also comes back in when the scene ends or is
  stopped; a change that is refused (no other position fits here) does not fade; presses while a fade runs wait
  their turn (up to 8) and each plays through its own fade, in order (a stop clears them: a mod that walks to a
  position by pressing the key every 0.6 s reaches it); no fade while a Cinematic fade is running. **Fade between positions** on the Hot coffee page (on by
  default; off: the instant change as before); saved as `swapfade`. Seen in the game (2026-12-16: to black and back
  in about 0.55 s round the change; the presses waiting their turn: not yet).

## Setup

- **Setup after moving or renaming the mod's folder** (`fix/setup-moved-folder`): a build folder made by a first setup
  at another path is recognised and configured again from clean, with a line saying so (CMake refused it: "The
  source directory ... does not exist", and setup stopped in its build step). The scene data is not built again
  after a move (its stamps never held this folder's path). Tested on a moved copy, offline; not tried in a game.

## For contributors

- **Second animation slot, tooling only** (`feature/anim-slots`): `tools/gtav_pair.py --slot <clip>` encodes a scene's
  loop onto another pair clip of the template dictionary (for example `c_kiss_double_02`, 4.333 s) instead of
  `b_makeout_loop`, stretched to the clip's length and repeated when the clip is several loops long, written as
  `<scene>__<clip>_a.viap` / `_b.viap` beside today's files (without `--slot` the output is byte for byte what it was).
  Many clips of the dictionary are windows of one shared animation, which a patch rewrites whole and the core refuses
  to patch twice: the build refuses a clip whose body animation is shared with the scene clips, leaves out the minor
  layers it shares, and refuses a clip lacking a track the scene moves (`tools/anim_slots.py`).
  `tools/build_slot_test.py` builds one scene for slot A and one for slot B and prints the commands for an in-game
  experiment about smooth position changes. Nothing in the game uses these files yet and setup builds none, so nothing
  changes in play. Tested offline (`tools/test_slots.py`, part of `tools/selftest.py`).
