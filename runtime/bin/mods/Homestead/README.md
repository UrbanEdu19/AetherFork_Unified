# Homestead

Buy, furnish and sell 13 homes in single-player free roam. You can also buy and furnish
20 garages with space for 22 cars. Homestead needs the Xbox Series 1.0.2.1 game build and
a launcher that loads native mods. Supply the game and launcher separately. Homestead works
with and without ViceHook. It is independent of the game's publisher and developer.

## Install and play

1. Close the game and back up your whole save folder. This is a release candidate.
2. Download **Homestead.exe** from the newest release and open it. It isn't signed, so
   Windows may warn about an unknown app: choose **More info**, then **Run anyway**.
3. Choose **Install** beside your game. If your game isn't listed, choose **Add a game…**
   and pick the folder you start your launcher from, or its `mods` folder.
4. Turn on native mods in your launcher and start the game. In free roam pause, then select
   **Homestead** below Settings or press **H** while paused. Save manually after buying a
   home or garage.

The app downloads Homestead, puts it in your launcher's `mods` folder and leaves a
**Homestead** shortcut on your desktop. Keep the app: it is how you update.

Homestead has run with LarpCity 1.3.1 NVIDIA, larp-more-better Universal 0.6.2 and 0.6.3,
Vodka 0.7.6 and 0.7.7, Vodka RDNA 1.4.1 and VIctory Bogdy 2.5.0, and with standard Vodka
under AmericasLauncher. Other versions and launchers that load native mods from a `mods`
folder need nothing extra: Homestead checks the game itself and changes nothing on another
game build. Tests used NVIDIA graphics.

## Update

Open **Homestead** from your desktop. When a newer version is out the app says so: choose
**Update**. Your homes, parking and settings are in your save folder and stay as they are.
The app keeps itself up to date too, and goes online only for that, when you open it.
Homestead in the game never goes online.

Coming from the older setup app, up to 0.2.0-rc.15? Choose its **Update available**, or
download the new **Homestead.exe**, then choose **Update** beside your game. Your homes,
home packs and pictures carry over, and the payment history of every game the old setup
knew goes beside that game's saves. The old installation stays in
`%LOCALAPPDATA%\Homestead` as a copy, and no longer starts with the game.

## Remove

Open the app and choose **Remove** beside the game. Your homes stay in your save folder and
come back when you install again.

## Without the app

Download `Homestead-<version>.zip` from the same release and extract it into your
launcher's `mods` folder, so that `homestead.dll` and the `Homestead` folder are directly
inside `mods`. To update, extract a newer ZIP over it. To remove, delete those two. The app
recognises a folder filled this way.

`mods` is in the folder you start the launcher from: beside `vodka-launcher.exe` for Vodka,
`larp-launcher.exe` for larp-more-better, `BUILD.txt` for LarpCity and `victory-amd.exe`
for VIctory Bogdy. With AmericasLauncher it is the `mods` folder beside `vodka.exe`.

A launcher or front end can install without a window. Close the game first and give
absolute Windows paths:

```text
Homestead.exe --install --mods "D:\Games\Vodka\mods"
Homestead.exe --install --launcher "D:\Games\Vodka"
```

`--launcher` takes only a folder the app recognises as a launcher's; for any other, give
its `mods` folder with `--mods`. Without `--install`, `--launcher` opens the app, as it
opened setup up to 0.2.0-rc.15.
Exit 0 means installed, with a message on standard output. Exit 1 means it could not be,
and 2 invalid arguments, both with the reason on standard error. This mode needs no
WebView2 and makes no shortcut. It downloads Homestead when the PC holds no copy of it.
Under Wine or Proton run it in the same prefix as the game. That is untested here.

## Playing with other mods

