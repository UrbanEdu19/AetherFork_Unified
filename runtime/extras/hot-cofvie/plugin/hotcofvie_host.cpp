// hotcofvie.asi: the host of Hot CofVIe (GTA VI, Xbox build 1.0.2.1, PE timestamp 1794606036), a VISE plugin. It
// stays loaded for the whole game and runs hotcofvie_core.dll, which it reloads while the game runs: see host_api.h.
//
// It owns what must outlive a reload:
//   - the hook on the game's "put an outfit on a ped" native (_0xCB938A84ADA7AA53): it records each ped's item
//     list as the game leaves it (the core's get_look), changing nothing;
//   - the keyboard callback (keys queue up for the core; Ctrl+F5 reloads the core);
//   - the script fiber (it calls the core's tick every frame);
//   - a store the core keeps its state in across reloads.
//
// Reloading: every 500 ms the host looks at <VISE plugins>\hotcofvie\hotcofvie_core.dll; when its time or size changed
// and stayed so for one more look, or on Ctrl+F5, it calls the core's shutdown, unloads it, copies the file to
// hotcofvie\runtime\core-<n>.dll (so the file itself is never locked) and loads that copy. A core that faults in
// tick is unloaded (logged); the next new file loads again.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <hcv/platform.h>
#include <hcv/hcv.hpp>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <atomic>
#include <cctype>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "host_api.h"

