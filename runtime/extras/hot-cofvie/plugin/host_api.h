/* The interface between hotcofvie.asi (the host: a small plugin that stays loaded) and hotcofvie_core.dll (the
   menu and everything else, reloaded while the game runs).

   The host owns what must outlive a reload: the hook on the game's outfit native and the looks it records, the
   keyboard callback, the script fiber, and a small store the core keeps its state in across reloads. It loads a
   copy of hotcofvie_core.dll (so the file itself can be replaced), calls tick() on its script fiber every frame,
   and reloads the core when the file changes or on Ctrl+F5: shutdown(), FreeLibrary, load the new copy, init.

   Rules for the core: register nothing with VISE (no keyboard, HUD or script callbacks: they would outlive the
   DLL); start no threads that outlive shutdown(); keep state that must survive a reload in the
   host's store. Plain C types only across this boundary (host and core each have their own C runtime). */
#pragma once
#include <stdint.h>

#include <hcv/hcv.h>

#define WARDROBE_HOST_ABI 1u

typedef struct wardrobe_host {
    uint32_t abi;   /* WARDROBE_HOST_ABI */
    uint32_t size;  /* sizeof(wardrobe_host) */
    const hcv_api* api;
    uintptr_t image_base;  /* the mapped game image (build 1794606036) */
    const char* dir;       /* <game>\hcv\hotcofvie\ (ends with a backslash) */
    int hook_ok;           /* 1: the outfit native is hooked and looks are recorded */
    void (*log)(const char* text);  /* one line into hotcofvie.log */
    /* The next key event from the game window (Ctrl+F5 is the host's), 1 if there was one. */
    int (*pop_key)(uint32_t* vk, int* down);
    /* A ped's look: game = 1 for the last one the game put on it, 0 for what it wears now (the game's or the
       core's last). Returns how many items there are (may be more than max; 0 if none is known). */
    int (*get_look)(uint64_t lo, uint64_t hi, int game, uint64_t* items, int max);
    void (*set_look)(uint64_t lo, uint64_t hi, const uint64_t* items, int count);
    /* Bytes kept under a name across reloads: get returns the stored size (0 if none), copying up to size. */
    int (*state_get)(const char* name, void* data, int size);
    void (*state_set)(const char* name, const void* data, int size);
    /* (2026-12-14, appended: a core checks `size` before it reads these) The game's pose pass, hooked by the host
       through VISE's register_hook (pose_hook_ok 0: not hooked: an older VISE, another build of the game). A core
       gives one function with set_pose_after; the host calls it right after the game's own pass, for EVERY skeleton,
       on the game's worker threads, several at once: it must be tiny, call no natives, take no locks and never wait.
       set_pose_after(NULL) takes it out and returns only when no thread is inside it any more; the host does that
       itself before it unloads a core. */
    int pose_hook_ok;
    void (*set_pose_after)(void (*fn)(void* state, void* frame, void* records));
    /* (1.3.4, appended; a core checks `size` and each pointer) The phone pages drawn by the game (core_rphone.inl):
       rphone_hook(1) puts the host's hook on the game's UI scene reader (parRbfReader's constructor) through VISE's
       register_hook, rphone_hook(0) takes it out (a VISE status, 0 = done). rphone_arm(mode, scene, len, screen,
       shots): mode 0 off (the hook passes everything on), 3 on; a scene given (at most 4096 bytes, copied) is swapped
       in for ONE read of the screen named `screen` within 3 s of arming (`shots` is ignored: one); none: nothing armed.
       rphone_state writes one line of what the hook saw. gameui: VISE's game UI table (vise_gameui_api_v1) once the
       host has it, else NULL; vise_scripts: VISE's scripts folder (ends with a backslash). */
    int (*rphone_hook)(int on);
    void (*rphone_arm)(int mode, const unsigned char* scene, int len, const char* screen, int shots);
    int (*rphone_state)(char* out, int max);
    const void* (*gameui)(uint32_t* size);
    const char* (*vise_scripts)(void);
    /* rphone_root: op 1 asks for the host's UI data-model root "HcvPhonePage" (registered at the next scene read the
       hook sees; the host is then pinned until the game ends), op 2 sets its page key (0 keeps it) and its Back flag
       (-1 keeps it) and tells the UI, op 3 says its state (2 registered, 1 asked, 3 registering, 0 not asked, -1
       refused by a check, -2 a call faulted). rphone_transition: the cellphone app's transition by hash (1 accepted,
       0 refused, -1 not this build, -2 faulted). */
    int (*rphone_root)(int op, uint64_t key, int flag);
    int (*rphone_transition)(uint32_t transition);
} wardrobe_host;

#define WARDROBE_CORE_ABI 1u

typedef struct wardrobe_core {
    uint32_t abi;   /* WARDROBE_CORE_ABI */
    uint32_t size;  /* sizeof(wardrobe_core) */
    void (*tick)(void);      /* once a frame on the host's script fiber; may wait (hcv script_wait) */
    void (*shutdown)(void);  /* before the DLL is unloaded: save state, release what it holds */
} wardrobe_core;

/* Exported by hotcofvie_core.dll. NULL if it cannot run (it logs why). */
typedef const wardrobe_core* (*wardrobe_core_init_fn)(const wardrobe_host* host);
