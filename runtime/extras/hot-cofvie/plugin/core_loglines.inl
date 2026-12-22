// Part of hotcofvie_core.cpp: what other mods rely on (docs/COMPAT.md), as named constants. (1.3.3, the owner 2026-12-16:
// "See if you can keep their bridge intact with all our updates ... light support for it") The Hot-CofVIe ViceNet Bridge
// (trevaun23, MIT) drives the mod through cmd.txt and reads hotcofvie.log with its own patterns: each line it reads is
// logged through its constant here, and selftests/compat.inl formats every one and matches it against the bridge's own
// pattern (copied there). Change one of these only after telling the lead: the community tells the bridge's author
// before a release.

constexpr DWORD kCmdPollMs = 250;   // cmd.txt is read and deleted this often (the bridge waits 1 s, then appends)

constexpr const char* kLogSceneStarted = "hotcoffee: %s started (%zu beats a loop, %.2f s), stamina %s %.1f / %.1f%s";
constexpr const char* kLogScenePartner = "hotcoffee: partner %s, model %08X; IK %s";
constexpr const char* kLogSwapped = "hotcoffee: swapped to %s (pleasure %.0f, intensity %d)";
constexpr const char* kLogNoSwap = "hotcoffee: next position: %s";   // only a refused change (the bridge: "swap_refused")
constexpr const char* kLogSwapWaits = "hotcoffee: position change waits its turn (%d waiting)";   // NOT a refusal
constexpr const char* kLogEnded = "hotcoffee: ended (%s): pleasure %.0f, hits %d, misses %d, best combo %d%s";
constexpr const char* kLogSelect = "select: %016llX %016llX, model %08X";
constexpr const char* kLogLook = "look of %s: %zu items (%zu persistent)";
constexpr const char* kLogLookItem = "  0x%016llX  %-9s %-6s category %08X%s";
constexpr const char* kLogCuddleOn = "cuddle: on %s (%s)";
constexpr const char* kLogCuddleAfter = "cuddle: after the scene (%s)";
constexpr const char* kLogCuddleEnded = "cuddle: ended (%s)";
constexpr const char* kLogCmd = "cmd: %s";
constexpr const char* kStatusCharacter = "Character: %s";