namespace {

// ---------------------------------------------------------------- log

std::string g_dir;  // <VISE plugins folder>\hotcofvie\  .
CRITICAL_SECTION g_logLock;
FILE* g_log = nullptr;

void LogLine(const char* text) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    EnterCriticalSection(&g_logLock);
    if (g_log) {
        std::fprintf(g_log, "[%02u:%02u:%02u.%03u] %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, text);
        std::fflush(g_log);
    }
#ifdef HOST_SELFTEST
    std::printf("log: %s\n", text);
#endif
    LeaveCriticalSection(&g_logLock);
}

void Log(const char* fmt, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    LogLine(b);
}

bool ReadOk(const void* p, void* out, std::size_t n) {
    __try {
        std::memcpy(out, p, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool LooksLikePointer(std::uint64_t v) { return v >= 0x1'0000'0000ull && v < 0x7FFF'FFFF'0000ull && (v & 7) == 0; }

// ---------------------------------------------------------------- the game image and the hook

constexpr std::uint32_t kBuild = 1794606036u;
constexpr std::uintptr_t kRequestTable = 0x78A34D0;  // u32, u32 count; 0x80-byte entries from +8
constexpr std::uintptr_t kRvaApply = 0x3E829C0;      // handler of _0xCB938A84ADA7AA53
constexpr std::uint8_t kApplyHead[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x83, 0x79, 0x10, 0x00};

std::uintptr_t g_base = 0;

std::uintptr_t FindImage(std::uint32_t timestamp) {
    std::uintptr_t a = 0x10000;
    MEMORY_BASIC_INFORMATION m;
    while (a < 0x7FFF'FFFF'0000ull && VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof(m)) == sizeof(m)) {
        std::uintptr_t base = reinterpret_cast<std::uintptr_t>(m.BaseAddress);
        if (m.State == MEM_COMMIT && m.BaseAddress == m.AllocationBase && !(m.Protect & PAGE_GUARD) && (m.Protect & 0xFF) != PAGE_NOACCESS) {
            IMAGE_DOS_HEADER dos;
            IMAGE_NT_HEADERS64 nt;
            if (ReadOk(m.BaseAddress, &dos, sizeof(dos)) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 && dos.e_lfanew < 0x1000 &&
                ReadOk(reinterpret_cast<void*>(base + dos.e_lfanew), &nt, sizeof(nt)) && nt.Signature == IMAGE_NT_SIGNATURE &&
                nt.FileHeader.TimeDateStamp == timestamp && nt.OptionalHeader.SizeOfImage >= 0x8000000)
                return base;
        }
        std::uintptr_t next = base + m.RegionSize;
        if (next <= a) break;
        a = next;
    }
    return 0;
}

using Items = std::vector<std::uint64_t>;
using PedKey = std::pair<std::uint64_t, std::uint64_t>;

// A request's item list (u32 count at +0x4C, pointer at +0x50 to {u32 item, u32 type}).
Items ReadItems(std::uint32_t handle) {
    Items out;
    std::uint32_t hdr[2];
    if (!g_base || !ReadOk(reinterpret_cast<const void*>(g_base + kRequestTable), hdr, sizeof(hdr))) return out;
    std::uint32_t idx = handle & 0xFFFF;
    if (hdr[1] == 0 || hdr[1] > 65536 || idx >= hdr[1]) return out;
    std::uintptr_t e = g_base + kRequestTable + 8 + std::uintptr_t(idx) * 0x80;
    std::uint16_t gen = 0;
    std::uint32_t count = 0;
    std::uint64_t ptr = 0;
    if (!ReadOk(reinterpret_cast<const void*>(e + 0x78), &gen, 2) || gen != (handle >> 16)) return out;
    if (!ReadOk(reinterpret_cast<const void*>(e + 0x4C), &count, 4) || !ReadOk(reinterpret_cast<const void*>(e + 0x50), &ptr, 8) ||
        count == 0 || count > 512 || !LooksLikePointer(ptr))
        return out;
    std::vector<std::uint32_t> raw(count * 2);
    if (!ReadOk(reinterpret_cast<const void*>(ptr), raw.data(), count * 8)) return out;
    for (std::uint32_t i = 0; i < count; ++i) out.push_back((std::uint64_t(raw[2 * i + 1]) << 32) | raw[2 * i]);
    return out;
}

CRITICAL_SECTION g_lookLock;
std::map<PedKey, Items> g_gameLook, g_look;

struct ViCtx {
    std::uint64_t* args;
    std::uint64_t* ret;
    std::uint32_t argCount;
    std::uint32_t retCount;
};
using Handler = void (*)(ViCtx*);
Handler g_applyTramp = nullptr;

bool CopyArgs(ViCtx* ctx, std::uint64_t* out) {
    __try {
        if (!ctx->args || ctx->argCount < 3) return false;
        std::memcpy(out, ctx->args, 3 * 8);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

extern "C" void WardrobeApplyDetour(ViCtx* ctx) {
    std::uint64_t a[3] = {};
    bool ok = CopyArgs(ctx, a);
    g_applyTramp(ctx);
    if (!ok) return;
    Items items = ReadItems(static_cast<std::uint32_t>(a[2]));
    if (items.empty()) return;
    EnterCriticalSection(&g_lookLock);
    if (g_look.size() > 2048) { g_look.clear(); g_gameLook.clear(); }
    g_gameLook[{a[0], a[1]}] = items;
    g_look[{a[0], a[1]}] = std::move(items);
    LeaveCriticalSection(&g_lookLock);
}

std::uint64_t g_applyOrig8 = 0;   // the handler's first 8 bytes before HookApply (UnhookApply puts them back)

// Inline hook: the handler's first 6 bytes (push rsi; push rdi; sub rsp, 38h) to a trampoline, a 5-byte jump to a
// stub near the image that jumps to WardrobeApplyDetour.
std::string HookApply() {
    std::uint8_t head[sizeof(kApplyHead)];
    if (!g_base || !ReadOk(reinterpret_cast<const void*>(g_base + kRvaApply), head, sizeof(head)) ||
        std::memcmp(head, kApplyHead, sizeof(head)) != 0)
        return "the apply handler is not what this build has (another plugin hooking it?)";
    std::uint8_t* fn = reinterpret_cast<std::uint8_t*>(g_base + kRvaApply);
    std::uint8_t* stub = nullptr;
    for (std::uintptr_t a = (g_base - 0x100000) & ~std::uintptr_t(0xFFFF); a > g_base - 0x70000000 && !stub; a -= 0x10000)
        stub = static_cast<std::uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(a), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!stub) return "no stub memory near the image";
    std::int64_t rel = reinterpret_cast<std::int64_t>(stub) - reinterpret_cast<std::int64_t>(fn + 5);
    if (rel < INT32_MIN || rel > INT32_MAX) return "stub out of range";
    stub[0] = 0x48; stub[1] = 0xB8;  // mov rax, WardrobeApplyDetour ; jmp rax
    std::uint64_t det = reinterpret_cast<std::uint64_t>(&WardrobeApplyDetour);
    std::memcpy(stub + 2, &det, 8);
    stub[10] = 0xFF; stub[11] = 0xE0;
    std::uint8_t* t = stub + 32;  // the 6 copied bytes, then jmp [rip+0] to fn+6
    std::memcpy(t, fn, 6);
    t[6] = 0xFF; t[7] = 0x25;
    std::uint32_t zero = 0;
    std::memcpy(t + 8, &zero, 4);
    std::uint64_t back = reinterpret_cast<std::uint64_t>(fn + 6);
    std::memcpy(t + 12, &back, 8);
    FlushInstructionCache(GetCurrentProcess(), stub, 64);
    g_applyTramp = reinterpret_cast<Handler>(t);
    std::uint64_t orig8, patched;
    std::memcpy(&orig8, fn, 8);
    g_applyOrig8 = orig8;
    patched = orig8;
    auto* pb = reinterpret_cast<std::uint8_t*>(&patched);
    pb[0] = 0xE9;
    std::int32_t r32 = static_cast<std::int32_t>(rel);
    std::memcpy(pb + 1, &r32, 4);
    DWORD old;
    if (!VirtualProtect(fn, 8, PAGE_EXECUTE_READWRITE, &old)) return "VirtualProtect failed";
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(fn), static_cast<LONG64>(patched));
    VirtualProtect(fn, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, 8);
    return "";
}

// The hook undone (the plugin shutting down: VISE unloads or reloads it). The stub and trampoline stay allocated: a
// call already inside them finishes.
std::string UnhookApply() {
    if (!g_applyOrig8 || !g_base) return "";
    std::uint8_t* fn = reinterpret_cast<std::uint8_t*>(g_base + kRvaApply);
    if (fn[0] != 0xE9) return "the handler's start is not our jump any more";
    DWORD old;
    if (!VirtualProtect(fn, 8, PAGE_EXECUTE_READWRITE, &old)) return "VirtualProtect failed";
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(fn), static_cast<LONG64>(g_applyOrig8));
    VirtualProtect(fn, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, 8);
    g_applyOrig8 = 0;
    return "";
}

// ---------------------------------------------------------------- what the core gets

CRITICAL_SECTION g_keyLock;
std::deque<std::pair<std::uint32_t, int>> g_keys;
volatile LONG g_reloadAsked = 0;

void OnKey(std::uint32_t vk, int down, void*) {
    if (vk == VK_F5 && down && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) {
        InterlockedExchange(&g_reloadAsked, 1);
        return;
    }
    EnterCriticalSection(&g_keyLock);
    if (g_keys.size() < 64) g_keys.emplace_back(vk, down);
    LeaveCriticalSection(&g_keyLock);
}

int PopKey(std::uint32_t* vk, int* down) {
    EnterCriticalSection(&g_keyLock);
    bool any = !g_keys.empty();
    if (any) {
        *vk = g_keys.front().first;
        *down = g_keys.front().second;
        g_keys.pop_front();
    }
    LeaveCriticalSection(&g_keyLock);
    return any ? 1 : 0;
}

int GetLook(std::uint64_t lo, std::uint64_t hi, int game, std::uint64_t* items, int max) {
    EnterCriticalSection(&g_lookLock);
    const auto& m = game ? g_gameLook : g_look;
    auto it = m.find({lo, hi});
    int n = 0;
    if (it != m.end()) {
        n = static_cast<int>(it->second.size());
        for (int i = 0; i < n && i < max; ++i) items[i] = it->second[static_cast<std::size_t>(i)];
    }
    LeaveCriticalSection(&g_lookLock);
    return n;
}

void SetLook(std::uint64_t lo, std::uint64_t hi, const std::uint64_t* items, int count) {
    EnterCriticalSection(&g_lookLock);
    g_look[{lo, hi}] = Items(items, items + (count > 0 ? count : 0));
    LeaveCriticalSection(&g_lookLock);
}

std::map<std::string, std::vector<std::uint8_t>> g_state;  // script fiber only

int StateGet(const char* name, void* data, int size) {
    auto it = g_state.find(name);
    if (it == g_state.end()) return 0;
    int n = static_cast<int>(it->second.size());
    if (data && size > 0) std::memcpy(data, it->second.data(), static_cast<std::size_t>(n < size ? n : size));
    return n;
}

void StateSet(const char* name, const void* data, int size) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    g_state[name] = std::vector<std::uint8_t>(p, p + (size > 0 ? size : 0));
}

wardrobe_host g_hostApi{};

// ---------------------------------------------------------------- the game's pose pass (2026-12-14)
// The owner's yes to "the raised state by posing". The game's forward-kinematics pass (eval_pose(state, frame,
// records), rva 0x04DA5740 in build 1.0.2.1: VISE's docs/re-deep/skeleton-pose-1.0.2.1.md) computes every bone from
// the animation frame; what is written into the skeleton before it is erased, what is written after it is what is
// drawn. The hook lives here because VISE never unloads a module that registered one and a game thread may be inside
// the detour at any time; the logic lives in the core, which hands over one function (set_pose_after) and takes it
// back before it unloads. The detour: the game's own pass first, untouched; then the core's function, if any.
// Registered through VISE's register_hook (ABI 1.6), guarded by the function's first bytes as read from the game.
constexpr std::uint64_t kRvaEvalPose = 0x04DA5740;
constexpr std::uint8_t kEvalPoseStart[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                           0x48, 0x81, 0xEC, 0x28, 0x01, 0x00, 0x00};
using PoseFn = std::uintptr_t(std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t);
using PoseAfterFn = void(void*, void*, void*);
PoseFn* g_poseOriginal = nullptr;
std::atomic<PoseAfterFn*> g_poseAfter{nullptr};
std::atomic<long> g_poseInside{0};

std::uintptr_t PoseDetour(std::uintptr_t a, std::uintptr_t b, std::uintptr_t c, std::uintptr_t d, std::uintptr_t e, std::uintptr_t f) {
    const std::uintptr_t r = g_poseOriginal(a, b, c, d, e, f);
    g_poseInside.fetch_add(1, std::memory_order_acquire);
    if (PoseAfterFn* fn = g_poseAfter.load(std::memory_order_acquire))
        fn(reinterpret_cast<void*>(a), reinterpret_cast<void*>(b), reinterpret_cast<void*>(c));
    g_poseInside.fetch_sub(1, std::memory_order_release);
    return r;
}

// The core's function in or out. Out: no new call starts, and this returns when none is inside any more (at most 2 s).
void SetPoseAfter(PoseAfterFn* fn) {
    g_poseAfter.store(fn, std::memory_order_release);
    if (fn) return;
    for (int i = 0; i < 2000 && g_poseInside.load(std::memory_order_acquire) > 0; ++i) Sleep(1);
}

// ---------------------------------------------------------------- the phone pages drawn by the game (1.3.4)
// The owner wants our phone pages drawn BY THE GAME on the phone's screen (feature/phone-native; its option, saved, off
// by default: `script phone native on`; DESIGN-phone-native.md in the workspace). The phone's app screens are RBF0
// scene files that the game reads with parRbfReader; its constructor (reader, stream, settings) gets a buffered stream
// whose 4096-byte buffer already holds the file's start: +0x10 the buffer, +0x20 u32 read position (4: the magic was
// checked), +0x24 u32 bytes in the buffer, +0x28 u32 the buffer's size. All of that, the address and the entry bytes
// are read in bbc-mods (fxceless, GPL-3.0-or-later) custom-radio src/phone_screen.rs:3-10, 16-18, 56-77, which swaps
// the stock Weather app's scene in that buffer for its own player screen: the same trick here. Armed only by the core's
// `rphone open` (our own home tile), for ONE read of the Weather screen within kRpArmMs of arming; any other screen,
// a second read or a later one is left alone. Build 1.0.2.1 only (rva 0x016B3200, checked against the entry bytes
// before the hook goes in, by us and by VISE). The hook is placed through VISE's register_hook when the core asks
// (host_vise.inl) and taken out on `rphone native off`; mode 0 passes everything on. Every read and write of the
// game's stream is fault-guarded; a fault turns the swap off (mode 0). (The research build, research/phone-native,
// has the probe, the scene dumps, the swap of any screen and the transitions watch; not this one.)
constexpr std::size_t kRpBuf = 0x1000;
using RbfReaderFn = std::uintptr_t(std::uintptr_t reader, std::uintptr_t stream, std::uintptr_t settings);
RbfReaderFn* g_rbfOriginal = nullptr;
int (*g_rpHookImpl)(int on) = nullptr;   // host_vise.inl: VISE's register_hook / unregister_hook
std::atomic<int> g_rpMode{0};            // 0 off (the detour passes everything on), 3 on (an armed scene is swapped in)
constexpr DWORD kRpArmMs = 3000;         // an armed scene is swapped in only within this time of arming
std::atomic<DWORD> g_rpArmedAt{0};       // when the scene was armed (GetTickCount)
CRITICAL_SECTION g_rpLock;               // the scene, its target and the shots left
std::uint8_t g_rpScene[kRpBuf];
int g_rpLen = 0, g_rpShots = 0;
char g_rpTarget[64] = {};
std::atomic<long> g_rpReads{0}, g_rpScenes{0}, g_rpSwaps{0}, g_rpLate{0}, g_rpFaults{0};
char g_rpLast[64] = {};                  // the last screen name seen (for rphone_state; racy by design, text only)

bool WriteOk(void* p, const void* in, std::size_t n) {
    __try {
        std::memcpy(p, in, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// ---- (route "own", 2026-12-16 second round) a UI data-model root of ours, so our scene's picture is bound
// to a field WE own instead of the phone's wallpaper. "HcvPhonePage" { u64 _pageTiledTextureId; bool _backEnabled }:
// the page picture's key, and whether the scene's own Back (EXIT, the stock Weather screen's) is live. Registered the
// way bbc-mods custom-radio registers its own root (src/phone_app.rs:887-1016: parStructure::RegisterStatic,
// CreateParDataModelNode, CParDataModelNode::Bind, UIDataModelMgr::RegisterRoot; layouts :197-337, "VISF's verified
// layouts"), notified as it notifies (:674-689: BuildPropertyPathKey + NotifyPropertyChanged). Every address, entry and
// signature below is READ there (build 1.0.2.1 only); each function's first bytes are compared before anything is
// called, and the calls are fault-guarded. Registration runs once, on the thread that reads the game's UI scenes (in
// the reader hook, as bbc registers on the UI thread inside its home-refresh hook), when the core asked for it.
constexpr std::uintptr_t kRvaUiDmMgrPtr = 0x09E24DA8, kRvaParManagerPtr = 0x0ABCD240, kRvaParAttrRw = 0x06864BD0,
                         kRvaParAttrRwVtable = 0x061B5A60;
// EVERY ADDRESS THE PHONE PAGES USE, in one place. Game build 1.0.2.1 only (PE timestamp 1794606036): on any other
// build the host stays off as a whole (kBuild, Script() in host_vise.inl), and before a function here is hooked or
// called its first bytes are compared with these (VISE compares the hooked ones again); a mismatch refuses that step
// and says which. Sources: the reader bbc-mods custom-radio src/phone_screen.rs:16-18; the data-model functions and
// the transition src/phone_app.rs:27-67 (and VISF intimacy/src/rva.rs:418-420); fxceless, GPL-3.0-or-later.
// Globals (read only, checked before use, RpChecks): the UI data-model manager's pointer 0x09E24DA8 (ready byte
// +0x82B10 == 1), the parser manager's pointer 0x0ABCD240, the parser's read/write attribute object 0x06864BD0 (its
// vtable 0x061B5A60).
struct RpFn {
    const char* name;
    std::uintptr_t rva;
    std::uint8_t entry[16];
    std::size_t n;
};
const RpFn kRpFns[] = {
    {"parStructure::RegisterStatic", 0x00C884B0, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCB}, 10},
    {"CreateParDataModelNode", 0x014E7310, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28}, 9},
    {"CParDataModelNode::Bind", 0x01B18240, {0x48, 0x89, 0x91, 0xB8, 0x04, 0x00, 0x00, 0x4C, 0x89, 0x81, 0xC0, 0x04, 0x00, 0x00}, 14},
    {"UIDataModelMgr::RegisterRoot", 0x01B18260, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x83, 0x3A, 0x00}, 11},
    {"BuildPropertyPathKey", 0x003877D0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xD7, 0x48, 0x89, 0xCE}, 12},
    {"NotifyPropertyChanged", 0x00787A70, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0x80, 0xB9, 0x10, 0x2B, 0x08, 0x00, 0x01}, 15},
    // UIAPPS::REQUEST_UIAPP_TRANSITION_BY_HASH(app, transition) -> u8: bbc phone_app.rs:61-62, 669-672; VISF rva.rs:418-420
    {"REQUEST_UIAPP_TRANSITION_BY_HASH", 0x044D0A50, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x89, 0xD6, 0x89, 0xCF}, 11},
    // parRbfReader's constructor (reader, stream, settings) -> reader, hooked: `mov rax, rcx; lea r9, [rip+...]`
    {"parRbfReader (the UI scene reader)", 0x016B3200, {0x48, 0x89, 0xC8, 0x4C, 0x8D, 0x0D, 0xB6, 0xE9, 0xEE, 0x04}, 10},
};
enum RpFnId { kFnRegisterStatic, kFnCreateNode, kFnBind, kFnRegisterRoot, kFnBuildPath, kFnNotify, kFnTransition, kFnReader };

