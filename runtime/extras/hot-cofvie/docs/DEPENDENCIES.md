# Dependencies

Every dependency of Hot CofVIe: what it is, how we use it, its license, and why it is needed. Rule of thumb
(see [COMMUNITY_RULES.md](../COMMUNITY_RULES.md)): copy a small part into `third_party/` rather than depend on a
whole project, keep the copy unchanged and credited, and never depend on anything that ships game files.

## At run time (in the game)

| Dependency | Kind | License | Why |
|---|---|---|---|
| GTA VI, build 1.0.2.1 (Xbox Series, PE 1794606036) | the player's own copy | proprietary | the game. The plugin reads game structures at fixed places of this build (`kBuild` in `plugin/core_engine.inl` and `plugin/hotcofvie_host.cpp`). On any other build the host stays off. |
| A runner that runs the game: [vodka](https://github.com/skuza-oss/vodka) (tested: v0.7.0), or [LarpCity](https://git.larpcity.xyz/larpcity/larp) | external, installed by the player | GPL-3.0-or-later | the game runs in it; VISE sits beside its exe. Hot CofVIe does not ship or host it. |
| [VISE](https://github.com/letilav0/VISE) runtime (`xinput1_4.dll`, `vise_core.dll`, its profiles; tested: v0.6.0) | external, installed by the player (its `Install-VISE.cmd`) | MIT | runs the plugin: its script fiber, natives by the game's ids, keys, the overlay the menu and HUD draw on |
| Windows: Direct3D 12, DXGI, GDI+ | system | Windows | the overlay and screenshots |

## To build the plugin

| Dependency | Kind | License | Why |
|---|---|---|---|
| ScriptHook VI SDK headers (5 files) | **copied** at commit `75d05f6` and renamed (`hcv`) into `plugin/sdk` | GPL-3.0-or-later | the host-core API and the menu library |
| Visual Studio 2022 or newer (MSVC, x64), CMake 3.24+ | tools | proprietary / BSD-3 | compiler and build |

## To make the data (the tools)

| Dependency | Kind | License | Why |
|---|---|---|---|
| Python 3.12, standard library only | tool | PSF | every script in `tools/` |
| mandy readers (`anim_clips`, `anim_index`, `skin_streams` + 5 helpers; a skeleton-reader excerpt of `anim_glb`) | **copied** into `third_party/mandy` at commit `a917c54` | GPL-3.0-or-later | reading GTA VI archives, animations and skeletons |
| [OpenRAGE](https://github.com/Two-Play/openRAGE) `rage-formats`, `rage-resource` crates | **legacy only**: git dependency of `tools/legacy/ycd2json`, pinned to commit `982468f` | GPL-3.0-only | decoding GTA V clip dictionaries. Too large to copy (whole crates with their own dependencies). |
| OpenRAGE `openrage` program | external tool, **legacy only** | GPL-3.0-only | extracting GTA V `.ycd` clips and `.yft` skeletons from the player's GTA V, and its keys |
| CodeWalker key data (`magic.dat`, via `openrage keys --download-magic`) | optional download, by the player | MIT (CodeWalker) | only if the player's GTA5.exe does not hold the keys in plain form |
| Rust (stable), Cargo | tool, **legacy only** | MIT / Apache-2.0 | building `tools/legacy/ycd2json` |
| GTA V (PC, Legacy) | the player's own copy, **legacy only** | proprietary | the source of the legacy GTA V scenes (retargeted, never copied); the default scenes are built and need no GTA V |

## Not part of the mod

These were used while the mod was being made; they stay out of this repository:
- the research plugin (native tracer);
- memory scanners;
- screenshot grid tools;
- mandy's other tools (text tables, catalogues, archive indexes).

What was learned from them is in the code comments and in [CREDITS.md](../CREDITS.md).

## Open questions

1. **ycd2json (legacy).** The pinned OpenRAGE commit has not been built from the git dependency yet (only from a
   local checkout of the same commit).
2. **One setup script:** done (`setup.py` / `setup.cmd`, 0.9.1).
