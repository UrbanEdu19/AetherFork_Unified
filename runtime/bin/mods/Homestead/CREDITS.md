# Credits and sources

Our code is written here. What it knows about the game was first worked out by others; this
file says what came from where, so the licence position of every part stays clear.

## Original Homestead art

The native house is a redraw of the Homestead design mark. The phone icon redraws the
initial from the Homestead wordmark.
The keys, wordmark and setup illustrations were made for Homestead. The house photographs
and furniture pictures in the download's Artwork folder show the game's own homes and
models: the photographs are captures of the game and the pictures are rendered from its
files. That art belongs to the game's publisher. None of it is stored in the source
repository.

## Ported, with its licence

**modsdk** (`git.gtahub.st/jack/mod-sdk`, commit `33727a4d`, MIT). `crates/homestead/src/script.rs`
follows its `game/gta6/script_tick.cpp`: the script update's address and patterns, the offsets
in it, the scope layout, and the rule for picking the game script the tick runs as.
`directory/layout.rs` and `directory/native.rs` adapt the RBF format, pause list binding,
reader and script event entry points from `core/rbf.cpp`, `core/pause_menu.cpp` and
`game/gta6/mods_menu_hooks.cpp` in the same project.
`crates/homestead/src/natives.rs` follows its native call context and cell layout
(`core/natives.h`, `include/modsdk/native.hpp`). `crates/homestead/src/nearby.rs` takes the blip
natives' argument forms and the objective style hash from its `include/modsdk/game/blip.hpp`,
and `handset.rs` uses the waypoint call form from the same SDK. `nearby.rs` takes
from its MAP notes that `_BLIP_SET_TEXT` reads its text through the object's +0x18; the
string's virtual call, the copy, and the title's blip styles and icons were then read from the
executable and the running game.
`notices/hud.rs` uses the tip request, status and cancellation natives identified in its
HUD notes. The type ids, field layout, literal copy and queue states were checked against
the executable and the running game.
`tools/realestate.py` starts from what its `docs/tentative-natives` (MISC, SCRIPT, INVENTORY,
ITEMDATABASE) say about the real-estate tables, the script array and the inventory and cost
natives; the record layouts in the tool were then read from the running game.
`crates/homestead/src/inventory.rs` builds the add and spend requests as its INVENTORY notes
describe typed script requests (the type hash at +0x10 of the record the struct points at),
with the add reason and the money item from `game/gta6/direct.h`; the fields, the fee and the
checking account were then read from the executable and the running game.
`inventory/stash.rs` uses the move request layout from those INVENTORY notes, checked against
the handler and the two live cash stacks in Chapter 1. `fixtures/drink.rs` uses its TASK
notes for the item interaction parameters and the live pickup for the state. `nearby.rs`'s
for-sale check uses the quantity native as those notes give it. `crates/homestead/src/doors.rs`
takes the door record's state bits and flag layers and the cells of the door natives from its
OBJECT notes, and the line probe's cells and options from `include/modsdk/game/world.hpp` (now
in `probe.rs`, which `travel.rs` also uses); the tables' layouts, the record pool and the door
ids were then read from the executable and the running game. `crates/homestead/src/presets.rs`
takes the entity-set natives' cells from its `include/modsdk/game/interior.hpp` and the set list's
place in an interior's definition from its INTERIOR notes; the pool, the id check and the active
list were then read from the executable and the running game. Its notice:

> MIT License
>
> Copyright (c) 2026 The modsdk authors
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software
> and associated documentation files (the "Software"), to deal in the Software without
> restriction, including without limitation the rights to use, copy, modify, merge, publish,
> distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
> Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or
> substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
> BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
> NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
> DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

`crates/homestead/src/making.rs` also follows modsdk's `game/gta6/async_natives.cpp` and
`script_types.h`: an async native is called from inside a native a game script is calling (a
carrier), because the tick's own script context has no program. `parking.rs` and `nearby.rs`
take the nearby-entities lists' layout from its `include/modsdk/game/world.hpp`.
`crates/homestead/src/marking.rs` builds the block `_ADD_DECAL_WITH_PARAMS` takes as its
`docs/tentative-natives/GRAPHICS.md` places the fields; which way a decal's width runs, what
the byte at +0x75 does for a car standing there and that a decal removed early is removed
again were then read from the running game (runs 228 to 232).