constexpr std::uint32_t Joaat(const char* s) {   // case-sensitive joaat (the UI's path hashes, bbc phone_app.rs:77-90)
    std::uint32_t h = 0;
    for (; *s; ++s) {
        h += static_cast<std::uint8_t>(*s);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
constexpr std::uint32_t kRpRootName = Joaat("HcvPhonePage"), kRpFieldKey = Joaat("_pageTiledTextureId"),
                        kRpFieldBack = Joaat("_backEnabled");
constexpr std::uint32_t kCellphone = 0xC44A10D7;   // the cellphone UI app (joaat "cellphone")

#pragma pack(push, 1)
struct RpMemberString {   // ParMemberStringData, 40 bytes
    std::uint64_t extraAttributes, extraData, offset;
    std::uint32_t nameHash;
    std::uint8_t parType, parSubtype;
    std::uint16_t flags, visitFlags, extraFlags;
    std::uint32_t maxLen;
};
struct RpMemberSimple {   // ParMemberSimpleData, 44 bytes
    std::uint64_t extraAttributes, extraData, offset;
    std::uint32_t nameHash;
    std::uint8_t parType, parSubtype;
    std::uint16_t flags, visitFlags, extraFlags;
    double initValue;
};
struct RpBlob {   // the member blob: flags, count, each member's offset from the blob, the members
    std::uint8_t blobFlags;
    std::uint16_t count;
    std::uint16_t relOffsets[2];
    RpMemberString key;
    RpMemberSimple back;
};
struct RpStatic {   // ParStructureStaticData<2>
    std::uint64_t parStruct, blobPtr;
    std::uint32_t structNameHash, structSize;
    std::uint16_t flags;
    std::uint32_t memberOffsets[2];
};
#pragma pack(pop)
static_assert(sizeof(RpMemberString) == 40 && sizeof(RpMemberSimple) == 44, "bbc phone_app.rs:547-550");
struct alignas(8) RpRootData {
    std::uint64_t key;
    std::uint8_t backEnabled;
    std::uint8_t pad[7];
};
struct RpShared {
    std::uintptr_t ptr, ctrl;
};

RpBlob g_rpBlob{0, 2, {static_cast<std::uint16_t>(offsetof(RpBlob, key)), static_cast<std::uint16_t>(offsetof(RpBlob, back))},
                {0, 0, 0, kRpFieldKey, 0x0B, 0x0E, 0x0001, 0xFFFF, 0x0002, 0},   // string, hash64 (bbc :263-268)
                {0, 0, 0, kRpFieldBack, 0x00, 0x00, 0x0001, 0xFFFF, 0, 1.0}};   // bool (bbc :155, :216-230)
RpStatic g_rpStatic{0, 0, kRpRootName, sizeof(RpRootData), 0x0180,
                    {static_cast<std::uint32_t>(offsetof(RpRootData, key)), static_cast<std::uint32_t>(offsetof(RpRootData, backEnabled))}};
RpRootData g_rpRoot{0, 1, {}};
RpShared g_rpRootNode{};
std::atomic<int> g_rpRootState{0};   // 0 not asked, 1 asked (at the next scene read), 2 registered, -1 refused, -2 faulted
char g_rpRootWhy[320] = {};

bool LooksLikeHeap(std::uintptr_t p) { return p >= 0x10000 && p < 0x7FFF'FFFF'FFFFull; }

// The checks before any call: every function's first bytes, the data-model manager there and ready, the parser's
// read/write attribute object with its vtable (bbc phone_app.rs:674-677, 934-948). "" when all hold.
// (fourth round, the lead's run of 1e85dd8: "root refused: parRbfReader": with the option saved on, the reader was
// hooked at load BEFORE the root's checks ran, and the check saw our own hook's jump) Each function's bytes are judged
// against the game's ORIGINAL entry: once for all when the game image is known (RpVerifyAll, before anything can be
// hooked), again right before each hook of ours goes in, and the verdict kept. Later a function passes when its entry
// is the game's, or when it is exactly our own hook's patch (VISE's 5-byte E9 jump) at a function WE hooked through
// VISE and saw unhooked first; anything else is refused, with the bytes found and expected.
constexpr std::size_t kRpFnCount = sizeof(kRpFns) / sizeof(kRpFns[0]);
std::atomic<int> g_rpVerdict[kRpFnCount];    // 1: seen with the game's own entry
std::atomic<bool> g_rpOurHook[kRpFnCount];   // our VISE hook is in at this function (host_vise.inl marks it)

void RpHex(const std::uint8_t* b, std::size_t n, char* out, std::size_t max) {
    std::size_t at = 0;
    out[0] = 0;
    for (std::size_t i = 0; i < n && at + 4 < max; ++i) at += static_cast<std::size_t>(std::snprintf(out + at, max - at, i ? " %02X" : "%02X", b[i]));
}

// True when function i may be called or hooked; `why` (when given) says in full why not.
bool RpFnOk(int i, char* why = nullptr, std::size_t whyMax = 0) {
    const RpFn& f = kRpFns[i];
    std::uint8_t b[16] = {};
    if (!g_base || !ReadOk(reinterpret_cast<const void*>(g_base + f.rva), b, f.n)) {
        if (why) std::snprintf(why, whyMax, "%s at rva %llX: not readable", f.name, static_cast<unsigned long long>(f.rva));
        return false;
    }
    if (std::memcmp(b, f.entry, f.n) == 0) {
        g_rpVerdict[i].store(1);
        return true;
    }
    const bool ours = g_rpOurHook[i].load();
    if (ours && g_rpVerdict[i].load() == 1 && b[0] == 0xE9) return true;   // our own hook's jump, the entry seen unhooked first
    if (why) {
        char found[64], want[64];
        RpHex(b, f.n, found, sizeof(found));
        RpHex(f.entry, f.n, want, sizeof(want));
        std::snprintf(why, whyMax, "%s at rva %llX: entry bytes differ: found %s, expected %s%s", f.name, static_cast<unsigned long long>(f.rva),
                      found, want, ours ? " (our hook is there, but its entry was never seen unhooked)" : b[0] == 0xE9 ? " (a jump: another tool's hook?)" : "");
    }
    return false;
}

// Every function's verdict while nothing of ours is hooked yet (Script(), once the game image is known)
void RpVerifyAll() {
    for (std::size_t i = 0; i < kRpFnCount; ++i)
        if (!g_rpOurHook[i].load()) RpFnOk(static_cast<int>(i));
}

// host_vise.inl: our hook at function i went in (true) or came out (false)
void RpMarkHooked(int i, bool on) { g_rpOurHook[i].store(on); }

bool RpChecks(std::uintptr_t* mgrOut, char* why, std::size_t whyMax) {
    if (!g_base) { std::snprintf(why, whyMax, "no game image"); return false; }
    for (std::size_t i = 0; i < kRpFnCount; ++i)
        if (!RpFnOk(static_cast<int>(i), why, whyMax)) return false;
    std::uint64_t mgr = 0, par = 0, vt = 0;
    std::uint8_t ready = 0;
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaUiDmMgrPtr), &mgr, 8) || !LooksLikeHeap(mgr) ||
        !ReadOk(reinterpret_cast<const void*>(mgr + 0x82B10), &ready, 1) || ready != 1) {
        std::snprintf(why, whyMax, "the UI data-model manager (rva %llX): not there or not ready", static_cast<unsigned long long>(kRvaUiDmMgrPtr));
        return false;
    }
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaParManagerPtr), &par, 8) || !LooksLikeHeap(par)) {
        std::snprintf(why, whyMax, "the parser manager (rva %llX): not there", static_cast<unsigned long long>(kRvaParManagerPtr));
        return false;
    }
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaParAttrRw), &vt, 8) || vt != g_base + kRvaParAttrRwVtable) {
        std::snprintf(why, whyMax, "the parser's read/write attribute (rva %llX): vtable %llX, expected %llX",
                      static_cast<unsigned long long>(kRvaParAttrRw), static_cast<unsigned long long>(vt),
                      static_cast<unsigned long long>(g_base + kRvaParAttrRwVtable));
        return false;
    }
    if (mgrOut) *mgrOut = static_cast<std::uintptr_t>(mgr);
    return true;
}

