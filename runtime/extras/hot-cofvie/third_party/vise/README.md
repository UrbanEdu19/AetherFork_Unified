# VISE SDK headers

`vise.h`, the C plugin ABI of [VISE](https://github.com/letilav0/VISE) (the VI Script Extender) by letilav0 and the
VISE contributors, and `game_ui.hpp`, its game UI table (`vise_gameui_api_v1`, from `core/include/vise/`), both copied
unchanged from commit `64e08a19a3322dfa526a4c59d3ff502d7c775131` (VISE 0.5.0, plugin ABI 1.5). MIT License: see
[LICENSE](LICENSE). Only the VISE build of `hotcofvie.asi` uses them (CMake option `HOTCOFVIE_VISE`,
`plugin/host_vise.inl`).