**Kerosene** (`github.com/ACDevkit/Kerosene`, commit `2e42fa0`, MIT) and **vicehook**
(`github.com/0x000NULL/vicehook`, commit `10d4c35`, MIT). `crates/homestead/src/making.rs`
follows Kerosene's `src/spawn.cpp` and vicehook's `docs/SPAWNING.md` for the ped and vehicle
creation layouts and task types, the script context in the game's thread block, its program
function and the program's type ranges and records. The object request, task
type and result fields follow vicehook's `docs/SPAWNING.md` (run120). The native prop path in
`making.rs` follows vicehook's `src/spawn.cpp` for strong task handles, relocation and release
on completion. Runs 94 to 97 verified the change of thread storage slot on the layer, the
absence of a script program in the tick and vehicle creation without holding the task.
`crates/homestead/src/overlay.rs` and its shared `layer.rs` are ported from vicehook's `src/overlay.cpp`: how the game's
window is found (this process's visible window with the largest client area), the panel's
window (topmost, layered, transparent, non-activating tool window owned by the game's), hiding
it while the game is not in front or is minimised, painting a premultiplied DIB shown with
UpdateLayeredWindow, and the thread woken by an event or every 250 ms; here it draws with GDI,
not Direct2D, in a window the size of the panel. Kerosene's `research/visuals/NOTES.md` was read
for how that overlay behaves in play (it is not in a capture of the game's own picture). That it
is made, painted and held back on a hands-off run was then seen in the running game (run110).
Their notices, each under the MIT terms quoted above:

> Copyright (c) 2026 ACDevkit and the Kerosene contributors (https://github.com/ACDevkit/Kerosene, https://kerosene.gg)

> Copyright (c) 2026 Ethan Aldrich

[VISE 0.7.1](https://github.com/letilav0/VISE/blob/v0.7.1/core/include/vise/game_ui.hpp)
(MIT). `handset/vise.rs` adapts the public Game UI v1 C declarations for Rust. The
registration, input and rendering logic is ours. Under the MIT terms quoted above:

> Copyright (c) 2026 letilav0

## Native table and Windows setup

The player uses a subset of [rage.tools / vi-natives](https://github.com/ragetools/vi-natives)
as distributed in modsdk's `natives.tsv`. Homestead selects the rows it calls and keeps
hashes, handler offsets and cell counts. It removes names and type descriptions. The
SDK credits missing parameter types to GTA VI NativeDB from
[ScriptHook VI](https://github.com/modpapi/scripthook-vi), licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

The native table and the [WebView2 Rust bindings](https://github.com/wravery/webview2-rs)
used by setup carry these notices under the MIT terms quoted above, respectively.

> Copyright (c) 2026 rage.tools contributors

> Copyright (c) 2021 Bill Avery

The phone renderer uses Microsoft's [windows-rs](https://github.com/microsoft/windows-rs)
D3D12 bindings. The locked packages and their licence notices go in `THIRD-PARTY.txt`.

## Local research data

**gta6-hash-database by NotHGM** (MIT; its `data/community-gpl` part GPL-3.0): hash to name, read
by `tools/realestate.py` when it writes tables outside this repository. The only names from it
here are the ped attributes `SA_Fatigued` and `PA_MeleeStamina`, in `fixtures/rest.rs` and
`docs/furniture.md`.

**vicerpf by 0x000NULL** (MIT) with **bcpack-rs** (MIT or Apache-2.0): built from source and run
outside the game by a maker, to read the catalogue's models from the user's own game files for
the card pictures `tools/render_pictures.py` renders (`docs/pictures-from-files.md`). None of
their code is here; the models and pictures stay outside this repository.

## Read, nothing copied

- **worldsmith by worldsmithh** (GPL-3.0-or-later with an attribution term): read to learn that
  an injected DLL works on the CNF build of larp and that the game image can be found by its
  CodeView record. The build's identity values in `image.rs` were checked against our own copy
  of the game. No code of it is here; keep it that way, or its licence applies.
- **ViceHook** and **Kerosene** (MIT; what is ported from them is above), **ViceX**,
  **scripthook-vi** (GPL-3.0-or-later), **menyoo-dx12**: read for what is possible and how
  others load. Kerosene's cash notes
  (`research/cash/NOTES.md`) gave the fact that a shop purchase calls `_INVENTORY_SPEND_ITEM`
  and that big purchases are charged to the bank; `buy.rs` was written here from that.
  menyoo-dx12's changelog gave the lead that tiredness is the attribute `SA_Fatigued` and that
  10 set to 0 resets it. `fixtures/rest.rs` does that after a sleep; the index was checked
  in the game's own enum table and by setting and reading it in the game.
- **save-garage** (GPL-3.0) and worldsmith's garage code: read for facts about the inventory
  (a property item under the property storage, its garage container, the garage item, cars in
  vehicle slots; the save file is an encrypted container). Each was then read from the
  running game with our own commands. No code or structure of either is here.
  Save Garage's money notes gave checking's own cash containers per tier and that the game
  spends only the first stack of each. `inventory.rs` keeps the ids: Standard and Silver match
  our chapter 3 tree and Gold our $500,000 maker run. A player's edited bank, counted as
  $4,480,000, paid $5,000 of $260,000 (2026-12-18). Black is a game item in our sweep, its
  place unverified.
- **ViceGarage** (`github.com/vicegarage/vicegarage`, commit `e01551e`, no licence): read for
  facts about the game's garage system (property tables, parking points, slot names, spot
  lists, zone entry, car park fill), studied in `docs/garages.md`. Its hook sites were checked
  on our executable. No code or structure of it is here.
- worldsmith's decals on a car: read for facts (that a setting's pictures are asked for before
  a decal of it is laid, what it gives the block's depth, alpha, lifetime and bytes, and the
  ids of the settings scripts lay). Each was then seen in the running game (runs 227 to 229).
  The ids are in the tables' folder (`marks.tsv`), not here. No code or structure of it is here.
- `crates/homestead/src/ui.rs`: the UI app manager's and event hub's layouts were read from
  the executable here; scripthook-vi's native database gave facts only (which natives scripts
  poll the hub with). No code or structure of it is here.
- Kerosene's [pause research](https://kerosene.gg/research/handbook/pause-menu-and-wheels/)
  and [page experiments](https://kerosene.gg/research/handbook/own-pages/) identified the
  binding dispatcher and input types. We checked them with stock pad scripts and wrote
  the input handler and window here.
- [Wardrobe Studio 1.0.5](https://github.com/SirReborn/wardrobe-studio/releases/tag/v1.0.5)
  by SirReborn. We checked the pause row identifier and selection event for compatibility.
  `fixtures/studio.rs` can signal that version's existing per-process pause selection event.
  Homestead uses its own menu reader and includes no Wardrobe Studio code or assets.
- **larp-more-better Universal 0.6.2 and 0.6.3** (GPL-3.0). The running launchers' logs
  identified a replacement for the game's lock. We measured its entry and destination on
  private copies. Homestead calls the game entry as installed. No launcher code or
  structure was ported.
- [Kerosene](https://kerosene.gg/research/handbook/phone/),
  [VISE](https://raw.githubusercontent.com/letilav0/VISE/main/docs/ui/phone.md)
  and [PandaMart](docs/pandamart.md#phone) suggested looking at the phone list, UI
  events and render transitions. We verified build facts locally. The grid extension,
  original icon and pages, D3D12 copies and completion checks were written here.
  [Rent Mod](https://github.com/extralifemike/gta6-rent-mod) provided a comparison
  for phone navigation. Rent and [Marina](https://github.com/sjackp/brians-boatworks-marina)
  were compatibility tests only. No code, structure or assets from either app were ported.
- [PandaMart v5.2.1](docs/pandamart.md#fitness) pointed to map pinning during exercise.
  We measured the failed lookup, result cells, handler sites and workout lifecycle on stock
  LarpCity. No code, data or structure from PandaMart or VODKA is included.
- `crates/homestead/src/fixtures`: Kerosene's wardrobe notes gave leads on inventory slots
  and the difference between equip flags and appearance. Our measurements on copies verified
  the item records, interaction handles, sleep task and clock. No source was ported.
- **VIper** (`github.com/viper-community/viper`, commit `562e79ba`, GPL-3.0). Leads on game
  entry points, shader parameters, buffer and texture layouts only. Checked on the known
  executable and in private runs. Homestead constructs its own meshlets, materials and
  instance drawables. No VIper code or structure is included.
- **gta6-native-db**: its README forbids reading by AI tools. It is not read and not used.
  (On 2026-12-11 a session listed its folder and its table's first lines before it had read
  this line; nothing was taken from it.)

Rule for new work: port from MIT sources and say so above; from GPL sources take facts about
the game (an address, an id, a layout) and verify them, never code or structure.