// The registration's calls, fault-guarded (no C++ objects here: SEH). 0 done; else the step that failed.
int RpRegisterCalls(std::uintptr_t mgr) {
    __try {
        const std::uintptr_t rw = g_base + kRvaParAttrRw;
        g_rpBlob.key.extraAttributes = rw;   // each member's attribute object, as bbc writes it (:898-902)
        g_rpBlob.back.extraAttributes = rw;
        g_rpStatic.blobPtr = reinterpret_cast<std::uint64_t>(&g_rpBlob);
        using RegisterStaticFn = std::uintptr_t(void*, std::uintptr_t);
        const std::uintptr_t ps = reinterpret_cast<RegisterStaticFn*>(g_base + kRpFns[kFnRegisterStatic].rva)(&g_rpStatic, 0);
        if (!LooksLikeHeap(ps)) return 1;
        using CreateNodeFn = void(RpShared*, const std::uint32_t*);
        RpShared sp{};
        const std::uint32_t name = kRpRootName;
        reinterpret_cast<CreateNodeFn*>(g_base + kRpFns[kFnCreateNode].rva)(&sp, &name);
        if (!LooksLikeHeap(sp.ptr) || !LooksLikeHeap(sp.ctrl)) return 2;
        using BindFn = void(std::uintptr_t, void*, std::uintptr_t, std::uint32_t);
        reinterpret_cast<BindFn*>(g_base + kRpFns[kFnBind].rva)(sp.ptr, &g_rpRoot, ps, 0);
        g_rpRootNode = sp;
        InterlockedIncrement(reinterpret_cast<volatile LONG*>(sp.ctrl + 8));   // one strong reference kept for us (:924-925)
        RpShared iface{sp.ptr + 8, sp.ctrl};
        using RegisterRootFn = void(std::uintptr_t, RpShared*);
        reinterpret_cast<RegisterRootFn*>(g_base + kRpFns[kFnRegisterRoot].rva)(mgr, &iface);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

// From RpSee (the scene reader's thread), when the core has asked and it is not done.
void RpRootRegister() {
    int asked = 1;
    if (!g_rpRootState.compare_exchange_strong(asked, 3)) return;   // 3: registering (one thread)
    std::uintptr_t mgr = 0;
    char why[sizeof(g_rpRootWhy)] = {};
    if (!RpChecks(&mgr, why, sizeof(why))) {
        std::snprintf(g_rpRootWhy, sizeof(g_rpRootWhy), "%s", why);
        g_rpRootState.store(-1);
        Log("rphone root: NOT registered (build 1.0.2.1's checks; nothing called): %s", why);
        return;
    }
    // The game's UI keeps pointers into this module from here on (g_rpRoot, g_rpBlob, g_rpStatic) and nothing takes the
    // root out again: the host is pinned first, so it is never unloaded while the game runs (VISE's plugin reload).
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&g_rpRoot), &self)) {
        std::snprintf(g_rpRootWhy, sizeof(g_rpRootWhy), "the host could not be pinned in memory (error %lu)", GetLastError());
        g_rpRootState.store(-1);
        Log("rphone root: NOT registered (nothing called): %s", g_rpRootWhy);
        return;
    }
    g_rpRootWhy[0] = 0;
    const int r = RpRegisterCalls(mgr);
    if (r != 0) {
        std::snprintf(g_rpRootWhy, sizeof(g_rpRootWhy), "%s", r < 0 ? "a call faulted" : r == 1 ? "RegisterStatic gave nothing" : "no node");
        g_rpRootState.store(r < 0 ? -2 : -1);
        Log("rphone root: NOT registered: %s (thread %lu)", g_rpRootWhy, GetCurrentThreadId());
        return;
    }
    g_rpRootState.store(2);
    Log("rphone root: HcvPhonePage registered (node %p, thread %lu; the host pinned until the game ends): our scene binds HcvPhonePage._pageTiledTextureId",
        reinterpret_cast<void*>(g_rpRootNode.ptr), GetCurrentThreadId());
}

