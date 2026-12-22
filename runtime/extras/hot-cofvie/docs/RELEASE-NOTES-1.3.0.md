# Hot CofVIe 1.3.0: release notes

Hot CofVIe 1.3.0 (2026-12-15, the tag `v1.3.0` on `main`) follows 1.2.0 (`v1.2.0-unstable`); main was at 1.1.0 before it. The mod is for adults only: every partner goes through its adult check. Tested with VISE v0.6.0 on vodka v0.7.1, on vodka v0.7.5 (after a full shader build) and on LarpCity v1.3.0: the release check passed on all three (2026-12-15; vodka v0.7.5 one commit before Aim's new default size, LarpCity with it). The controller's presses on the game's own prompts and Auto play's switch were seen in the game, not run through the check.

LarpCity v1.3.1 is not tried.

## Highlights

- **The game's own prompts, on foot.** On foot a scene's button rows and the prompt lines (Hot coffee, Pay for services) are now prompts of the game itself. The game draws them in its own font, with the key your runner shows for each button, or a controller's buttons. They follow a rebind in the runner and the device used last. In a vehicle (the car scenes, the Hot coffee line at the wheel), for the Tip for more line in the club's VIP booth and on LarpCity's keyboard (with a controller the game's prompts show there too) the mod draws its own rows and line, as before.
- **A controller plays a scene.** RB held goes faster, LB changes the camera, X / B is the next / previous position, Y ends, A finishes (from 10 s on). **Auto play has its own switch**: D-pad left (the Left key); its row says (ON) or (OFF). With it off, RT hits the beat. Seen working by the owner on 2026-12-15.
- **The phone pages sit in the handset's screen.** A page is laid out along the screen's slanted edges, so it reads as an app on the phone. Measured at 16:9 for Jason and Lucia, on foot and at a car's wheel.
- **Scenes in cars.** Four scenes in the front seats: Car: on his lap; Car: oral; Car: on his lap, facing away; Car: her hand. Sit at the wheel of a standing car with your partner beside you. Built for a sedan and for the Buckingham Windsor Drop; any other car plays the sedan's build. The cabin camera keeps out of the bodies and the wheel: C cycles three views (from the windscreen, from her window, from the back seat) and the free camera, and each view takes the first of its places that is clear of both.
- **Aim by posing** (needs VISE v0.6.0). Aim poses him after the game's own pose pass: any angle in front of him, toward the partner, eased in and out. Aim length and Aim girth (80 to 150 %) are on the Hot coffee page's Dev. On an older VISE, Aim uses the physics' springs as before.
- **Scenes lined up with the game's bodies.** The contact of every built scene was read in the game; the partner is moved to fit and the poses are kept. Clipping fixes: in Doggy his hands reach her hips; Spooning is posed anew; in both cowgirl scenes his hips no longer go into her knees; in the Windsor's Car: on his lap, facing away, her hands rest on the dashboard, clear of the wheel.
- **Five more positions, as a pack** ("More positions" on the Hot coffee page): a standing carry; lying side by side, face to face; prone from behind (a bed); on his lap facing away (a sofa's edge); standing face to face. Each has its own camera shots.
- **Playing as Lucia.** As Lucia the player takes the woman's part, with a man as the partner. The apps' people and the club's dancers are women, so with them she plays the man's part.
- **Street pickups.** The person who comes out near a spot is one of eight of the game's nightlife, glam and promoter women. When Lucia plays, the pickups are men (eight of the game's nightlife men), with the same flow and price. Every model goes through the adult check.
- **Keys per runner.** vodka keeps F5 to F10 for its own hotkeys, so on vodka the menu is **F11** and the phone launcher **F12**. LarpCity keeps F5 and F8. A vodka player with F5 saved is asked once.

## Also new

