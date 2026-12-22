# What other mods rely on

Other mods drive Hot CofVIe through its files. We keep what they rely on working across our updates, at little cost
to us. We do not test their mods, but we know what they use. When a change of ours must break one of the things below,
tell the lead first, so the community can tell the other mod's author before a release.

The core selftest `compat` (`plugin/selftests/compat.inl`) pins this list. It checks that every command below is
registered. It formats every log line below from its named constant (`plugin/core_loglines.inl`) and matches it with
the other mod's own pattern, copied into the test. It also checks the cmd.txt poll time and the order of
hotcoffee.ini's scenes.

## The Hot-CofVIe ViceNet Bridge

The [Hot-CofVIe ViceNet Bridge](https://github.com/trevaun23/Hot-CofVIe-ViceNet-Bridge) is by trevaun23
("refridgerator" in the community) and is MIT licensed. It is a plugin of an AI-NPC mod. It starts, steers and ends our
scenes and dresses people. What it uses was read from its public source on 2026-12-16.

### Files

- **Finding us:** it looks for `hotcoffee.ini` in `plugins\hotcofvie`.
- **`cmd.txt`:** it writes `cmd.tmp`, then renames it to `cmd.txt`.
  - It expects us to read and delete the file every 250 ms (`kCmdPollMs`).
  - If the file is still there, it waits 1 s and then appends.
  - One command per line.
  - Release builds keep the 250 ms poll. Do not slow it down (for example, to 1 Hz).
- **`hotcofvie.log`:** it tails the log every 0.35 s and strips the `[hh:mm:ss.mmm] ` prefix.
  - The host writes and flushes every line at once.
  - A buffered log, if we ever build one, must flush within 250 ms.
- **`hotcoffee.ini`:** a scene's index is the order of its `[sections]` (`hotcoffee <index>`).
  - Pack scenes come after the ini's own scenes.
  - A scene whose `patch =` file is missing is left out, and every later scene moves up one. The bridge does the same.
  - The keys it reads:
    - `floor`
    - `edge <top> <y>`
    - `patch`
    - `jason` / `lucia` = `<dict> <clip> [seconds]`
  - It walks to a position by our swap-fit rule: lying with lying, standing with standing, the same edge with the same
    edge.
  - Keep these facts true:
    - Every `patch =` line names the exact file that setup builds (`.viap`). Our loader also accepts the other
      extension, but the bridge does not.
    - Our own `hotcoffee.ini` has no scene that the loader refuses when it reads it. The bridge does not leave refused
      scenes out, so its numbers would shift.
- **`clothing_catalogue.tsv`:** our `catalogue` command writes it, and the bridge reads it.
- **`outfits.ini`:** section -> outfit name -> keys.

### Commands

- `select id <lo> <hi>` | `nearest` | `look` | `next` | `clear`
- `hcwhere <0..4> 0`
- `hotcoffee <index>`
- `hcstop`
- `key 68` / `key 62`: faster / slower.
- `key 46`: the next position. The bridge presses it N times, 600 ms apart, to reach a position.
  - 1.3.2 queues presses made during the fade, so none is lost.
  - The swap key stays key 46 (F) by default.
- `hcauto 1` + `hcpleasure 95` to finish, then `hcauto 0`.
  - `hcpleasure <n>` with `hcauto 1` still finishes on the next beat, with the split meters too: it sets every meter
    that can finish (his too, so the finish is Together), at any time in the scene. The core selftest drives this on a
    fake clock (selftests/compat.inl); a split scene finished this way says "forced" in its result.
- `cuddle force 1|0`, `cuddle`, `cuddle stop`
- `who player|lucia|jason|selected`
  - It keeps printing `Character: ...` (`kStatusCharacter`). The command echo is `cmd: who ...` (`kLogCmd`).
- `list`
- `remove everything` and `remove <area>`: the area names stay.
- `removeitem 0x<16 hex>`
- `putback`
- `wearitem 0x<8 hex>`
- `outfit <name>`
- `catalogue`
- `animunpatch`
- `animpatch <file>`

### Log lines it reads

Each line is logged through its constant in `plugin/core_loglines.inl`:

| Line | Constant |
| --- | --- |
| `hotcoffee: <name> started (<n> beats a loop, <s> s)` | `kLogSceneStarted` |
| `hotcoffee: partner <desc>, model <8 hex>` (it takes the description's part before the first comma) | `kLogScenePartner` |
| `hotcoffee: swapped to <name> (pleasure <f>, intensity <n>)` | `kLogSwapped` |
| `hotcoffee: next position: <why>`: a REFUSED change only. From 1.3.3, a change that waits its turn says `hotcoffee: position change waits its turn (<n> waiting)` (`kLogSwapWaits`), which it does not read. 1.3.2 prints `hotcoffee: next position: waits its turn (<n> waiting)` for it, which the bridge logs as a refusal (a wrong note only: the swap still happens) | `kLogNoSwap` |
| `hotcoffee: ended (<reason>): pleasure <f>, hits <n>, misses <n>, best combo <n>` (a reason starting with "finish" is a finish; with the split meters, pleasure is the partner's meter, and the meters' tail comes after it) | `kLogEnded` |
| `select: <16 hex> <16 hex>, model ...` | `kLogSelect` |
| `look of <who>: <n> items (<m> persistent)`, then one line per item: `0x<16 hex> body\|clothing\|unnamed\|underwear <area> category <8 hex>[ (persistent)]` | `kLogLook`, `kLogLookItem` |
| `cuddle: on <where> (<clip>)`, `cuddle: after the scene (<clip>)`, `cuddle: ended (<reason>)` | `kLogCuddleOn`, `kLogCuddleAfter`, `kLogCuddleEnded` |

### Rules for our work

- Changes in flight must keep the commands, lines and files above working: the split meters, the swap queue, and
  anything that touches the log, cmd.txt or hotcoffee.ini.
- A new line must not start with a prefix the bridge reads unless it means the same thing. Example: from 1.3.3, the
  swap queue's waiting line does not start with `next position:`.
- When a change must break one of these, tell the lead first.

## The people events on VISE's bus: `hotcofvie.people` (1.3.4)

Any VISE Luau script can follow what happens with the people the mod knows, without reading our files:

```lua
vise.events.on("hotcofvie.people", function(e)
    -- e.event: "met" | "changed" | "scene" | "asked" | "answered"
    vise.log(string.format("%s: %s (%s), affection %s", e.event, tostring(e.name), tostring(e.kind), tostring(e.affection)))
end)
```

Every event is one flat table of plain values (strings, numbers, booleans), made by `People.busPayload`
(`scripts/lib/hotcofvie_cards.luau`):

| Field | Always | What |
| --- | --- | --- |
| `event` | yes | `met`, `changed`, `scene`, `asked` or `answered` |
| `name` | when known | the person's name on her card ("Lucia", a profile's name) |
| `kind` | yes | `story`, `app`, `escort`, `dancer`, `street`, `boss` or `stranger` |
| `affection`, `trust`, `mood` | yes | the card's values (affection and trust 0 to 100, mood -50 to 50) after the event |

And by event:

| Event | When | More fields |
| --- | --- | --- |
| `met` | a card is made (the first meeting) | `key`: the card's key |
| `changed` | affection, trust or mood changed | `field` (`score`, `trust` or `mood`), `from`, `to` |
| `scene` | a scene with her ended | `auto` (Auto play), and with the split meters `satisfaction` (0 to 100) and `scene` (its name) |
| `asked` | the player asked her for a scene | (none) |
| `answered` | her answer | `yes`, `reason` |

What it is not:

- Read only: nothing a listener does changes a card, and a listener that fails is caught (it never reaches the mod).
- No adult or consent verdict is in it: the core's adult check stays in front of every action, as before. Do not use
  an event as a permission.
- The fields above stay; new fields may be added. A rename or a removal is a breaking change: it is announced in the
  changelog first.
- On a version before 1.3.4 there is no bus: nothing is emitted (the mod's own listeners are unchanged).