// A field of ours changed: the UI told (bbc phone_app.rs:679-689), fault-guarded. True when told.
bool RpNotify(std::uint32_t field) {
    std::uintptr_t mgr = 0;
    std::uint64_t m = 0;
    std::uint8_t ready = 0;
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaUiDmMgrPtr), &m, 8) || !LooksLikeHeap(m) ||
        !ReadOk(reinterpret_cast<const void*>(m + 0x82B10), &ready, 1) || ready != 1)
        return false;
    mgr = static_cast<std::uintptr_t>(m);
    __try {
        std::uint32_t path[2] = {kRpRootName, field}, pair[2] = {0, 0};
        using BuildFn = void(std::uint32_t*, const std::uint32_t*, std::size_t);
        reinterpret_cast<BuildFn*>(g_base + kRpFns[kFnBuildPath].rva)(pair, path, 2);
        using NotifyFn = void(std::uintptr_t, const std::uint32_t*);
        reinterpret_cast<NotifyFn*>(g_base + kRpFns[kFnNotify].rva)(mgr, pair);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The host API's rphone_root: op 1 ask for the root (registered at the next scene read; the hook must be on), op 2 set
// the page key (0 keeps it) and the Back flag (-1 keeps it) and tell the UI, op 3 the state (0, 1 asked, 2 registered,
// -1 refused, -2 faulted). Returns the state (op 2: 1 when the UI was told, 0 when only kept, -3 when a notify failed).
int RphoneRoot(int op, std::uint64_t key, int flag) {
    if (op == 1) {   // asked: also again after a refusal (the checks run anew at the next read); a fault stays
        int st = g_rpRootState.load();
        while ((st == 0 || st == -1) && !g_rpRootState.compare_exchange_weak(st, 1)) {
        }
        return g_rpRootState.load();
    }
    if (op == 2) {
        bool keyChanged = false, backChanged = false;
        if (key && key != g_rpRoot.key) { g_rpRoot.key = key; keyChanged = true; }
        if (flag >= 0 && static_cast<std::uint8_t>(flag ? 1 : 0) != g_rpRoot.backEnabled) {
            g_rpRoot.backEnabled = flag ? 1 : 0;
            backChanged = true;
        }
        if (g_rpRootState.load() != 2) return 0;
        bool ok = true;
        if (keyChanged) ok = RpNotify(kRpFieldKey) && ok;
        if (backChanged) ok = RpNotify(kRpFieldBack) && ok;
        return ok ? 1 : -3;
    }
    return g_rpRootState.load();
}

// The host API's rphone_transition: the cellphone app's transition by hash (to_app_weather, exit_app), on the calling
// thread (the core's script fiber; VISF calls it from its per-frame game-thread tick, intimacy/src/lib.rs:1150-1185).
// 1 accepted, 0 refused by the game, -1 not this build (bytes), -2 faulted.
int RpTransitionCall(std::uint32_t transition) {
    __try {
        using TransitionFn = std::uint8_t(std::uint32_t, std::uint32_t);
        return reinterpret_cast<TransitionFn*>(g_base + kRpFns[kFnTransition].rva)(kCellphone, transition) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -2;
    }
}
const char* TransitionName(std::uint32_t h) { return h == Joaat("to_app_weather") ? "to_app_weather" : h == Joaat("exit_app") ? "exit_app" : "?"; }

int RphoneTransition(std::uint32_t transition) {
    char why[256];
    if (!RpFnOk(kFnTransition, why, sizeof(why))) {   // the game's own entry (we never hook it)
        Log("rphone transition %08X: not called: %s", transition, why);
        return -1;
    }
    const int r = RpTransitionCall(transition);
    Log("rphone transition %08X (%s): %s", transition, TransitionName(transition), r == 1 ? "accepted" : r == 0 ? "refused by the game" : "FAULTED");
    return r;
}

// What a scene's first bytes say: the root element's name, and the first text value that starts with SCRN_ (the
// screen's own <Name>, as in bbc-mods' scene, where it comes before the children's names). Both "" when absent.
void RpSummary(const std::uint8_t* d, std::size_t n, char* root, std::size_t rootMax, char* screen, std::size_t screenMax) {
    root[0] = screen[0] = 0;
    if (n < 12 || std::memcmp(d, "RBF0", 4) != 0) return;
    std::uint16_t idx = 0, len = 0;
    std::memcpy(&idx, d + 8, 2);
    std::memcpy(&len, d + 10, 2);
    if (idx == 0 && len > 0 && len < rootMax && 12u + len <= n) {
        std::memcpy(root, d + 12, len);
        root[len] = 0;
    }
    for (std::size_t i = 8; i + 6 + 5 < n; ++i) {
        if (d[i] != 0xFD || d[i + 1] != 0xFF) continue;
        std::uint32_t tl = 0;
        std::memcpy(&tl, d + i + 2, 4);
        if (tl < 6 || tl >= screenMax || i + 6 + tl > n || std::memcmp(d + i + 6, "SCRN_", 5) != 0 || d[i + 6 + tl - 1] != 0)
            continue;
        std::memcpy(screen, d + i + 6, tl);
        return;
    }
}

// Called by the detour (any game thread) before the reader is built. Never throws; reads and writes the game's stream
// only through ReadOk / WriteOk.
void RpSee(std::uintptr_t stream) {
    const int mode = g_rpMode.load(std::memory_order_acquire);
    if (!mode || stream < 0x10000) return;
    const long nth = g_rpReads.fetch_add(1) + 1;
    std::uint64_t buf = 0;
    std::uint32_t pos = 0, filled = 0, cap = 0;
    if (!ReadOk(reinterpret_cast<const void*>(stream + 0x10), &buf, 8) || !ReadOk(reinterpret_cast<const void*>(stream + 0x20), &pos, 4) ||
        !ReadOk(reinterpret_cast<const void*>(stream + 0x24), &filled, 4) || !ReadOk(reinterpret_cast<const void*>(stream + 0x28), &cap, 4)) {
        if (nth <= 8) Log("rphone: read #%ld: the stream at %p is not readable", nth, reinterpret_cast<void*>(stream));
        return;
    }
    std::uint8_t local[kRpBuf];
    const std::uint32_t n = filled < kRpBuf ? filled : static_cast<std::uint32_t>(kRpBuf);
    if (buf < 0x10000 || n < 12 || !ReadOk(reinterpret_cast<const void*>(buf), local, n) || std::memcmp(local, "RBF0", 4) != 0) {
        if (nth <= 8) Log("rphone: read #%ld: not an RBF0 buffer (buffer %p, pos %u, filled %u, size %u)", nth,
                          reinterpret_cast<void*>(buf), pos, filled, cap);
        return;
    }
    g_rpScenes.fetch_add(1);
    if (g_rpRootState.load() == 1) RpRootRegister();   // asked for: on the thread that reads the UI's scenes
    char root[48], screen[64];
    RpSummary(local, n, root, sizeof(root), screen, sizeof(screen));
    if (screen[0]) std::memcpy(g_rpLast, screen, sizeof(g_rpLast));
    if (mode != 3 || !screen[0]) return;
    EnterCriticalSection(&g_rpLock);
    bool match = g_rpShots > 0 && g_rpLen > 0 && std::strcmp(screen, g_rpTarget) == 0 && std::strcmp(root, "UIScreen") == 0 &&
                 pos == 4 && cap >= static_cast<std::uint32_t>(g_rpLen) && g_rpLen <= static_cast<int>(kRpBuf);
    bool late = false;
    if (match && GetTickCount() - g_rpArmedAt.load() > kRpArmMs) {   // armed too long ago: not ours to open now
        late = true, match = false;
        g_rpShots = 0;
    }
    bool ok = false;
    if (match) {
        const std::uint32_t len = static_cast<std::uint32_t>(g_rpLen);
        ok = WriteOk(reinterpret_cast<void*>(buf), g_rpScene, len) && WriteOk(reinterpret_cast<void*>(stream + 0x24), &len, 4);
        if (ok && g_rpShots > 0) --g_rpShots;
    }
    const int left = g_rpShots;
    LeaveCriticalSection(&g_rpLock);
    if (late) {
        g_rpLate.fetch_add(1);
        Log("rphone: %s read more than %lu ms after our page was armed: left as it is, disarmed", screen, static_cast<unsigned long>(kRpArmMs));
        return;
    }
    if (!match) return;
    if (!ok) {
        g_rpFaults.fetch_add(1);
        g_rpMode.store(0, std::memory_order_release);
        Log("rphone swap: writing our scene into the stream FAULTED: the swap is off until `rphone native on`");
        return;
    }
    const long swaps = g_rpSwaps.fetch_add(1) + 1;
    Log("rphone swap: %s -> our scene (%d bytes), swap #%ld%s", screen, g_rpLen, swaps, left == 0 ? "; no shots left" : "");
}

std::uintptr_t RbfReaderDetour(std::uintptr_t reader, std::uintptr_t stream, std::uintptr_t settings) {
    if (g_rpMode.load(std::memory_order_acquire)) RpSee(stream);
    return g_rbfOriginal(reader, stream, settings);
}

int RphoneHook(int on) { return g_rpHookImpl ? g_rpHookImpl(on) : -1; }

// The host API's rphone_arm: mode 0 off, 3 on; a scene given: swapped in for ONE read of `screen` within kRpArmMs from
// now (`shots` is kept for the API's shape: any value arms one read); none: nothing armed (what was is dropped)
void RphoneArm(int mode, const unsigned char* scene, int len, const char* screen, int shots) {
    (void)shots;
    EnterCriticalSection(&g_rpLock);
    g_rpLen = 0, g_rpShots = 0;
    if (mode == 3 && scene && len > 0 && len <= static_cast<int>(kRpBuf) && screen && *screen) {
        std::memcpy(g_rpScene, scene, static_cast<std::size_t>(len));
        g_rpLen = len, g_rpShots = 1;
        g_rpArmedAt.store(GetTickCount());
    }
    std::snprintf(g_rpTarget, sizeof(g_rpTarget), "%s", g_rpShots && screen ? screen : "");
    LeaveCriticalSection(&g_rpLock);
    g_rpMode.store(mode == 3 ? 3 : 0, std::memory_order_release);
}

const char* RpRootStateName(int s) {
    return s == 2 ? "registered" : s == 1 ? "asked" : s == 3 ? "registering" : s == -1 ? "refused" : s == -2 ? "faulted" : "not asked";
}

int RphoneState(char* out, int max) {
    if (!out || max <= 0) return 0;
    EnterCriticalSection(&g_rpLock);
    const int shots = g_rpShots, len = g_rpLen;
    char target[64];
    std::memcpy(target, g_rpTarget, sizeof(target));
    LeaveCriticalSection(&g_rpLock);
    char last[64];
    std::memcpy(last, g_rpLast, sizeof(last));
    last[sizeof(last) - 1] = 0;
    const int mode = g_rpMode.load();
    return std::snprintf(out, static_cast<std::size_t>(max),
                         "mode %s, reads %ld, scenes %ld, swaps %ld, late %ld, faults %ld, last screen %s; armed %s (%d bytes, shots %d); "
                         "root %s%s%s",
                         mode == 3 ? "on" : "off", g_rpReads.load(), g_rpScenes.load(),
                         g_rpSwaps.load(), g_rpLate.load(), g_rpFaults.load(), last[0] ? last : "-", target[0] ? target : "-", len, shots,
                         RpRootStateName(g_rpRootState.load()), g_rpRootWhy[0] ? ": " : "", g_rpRootWhy);
}

const void* (*g_rpGameUiImpl)(std::uint32_t* size) = nullptr;   // host_vise.inl
const char* (*g_rpScriptsImpl)() = nullptr;                      // host_vise.inl
const void* RphoneGameUi(std::uint32_t* size) { return g_rpGameUiImpl ? g_rpGameUiImpl(size) : nullptr; }
const char* RphoneScripts() { return g_rpScriptsImpl ? g_rpScriptsImpl() : ""; }

// ---------------------------------------------------------------- loading and reloading the core

std::string g_coreFile;  // <dir>hotcofvie_core.dll
HMODULE g_coreModule = nullptr;
const wardrobe_core* g_core = nullptr;
std::string g_coreCopy;
int g_loadCount = 0;
FILETIME g_coreTime{};
ULONGLONG g_coreSize = 0;

bool FileStamp(const std::string& path, FILETIME& time, ULONGLONG& size) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d)) return false;
    time = d.ftLastWriteTime;
    size = (ULONGLONG(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    return true;
}

bool SafeShutdown(const wardrobe_core* core) {
    __try {
        core->shutdown();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool SafeTick(const wardrobe_core* core) {
    __try {
        core->tick();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

const wardrobe_core* SafeInit(wardrobe_core_init_fn init) {
    __try {
        return init(&g_hostApi);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void UnloadCore(bool callShutdown) {
    SetPoseAfter(nullptr);   // before its code goes: no game thread is left inside the core's pose function
    if (g_core && callShutdown && !SafeShutdown(g_core)) Log("the core faulted in shutdown");
    g_core = nullptr;
    if (g_coreModule) FreeLibrary(g_coreModule);
    g_coreModule = nullptr;
    if (!g_coreCopy.empty()) DeleteFileA(g_coreCopy.c_str());
    g_coreCopy.clear();
}

// Loads a fresh copy of the core file. The old core is shut down and unloaded first.
bool LoadCore() {
    UnloadCore(true);
    FileStamp(g_coreFile, g_coreTime, g_coreSize);
    std::string runtime = g_dir + "runtime\\";
    CreateDirectoryA(runtime.c_str(), nullptr);
    char name[64];
    std::snprintf(name, sizeof(name), "core-%lu-%d.dll", GetCurrentProcessId(), ++g_loadCount);
    std::string copy = runtime + name;
    if (!CopyFileA(g_coreFile.c_str(), copy.c_str(), FALSE)) {
        Log("core: cannot copy %s (error %lu)", g_coreFile.c_str(), GetLastError());
        return false;
    }
    HMODULE m = LoadLibraryA(copy.c_str());
    if (!m) {
        Log("core: cannot load %s (error %lu)", copy.c_str(), GetLastError());
        DeleteFileA(copy.c_str());
        return false;
    }
    auto init = reinterpret_cast<wardrobe_core_init_fn>(GetProcAddress(m, "wardrobe_core_init"));
    const wardrobe_core* core = init ? SafeInit(init) : nullptr;
    if (!core || core->abi != WARDROBE_CORE_ABI || core->size < sizeof(wardrobe_core)) {
        Log("core: %s did not start (%s)", name, init ? "init refused, faulted or wrong ABI" : "no wardrobe_core_init export");
        FreeLibrary(m);
        DeleteFileA(copy.c_str());
        return false;
    }
    g_coreModule = m;
    g_core = core;
    g_coreCopy = copy;
    Log("core: %s loaded (load %d)", name, g_loadCount);
    return true;
}

// Old copies from earlier runs (a crash leaves them behind).
void CleanRuntime() {
    std::string runtime = g_dir + "runtime\\";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((runtime + "core-*.dll").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do DeleteFileA((runtime + fd.cFileName).c_str());
    while (FindNextFileA(h, &fd));
    FindClose(h);
}

// Once a frame: reload when asked or when the file changed (and stayed changed for one more look), then tick.
DWORD g_lastLook = 0;
bool g_changeSeen = false;
FILETIME g_seenTime{};
ULONGLONG g_seenSize = 0;

void HostFrame() {
    if (InterlockedExchange(&g_reloadAsked, 0)) {
        Log("core: reload asked (Ctrl+F5)");
        LoadCore();
    }
    if (GetTickCount() - g_lastLook > 500) {
        g_lastLook = GetTickCount();
        FILETIME t;
        ULONGLONG size;
        if (FileStamp(g_coreFile, t, size)) {
            bool differs = CompareFileTime(&t, &g_coreTime) != 0 || size != g_coreSize;
            if (!differs) {
                g_changeSeen = false;
            } else if (g_changeSeen && CompareFileTime(&t, &g_seenTime) == 0 && size == g_seenSize) {
                g_changeSeen = false;
                Log("core: the file changed; reloading");
                LoadCore();
            } else {
                g_changeSeen = true;  // wait one more look: the build may still be writing it
                g_seenTime = t;
                g_seenSize = size;
            }
        }
    }
    if (g_core && !SafeTick(g_core)) {
        Log("core: faulted in tick; unloaded (fix and rebuild; the next file loads again)");
        UnloadCore(false);
    }
}

void SetupHost(const hcv_api* a) {
    g_hostApi.abi = WARDROBE_HOST_ABI;
    g_hostApi.size = sizeof(wardrobe_host);
    g_hostApi.api = a;
    g_hostApi.image_base = g_base;
    g_hostApi.dir = g_dir.c_str();
    g_hostApi.log = &LogLine;
    g_hostApi.pop_key = &PopKey;
    g_hostApi.get_look = &GetLook;
    g_hostApi.set_pose_after = &SetPoseAfter;
    g_hostApi.set_look = &SetLook;
    g_hostApi.state_get = &StateGet;
    g_hostApi.state_set = &StateSet;
    // the phone pages in the phone (1.3.4): in every build; nothing happens until the core asks (its
    // option, saved, off by default: `script phone native on`)
    g_hostApi.rphone_hook = &RphoneHook;
    g_hostApi.rphone_arm = &RphoneArm;
    g_hostApi.rphone_state = &RphoneState;
    g_hostApi.gameui = &RphoneGameUi;
    g_hostApi.vise_scripts = &RphoneScripts;
    g_hostApi.rphone_root = &RphoneRoot;
    g_hostApi.rphone_transition = &RphoneTransition;
    g_coreFile = g_dir + "hotcofvie_core.dll";
}

}  // namespace

#ifdef HOST_SELFTEST
// Without the game: the hook on a fake image, then the real core DLL (CORE_DLL, built next to this test) loaded,
// ticked with keys, reloaded by a file change and by Ctrl+F5, its state kept across reloads.
namespace {
std::uint64_t g_ret[8];
std::uint32_t g_waits = 0;
void FakeLog(const char* m) { std::printf("hcv: %s\n", m); }
const char* FakeName() { return "test"; }
std::uint32_t FakeBuild() { return kBuild; }
void FakeInit(std::uint64_t) { std::memset(g_ret, 0, sizeof(g_ret)); }
void FakePush(std::uint64_t) {}
std::uint64_t* FakeCall() { return g_ret; }
void FakeWait(std::uint32_t) { ++g_waits; }
int FakeExists(std::uint64_t) { return 1; }
int g_presentRegs = 0;
int FakePresentRegister(hcv_present_fn, void*) { ++g_presentRegs; return HCV_OK; }
int FakePresentUnregister(hcv_present_fn, void*) { return HCV_OK; }
}  // namespace

int main() {
    int fails = 0;
    InitializeCriticalSection(&g_logLock);
    InitializeCriticalSection(&g_lookLock);
    InitializeCriticalSection(&g_keyLock);
    // beside the test program (the build folder), not %TEMP%: a user name with characters outside the ANSI code page
    // breaks the A-functions' %TEMP% path
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, sizeof(exe));
    std::string here(exe);
    g_dir = here.substr(0, here.find_last_of("\\/") + 1) + "host_test\\";
    CreateDirectoryA(g_dir.c_str(), nullptr);

    // The hook on a fake image.
    // (the reservation reaches the phone pages' globals too, 0x0ABCD240: only the pages a test writes are committed)
    auto* img = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 0x0AC00000, MEM_RESERVE, PAGE_NOACCESS));
    VirtualAlloc(img + (kRvaApply & ~0xFFFull), 0x2000, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    VirtualAlloc(img + kRequestTable, 0x4000, MEM_COMMIT, PAGE_READWRITE);
    static const std::uint8_t body[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x83, 0x79, 0x10, 0x00, 0x78, 0x00, 0x48, 0x8B, 0x41, 0x08,
                                        0x48, 0xC7, 0x00, 0x07, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x38, 0x5F, 0x5E, 0xC3};
    std::memcpy(img + kRvaApply, body, sizeof(body));
    std::uint32_t hdr[2] = {0xC0, 0xC0};
    std::memcpy(img + kRequestTable, hdr, 8);
    std::uint8_t* e = img + kRequestTable + 8 + 9 * 0x80;
    static std::uint32_t list[4] = {0x11111111, 0x44E21C90, 0x22222222, 0x1E2F0834};
    std::uint32_t count = 2;
    std::uint64_t ptr = reinterpret_cast<std::uint64_t>(list);
    std::uint16_t gen = 3;
    std::memcpy(e + 0x4C, &count, 4);
    std::memcpy(e + 0x50, &ptr, 8);
    std::memcpy(e + 0x78, &gen, 2);
    g_base = reinterpret_cast<std::uintptr_t>(img);
    std::string why = HookApply();
    if (!why.empty()) { std::printf("FAIL hook: %s\n", why.c_str()); ++fails; }
    else {
        std::uint64_t args[5] = {0xAAAA, 0xBBBB, (3u << 16) | 9u, 0, 0}, ret[1] = {0};
        ViCtx c{args, ret, 5, 1};
        reinterpret_cast<Handler>(img + kRvaApply)(&c);
        std::uint64_t got[4] = {};
        int n = GetLook(0xAAAA, 0xBBBB, 1, got, 4);
        if (ret[0] != 7) { std::printf("FAIL hooked handler did not run\n"); ++fails; }
        if (n != 2 || got[0] != 0x44E21C9011111111ull || got[1] != 0x1E2F083422222222ull) { std::printf("FAIL look not recorded\n"); ++fails; }
        if (HookApply().empty()) { std::printf("FAIL hooked twice\n"); ++fails; }
        // undone: the handler's own first bytes back, and it hooks again after
        std::string un = UnhookApply();
        if (!un.empty() || std::memcmp(img + kRvaApply, kApplyHead, sizeof(kApplyHead)) != 0) {
            std::printf("FAIL unhook: %s\n", un.empty() ? "the head is not the handler's" : un.c_str());
            ++fails;
        } else if (!HookApply().empty()) {
            std::printf("FAIL hook after unhook\n");
            ++fails;
        }
    }

    // The phone pages (1.3.4): the scene reader's swap on a fake stream (no game, no hook: RpSee is what the detour
    // calls). A stock screen's first bytes, our scene, and the cases that must leave it alone: another screen (another
    // mod's or the game's own app opening), a second read, a read too long after arming, the reader not at the file's
    // start, nothing armed, the mode off, a stream that cannot be read.
    {
        InitializeCriticalSection(&g_rpLock);
        auto put = [](std::vector<std::uint8_t>& v, const void* p, std::size_t n) {
            const auto* b = static_cast<const std::uint8_t*>(p);
            v.insert(v.end(), b, b + n);
        };
        auto scene = [&](const char* screen) {   // RBF0: <UIScreen><Name>screen</Name></UIScreen>, then filler
            std::vector<std::uint8_t> v;
            put(v, "RBF0\xFB\xFF\x01\x00", 8);
            put(v, "\x00\x00\x08\x00" "UIScreen" "\x00\x00\x00\x00\x00\x00", 18);
            put(v, "\x01\x00\x04\x00" "Name" "\x00\x00\x00\x00\x00\x00", 14);
            const std::uint32_t tl = static_cast<std::uint32_t>(std::strlen(screen) + 1);
            put(v, "\xFD\xFF", 2);
            put(v, &tl, 4);
            put(v, screen, tl);
            put(v, "\xFF\xFF\xFF\xFF", 4);
            v.resize(0x1000, 0xAB);   // a stock scene fills the whole buffer
            return v;
        };
        static const std::uint8_t ours[] = {'R', 'B', 'F', '0', 0xFB, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 'O', 'U', 'R', 'S',
                                            0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
        struct FakeStream {
            std::uint8_t pad[0x10];
            std::uint64_t buf;
            std::uint8_t pad2[8];
            std::uint32_t pos, filled, cap;
        };
        static_assert(offsetof(FakeStream, buf) == 0x10 && offsetof(FakeStream, pos) == 0x20 && offsetof(FakeStream, cap) == 0x28);
        std::vector<std::uint8_t> weather = scene("SCRN_App_Weather"), other = scene("SCRN_App_News");
        char root[48], screen[64];
        RpSummary(weather.data(), weather.size(), root, sizeof(root), screen, sizeof(screen));
        if (std::strcmp(root, "UIScreen") != 0 || std::strcmp(screen, "SCRN_App_Weather") != 0) {
            std::printf("FAIL rphone summary: root '%s' screen '%s'\n", root, screen);
            ++fails;
        }
        auto run = [&](std::vector<std::uint8_t>& data, std::uint32_t pos) {
            FakeStream s{};
            s.buf = reinterpret_cast<std::uint64_t>(data.data());
            s.pos = pos;
            s.filled = s.cap = 0x1000;
            RbfReaderFn* keep = g_rbfOriginal;
            RpSee(reinterpret_cast<std::uintptr_t>(&s));
            g_rbfOriginal = keep;
            return s.filled;
        };
        RphoneArm(3, ours, static_cast<int>(sizeof(ours)), "SCRN_App_Weather", 1);
        std::vector<std::uint8_t> w1 = weather, n1 = other, w2 = weather, w3 = weather;
        const std::uint32_t f0 = run(n1, 4);   // another screen (another app opening): left alone, the shot kept
        const std::uint32_t f1 = run(w1, 4);   // the target: ours
        const std::uint32_t f2 = run(w2, 4);   // no shots left: left alone
        if (f0 != 0x1000 || n1 != other || f1 != sizeof(ours) || std::memcmp(w1.data(), ours, sizeof(ours)) != 0 ||
            f2 != 0x1000 || w2 != weather || g_rpSwaps.load() != 1) {
            std::printf("FAIL rphone swap: filled %u %u %u, swaps %ld\n", f0, f1, f2, g_rpSwaps.load());
            ++fails;
        }
        RphoneArm(3, ours, static_cast<int>(sizeof(ours)), "SCRN_App_Weather", -1);   // any shots asked: one
        const std::uint32_t f3 = run(w3, 8);   // the reader is not at the start of the file: left alone
        if (f3 != 0x1000 || w3 != weather) { std::printf("FAIL rphone swap at read position 8\n"); ++fails; }
        {   // armed too long ago (another opening than ours, later): left alone and disarmed; nothing armed: left alone
            RphoneArm(3, ours, static_cast<int>(sizeof(ours)), "SCRN_App_Weather", 1);
            g_rpArmedAt.store(GetTickCount() - kRpArmMs - 500);
            const long swaps = g_rpSwaps.load(), late = g_rpLate.load();
            std::vector<std::uint8_t> l1 = weather, l2 = weather, l3 = weather;
            const std::uint32_t g1 = run(l1, 4);
            g_rpArmedAt.store(GetTickCount());   // even back in time: disarmed by the late read
            const std::uint32_t g2 = run(l2, 4);
            RphoneArm(3, nullptr, 0, nullptr, 0);   // on, nothing armed
            const std::uint32_t g3 = run(l3, 4);
            if (g1 != 0x1000 || l1 != weather || g2 != 0x1000 || l2 != weather || g3 != 0x1000 || l3 != weather ||
                g_rpSwaps.load() != swaps || g_rpLate.load() != late + 1) {
                std::printf("FAIL rphone arm window: filled %u %u %u, swaps %ld -> %ld, late %ld -> %ld\n", g1, g2, g3, swaps,
                            g_rpSwaps.load(), late, g_rpLate.load());
                ++fails;
            }
            RphoneArm(1, ours, static_cast<int>(sizeof(ours)), "SCRN_App_Weather", 1);   // the research modes are gone: off
            std::vector<std::uint8_t> l4 = weather;
            if (g_rpMode.load() != 0 || run(l4, 4) != 0x1000 || l4 != weather) { std::printf("FAIL rphone mode 1 is not off\n"); ++fails; }
        }
        RphoneArm(0, nullptr, 0, nullptr, 0);
        const long reads = g_rpReads.load();
        std::vector<std::uint8_t> w4 = weather;
        run(w4, 4);
        void* unreadable = VirtualAlloc(nullptr, 0x10000, MEM_RESERVE, PAGE_NOACCESS);   // a stream that cannot be read
        RphoneArm(3, nullptr, 0, nullptr, 0);
        RpSee(reinterpret_cast<std::uintptr_t>(unreadable));
        RphoneArm(0, nullptr, 0, nullptr, 0);
        if (g_rpReads.load() != reads + 1 || w4 != weather || g_rpFaults.load() != 0) {
            std::printf("FAIL rphone off / unreadable stream: reads %ld -> %ld, faults %ld\n", reads, g_rpReads.load(), g_rpFaults.load());
            ++fails;
        }
        // (second round) our data-model root: the layouts bbc's are (sizes, the blob's member offsets: 1 + 2 + 2 * 2
        // bytes of header, then the 40-byte string member), the names' hashes, and on a fake image every check refuses
        // before a call: the root is "refused", the transition "not this build", nothing faults
        if (offsetof(RpBlob, key) != 7 || offsetof(RpBlob, back) != 47 || sizeof(RpStatic) != 34 || offsetof(RpRootData, backEnabled) != 8 ||
            g_rpBlob.relOffsets[0] != 7 || g_rpBlob.relOffsets[1] != 47 || Joaat("UiHomeScreenApp") != 0x5AF9E133u ||
            Joaat("_wallpaperTiledTextureId") != 0x1DB2724Fu || Joaat("exit_app") != 0xF3D4D121u) {
            std::printf("FAIL rphone root layout: blob %zu/%zu, static %zu\n", offsetof(RpBlob, key), offsetof(RpBlob, back), sizeof(RpStatic));
            ++fails;
        }
        const int asked = RphoneRoot(1, 0, -1);
        RphoneArm(3, nullptr, 0, nullptr, 0);
        std::vector<std::uint8_t> w5 = weather;
        run(w5, 4);   // the next scene read registers: on this fake image the checks refuse
        RphoneArm(0, nullptr, 0, nullptr, 0);
        const int state = RphoneRoot(3, 0, -1), kept = RphoneRoot(2, 0x1234, 0), transition = RphoneTransition(0xF3D4D121u);
        if (asked != 1 || state != -1 || kept != 0 || g_rpRoot.key != 0x1234 || g_rpRoot.backEnabled != 0 || transition != -1 ||
            g_rpFaults.load() != 0) {
            std::printf("FAIL rphone root on a fake image: asked %d, state %d, kept %d, transition %d\n", asked, state, kept, transition);
            ++fails;
        }
        // (fourth round) the root's checks in every order the game can see them, on the fake image with the phone pages'
        // functions and globals written in: each function judged against its ORIGINAL entry (the lead's run of 1e85dd8
        // refused the root because the reader, hooked at load by the saved option, showed our own jump)
        {
            auto commitAt = [&](std::uintptr_t rva, std::size_t n) {
                VirtualAlloc(img + (rva & ~std::uintptr_t(0xFFF)), ((rva & 0xFFF) + n + 0xFFF) & ~std::uintptr_t(0xFFF), MEM_COMMIT, PAGE_READWRITE);
            };
            for (const RpFn& f : kRpFns) {
                commitAt(f.rva, 16);
                std::memcpy(img + f.rva, f.entry, f.n);
            }
            commitAt(kRvaUiDmMgrPtr, 8);
            commitAt(kRvaParManagerPtr, 8);
            commitAt(kRvaParAttrRw, 8);
            auto* mgr = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 0x83000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
            mgr[0x82B10] = 1;
            const std::uint64_t mgrPtr = reinterpret_cast<std::uint64_t>(mgr), parPtr = mgrPtr + 0x100, vt = g_base + kRvaParAttrRwVtable;
            std::memcpy(img + kRvaUiDmMgrPtr, &mgrPtr, 8);
            std::memcpy(img + kRvaParManagerPtr, &parPtr, 8);
            std::memcpy(img + kRvaParAttrRw, &vt, 8);
            auto hookAt = [&](int i, bool ours) {   // VISE's patch: a 5-byte E9 jump at the entry
                static const std::uint8_t jump[5] = {0xE9, 0x01, 0x02, 0x03, 0x04};
                std::memcpy(img + kRpFns[i].rva, jump, 5);
                if (ours) RpMarkHooked(i, true);
            };
            auto unhookAt = [&](int i) {
                std::memcpy(img + kRpFns[i].rva, kRpFns[i].entry, kRpFns[i].n);
                RpMarkHooked(i, false);
            };
            char why[320] = {};
            auto checks = [&] { return RpChecks(nullptr, why, sizeof(why)); };
            RpVerifyAll();                       // Script(): the image known, nothing hooked yet
            std::string failed;
            if (!checks()) failed += " nothing-hooked";
            hookAt(kFnReader, true);             // the option saved on: the reader hooked at load, the root asked after
            if (!checks()) failed += " option-on-at-load";
            if (!checks()) failed += " core-reload";   // a core reload: the host keeps its hook and verdicts
            unhookAt(kFnReader);                 // `rphone native off`
            if (!checks()) failed += " off";
            hookAt(kFnReader, true);             // on again
            if (!checks()) failed += " on-again";
            unhookAt(kFnReader);
            hookAt(kFnCreateNode, false);        // another tool's jump at a function we never hooked: refused, in full
            const bool foreign = !checks() && std::strstr(why, "CreateParDataModelNode at rva 14E7310: entry bytes differ: found E9 01 02 03 04") &&
                                 std::strstr(why, "expected 41 56 56 57 53 48 83 EC 28");
            unhookAt(kFnCreateNode);
            g_rpVerdict[kFnBuildPath].store(0);  // our mark on an entry never seen unhooked (a hook VISE could not take out)
            hookAt(kFnBuildPath, true);
            const bool unseen = !checks() && std::strstr(why, "never seen unhooked");
            unhookAt(kFnBuildPath);
            const int before = RphoneRoot(3, 0, -1), again = RphoneRoot(1, 0, -1);   // refused before: asked again
            if (!failed.empty() || !foreign || !unseen || before != -1 || again != 1 || !checks()) {
                std::printf("FAIL rphone checks in order: failed [%s], foreign %d, unseen %d, root %d -> %d; why: %s\n", failed.c_str(),
                            foreign ? 1 : 0, unseen ? 1 : 0, before, again, why);
                ++fails;
            }
            g_rpRootState.store(0);
        }
        char line[640];
        RphoneState(line, sizeof(line));
        std::printf("rphone: %s\n", line);
    }

    // The core: a fake API whose natives all return zeros.
    static hcv_api api{};
    api.size = sizeof(hcv_api);
    api.abi_major = HCV_ABI_MAJOR;
    api.abi_minor = HCV_ABI_MINOR;
    api.log = FakeLog;
    api.game_name = FakeName;
    api.game_build = FakeBuild;
    api.script_wait = FakeWait;
    api.native_init = FakeInit;
    api.native_push64 = FakePush;
    api.native_call = FakeCall;
    api.native_exists = FakeExists;
    api.present_register = FakePresentRegister;
    api.present_unregister = FakePresentUnregister;
    hcv::api() = &api;
    SetupHost(&api);
    if (!CopyFileA(CORE_DLL, g_coreFile.c_str(), FALSE)) { std::printf("FAIL no core dll at %s\n", CORE_DLL); return 1; }
    CleanRuntime();
    if (!LoadCore()) { std::printf("FAIL first load\n"); return 1; }
    for (int i = 0; i < 5; ++i) HostFrame();
    OnKey(VK_F5, 1, nullptr);   // open
    OnKey(0x62, 1, nullptr);    // numpad 2 (down) three times: past "Hot coffee", "Select a ped" and "Animations"
    OnKey(0x62, 1, nullptr);    // to "Character"
    OnKey(0x62, 1, nullptr);
    OnKey(0x66, 1, nullptr);    // numpad 6 on "Character": Lucia
    for (int i = 0; i < 3; ++i) HostFrame();
    int who = 0;
    // A file change: same file, new time.
    Sleep(1100);
    CopyFileA(CORE_DLL, g_coreFile.c_str(), FALSE);
    HANDLE f = CreateFileA(g_coreFile.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    SetFileTime(f, nullptr, nullptr, &now);
    CloseHandle(f);
    int before = g_loadCount;
    // up to 10 s: a virus scanner may hold a freshly copied dll for a while (2 s was too short on some PCs)
    for (int i = 0; i < 200 && g_loadCount == before; ++i) { HostFrame(); Sleep(50); }
    if (g_loadCount != before + 1) { std::printf("FAIL no reload on file change\n"); ++fails; }
    StateGet("who", &who, sizeof(who));
    if (who != 1) { std::printf("FAIL who not kept (%d)\n", who); ++fails; }
    bool open = false;
    StateGet("open", &open, sizeof(open));
    if (!open) { std::printf("FAIL open not kept\n"); ++fails; }
    // Ctrl+F5 (the test cannot hold Ctrl: ask directly), then the state again after another reload.
    InterlockedExchange(&g_reloadAsked, 1);
    before = g_loadCount;
    HostFrame();
    if (g_loadCount != before + 1) { std::printf("FAIL no reload when asked\n"); ++fails; }
    for (int i = 0; i < 3; ++i) HostFrame();
    UnloadCore(true);
    who = 0;
    StateGet("who", &who, sizeof(who));
    if (who != 1) { std::printf("FAIL who lost over two reloads (%d)\n", who); ++fails; }
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_dir + "runtime\\core-*.dll").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) { std::printf("FAIL runtime copy left: %s\n", fd.cFileName); ++fails; FindClose(h); }
    std::printf(fails ? "SELFTEST FAILED\n" : "SELFTEST PASSED\n");
    return fails;
}
#endif

#include "host_vise.inl"   // hotcofvie.asi as a VISE plugin: its entry points (vise_plugin_init / shutdown)