- **Keep one `homestead.dll`.** A second copy in another folder your launcher loads
  (`bin\mods`, the shared `%LOCALAPPDATA%\larp\mods` or Vodka's extra mods folder) is
  refused when the game starts, and `homestead.log` says so.
- **Kerosene** and Homestead share one `ViceHook.dll`. Keep the copy that came with
  Kerosene, in its usual place. Never replace another mod's DLL.
- **Wardrobe Studio** — when its installer adds Wardrobe to the pause menu file, look
  for Homestead just below Wardrobe. If VISE controls the menu, use the shortcut below
  when the Homestead row is missing. Leave Wardrobe Studio and its loader in place.
- **ExtendedShops or Wardrobe Studio through VISE** — keep the VISE bridge with its
  loader. A second standalone ViceHook can conflict with it. When VISE manages the UI,
  Homestead leaves the pause rows to VISE. Pause in free roam and press **H** or your
  editor key. Use keyboard and mouse.
- **VicePatch, Custom Radio or an unresponsive row** — close other menus, return to free roam,
  pause, wait a moment and tap your editor key (default **H**) without modifiers.
  Use keyboard and mouse if another mod controls the pause menu. Change the key under
  **Homestead → Settings → Interface**. With Quick warp enabled, clear your waypoint
  first if you want to open the main page.
- **Another mod or trainer changed PLAYER_PED_ID** — the editor shows this when it can't
  add furniture, and pets and purchase props can be missing for the same reason. A trainer,
  cheat tool or script mod has patched the game code Homestead adds things through. Close
  it, restart the game and try again. If the message stays, send `homestead.log`: its
  `PLAYER_PED_ID's handler reads` line shows what was changed.
- **Vodka fails even with Homestead off** — for error `0x887E0003`, check the Direct3D 12
  Agility SDK under **System → Components**. Allow several minutes for the first shader
  build. Check the base game opens before installing Homestead.

## What it does

- Approach a Homestead For Sale sign to see the home's name and price. Use the displayed
  action (F on keyboard or Y on controller) to spend the current character's money.
  The sign disappears once you own the home. Older listings can have a sign at the entrance.
- A **PROPERTY PURCHASED** tip confirms ownership. If a separate reminder appears, save the game
  manually to keep your progress. If payment or ownership is uncertain, check your balance
  and the home's status before trying again.
- Former residents and their parked cars clear out when you own the home. Your cars,
  active traffic and mission vehicles are protected.

## Garages

In free roam, pause and choose **Homestead → Garages**. Each card shows the price and
how many cars fit. There are 18 single garages and two doubles, including eight places
without a game price. Prices range from $4,400 to $75,000.

If either character already owns a garage, the card says **Owned**. Otherwise **Buy garage**
charges the displayed price from checking. Save the game after buying. Home discounts
and sale credit do not apply. If you bought Switchback Garage before the tab was renamed,
your purchase and furniture carry over.

Enable **Quick warp** in Properties to travel there from the owned card. Approach the
shutter in free roam and use your editor key inside to furnish the garage. A new purchase
starts with a fresh layout. The game handles parking, storage and delivery. Homestead
adds no sale signs or extra bays.

## Profile settings

Pause in free roam and choose **Homestead → Settings**. Select a section, then use Enter
or A to move into its options. Left and Right adjust a value. Back returns to the sections.
You can also click the controls. Choose **Save settings** before leaving the tab. **Reset all**
previews the defaults until you save. These changes apply to all slots in this save folder.

- **Economy** changes the price multiplier from x0 to x100 in steps of 0.1. **Sale credit**
  ranges from x0 to x1 in steps of 0.05 and applies to the amount originally paid. Both
  default to full price. Click a number and type up to two decimal places. A comma or
  decimal point works. Press Enter to finish or click another control.
- **House prices** shows the base price and your preview. Choose a property, select
  **Fixed price** and type whole dollars or use the arrows. A fixed price replaces the
  multiplier. **Reset price** restores the multiplier. A zero multiplier makes even fixed
  prices free. A free claim costs no cash or credit and has no resale value.
- **Properties** controls sale signs, owned home markers and the distance for opening the editor
  outside your lot. You can still use **Show on map** with home markers off.
- **Parking** controls automatic parking, returns and bay outlines. Turning off returns
  keeps existing reservations.
- In **Interface**, turn off **Routine notices** to hide the opening and furniture tips,
  parking updates and layout save confirmations. Payment and save warnings stay on.
  Click the editor key and type a letter or digit, or use the arrows. The default is H.
  The opening tip shows the game's pause control first, then your editor key.
  The controller shortcut starts on. Hold both sticks in together for about a second to
  open or close the editor. Use the mouse and keyboard to furnish the home.
  **Listing hints** controls the opening tip and tips on My homes and property details.
- **Lifestyle** lets you pause **Pet visits** while keeping your pet and its home.
  **Sleep** and **Wardrobe** show or hide your home's bedside and wardrobe prompts.
  **Garages** starts on. Step outside before turning it off and saving. This hides the tab,
  pauses furnishing and lets the game lock its shutters again. Ownership and layouts stay
  intact. The switch keeps your previous Safehouses setting.

Finish any pending purchase before changing prices. Save the game after buying a home.
Keep `homestead-settings.tsv` with your saves. If the log reports invalid settings, close the
game, back up the profile and move only that file aside to restore defaults.

## On the phone

In free roam, open your phone and select the cream **H** on the purple and orange icon.
**My homes** starts with the closest entrance. Use the phone's usual directions on the
keyboard or D-pad, Select (A) and Back (B).

- Left and right switch between **My homes**, **Listings**, then a second page of
  **My garages** and garages **For sale**, and the sliders for **Settings** at the right.
  Up and down change the property or highlighted action. Distances are straight lines from
  where you opened the app. Reopen to refresh them.
- Choose **View home** or **View garage** for parking and directions. **Set waypoint**
  replaces the current route. **Quick warp** is available for owned homes and garages when
  enabled, on foot in free roam.
- **Quick warp**, **Map icons** and **Sale signs** save immediately on the phone.
  Pause to buy or sell, manage parking or change other settings.
- Back from a home returns to its card. Back again returns to the phone grid.

With VISE 0.7.1, look for the H beside the other apps or use **Next Page** to find it.
If only one slot is free, move off that tile and back to cycle apps. If **Next Page**
keeps skipping every other app, Homestead can give up its icon for the rest of that
game session so you can reach the other apps. Homestead also works without VISE.

The phone needs a compatible Direct3D 12 renderer and a free slot. If your setup has no
Homestead icon, pause in free roam and choose **Homestead**. If VISE owns the pause rows,
press **H** or your editor key instead.

## Quick warp

Turn on **Settings → Properties → Quick warp** and save. On foot in free roam, open
**My homes**, choose an owned home and select **Quick warp**. The game resumes and
loads the entrance. Wait for the ground to load before moving.

From the pause map, place a waypoint on one owned home. Press the home editor key
or hold both sticks in together to open that home's page. Choose **Quick warp** to go
there. The waypoint stays on the map. If several homes share the spot, use **My homes**.
To open that home directly, put the waypoint within 15 metres of exactly one owned
entrance. Otherwise the shortcut opens the browser.

## Browse homes

In free roam, pause and select **Homestead** below Settings. Browse with the arrows or
D-pad. Enter or A selects. Click **Back** at the bottom left, press R or B, or right-click
to go up one level. From the grid this returns to the selected pause row. Click **Resume**
at the top right or press Esc to return to play, even in review.

Switching to another app keeps your page while the game stays paused. Return to the game
before making a selection. A confirmation returns to Cancel and the review timer keeps running.
You can also click a card and scroll through pages. Tab or X cycles through Listings, My homes,
Garages (when available) and Settings. From a card, go up for filters and sorting,
then up again for the tabs.

Stock maps the mouse to controller buttons in the pause list. To open Homestead with
the wheel button, put `MOUSE3` alone in `pause-key.txt` beside `listings.tsv` and restart.
Use it only while paused. This optional binding also works over Map.

**Buy home** shows a review with Cancel selected. Check the home and the amount before
choosing Confirm purchase. Homestead uses credit if it covers the entire price. Otherwise
the active character pays the full price from checking. Resume to see the game's purchase tip.
You can still buy at the sign.

**Pin home** saves a favourite until you quit. **Show on map** adds a marker. Back out
to Map to see it. My homes shows saved parking, reservations and edits. Only nearby spaces
have live occupancy. Use the editor at the property to change it.

Each home has a photograph and each piece of furniture a picture, in `properties` and
`pictures` among Homestead's files. Without a picture the game draws a house illustration
or a furniture category icon. Restart the game after changing local pictures.

## Adopt a pet

Pause in free roam and open **Homestead → My homes**. Pick a home you own, then choose
**Pets → Adopt a pet**. One dog or cat can live with you for free. All save slots in the
same launcher data folder share that pet.

1. Choose a dog breed or cat group, then pick a coat. There are 158 looks in all.
2. Type a name up to 16 characters long or use Left and Right to browse suggestions.
   Press Enter or A to review. The first selection is **Cancel**. Choose **Adopt** to confirm.
3. Visit the home in free roam. Give your pet a moment to appear in an open room away
   from doors and stairs. Face your pet nearby and follow the game's prompts. Feeding
   can use a snack. You don't need special furniture.

Use **Pets** at your pet’s home to rename it. Selling the house keeps your pet but leaves
it without a home. You can then open **Pets** at a home you own and confirm **Move here**.
To part with your pet, open **Pets** at any home you own, choose **Say goodbye** and confirm.
Your pet goes to a new family for good, and every save slot in the folder can adopt again.
Back up `homestead-pets.tsv` with the rest of your saves.

## Park a car

Park in a marked space at a home you own, get out and walk at least 3 m away.

**Personal cars.** Register the car in the game first. Look for **Space reserved**.
Driving away keeps the reservation, even across a reload. Parking that car in another
space moves its reservation. Parking a different personal car there replaces it.
After upgrading, check your reservations in **My homes**. Some bays have moved or
changed shape. If a reservation is missing, park the registered car again.

To try a return in free roam, leave the car empty about 150 m from home and walk back.
The one-minute wait starts once you're at least 80 m from the stationary car and the car
is at least 60 m from its space. Stay 5–40 m from the space and leave it clear for eight
seconds. Those waits can overlap. Driving another personal car can shorten the minute.
Look for **Your personal vehicle is back in its space**.

Homestead only moves the original car. If the game unloads it, your space stays reserved.
Return to the car's area or use the game's recovery service. A stored, impounded or wrecked
car needs the game's help first. The game controls registration, garage capacity and map icons.

**Borrowed cars.** An unreserved space can keep one until you drive it away. If the game
removes it, Homestead can make a replacement with the saved parts. The plate, damage and
trunk contents can change. A borrowed car can block a reservation but cannot replace it.
Homestead skips saving a borrowed car of the same model as a reserved one.

Parking returns are experimental. Back up the profile before upgrading. Older versions
cannot read reservations.

## Edit a home

Press your editor key (H by default) on foot inside a room of an owned home or garage
in free roam. Separate interiors on the same lot can each have their own furniture.
The game keeps running. Hold the right mouse button to look around. The editor uses a
keyboard and mouse.

| Action | Control |
|---|---|
| Browse | Click **+ Add furniture**. Choose a category, scroll through pages or click Search and type. Enter or Esc leaves the search field. |
| Browse variants | Click the arrows on a card or hover over it and press Left or Right. With one search result, the keys work anywhere on the shelf. |
| Try a design | Click the picture or name. Move the pointer across the floor, hold Shift to lift and scroll to turn. Left and Right try other variants in place. |
| Place | Click the room or press Enter once the preview appears. Esc cancels and returns to the shelf. |
| Find a copy | **My pieces** lists your additions in this interior. Select one by its number, even behind another piece. |
| Select furniture | Point and click. Look for the piece name and gold highlight. |
| Move, raise or lower | Drag, or hold Shift while dragging for height. Stay in the same interior. |
| Turn | Scroll for 15° steps, Shift and scroll for 5°. |
| Remove | Delete or Remove |
| Undo or redo | Ctrl+Z or Ctrl+Y, within this editing session |
| Cancel a drag, clear selection or go back | Esc |
| Finish | Done or your editor key |

The number on a design card shows its current variant and total. The arrows wrap around.
The shelf remembers your choice while the editor is open. Choose the same card again to place another
copy. You can try the actual model in the room even if its card uses a category icon.
Done or your editor key cancels an unplaced preview. Choose Hide shelf to resume dragging.

Drag to move a piece at its current height, even under a table. Release it inside the
same interior. If the drop is outside, the piece returns to where you picked it up.

Hold Shift and drag down until **On surface** appears. The piece stops on the floor or
the first support below its centre. Reverse the mouse to lift again. To move a piece
off a table, slide it sideways first, then lower it. **No support detected** keeps the
last height. Try a clearer spot. The edges of wide pieces can still pass through walls.

Small items such as books, bottles and bags are selectable by default. Aim close to the
item itself. Identical objects packed too closely together may be fixed to protect their
neighbours. Point at a chair's back or seat to highlight it, then click for a stronger
gold glow. Some built-in decorations show only their name until moved.
Keep paths and doors clear. The editor checks the interior, but furniture can overlap.

Each completed change saves automatically. A trip or interruption cancels an unfinished
drag. Wait for Saved before quitting. If Unsaved appears, keep playing while Homestead
retries and check the save folder for write access. The backup `homestead-layout.bak`
holds the previous save for **all homes**. Recover it only with the game closed and
after backing up the whole folder.

Open Property inside, or use your editor key near the entrance outside. Lock or unlock the home's
doors and set separate opening distances for automatic gates and garages where available.
If locked out, unlock from outside. Reset ranges restores the property's defaults.

To put all furniture and decorations back, choose Property → Restore layout. Check the
piece count and choose Confirm restore, or use Cancel or Esc to keep your changes.
Restoring clears additions and brings back removed pieces. You keep the home, locks and ranges.
The restore saves automatically and clears undo and redo for this session.

To sell, step outside, press your editor key, choose Sell home and confirm. This clears your layout and
restores the home's access settings. By default you get the original payment back in
**Homestead credit**. The Sale credit setting applies when you sell.
The next purchase it covers in full uses credit automatically. Any remainder stays on
your account. A more expensive home still charges the full price to your character.

## Using furniture at home

Wait for **Saved** and close the editor. In free roam, walk up to the piece and face it.
Use **F** or the interaction button shown by the game. If you see the wrong prompt, step
closer to the piece you want or move its neighbour in the editor.

| Furniture | How to use it |
|---|---|
| Beds | Leave a clear path along one side. **Sleep until morning** appears on supported queen, twin and double beds. Once you're lying down, the clock moves on to 7:00, the next day if it's already past 7:00, like the game's Morning alarm. You wake beside the bed and rested, as after the game's own beds. Save separately. |
| Wardrobe or chest of drawers | Face the doors or drawers and use **Wardrobe** to preview and wear clothes in the game's wardrobe. A chest at least waist high works. Bedside cabinets don't. |
| Coffee maker | Choose **Appliances** and use Shift to set it on a counter. Leave standing room in front. Choose **Pour Coffee**, then follow the game's prompts to drink or put down the mug. |
| Sink | Choose **Appliances** and stand it against a wall with standing room in front. Choose **Freshen up**: your character washes at the basin and the game buffs Focus. The bathroom sinks at 10th Ave and in the Keys house offer it too. In a small bathroom, look down at the basin to see the prompt. |
| Drinks fridge | Choose **Appliances** or try the kitchen fridge. Stand a step back from the door with empty hands and press F. Choose beer, protein shake or water with the game's list. Use the displayed select key (Shift or A) or Back (R or B). Once you have the drink, step clear of the counter to drink, put it down or throw it. |
| Cash safe | Choose **Storage**. Put the small safe on a shelf, counter or floor, or put the tall variant on the floor. Face the lock and choose **Open safe**. Up deposits from your wallet and Down withdraws from the stash. Tap for $1 or hold to speed up. Release, press F to review and press again to confirm. Back or walking away cancels. |
| Kettlebell and treadmill | Search for **gym** in **Add furniture**. Place each on the floor with space to swing or step off. Keep doorways clear and separate identical pieces. Follow the workout prompts through **Put Down** or **Get Off** before editing again. |

The fridges offer drinks even when you have none in your bag. Leave room for the door to
swing. Your character takes the selected drink after closing the door. Fridges have no
personal stock. Both the original furnishings and your saved additions can offer actions.
Aim at a bedroom closet in Belville or the mirrored doors by the gym at Star Island to
check your clothes.

Every cash safe accesses Jason's existing Keys stash. Moving or removing a safe or selling
the home leaves the money there. Save the game to keep transfers. Loading an older save
restores its balances. This version supports one funded wallet and one funded Keys stash
with no other cash stacks. Keep each balance between $1 and $20,000. If a move is
unconfirmed, check the money in game. Safe transfers stay off until restart.

Leave room in front of your wardrobe for the preview camera. If you only see a clothing
count, step to one side or try a more open spot. **Check wardrobe** shows your character's
tops, hats and eyewear when the game's wardrobe is unavailable.

Wardrobe Studio is optional. When it's running, the prompt opens **Wardrobe Studio**
instead. If you see only your character and **Exit**, check its pause menu page. The
plugin may be running without its clothing files.

Wardrobe Studio normally takes you to its studio and brings you back. If you set
`native_shop_teleport=0` in its own settings, leave space for the camera. In a small room
a door or wall can block the view. Homestead leaves that setting alone.

The game controls when it offers coffee and workouts. Some designs and rooms have too
little clearance to use a piece. Try another spot or variant if the prompt stays hidden.

## Your saves

Homestead keeps your homes, parking, pets, settings and payment history as `homestead-*.tsv`
files in the launcher's save folder, so one backup of that folder holds everything. Every
save slot under one save folder shares them. No item is added to the game's own inventory,
and a save still loads without the mod. The game saves money separately from Homestead's
ownership: save manually when prompted. Under a launcher that names no save folder, the
files are in the `Homestead` folder instead.

## A purchase stopped

Save the game manually when asked. Money and Homestead ownership save separately. The
previous ownership and credit record is `homestead-owned.bak`. Restoring it by itself can
undo a purchase.

1. Stop buying. Back up the save folder with the game closed. Compare the last entries in
   `homestead.log`, the character's saved balance and **My homes**.
2. If a notice said **OWNERSHIP UNCONFIRMED**, the payment is recorded: select the same home
   again and it completes without another charge.
3. If a notice said **PAYMENT UNCONFIRMED**, Homestead could not tell whether the game took
   the money, and that home stays blocked. Copy `homestead-ledger.tsv` from the save folder,
   then open it and find the last line with `asked to pay`. If the money was taken, change
   `asked to pay` to `paid` and select the home again: it completes without another charge.
   If it wasn't, delete the line. Keep the tabs and the line break at the end of the file.

## If something is wrong

Open the app first: a game whose row says **Repair** or **Update** is fixed by that button.
Then look at `homestead.log` in the `Homestead` folder inside `mods`. It says what happened
at the last start.

| The log says | What to do |
|---|---|
| Nothing new, or there is no log | The launcher didn't load the mod. Turn on native mods, and check in the app that Homestead is installed for the game you start. |
| `no image of the game's build` | The game isn't the Xbox Series 1.0.2.1 build. Homestead changes nothing on another build. |
| `another homestead.dll already runs` | Remove the second copy from the other mods folder. |
| `an older Homestead setup starts Homestead` | Open the app and choose **Update** beside the game. |
| `the game does not spend` | A save editor put bank money outside checking's own accounts. The bank app shows it, but the game doesn't spend it, so Homestead counts only the rest. Edit the bank again within your account's limit, without extra stacks, or earn the difference in the game. |
| `Homestead stopped:` anything else | The line names the file. Restore it from your backup of the save folder. |
| `no native entry` | Pause in free roam and press **H**: the menu row is missing, the mod runs. |

If the game runs but the Homestead row is missing or does nothing, focus the game, try
windowed or borderless mode and see [Playing with other mods](#playing-with-other-mods).
When you report a problem, include your launcher and its version, your other mods and the
last session in `homestead.log`. Remove personal paths first.

Finish open purchases before changing home packs. If an optional home pack fails to load,
move its file out of `packs` in the `Homestead` folder and restart. Missing packs hide
their homes. Keep their files to bring them back.

## Credits

See `CREDITS.md` for sources, ported code and licences.