- **Scenes**
  - Every end of a scene dresses the pair again as they were before it. Stop goes out as a finish does with Cinematic on: black, both stand up and dress, then the picture clears.
  - Hot coffee on focus: hold the aim on a partner within 3 m and a Hot coffee line shows; its press starts a scene. Never a stranger. The Hot coffee page has its switch (on by default).
  - Close, Wide and Orbit step out of the bodies when they would stand in them.
  - Partners of other sizes line up too (legs from 0.97 to 1.06 of Lucia's in the people measured); the scenes need no correction.
  - A scene, also a pack's, can name what Aim points at (`aim = pelvis`, `head` or `hand`).
- **Cars**
  - A Hot coffee line at the wheel when your partner sits beside you in a standing car.
  - A street pickup you paid, a meetup's person or a companion gets into your front passenger's seat when you sit at the wheel, and out when you get out.
  - A street pickup's scene plays in your car if you sit at its wheel as she reaches you, or get in within 10 s. A meetup booked from the driver's seat comes over and gets in.
- **Prompts and messages**
  - The prompt lines use one button: D-pad down on a controller, and on the keyboard the key your runner gives that button (Down on vodka's defaults). `tip_key` in `keys.ini` names it. The lines hide while the phone or the menu is up.
  - The mod's own rows and line stay where the game's prompts are not used: in a vehicle, in the club's VIP booth, with the free and first person cameras, on a game build the mod does not know, or with **Prompts** on the Hot coffee page set to **The mod's** (The game's own by default).
  - The mod's messages are its own small line at the top right, not the game's hint box or notifications.
- **Phone and clubs**
  - Night Market is now "After Dark" (the name only). Club visit is now "Club VIP": the help for the game's own VIP, and its status.
  - In the game's own VIP, Tip for more ($500) starts a scene from your seat, paid once it has started. The page's own visit was taken out.
  - A page closes when a scene starts. While a call only rings, a page shows as the panel beside.
- **People**
  - People keep all of their own look: a rebuild no longer loses their small items, and Restore look puts them back whole.
  - People who come along (a street pickup, a meetup's person, a companion) join your group and stay with you; one who walks off is called back.
  - Street pickups: Pay for services goes straight to the scene. They are offered at the spot you stand at, with twelve places round you.
  - Body details go on one style at a time. Body details by skin tone are being tested: each person of the apps has a tone.
- **Setup and VISE**
  - One build for everyone: setup always makes the animation library for the Animations page (under a minute more, the first time only). There is no quick or full question any more.
  - Setup is about three times faster (every scene build in one pool, the plugin built in parallel), builds again only what changed, gives the same bytes for the same inputs, finds your game by itself, checks for the Windows SDK, and links the latest VISE (saying when yours is newer or older than the tested v0.6.0).
  - VISE v0.6.0 is now the tested release. On v0.5.2 everything runs but Aim's pose way and the people's pictures on the phone pages.
  - Setup finds LarpCity's `series-x.cmd` for `setup.cmd launch`, says when VISE's Luau plugin is missing, and builds with Visual Studio 2022 or newer.

## Fixes

- The people's pictures on the phone pages are back on VISE v0.6.0 (a wrong version test had kept them off).
- Vicki's body details go on at a meetup again, and her look no longer resets.
- In a car, your partner is the person beside you; before, the other story character elsewhere in the world was taken and the car scene did not start.
- Someone getting into your car waits until you are seated.
- A car standing on a slope or up a kerb is read in its own axes, so its seats no longer read skewed.
- The checks of a person's look read what she really wears. A look that could not be put back after a meetup's body details is said so.
- The cuddle's camera keeps both people in view; before, the nearer body could hide the other.
- A scene's button rows can no longer be drawn twice for a moment, and a prompt line is no longer drawn over them.
- Scenes with people from the street, the apps and the clubs keep their animation through every speed change, and start in 0.1 s instead of 1.3 s.

## Known issues

- Car scenes are in the front seats only, with the player at the wheel. The back seat has no scenes yet, and the passenger's side is not done.
- As Lucia: car scenes are refused (play them as Jason), the men for the apps are not in yet, and the club is not seen yet. The street's men have no bones for Aim to pose.
- A partner taller or shorter than Lucia (up to 6 % in the people seen) can have her feet and knees a few centimetres off the surface.
- Hot coffee on focus is built but not seen in the game yet.
- The phone pages are not seen yet at a window shape other than 16:9, or in first person.
- The prompt line's button, D-pad down: on foot the game also shows its HUD with it. In the club's VIP booth it is still to be confirmed. The tip there is the mod's own line; Tip for more has not been seen in the booth since the prompts changed.
- After Alt+Tab out of the game and back, the controller can stop working in the mod's menu and scenes (a player's report; from the code, the mod still counts Alt as held). Tap Alt once in the game and it works again. A fix is planned for 1.3.1.
- On a PlayStation controller the mod's own rows show the Xbox buttons' pictures. What the game's own prompts show there is not seen yet.
- Body details by skin tone: the tone's own genital item is refused by the game, so she keeps the game's own.
- Not seen yet: Close, Wide and Orbit stepping out of the bodies between walls.
- In the car scenes her hands are not placed well yet (Car: oral and Car: her hand): planned for 1.3.x.
- On LarpCity's keyboard the scene keys are vodka's defaults, named by the mod's own rows: LarpCity's own key choices in `controls.ini` are not read yet. A controller plays as on vodka.

## Install / update

- **You need:** GTA VI, Xbox Series build 1.0.2.1, running under vodka or LarpCity; Python 3.12 or newer; Visual Studio 2022 or newer with "Desktop development with C++"; VISE installed beside your runner (tested with v0.6.0).
- **Install:** download the release's zip, unzip it anywhere outside the game, vodka and Larp folders, double-click `setup.cmd` (it asks only for what it cannot find: your game folder, or which runner when there are several). Wait for **Installed**.
- **Update:** download the new release, unzip it and run `setup.cmd` again. Your outfits and options are kept. `setup.cmd settings` changes the menu key.
- **Coming from 1.0.x (ScriptHook VI):** install VISE and run the new `setup.cmd`. Setup switches the old copy off and brings your outfits and options over.
