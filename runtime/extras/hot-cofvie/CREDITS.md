# Credits

Hot CofVIe would not exist without these projects and the people behind them. Each keeps its own license.

## Code copied into this repository

| Project | What we copied | From | License |
|---|---|---|---|
| [ScriptHook VI](https://github.com/modpapi/scripthook-vi) by modpapi and the ScriptHook VI contributors | its SDK headers, renamed (`shvi` to `hcv`), as the host-core API and the menu library in [plugin/sdk](plugin/sdk) (Hot CofVIe ran on ScriptHook VI up to 1.0.5) | commit `75d05f69d44826d601b8768cdc51c1972b4f26f0` | GPL-3.0-or-later |
| [VISE](https://github.com/letilav0/VISE) by letilav0 and the VISE contributors | the plugin ABI header (`vise.h`) `hotcofvie.asi` compiles against, in [third_party/vise](third_party/vise) | commit `64e08a19a3322dfa526a4c59d3ff502d7c775131` (VISE 0.5.0) | MIT |
| Z-ROX by **KLVS and Z-ROX** (via [Vicky Love](https://github.com/Cosatal/Vicky-Love/tree/3d1e95f72eb22fc110461c545ce6f67838c949cd), from the [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor)'s tables) | the body and apparel component tables, sorted, in [third_party/zrox](third_party/zrox) (brought over by encrypted studios' PR #5): body components are never taken off | Vicky Love `source/src/zrox.rs` at the commit above | GPL-3.0-or-later, with the attribution term in [NOTICE.md](third_party/zrox/NOTICE.md) |
| [mandy](https://github.com/ProjectLeonida/mandy) by the ProjectLeonida contributors | the GTA VI archive and animation readers (`anim_clips`, `anim_index`, `skin_streams` and their helpers), unchanged, and an excerpt of the skeleton reader of `anim_glb.py` (`vi_skeleton_reader.py`) in [third_party/mandy](third_party/mandy) | commit `a917c54d6aff8c9ef5dda2d8ebf938cb5c693902` | GPL-3.0-or-later |
| viper-mods/mod-appearance-menu (as Encrypted's pull request #8 names it) | adapted in [plugin/core_body_details.inl](plugin/core_body_details.inl): the body-details catalogue layout (its adult-model check is the core's `AdultPed` now); in [plugin/body_morph_kinds.inl](plugin/body_morph_kinds.inl): the game kind labels, from its `src/kinds.rs`; the morph labels are derived from it | not named in the pull request | GPL-3.0-or-later (the files' SPDX lines) |
| VISF (as pull request #8 names it) | its verified chest and lower-body item identifiers, in [plugin/core_body_details.inl](plugin/core_body_details.inl) | not named in the pull request | GPL-3.0-or-later (as pull request #8 states for VISF) |

## Code we build with or run

| Project | How | License |
|---|---|---|
| [VISE](https://github.com/letilav0/VISE) | the plugin loader the plugin runs in: its script fiber, natives (by the game's ids), keys and the overlay the menu and HUD draw on | MIT |
| [vodka](https://github.com/skuza-oss/vodka) | the runner the game and VISE run in (tested: v0.7.0) | GPL-3.0-or-later |
| [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi/tree/main/nativedb) | the native names the plugin's code calls by (not copied here; the ids come from VISE's native map) | CC BY 4.0 |
| [Kenney](https://kenney.nl) "Input Prompts" 1.5a | the HUD's mouse and key pictures are drawn after the ones truekeys uses in the game's prompts (not copied: redrawn from shapes) | CC0 |
| [OpenRAGE](https://github.com/Two-Play/openRAGE) by Two-Play and contributors | the legacy `tools/legacy/ycd2json` links its `rage-formats` and `rage-resource` crates (commit `982468fc8615d7ffefa43f028c99af14b05e2d37`); its `openrage` tool extracts GTA V clips and skeletons from your copy | GPL-3.0-only |
| [CodeWalker](https://github.com/dexyfex/CodeWalker) by dexyfex and Neodymium | format knowledge in OpenRAGE, and the GTA V key data OpenRAGE can fetch from it | MIT |
| [VIctory](https://github.com/Marvisak/VIctory) and its forks, such as [LarpCity](https://git.larpcity.xyz/larpcity/larp) | the compatibility layers vodka comes from (LarpCity also runs VISE) | GPL-3.0-or-later (LarpCity) |

## Knowledge

- **mandy's documentation** (`docs/animation.md`, `character_models.md`, `character_skeleton.md`, `ped_catalogues.md`,
  `text.md` and more): the GTA VI formats this mod reads.
- **OpenRAGE** (`clip6.rs`): how GTA VI animations relate to GTA V's and RDR2's.
- **VICBBE** by fxceless ([github.com/fxceless/VICBBE](https://github.com/fxceless/VICBBE), GPL-3.0): that the game
  allows only genital items on its own whitelist (Jason's penis shape 7D49E472 and Lucia's parts, out of the box),
  which is why a man in a scene gets Jason's. Knowledge only: no code or assets of it are here.
- **VICBBE**, **VISF** and the **Modmee Character Editor** (by KLVS and Z-ROX, GPL-3.0): where the game's switch for
  the lower layers' content tag is, how its set of switched-on tags reads, under which lock it is called, and that
  the other skin tones' vulvas and penises go on only while that tag is on (`core_body_details.inl` `tag::`).
  Knowledge only: rebuilt from their notes, no code or tables of theirs are here.
- **ScriptHook VI's NativeDB, TRAINER.md and engine notes**: how to call the game safely.
- **VISF** by fxceless ([github.com/fxceless/VISF](https://github.com/fxceless/VISF), GPL-3.0-or-later): how a native
  prompt gets the right icon on keyboard and pad, and how two prompts share a button. Ideas rebuilt, no code copied:
  our prompt line is bound to a pad button, pressed on the keyboard by the key the runner's `bindings.ini` gives that
  button, and shows the device used last (`scripts/lib/hotcofvie_prompt.luau`, Order 26).
- **VISE** by letilav0 and contributors (MIT): how the game registers one of its own prompts (its `docs/ui/prompts.md`
  and `core/src/game_ui.cpp`: the natives in order, the prompt lookup and the plain-string setter under the scripts'
  UI lock). Knowledge only, no code copied: the mod registers a prompt per row itself, each on the game's menu action
  of its pad button, so the game draws the scene's rows and the prompt line with the runner's own key or button art
  (`plugin/core_nprompt.inl`).
- **VISF** by fxceless: how the game refuses another person's body parts and what makes it accept them; its table of
  parts per skin tone. Ideas rebuilt, no code copied: the people data's tones (each tone's parts, variants and source
  models) and the source models' outfits held before a profile's build (`scripts/lib/hotcofvie_hold.luau`, Order 27).
- **VISF** by fxceless: the names of the game's intimate voice lines (the speech contexts `speech` tries). Ideas
  only.
- **VISE's research notes** (`docs/re-deep`: outfit collections, the ped speech request, the ECS components, the UI
  kit's game atlas) by letilav0 and the VISE contributors: what the outfit hold, `lookcheck`, `speech` and the prompt
  line's drawing are built on. MIT.
- **VISF** by fxceless: posing bones right after the game's own pose pass, so that what is written is what is drawn
  (the chain of his genitals raised and sized by Aim). Ideas only, no code: `plugin/core_pose.inl`.
- **VISE's skeleton-pose notes** (`docs/re-deep/skeleton-pose-1.0.2.1.md`: the forward-kinematics pass, the bone
  array's layout, the slot table) and its native notes (the function that gives a ped's object, and so its skeleton,
  from its handle), by letilav0 and the VISE contributors: what the pose way is built on. MIT.
- **VISE's example protagonist switcher** (`scripts/examples/protagonist_switcher.luau`, v0.6.0, and its notes
  `docs/re-deep/player-swap-and-mods-1.0.2.1.md`) by letilav0 and the VISE contributors: the safe way to make Lucia or
  Jason the player (only `PLAYER::_CHANGE_PLAYER_TO_PED` on a ped already in the world and ready), which
  `script swap lucia|jason` follows in `scripts/hotcofvie.luau`. MIT.
- **VISF** by fxceless: the game's own companion settings and the checks that keep a follower. With **Persistent
  Bodyguard** by Apiz Pudin: the follower watchdog (applied again every 2 s, "game scripts reset peds"), leaving story
  and script-owned people alone; its watchdog is partly based on **Kerosene** by ACDevkit and contributors (MIT). Ideas
  rebuilt, no code copied: `scripts/lib/hotcofvie_keep.luau` (Order 28).
- **Persistent Bodyguard** by Apiz Pudin
  ([github.com/affifuddin-hazam/persistent-bodyguard](https://github.com/affifuddin-hazam/persistent-bodyguard),
  GPL-3.0): where the game draws its interaction rows, and when (the 16:9 box, the caps' edge, the rows' spacing).
  Ideas rebuilt, no code copied: our prompt line's place.
- **bbc-mods** and **VISF** by fxceless ([github.com/fxceless/VISF](https://github.com/fxceless/VISF), GPL-3.0-or-later):
  the way our phone pages are drawn by the game on the phone's own screen. A stock app's screen file is swapped, in
  memory, for one of ours while it is read (the scene reader's place and its stream buffer: bbc-mods' custom-radio
  `phone_screen.rs`); its picture is bound to a UI data root of our own (the data-model registration and its notify:
  custom-radio `phone_app.rs`); the app is opened and left by the game's own transitions (custom-radio and VISF's
  `rva.rs`). The addresses and layouts are read there (`plugin/hotcofvie_host.cpp`, its one table of addresses, for game
  build 1.0.2.1). The UI root's registration (`RpRegisterCalls`) and the parser member and structure layouts (`RpBlob`,
  `RpMemberString`, `RpMemberSimple`, `RpStatic`) are TRANSLATED from custom-radio's `phone_app.rs` (lines 547-550 and
  887-930: `register_par_structure`, `bind_and_register_root`) into C++, under the same licence as ours
  (GPL-3.0-or-later); the rest is written anew (`plugin/core_rphone.inl`).
- **vicerpf** by 0x000NULL: the layout format (RBF0) of the game's UI screens, as its packed output in bbc-mods shows it;
  `tools/rbf0.py` and the core write it anew (byte for byte the same for that file).
- **VISE** by letilav0 and contributors (MIT): the pictures the phone page shows are VISE's game pictures (its asset
  override, which also draws our tile's icon), the hooks go in through its `register_hook`, and its phone research
  (`docs/re-deep/phone-3d-apps-1.0.2.1.md`: the home's bindings, the launch events, the phone's 512 x 512 target).

Found by this project and written down in the code (`tools/vi_anim.py`, `plugin/core_debug.inl`):
- the GTA VI animation block layout, its mover table and list padding;
- the in-memory clip and dictionary lookups.

## Games

GTA VI and GTA V are made by Rockstar Games. Their animations, characters and files belong to Take-Two Interactive.
This project contains none of their animations, models or other files and is not affiliated with or endorsed by them.
The tables in [config/catalogues](config/catalogues) (brought by pull request #8) list item and outfit names and ids
read from GTA VI's own catalogue: they are kept here for now, and are to be built at setup from your own copy instead.
The body details are read from the game's catalogue while it runs (pull request #8's table of them is not needed), and
the names of their drawables are built at setup from your own archives, with the furniture names.

## Contributors

The people who wrote Hot CofVIe are in the git history. Among them:

- **Encrypted** (encrypted studios): the VISE integration that showed the way (pull request #5), and pull request
  #8: the body-details page and its styles, the wardrobe and outfit names, the relationships, the clubs (their
  data, the dancers' names, the Club visit page and the idea of a visit; its private dance and own visit were taken
  out on 2026-12-14 in favour of the game's own VIP), the phone apps Palmline and Night Market with their meetups, the
  people data, the people's portraits and the pages' look, and the scene staging tool (`enc_anim_hotc.py`: a scene
  from a pose or a pair of BVH files, with its own scene file) that `tools/scene_pack.py`, the scene packs' tool, is
  rebuilt from. All of it is rebuilt on the VISE port, piece by piece, to run on a stock VISE, with their authorship
  kept on the commits that bring their files.

## The VISE port

The VISE build of Hot CofVIe follows the way shown by encrypted studios' VISE integration (pull request #5, Hot CofVIe 1.0.5-test on VISE 0.5.0): which VISE calls stand in for ScriptHook VI's, and the overlay and input handling. This port uses VISE's public plugin API, so a stock VISE runs it.
