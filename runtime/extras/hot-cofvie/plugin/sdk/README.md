# plugin/sdk: the host-core API and the menu library

Hot CofVIe's host (`hotcofvie.asi`, a VISE plugin) gives its core (`hotcofvie_core.dll`) a table of functions: call
a native by name, wait, keys, log (`hcv/hcv.h`, `hcv/hcv.hpp`, `hcv/platform.h`). The core's menu is drawn by the
small retained-mode menu library in `hcv/ui.hpp` and `hcv/vi_ui.hpp`.

- **Origin:** these five files began as the ScriptHook VI SDK headers (`sdk/include/shvi/` of
  https://github.com/modpapi/scripthook-vi, commit `75d05f69d44826d601b8768cdc51c1972b4f26f0`), by modpapi and the
  ScriptHook VI contributors.
- **Changed here:** renamed (`shvi` to `hcv`, `SHVI` to `HCV`, `shvi.h` / `shvi.hpp` to `hcv.h` / `hcv.hpp`) when
  Hot CofVIe moved from ScriptHook VI to VISE (2026-12-12). ScriptHook VI is no longer needed or used: the host builds
  this table on VISE's public plugin API (`plugin/host_vise.inl`).
- **License:** GPL-3.0-or-later, see [LICENSE](LICENSE) (copied from the same commit).
