"""The battery: Hot CofVIe's in-game test. One game start covers everything the mod does.

  python -I tools/battery.py --runner <runner folder> [--game <game folder>] [--out <folder>] [options]

It drives the mod through cmd.txt (the mod folder's command file: taken while the game ticks, also behind other
windows) and reads the mod's own log. Every item waits for the log line that says the thing happened (no fixed
sleeps to guess with), says why when it did not, and keeps a picture of the game window for the contact sheet
(shots.html): a person looks those over once, for what no log line tells (a "?" for a letter, a pair in the air, a
camera in a wall). An item the game itself broke off (it calls the story partner away at home) is tried again.

  --attach        the game is already running in that runner: nothing is started or stopped (the daily way: run the
                  battery, fix what it found, let the core reload, run the failed items again with --only)
  --only a,b      only these items (see --list); --skip a,b: all but these
  --keep          start the game, and leave it running at the end (then --attach --only for what failed)
  --save <folder> a copy of the runner's saves folder (data\\<title>\\saves), made when the save was right: put back
                  before the game starts. The game saves by itself while it runs, so the save it continues drifts
                  (the story partner leaves; the next start finds them gone). Its battery.ini, when it has one, names
                  the places the battery plays in with that save (with --attach nothing is copied: only the places
                  are read):
                      home = x y z [heading]    beside the bed, in the story partner's home: the items with the
                                                story partner (a scene, the furniture scenes, the cuddle), first
                      open = x y z [heading]    open, level ground with people about (a plaza): every camera view
                                                and every position
                  (z: the floor's height there, the "ground" of the mod's `where`). The player is put there by the
                  mod's goto. A save starts where it was made: on a balcony or in a doorway the scenes play squeezed
                  between walls, with the cameras in them. Away from home the game puts the story partner back
                  within half a minute: the mod's `partner hold` keeps them (the battery holds them before leaving
                  home and gives them back at the end); with a mod that has no such command the open place's scenes
                  are played with someone from the street
  --open "x y z [heading]", --home "x y z [heading]"   those places, given here (they win over the save's file).
                  Without either the battery plays where the player stands
  --version X     the version the core must report (the release check gives the clone's)
  --selftest      the battery against a stand-in for the game (no game needed): its own script, checked in seconds

Results: <out>/battery.json, battery.md, shots.html, shots/. Exit code 0: every item passed; 1: one failed; 2: none
failed, but some could not run here (nobody near, no bed, no library: each says what it needs).
The game is never brought to the front, but for each key press its start screens want (then the window that was in
front gets the focus back), and it is stopped as a player stops it: Ctrl+C in its console, never killed.
"""
import argparse
import ctypes
import html
import json
import math
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from ctypes import wintypes

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUNNERS = ("vodka.exe", "larp.exe")
STORY = ("Lucia", "Jason")
REST = 21.0   # the mod leaves a pair just out of a scene alone for 20 s (moving them then froze the game)


class Miss(Exception):
    """An item's check did not hold (again: the game broke it off, worth another try)."""

    def __init__(self, why, again=False):
        Exception.__init__(self, why)
        self.again = again


class NotTried(Exception):
    """An item could not run here (nobody near, no bed): said, not counted as passed."""


class GameGone(Exception):
    """The game no longer takes commands."""


def say(s=""):
    print(s, flush=True)


def runner_exe(folder):
    """The runner in `folder`: (the folder its exe is in, the exe's name): vodka.exe, or larp.exe (a LarpCity folder:
    its bin\\); None when there is neither."""
    for d in (folder, os.path.join(folder, "bin")):
        for n in RUNNERS:
            if os.path.isfile(os.path.join(d, n)):
                return os.path.normpath(d), n
    return None


# ---------------------------------------------------------------- Windows: processes, the game window, its picture
if os.name == "nt":
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    gdi32 = ctypes.WinDLL("gdi32", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    for f, res, args in (
            (user32.GetDC, ctypes.c_void_p, [wintypes.HWND]),
            (user32.ReleaseDC, ctypes.c_int, [wintypes.HWND, ctypes.c_void_p]),
            (user32.PrintWindow, wintypes.BOOL, [wintypes.HWND, ctypes.c_void_p, wintypes.UINT]),
            (gdi32.CreateCompatibleDC, ctypes.c_void_p, [ctypes.c_void_p]),
            (gdi32.CreateCompatibleBitmap, ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]),
            (gdi32.SelectObject, ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_void_p]),
            (gdi32.DeleteObject, wintypes.BOOL, [ctypes.c_void_p]),
            (gdi32.DeleteDC, wintypes.BOOL, [ctypes.c_void_p]),
            (gdi32.SetStretchBltMode, ctypes.c_int, [ctypes.c_void_p, ctypes.c_int]),
            (gdi32.StretchBlt, wintypes.BOOL, [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                               ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                               wintypes.DWORD]),
            (gdi32.GetDIBits, ctypes.c_int, [ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT, wintypes.UINT,
                                             ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT]),
            (kernel32.OpenProcess, wintypes.HANDLE, [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]),
            (kernel32.CloseHandle, wintypes.BOOL, [wintypes.HANDLE]),
            (kernel32.CreateToolhelp32Snapshot, wintypes.HANDLE, [wintypes.DWORD, wintypes.DWORD])):
        f.restype, f.argtypes = res, args
else:
    user32 = gdi32 = kernel32 = None
VK_RETURN, VK_SPACE, VK_MENU = 0x0D, 0x20, 0x12


class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD), ("th32ProcessID", wintypes.DWORD),
                ("th32DefaultHeapID", ctypes.c_void_p), ("th32ModuleID", wintypes.DWORD), ("cntThreads", wintypes.DWORD),
                ("th32ParentProcessID", wintypes.DWORD), ("pcPriClassBase", wintypes.LONG), ("dwFlags", wintypes.DWORD),
                ("szExeFile", wintypes.WCHAR * 260)]


def game_pids(runner):
    """The runner processes (vodka.exe, larp.exe) started from `runner` (a folder)."""
    want = os.path.normcase(os.path.abspath(runner))
    out = []
    snap = kernel32.CreateToolhelp32Snapshot(2, 0)   # TH32CS_SNAPPROCESS
    e = PROCESSENTRY32W()
    e.dwSize = ctypes.sizeof(e)
    ok = kernel32.Process32FirstW(snap, ctypes.byref(e))
    while ok:
        if e.szExeFile.lower() in RUNNERS:
            h = kernel32.OpenProcess(0x1000, False, e.th32ProcessID)   # PROCESS_QUERY_LIMITED_INFORMATION
            if h:
                buf = ctypes.create_unicode_buffer(1024)
                n = wintypes.DWORD(1024)
                if kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n)) and \
                        os.path.normcase(buf.value).startswith(want):
                    out.append(e.th32ProcessID)
                kernel32.CloseHandle(h)
        ok = kernel32.Process32NextW(snap, ctypes.byref(e))
    kernel32.CloseHandle(snap)
    return out


def game_window(pid):
    """The game's window: the largest visible top-level window of process `pid` (the runner also makes small or hidden
    helper windows), or None."""
    found = []
    proto = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def each(hwnd, _l):
        p = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
        if p.value == pid and user32.IsWindowVisible(hwnd):
            r = wintypes.RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            area = (r.right - r.left) * (r.bottom - r.top)
            if area > 640 * 360:
                found.append((area, hwnd))
        return True
    user32.EnumWindows(proto(each), 0)
    return max(found)[1] if found else None


def focus(hwnd):
    # a key event first lets this process give another window the foreground
    user32.keybd_event(VK_MENU, 0, 0, 0)
    user32.keybd_event(VK_MENU, 0, 2, 0)
    user32.ShowWindow(hwnd, 9)  # SW_RESTORE
    user32.SetForegroundWindow(hwnd)


def press_in(hwnd, vk):
    """A key press into the game (its start screens want one; a key goes to the window in front), the game in front
    for that moment only: the window that was in front gets the focus back at once."""
    prev = user32.GetForegroundWindow()
    focus(hwnd)
    time.sleep(0.15)
    scan = user32.MapVirtualKeyW(vk, 0)
    user32.keybd_event(vk, scan, 0, 0)
    time.sleep(0.08)
    user32.keybd_event(vk, scan, 2, 0)
    time.sleep(0.1)
    if prev and prev != hwnd:
        focus(prev)


def ctrl_c(pid):
    """Ctrl+C into the console process `pid` runs in, as a player stops the game: from a helper (it must leave this
    console to join that one)."""
    subprocess.run([sys.executable, "-I", os.path.abspath(__file__), "_ctrlc", str(pid)], timeout=30,
                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


def ctrl_c_helper(pid):
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.FreeConsole()
    if k.AttachConsole(pid):
        k.SetConsoleCtrlHandler(None, True)  # the helper itself ignores it
        k.GenerateConsoleCtrlEvent(0, 0)     # CTRL_C_EVENT: every process on the game's console
        time.sleep(1)


class BMIH(ctypes.Structure):
    _fields_ = [("biSize", wintypes.DWORD), ("biWidth", wintypes.LONG), ("biHeight", wintypes.LONG),
                ("biPlanes", wintypes.WORD), ("biBitCount", wintypes.WORD), ("biCompression", wintypes.DWORD),
                ("biSizeImage", wintypes.DWORD), ("biXPelsPerMeter", wintypes.LONG), ("biYPelsPerMeter", wintypes.LONG),
                ("biClrUsed", wintypes.DWORD), ("biClrImportant", wintypes.DWORD)]


class GUID(ctypes.Structure):
    _fields_ = [("a", wintypes.DWORD), ("b", wintypes.WORD), ("c", wintypes.WORD), ("d", ctypes.c_ubyte * 8)]


class EncoderParameter(ctypes.Structure):
    _fields_ = [("Guid", GUID), ("NumberOfValues", wintypes.ULONG), ("Type", wintypes.ULONG), ("Value", ctypes.c_void_p)]


class EncoderParameters(ctypes.Structure):
    _fields_ = [("Count", wintypes.UINT), ("Parameter", EncoderParameter * 1)]


class GdiplusStartupInput(ctypes.Structure):
    _fields_ = [("GdiplusVersion", ctypes.c_uint32), ("DebugEventCallback", ctypes.c_void_p),
                ("SuppressBackgroundThread", wintypes.BOOL), ("SuppressExternalCodecs", wintypes.BOOL)]


_gdip = None
JPEG = GUID(0x557CF401, 0x1A04, 0x11D3, (ctypes.c_ubyte * 8)(0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E))
QUALITY = GUID(0x1D5BE4B5, 0xFA4A, 0x452D, (ctypes.c_ubyte * 8)(0x9C, 0xDD, 0x5D, 0xB3, 0x51, 0x05, 0xE7, 0xEB))


def gdiplus():
    global _gdip
    if _gdip is None:
        _gdip = ctypes.WinDLL("gdiplus")
        _gdip.GdipCreateBitmapFromHBITMAP.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
        _gdip.GdipSaveImageToFile.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR, ctypes.POINTER(GUID), ctypes.c_void_p]
        _gdip.GdipDisposeImage.argtypes = [ctypes.c_void_p]
        P = ctypes.POINTER(ctypes.c_void_p)
        _gdip.GdipCreateBitmapFromScan0.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_void_p, P]
        _gdip.GdipGetImageGraphicsContext.argtypes = [ctypes.c_void_p, P]
        _gdip.GdipGraphicsClear.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
        _gdip.GdipSetInterpolationMode.argtypes = [ctypes.c_void_p, ctypes.c_int]
        _gdip.GdipLoadImageFromFile.argtypes = [wintypes.LPCWSTR, P]
        _gdip.GdipDrawImageRectI.argtypes = [ctypes.c_void_p, ctypes.c_void_p] + [ctypes.c_int] * 4
        _gdip.GdipGetDC.argtypes = [ctypes.c_void_p, P]
        _gdip.GdipReleaseDC.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
        _gdip.GdipDeleteGraphics.argtypes = [ctypes.c_void_p]
        gdi32.SetBkMode.argtypes = [ctypes.c_void_p, ctypes.c_int]
        gdi32.SetTextColor.argtypes = [ctypes.c_void_p, wintypes.DWORD]
        gdi32.TextOutW.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, wintypes.LPCWSTR, ctypes.c_int]
        token = ctypes.c_size_t()
        _gdip.GdiplusStartup(ctypes.byref(token), ctypes.byref(GdiplusStartupInput(1, None, False, False)), None)
    return _gdip


def capture(hwnd, path, width=1280):
    """The game window's own picture into `path` (a JPEG, `width` across): PrintWindow with PW_RENDERFULLCONTENT, the
    compositor's rendering of that one window, also while other windows cover it; never the screen. Returns its
    (width, height, mean brightness 0..255, spread of brightness), or None when the window gave no picture."""
    r = wintypes.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(r))
    w, h = r.right, r.bottom
    if w < 64 or h < 64:
        return None
    sw = min(width, w)
    sh = max(1, h * sw // w)
    hdc = user32.GetDC(hwnd)
    mem, small = gdi32.CreateCompatibleDC(hdc), gdi32.CreateCompatibleDC(hdc)
    bmp, sbmp = gdi32.CreateCompatibleBitmap(hdc, w, h), gdi32.CreateCompatibleBitmap(hdc, sw, sh)
    old, sold = gdi32.SelectObject(mem, bmp), gdi32.SelectObject(small, sbmp)
    try:
        if not user32.PrintWindow(hwnd, mem, 3):   # PW_CLIENTONLY | PW_RENDERFULLCONTENT
            return None
        gdi32.SetStretchBltMode(small, 4)          # HALFTONE
        gdi32.StretchBlt(small, 0, 0, sw, sh, mem, 0, 0, w, h, 0x00CC0020)
        bi = BMIH(ctypes.sizeof(BMIH), sw, -sh, 1, 32, 0, 0, 0, 0, 0, 0)
        buf = ctypes.create_string_buffer(sw * sh * 4)
        gdi32.SelectObject(small, sold)            # GetDIBits wants the bitmap out of any DC
        gdi32.GetDIBits(hdc, sbmp, 0, sh, buf, ctypes.byref(bi), 0)
        px = buf.raw
        lum = [(px[i] * 29 + px[i + 1] * 150 + px[i + 2] * 77) >> 8 for i in range(0, len(px) - 4, 4 * 211)]
        mean = sum(lum) / len(lum)
        spread = (sum((v - mean) ** 2 for v in lum) / len(lum)) ** 0.5
        g = gdiplus()
        img = ctypes.c_void_p()
        if g.GdipCreateBitmapFromHBITMAP(sbmp, None, ctypes.byref(img)) != 0:
            return None
        ok = save_jpeg(img, path)
        g.GdipDisposeImage(img)
        return (sw, sh, mean, spread) if ok else None
    finally:
        gdi32.SelectObject(mem, old)
        gdi32.DeleteObject(bmp)
        gdi32.DeleteObject(sbmp)
        gdi32.DeleteDC(mem)
        gdi32.DeleteDC(small)
        user32.ReleaseDC(hwnd, hdc)


def save_jpeg(image, path, quality=85):
    q = ctypes.c_ulong(quality)
    ep = EncoderParameters(1, (EncoderParameter * 1)(EncoderParameter(QUALITY, 1, 4, ctypes.cast(ctypes.byref(q), ctypes.c_void_p))))
    return gdiplus().GdipSaveImageToFile(image, path, ctypes.byref(JPEG), ctypes.byref(ep)) == 0


def contact_sheets(out, shots, cols=3, rows=3, w=640, h=360):
    """sheet_1.jpg ...: the pictures nine to an image, each under its name, for a look-over at a glance (a person's,
    or a Claude session's). `shots`: [(name, file)]. Returns the sheets' file names."""
    for n in [f for f in os.listdir(out) if re.match(r"sheet_\d+\.jpg$", f)]:
        os.remove(os.path.join(out, n))
    if os.name != "nt" or not shots:
        return []
    g, made, bar = gdiplus(), [], 24
    for n in range(0, len(shots), cols * rows):
        part = shots[n:n + cols * rows]
        used = (len(part) + cols - 1) // cols
        bmp, gr, hdc = ctypes.c_void_p(), ctypes.c_void_p(), ctypes.c_void_p()
        if g.GdipCreateBitmapFromScan0(w * cols, (h + bar) * used, 0, 0x21808, None, ctypes.byref(bmp)) != 0:   # 24 bit RGB
            break
        g.GdipGetImageGraphicsContext(bmp, ctypes.byref(gr))
        g.GdipGraphicsClear(gr, 0xFF16181C)
        g.GdipSetInterpolationMode(gr, 7)   # high quality bicubic
        for i, (_name, path) in enumerate(part):
            img = ctypes.c_void_p()
            if g.GdipLoadImageFromFile(path, ctypes.byref(img)) == 0:
                g.GdipDrawImageRectI(gr, img, (i % cols) * w, (i // cols) * (h + bar) + bar, w, h)
                g.GdipDisposeImage(img)
        if g.GdipGetDC(gr, ctypes.byref(hdc)) == 0:
            gdi32.SetBkMode(hdc, 1)
            gdi32.SetTextColor(hdc, 0x00FFFFFF)
            for i, (name, _path) in enumerate(part):
                gdi32.TextOutW(hdc, (i % cols) * w + 6, (i // cols) * (h + bar) + 4, name, len(name))
            g.GdipReleaseDC(gr, hdc)
        g.GdipDeleteGraphics(gr)
        name = "sheet_%d.jpg" % (n // (cols * rows) + 1)
        if save_jpeg(bmp, os.path.join(out, name), 82):
            made.append(name)
        g.GdipDisposeImage(bmp)
    return made


# ---------------------------------------------------------------- the game, as the battery sees it
STAMP = re.compile(r"^\[[0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3}\] ")   # the log's time, [HH:MM:SS.mmm]


def runner_switches(cache=None, environ=None):
    """The runner's own switches (LARP_*) a game started here gets, and the names left out: ([(name, value)], [name]).
    --cache's folder (LARP_CACHE_DIR; a fresh LarpCity otherwise builds its own shader cache, about 10 GB, on the first
    start), and every other LARP_* variable of this script's environment: started through Explorer, the game inherits
    nothing from here (LARP_D3D12_DRED=hw, the runner's GPU crash details, never reached it). A value a .cmd's `set`
    cannot carry is left out."""
    environ = os.environ if environ is None else environ
    given, left = ([("LARP_CACHE_DIR", cache)] if cache else []), []
    for name in sorted(environ):
        if name.startswith("LARP_") and name != "LARP_CACHE_DIR":
            if re.search(r'["%\r\n&|<>^]', environ[name]):
                left.append(name)
            else:
                given.append((name, environ[name]))
    return given, left


def host_abi(g):
    """The VISE plugin ABI in the mod's log's last host line ("(host) loaded in VISE (ABI x.y)": once a game start),
    or None."""
    abi = None
    for _at, line in g.lines(0):
        m = re.search(r"\(host\) loaded in VISE \(ABI (\d+\.\d+)\)", line)
        if m:
            abi = m.group(1)
    return abi


def ran_with(facts):
    """What the game ran with, for a report's header: the VISE plugin ABI the mod's host saw (hotcofvie.log), and the
    runner switches (LARP_*) the battery gave the game it started, names only."""
    sw = facts.get("switches")
    if sw is None:
        given = "not known (the battery attached to a game it did not start)"
    else:
        given = ", ".join(sw.get("given") or []) or "none"
        if sw.get("left"):
            given += " (left out, a value a .cmd cannot carry: %s)" % ", ".join(sw["left"])
    return "the game ran with VISE plugin ABI %s (as the mod's host saw it); runner switches given to it: %s" % (
        facts.get("vise_abi") or "not seen", given)


class Game:
    """The mod in a runner folder: its command file, its log, the game's window."""

    def __init__(self, runner, exe):
        self.runner, self.exe = runner, exe
        self.mod = os.path.join(runner, "plugins", "hotcofvie")
        self.log = os.path.join(self.mod, "hotcofvie.log")
        self.hwnd = None
        self.speed = 1.0   # the selftest's stand-in answers at once: its waits are shortened
        self.switches = None   # start(): {"given": [names], "left": [names]} (None: not started here)
        self.stderr = None     # start(): the file the runner's own lines (its stderr) go to

    def size(self):
        return os.path.getsize(self.log) if os.path.isfile(self.log) else 0

    def lines(self, start):
        """The log's whole lines from byte `start`: [(the byte after the line, its text without the time)]."""
        if not os.path.isfile(self.log):
            return []
        with open(self.log, "rb") as f:
            f.seek(start)
            data = f.read()
        out, at = [], start
        for raw in data.split(b"\n")[:-1]:   # the last piece is a line still being written (or empty)
            at += len(raw) + 1
            out.append((at, STAMP.sub("", raw.decode("utf-8", "replace").rstrip("\r"))))
        return out

    def send(self, *commands, timeout=40):
        """Commands for the mod: taken when the game ticks (every 250 ms), also behind other windows."""
        cmd, tmp = os.path.join(self.mod, "cmd.txt"), os.path.join(self.mod, "cmd.tmp")
        end = time.time() + timeout
        while os.path.exists(cmd):
            if time.time() > end:
                raise GameGone("the game does not take commands (paused, loading, or gone): %s" % cmd)
            time.sleep(0.1)
        with open(tmp, "w", encoding="utf-8") as f:
            f.write("\n".join(commands) + "\n")
        os.replace(tmp, cmd)
        while os.path.exists(cmd):
            if time.time() > end:
                raise GameGone("the game did not take: %s" % "; ".join(commands))
            time.sleep(0.05)

    def sleep(self, seconds):
        time.sleep(seconds * self.speed)

    def window(self):
        if self.hwnd and user32.IsWindow(self.hwnd):
            return self.hwnd
        pids = game_pids(self.runner)
        self.hwnd = game_window(pids[0]) if pids else None
        return self.hwnd

    def picture(self, path):
        hwnd = self.window()
        return capture(hwnd, path) if hwnd else None

    def start(self, game, work, cache=None, version=None):
        """Starts the runner (vodka.exe run <game exe> --execute -- -skipToIIS, in a console of its own, through
        Windows Explorer: the game is then no child of this script, and only ever stopped by Ctrl+C in its own
        console), presses Enter / Space through the start screens until the mod has loaded in the world.
        -skipToIIS is the title's own argument (after `--`): no intro video, as the runners' launchers start it.
        The runner's own lines (its log is its stderr: the GPU crash details' "DRED on", what it said before a
        crash) go to <work>\\vodka-stderr-<time>.log (self.stderr): `cmd /c` runs it in the new console (a batch
        file there would ask "Terminate batch job?" after the Ctrl+C)."""
        started, at = time.time(), self.size()
        starter = os.path.join(work, "start_game.cmd")
        with open(starter, "w", encoding="utf-8") as f:
            # The runner's own switches (runner_switches: --cache's folder, the LARP_* variables of this script's
            # environment). `start` opens the runner in its own console and the .cmd ends at once.
            given, left = runner_switches(cache)
            if self.exe.lower() == "larp.exe":
                # LarpCity's own launcher (bin\launch.ps1) names its data and cache folders; larp.exe started bare
                # uses %LOCALAPPDATA%\larp instead: a new profile (the first-run legal screens, a new game without
                # the save put back) and a shader cache of its own (seen 2026-12-15)
                home, names = os.path.dirname(self.runner), [n for n, _v in given]
                for name, sub in (("LARP_DATA_DIR", "data"), ("LARP_CACHE_DIR", "cache")):
                    if name not in names and os.path.isdir(os.path.join(home, sub)):
                        given.append((name, os.path.join(home, sub)))
            self.switches = {"given": [n for n, _v in given], "left": left}
            env = "".join('set "%s=%s"\r\n' % nv for nv in given)
            self.stderr = os.path.join(work, "vodka-stderr-%s.log" % time.strftime("%Y%m%d-%H%M%S"))
            f.write('@echo off\r\n%sstart "Hot CofVIe battery" /d "%s" cmd /c ""%s" run "%s" --execute -- -skipToIIS 2> "%s""\r\n'
                    % (env, self.runner, os.path.join(self.runner, self.exe), os.path.join(game, "game_scarlett_master.exe"),
                       self.stderr))
        prev = user32.GetForegroundWindow()
        subprocess.Popen(["explorer.exe", starter])
        time.sleep(3)
        if prev:
            focus(prev)   # the game's new console takes the focus: back to the window that had it
        want = re.compile(r"Hot CofVIe %s loaded \(build" % (re.escape(version) if version else r"\S+"))
        presses = 0
        # 8 minutes, or HOTCOFVIE_START_LIMIT seconds: a runner's first start after an update can build its shaders
        # for much longer (the owner, 2026-12-15: a full shader build on the latest vodka, however long it takes)
        try:
            limit = float(os.environ.get("HOTCOFVIE_START_LIMIT") or 480)
        except ValueError:
            limit = 480.0
        while time.time() - started < limit:
            time.sleep(3)
            if not self.window():
                continue
            if any(want.search(l) for _a, l in self.lines(at)):
                return time.time() - started, presses
            press_in(self.hwnd, VK_RETURN if presses % 2 == 0 else VK_SPACE)
            presses += 1
        raise GameGone("the mod did not load in the world within %d minutes (%d key presses): look at the game"
                       % (round(limit / 60), presses))

    def stop(self):
        """Ctrl+C in the game's console, as a player stops it (never killed). True when it went."""
        for pid in game_pids(self.runner):
            ctrl_c(pid)
        for _ in range(60):
            if not game_pids(self.runner):
                return True
            time.sleep(2)
        return False


# ---------------------------------------------------------------- one run of the battery
class Run:
    def __init__(self, game, out, version=None, attached=False, places=None):
        self.g, self.out = game, out
        self.version, self.attached = version, attached
        self.places = dict(places or {})   # {"open": "x y z [heading]", "home": ...}: where the items play
        self.at = None                     # the place the player was last put at
        self.person = None                 # the person from the street the open place's scenes are played with
        self.left = set()                  # people from the street whose scene the game broke off: not picked again
        self.hold = None                   # True: the story partner is held with the mod's `partner hold` (ours to
                                           # give back); False: this mod cannot (or the partner is not there)
        self.shots = os.path.join(out, "shots")
        os.makedirs(self.shots, exist_ok=True)
        self.cur = game.size()       # where the next wait reads the log from
        self.began = self.cur        # where this run's log starts
        self.item = None             # the item running: {"id", "shots": [], "notes": []}
        self.scene_end = 0.0         # when the last scene or cuddle ended (REST)
        self.facts = {}              # what the preflight found
        self.options = {}            # hotcoffee_options.ini as it was (put back at the end)
        self.results = []

    # -- commands and the log
    def cmd(self, *commands):
        self.g.send(*commands)

    def mark(self):
        self.cur = self.g.size()
        return self.cur

    def wait(self, pattern, seconds=10, bad=None, since=None):
        """The first log line from here on that matches `pattern`; the read position moves past it. A line matching
        `bad` first, or none in time, is a Miss."""
        pat = re.compile(pattern)
        badp = re.compile(bad) if bad else None
        start = self.cur if since is None else since
        end = time.time() + seconds * max(self.g.speed, 0.2)
        while True:
            for at, line in self.g.lines(start):
                if badp and badp.search(line):
                    self.cur = at
                    raise Miss(line)
                m = pat.search(line)
                if m:
                    self.cur = at
                    return m
            if time.time() > end:
                raise Miss("no \"%s\" in the log within %d s; the last lines: %s"
                           % (pattern, seconds, " | ".join(self.tail(start, 4)) or "(none)"))
            time.sleep(0.1)

    def seen(self, pattern, since):
        pat = re.compile(pattern)
        return [m for m in (pat.search(l) for _a, l in self.g.lines(since)) if m]

    def tail(self, since, n):
        quiet = re.compile(r"^(animpatch: layer|Animation patched|aim: |voice: |camera: scene shot|anim: dictionary)")
        return [l for _a, l in self.g.lines(since) if not quiet.search(l)][-n:]

    def ask(self, command, pattern, seconds=6):
        """A command, and the log line that answers it."""
        m = self.mark()
        self.cmd(command)
        return self.wait(pattern, seconds, since=m)

    def note(self, text):
        self.item["notes"].append(text)

    def shot(self, tag, look):
        """A picture of the game window for the contact sheet, with what to look for in it."""
        name = "%s_%s.jpg" % (self.item["id"], re.sub(r"[^a-z0-9]+", "-", tag.lower()).strip("-"))
        got = self.g.picture(os.path.join(self.shots, name))
        if not got:
            self.note("no picture (%s): the game window gave none" % tag)
            return
        w, h, mean, spread = got
        entry = {"file": name, "tag": tag, "look": look, "mean": round(mean, 1), "spread": round(spread, 1)}
        self.item["shots"].append(entry)
        if spread < 4.0:
            raise Miss("the picture \"%s\" is one flat colour (brightness %.0f, spread %.1f): a black or frozen screen"
                       % (tag, mean, spread))

    # -- scenes
    def rest(self):
        """Not before REST seconds after the last scene: for what moves the pair (furniture, a cuddle, a bring)."""
        left = self.scene_end + REST * self.g.speed - time.time()
        if left > 0:
            time.sleep(left)

    def ended(self):
        self.scene_end = time.time()

    BAD_START = r"Hot coffee: (no pair in the library.*|the scene has no beats|the pair did not start)"

    def start_scene(self, idx, where=0, cinema=0):
        """`hotcoffee idx` as the menu starts it; returns the log position before it. Waits out the mod's own "your
        partner just got up" refusal."""
        if where:
            self.rest()
        for _ in range(4):
            m = self.mark()
            self.cmd("cinema %d" % cinema, "hcwhere %d" % where, "hotcoffee %d" % idx)
            got = self.wait(r"hotcoffee: (.+) started \(\d+ beats|not started \((\d+) s to go\)|" + self.BAD_START, 40, since=m)
            if got.group(1):
                return m
            if got.group(2):
                self.g.sleep(int(got.group(2)) + 1)
                continue
            why = got.group(0)
            none = self.seen(r"^Together: (?!.* · )(.*)", m)
            raise Miss(why + (" (%s)" % none[-1].group(1) if none else ""))
        raise Miss("the partner stayed \"just out of the last scene\" four times")

    def stop_scene(self, command="hcstop"):
        m = self.mark()
        self.cmd(command)
        got = self.wait(r"hotcoffee: ended \((.*?)\)", 15, since=m)
        self.ended()
        return got.group(1)

    def broken_off(self, since):
        """The reason, when the game (not the battery) ended the scene since `since`."""
        got = self.seen(r"hotcoffee: ended \((?!stopped|finished)(.*?)\)", since)
        if got:
            self.ended()
            return got[-1].group(1)
        return None

    def patches_whole(self, since, what):
        parts = self.seen(r"animpatch: (\d+) of (\d+) layer\(s\)", since)
        if not parts:
            raise Miss("%s: no animation patch was applied" % what)
        short = [m.group(0) for m in parts if m.group(1) != m.group(2)]
        if short:
            raise Miss("%s: a scene patch went in only partly: %s" % (what, short[0]))

    def partner_name(self):
        return self.facts.get("partner")

    def positions(self):
        """Where the two story characters are now (the mod's `pos`): ({name: (x, y, z)}, the player's name or None)."""
        m = self.mark()
        self.cmd("pos")
        self.wait(r"pos: Jason ", 8, since=m)
        self.g.sleep(0.3)
        at, player = {}, None
        for got in self.seen(r"pos: (Lucia|Jason) (?:at ([-\d.]+) ([-\d.]+) ([-\d.]+) facing [-\d.]+( \(player\))?|not found)", m):
            if got.group(2):
                at[got.group(1)] = tuple(float(got.group(i)) for i in (2, 3, 4))
                if got.group(5):
                    player = got.group(1)
        return at, player

    def locate(self):
        """Where the two story characters are now (the mod's `pos`): the facts the partner items go by."""
        at, player = self.positions()
        if not player:
            raise Miss("the player is neither Lucia nor Jason here (pos: %s)" % (at or "nobody found"))
        other = STORY[1 - STORY.index(player)]
        was = self.facts.get("partner_m")
        self.facts.update(player=player, partner=other, partner_near=False, partner_m=None)
        if other in at:
            d = sum((a - b) ** 2 for a, b in zip(at[player], at[other])) ** 0.5
            self.facts["partner_m"] = round(d, 1)
            self.facts["partner_near"] = d <= 14.0
        if not self.facts["partner_near"]:
            where = "is not in the world here" if other not in at else "is %.0f m away" % self.facts["partner_m"]
            self.facts["partner_why"] = "%s %s (a scene takes someone within 15 m)%s" % (
                other, where, ": the game took them off since the battery began (they were %.1f m away); start the game "
                "again for this item" % was if was is not None and was <= 14.0 else ": use a save with both together at home")
        return at

    def fetch_partner(self):
        """The story partner put in front of the player again, as a player does it (the menu's Select a ped, then
        Bring). At home the game walks them off once a scene has let them go. False when they are out of reach."""
        name, pick = self.facts["partner"], r"^Selected (.+?) \(|^Select: (nobody.*)"
        m = self.mark()
        self.cmd("select nearest")
        got = self.wait(pick, 8, since=m)
        for _ in range(10):
            if got.group(2):
                return False
            if got.group(1).startswith(name):
                break
            m = self.mark()
            self.cmd("select next")
            got = self.wait(pick, 8, since=m)
        else:
            self.cmd("select clear")
            return False
        try:
            for _ in range(3):
                m = self.mark()
                self.cmd("select bring")
                got = self.wait(r"^The selected ped is in front of you|^Bring: .*?(?:: in (\d+) s)?$", 8, since=m)
                if got.group(0).startswith("The selected"):
                    self.g.sleep(1.0)
                    return True
                if not got.group(1):
                    return False
                self.g.sleep(int(got.group(1)) + 1)   # the mod's own wait after a scene
            return False
        finally:
            self.cmd("select clear")

    def bring_partner(self):
        """The story partner put in front of the player from any distance (the mod's `bring`: what the pairs' Together
        does). Only for a partner `pos` has just found in the world: with none the mod would take the nearest person."""
        self.cmd("select clear")
        for _ in range(3):
            m = self.mark()
            self.cmd("bring 1.2")
            got = self.wait(r"^bring: ped to |^Together: .*?(?:: in (\d+) s)?$", 8, since=m)
            if got.group(0).startswith("bring:"):
                self.g.sleep(1.5)
                return True
            if not got.group(1):
                return False
            self.g.sleep(int(got.group(1)) + 1)   # the mod's own wait after a scene
        return False

    FAR = 1000.0   # farther off than this the game has put the partner away (it parks them kilometres off)
    TAKEN = 0.9    # someone this near a place stands on it (go: the player is put BESIDE m away)
    BESIDE = 1.5

    def need_partner(self):
        """The story partner near (a scene takes someone within 15 m), fetched when the game has walked them off: as a
        player would while they are in reach of the menu's Select a ped, else with the mod's `bring`. Nobody else stays
        selected: a ped an item before left selected would be the partner instead."""
        if not self.person:
            self.cmd("select clear")
        self.locate()
        d = self.facts.get("partner_m")
        if not self.facts["partner_near"] and d is not None and d <= self.FAR:
            self.rest()   # nobody just out of a scene is moved
            if d <= 35.0 and self.fetch_partner():
                how = "Select a ped, Bring"
            elif self.bring_partner():
                how = "the mod's bring"
            else:
                how = None
            if how:
                self.item["notes"].append("%s (held: partner hold) brought here from %.0f m off" % (self.facts["partner"], d)
                                          if self.hold else
                                          "%s had walked %.0f m off: brought back (%s)" % (self.facts["partner"], d, how))
                self.facts["partner_m"] = None   # (not "the game took them off": they are back)
                self.locate()
        if not self.facts.get("partner_near"):
            raise NotTried(self.facts["partner_why"])

    def go(self, name):
        """The player at one of the run's places (the save's battery.ini, --open, --home). Nothing when the run has
        no such place, or the player is there already. Away from home the game puts the story partner back there
        within half a minute, out of a scene too (2026-12-13: brought to a plaza 65 m from home, taken back 22 s
        and 31 s later, then put away for good). So before leaving for the open place the partner is held with the
        mod's `partner hold` (the game's scripts then leave them be: the items there bring them over and play with
        them); with a mod that has no such command the scenes there are played with someone from the street
        (open_partner)."""
        spot = self.places.get(name)
        if not spot or self.at == name:
            return
        if name == "open":
            self.hold_partner()
        if self.ask("hcstate", r"hcstate: on (\d)").group(1) == "1":
            self.stop_scene()
        self.rest()   # nobody just out of a scene is moved
        xyz = spot.split()
        # someone standing on the place (the held story partner, left there by the items before): the player is put
        # 1.5 m beside it, away from them, not into them (the apps and tidy pictures showed two bodies in one spot)
        beside = ""
        at, player = self.positions()
        x0, y0 = float(xyz[0]), float(xyz[1])
        for who, (hx, hy, _hz) in sorted(at.items()):
            d = ((hx - x0) ** 2 + (hy - y0) ** 2) ** 0.5
            if who != player and d < self.TAKEN:
                if d > 0.1:
                    ux, uy = (x0 - hx) / d, (y0 - hy) / d
                else:   # right on it: to the place's right (its heading; the game's forward is (-sin h, cos h))
                    h = math.radians(float(xyz[3])) if len(xyz) > 3 else 0.0
                    ux, uy = math.cos(h), math.sin(h)
                xyz = ["%.2f" % (x0 + self.BESIDE * ux), "%.2f" % (y0 + self.BESIDE * uy)] + xyz[2:]
                beside = " (%.1f m beside it: %s stood %.1f m from it)" % (self.BESIDE, who, d)
                break
        self.cmd("select clear")
        self.person = None
        got = self.ask("goto " + " ".join(xyz), r"goto: (the player from|not now).*")
        if "not now" in got.group(0):
            raise Miss(got.group(0))
        self.at = None
        self.g.sleep(3)   # the place loads round the player, the player comes to stand
        w = self.ask("where", r"where: player ([-\d.]+) ([-\d.]+) ([-\d.]+) \(ground (\? )?([-\d.]+)")
        x, y, z, g = (float(w.group(i)) for i in (1, 2, 3, 5))
        off = ((x - float(xyz[0])) ** 2 + (y - float(xyz[1])) ** 2) ** 0.5
        if w.group(4) or off > 3.0 or not 0.5 <= z - g <= 1.6:
            raise Miss("the %s place (%s): the player is not standing there (at %.2f %.2f %.2f, %s): give the floor's "
                       "height as z, at a spot with room to stand" % (name, spot, x, y, z,
                                                                    "no floor found under them" if w.group(4) else "floor %.2f" % g))
        self.at = name
        self.item["notes"].append("the player put at the %s place (%s)%s" % (name, " ".join(xyz[:3]), beside))

    def hold_partner(self, when=""):
        """The story partner held with the mod's `partner hold` (the game's own follow mode's way, a level weaker):
        no script walks them off or puts them back home while it holds. False when this mod has no such command,
        or there is nobody to hold. `when`: said in the note ("from the scene item on")."""
        if self.hold:
            return True
        m = self.mark()
        self.cmd("partner hold 1")
        got = self.wait(r"^partner: (held|not held|no other story character)(.*)|^unknown command: partner", 8, since=m)
        self.hold = got.group(1) == "held"
        self.item["notes"].append("the story partner held%s (%s)" % (" " + when if when else "", got.group(0)) if self.hold else
                                  "the story partner not held: %s" % (got.group(0) if got.group(1) else
                                                                     "this mod has no `partner hold` command"))
        return self.hold

    def release_partner(self):
        """A partner this run holds is given back to the game's scripts."""
        if not self.hold:
            return
        m = self.mark()
        self.cmd("partner hold 0")
        got = self.wait(r"^partner: (released|nothing to release)(.*)", 8, since=m)
        self.hold = None
        self.item["notes"].append("the story partner given back to the game (%s)" % got.group(0))

    def pick_person(self):
        """Someone from the street selected (the people `select list` gives, within 40 m): a woman before a man, the
        nearer first, never a story character, never one whose scene the game broke off before (self.left). (1.3.4, the
        lead's X2) Never a made person: none of a named profile's model (people_models: the release check picked made
        Valeria, whom the made people's manager removed a moment later), none `select info` calls a mission entity (the
        scripts make theirs so), and none gone by `select info`: the next of the list then. Their name as the mod says it
        ("a woman, 6 m"), or None; self.picked is their handle."""
        m = self.mark()
        self.cmd("select list", "menustate")
        self.wait(r"menustate: open (\d)", 8, since=m)
        rows = [(g.group(4) != "female", float(g.group(3)), g.group(1), g.group(2), g.group(5)) for g in
                self.seen(r"^\s+([0-9A-F]{16}) ([0-9A-F]{16})\s+([\d.]+) m, .*?\b(male|female), model ([0-9A-F]{8})", m)]
        self.picked = None
        made = people_models()
        for _man, _d, lo, hi, model in sorted(rows):
            if (lo, hi) in self.left or model in made:
                continue
            m = self.mark()
            self.cmd("select id %s %s" % (lo, hi))
            got = self.wait(r"^Selected (.+?) \(by id\)|^select id: (no such ped)", 8, since=m)
            if not got.group(1) or got.group(1).startswith(STORY):
                continue
            info = self.ask("select info", r"select info: (nobody selected|.*?mission entity (\d))")
            if info.group(1) == "nobody selected" or info.group(2) == "1":   # gone at once, or one a script made
                self.left.add((lo, hi))
                continue
            self.picked = (lo, hi)
            return got.group(1)
        self.cmd("select clear")
        return None

    def open_partner(self):
        """Who the scenes where the pair stand are played with. At the open place: the story partner when the mod
        holds them there (hold_partner; need_partner brings them over), else someone from the street, selected
        (Select a ped) and kept for the items that follow; the scene's start brings them to the player. Elsewhere
        (a run without places): the story partner, as need_partner has it."""
        if self.at != "open" or self.hold:
            self.cmd("select clear")
            self.person = None
            self.need_partner()
            return self.partner_name()
        got = self.ask("select info", r"select info: (nobody selected|(.+?);)")
        if self.person and got.group(2) and not got.group(2).startswith(STORY):
            return self.person
        self.person = self.pick_person()
        if not self.person:
            raise NotTried("nobody from the street within 40 m of the open place to play the scenes with")
        self.item["notes"].append("with %s from the street (the story partner does not stay away from home, and is not held)"
                                  % self.person)
        return self.person

    # -- the scenes of the installed hotcoffee.ini and scene packs, as the mod numbers them: hotcoffee.ini's, then
    # each pack's (packs\<id>\scenes.ini, the ids [a-z0-9_] up to 32, in name order; the core's LoadHotCoffee)
    def scenes(self):
        out = []
        files = [(os.path.join(self.g.mod, "hotcoffee.ini"), None)]
        packs = os.path.join(self.g.mod, "packs")
        if os.path.isdir(packs):
            files += [(os.path.join(packs, n, "scenes.ini"), n) for n in sorted(os.listdir(packs))
                      if re.fullmatch(r"[a-z0-9_]{1,32}", n) and os.path.isfile(os.path.join(packs, n, "scenes.ini"))]
        for path, pack in files:
            inscene = False
            for line in open(path, encoding="utf-8", errors="replace"):
                line = line.strip()
                if line.startswith("[") and line.endswith("]"):
                    out.append({"name": line[1:-1], "floor": False, "edge": None, "pack": pack, "car": False, "car_model": None,
                                "wall": False})
                    inscene = True
                elif inscene and "=" in line and line[0] not in ";#":
                    k, v = (x.strip() for x in line.split("=", 1))
                    if k.lower() == "floor":
                        out[-1]["floor"] = v.lower() in ("on", "1", "yes", "true")
                    elif k.lower() == "wall":   # (1.3.4) plays at a wall only (the core finds one; none: refused)
                        out[-1]["wall"] = v.lower() in ("on", "1", "yes", "true")
                    elif k.lower() == "car":
                        # Order 25: plays only in a car (the positions leave it out); Order 30: `car = front <model>`, the
                        # same scene built for that car (a variant, not a row of the page)
                        words = v.split()
                        out[-1]["car"] = bool(words) and words[0].lower() == "front"
                        out[-1]["car_model"] = words[1].upper() if out[-1]["car"] and len(words) > 1 else None
                    elif k.lower() == "edge":
                        out[-1]["edge"] = tuple(round(float(x), 2) for x in v.split()[:2])
        for i, s in enumerate(out):
            s["index"] = i
            s["group"] = (s["car"], s["car_model"], s["floor"], s["edge"], s["wall"])   # a scene swaps to the next of its kind (HcSwapFits)
        return out

    def key_of(self, button, default):
        """The first key the runner's bindings.ini gives a pad button (the mod reads the same file), as a hex code."""
        names = {"shift": 0x10, "ctrl": 0x11, "enter": 0x0D, "space": 0x20, "backspace": 0x08, "tab": 0x09, "esc": 0x1B,
                 "up": 0x26, "down": 0x28, "left": 0x25, "right": 0x27}
        d = self.g.mod
        for _ in range(3):
            d = os.path.dirname(d)
            p = os.path.join(d, "bindings.ini")
            if os.path.isfile(p):
                for line in open(p, encoding="utf-8", errors="replace"):
                    if "=" in line and line.split("=", 1)[0].strip() == button:
                        for k in line.split("=", 1)[1].split(","):
                            k = k.strip().lower()
                            if len(k) == 1 and k.isalnum():
                                return "%02X" % ord(k.upper())
                            if k in names:
                                return "%02X" % names[k]
                break
        return default

    def menu_key(self):
        """The menu key setup wrote (keys.ini): (its name, its hex code)."""
        name = "F5"
        p = os.path.join(self.g.mod, "keys.ini")
        if os.path.isfile(p):
            m = re.search(r"(?mi)^\s*menu\s*=\s*F(\d+)\s*$", open(p, encoding="utf-8", errors="replace").read())
            if m and 1 <= int(m.group(1)) <= 12:
                name = "F" + m.group(1)
        return name, "%02X" % (0x70 + int(name[1:]) - 1)


# ---------------------------------------------------------------- the items
ITEMS = []


# (1.3.4, the lead's X2) The saved options the items depend on, whatever the runner's options file says (2026-12-16: a
# runner left with `hookers 0` from looks had the street item not tried). BASE_OPTIONS: every item's, set by the where
# item and put back by tidy as the file had them. ITEM_OPTIONS: an item's own, set by run_items before it and put back
# after it. Where and Cinematic need neither: every scene start sets them (Run.start_scene: `hcwhere`, `cinema`).
BASE_OPTIONS = {"three": "0", "furnitureanyone": "0", "hookersmap": "0", "fit": "0"}
ITEM_OPTIONS = {"street": {"hookers": "1"}, "wall": {"furnitureanyone": "1"}}


def item(id_, title, tries=1, place=None):
    """place: "open" or "home": where the item plays when the run has such a place (Run.go)."""
    def deco(fn):
        ITEMS.append({"id": id_, "title": title, "fn": fn, "tries": tries, "place": place})
        return fn
    return deco


_PEOPLE_MODELS = None


def people_models():
    """(1.3.4, X2) The 32-bit model keys (8 hex, as `select list` prints them) of the people data's named profiles
    (scripts/lib/hotcofvie_people.luau: `{ id = "valeria", ... model = "0x..." }`): someone of these is a person the
    scripts made (the apps', the meetups', the club's), never "someone from the street" for the person item. Not the
    hookers' and the levels' lists: those are the game's own street models (a passer-by has them too); a hooker the
    street made is a mission entity, which `select info` says. Empty when the file is not there."""
    global _PEOPLE_MODELS
    if _PEOPLE_MODELS is None:
        path = os.path.join(ROOT, "scripts", "lib", "hotcofvie_people.luau")
        try:
            text = open(path, encoding="utf-8", errors="replace").read()
        except OSError:
            text = ""
        _PEOPLE_MODELS = {m[-8:].upper() for m in re.findall(r'\{\s*id\s*=\s*"[^"]+"[^{}]*?model\s*=\s*"0x([0-9A-Fa-f]{16})"', text)}
    return _PEOPLE_MODELS


PHONE_ICONS = ("hotcofvie.png", "palmline.png", "market.png")   # (1.3.3) tools/make_phone_icons.py, setup installs them


@item("load", "VISE matched the game and loaded the mod; the core, its fonts and its files loaded")
def i_load(t):
    vlog = os.path.join(t.g.runner, "vise.log")   # VISE writes it anew at each start
    vise = open(vlog, encoding="utf-8", errors="replace").read() if os.path.isfile(vlog) else ""
    for what, pat in (("VISE matched the game (1.0.2.1)", r"matched target image: build='1\.0\.2\.1'"),
                      ("VISE loaded hotcofvie.asi", r"loaded plugin 'hotcofvie\.asi'"),
                      ("VISE loaded its Luau plugin (the fonts' folder)", r"loaded plugin 'vise-luau\.asi'")):
        if not re.search(pat, vise):
            raise Miss("vise.log: not seen: %s" % what)
    # the core's last start in the mod's log (this game's start, or its last reload)
    allof = t.g.lines(0)
    starts = [i for i, (_a, l) in enumerate(allof) if l.startswith("core loaded: Hot CofVIe ")]
    if not starts:
        raise Miss("the mod's log has no \"core loaded\" line")
    first = max([i for i, (_a, l) in enumerate(allof[:starts[-1] + 1]) if l.startswith("game image at ")] or [0])
    boot = [l for _a, l in allof[first:]]
    def has(pat):   # the last such line since the game started (a reload writes the core's lines again)
        return next((m for m in (re.search(pat, l) for l in reversed(boot)) if m), None)
    ver = has(r"core loaded: Hot CofVIe (\S+)")
    t.facts["version"] = ver.group(1)
    # the VISE plugin ABI the host was loaded with (its line comes before the game image's)
    abi = [m for m in (re.search(r"\(host\) loaded in VISE \(ABI (\d+\.\d+)\)", l) for _a, l in allof[:starts[-1] + 1]) if m]
    t.facts["vise_abi"] = abi[-1].group(1) if abi else None
    if t.version and ver.group(1) != t.version:
        raise Miss("the core says %s, not %s" % (ver.group(1), t.version))
    for what, pat in (("outfit tracking on", r"outfit tracking: on"),
                      ("the menu draws in its fonts", r"menu fonts: drawing in the loaded faces"),
                      ("the clothing catalogue", r"catalogue: [1-9]\d* clothing items"),
                      ("the furniture names (prop_names.tsv)", r"places: [1-9]\d* model names")):
        if not has(pat):
            raise Miss("the mod's log: not seen: %s" % what)
    n = has(r"hotcoffee\.ini: (\d+) scene\(s\)(.*)")
    mine = t.scenes()
    if not n or int(n.group(1)) != len(mine) or "left out" in n.group(2):
        raise Miss("hotcoffee.ini: the mod loaded %s, the file has %d scenes"
                   % (n.group(0) if n else "nothing", len(mine)))
    key = has(r"menu key: (F\d+)")
    if not key or key.group(1) != t.menu_key()[0]:
        raise Miss("the menu key: the mod says %s, keys.ini %s" % (key.group(1) if key else "nothing", t.menu_key()[0]))
    # (1.3.3) the phone tile's three icons, made by setup into the runner's scripts\hotcofvie\icons
    icons = os.path.join(t.g.runner, "scripts", "hotcofvie", "icons")
    missing = [n for n in PHONE_ICONS if not os.path.isfile(os.path.join(icons, n))]
    if missing:
        raise Miss("the phone tile's icons: not in %s: %s (setup makes them)" % (icons, ", ".join(missing)))
    packs = sorted({s["pack"] for s in mine if s["pack"]})
    from_packs = len([s for s in mine if s["pack"]])
    t.note("Hot CofVIe %s, %d scenes%s, menu key %s" % (ver.group(1), len(mine), " (%d from the pack(s) %s)" % (
        from_packs, ", ".join(packs)) if packs else "", key.group(1)))


@item("scripts", "the VISE Luau scripts: the bridge to the mod is up (\"scripts: bridge ready\"), `script selftest` answers, "
      "the wallet as it was")
def i_scripts(t):
    """The bridge (plugin/bridge_host.inl) and the scripts on it (scripts/hotcofvie.luau): the entry script says it is
    ready once at load (after the game has a wallet), and `script selftest` has it charge 1 and give it back and ask
    the core for the adults nearby. A mod without the bridge (no `script` command) leaves it "not tried"."""
    m = t.mark()
    t.cmd("script selftest")
    got = t.wait(r"script: sent|unknown command: script", 8, since=m)
    if got.group(0).startswith("unknown"):
        raise NotTried("this mod has no bridge to VISE scripts (no `script` command)")
    sel = t.wait(r"script selftest: bridge (\S+), money (ok|not confirmed) \((\S+) -> (\S+) -> (\S+)\), people (\d+), nearby (\S+)",
                 10, since=m)
    # the ready line: once at load, since the host started (it is not said again on a core reload)
    allof = [l for _a, l in t.g.lines(0)]
    start = max([i for i, l in enumerate(allof) if "hotcofvie.asi (host) loaded" in l or l.startswith("game image at ")] or [0])
    ready = next((l for l in reversed(allof[start:]) if "scripts: bridge ready" in l), None)
    if not ready:
        if any("bridge: off" in l for l in allof[start:]):
            raise Miss("the bridge is off: %s" % next(l for l in allof[start:] if "bridge: off" in l))
        raise Miss("no \"scripts: bridge ready\" line since the game started (are the scripts installed, and vise-luau.asi?)")
    if sel.group(1) != "ok":
        raise Miss("the selftest's bridge: %s" % sel.group(0))
    if sel.group(2) != "ok" or sel.group(3) != sel.group(5):
        raise Miss("the selftest's money: %s" % sel.group(0))
    t.note(re.sub(r"^.*?(scripts: )", r"\1", ready))
    t.note(sel.group(0))
    # (1.3.3) the phone tile's icons load in VISE (picture_load): one line each
    m = t.mark()
    t.cmd("script phone tiles")
    for n in PHONE_ICONS:
        got = t.wait(r"script phone tiles: picture %s: (\S+)" % re.escape(n), 10, since=m)
        if got.group(1) != "loaded,":
            raise Miss("the phone tile's icon %s did not load: %s" % (n, got.group(0)))
    t.note("the phone tile's three icons load")


@item("where", "who is where: the player, the other story character, people near (what the other items need)")
def i_where(t):
    t.options = {}
    p = os.path.join(t.g.mod, "hotcoffee_options.ini")
    if os.path.isfile(p):
        for line in open(p, encoding="utf-8", errors="replace"):
            if "=" in line and not line.startswith(";"):
                k, v = line.strip().split("=", 1)
                t.options[k.strip()] = v.strip()
    st = t.ask("hcstate", r"hcstate: on (\d)")
    if st.group(1) == "1":
        t.cmd("hcstop")
        t.g.sleep(1)
    at = t.locate()   # (where the save starts: each item that has a place moves the pair there itself, Run.go)
    player, other = t.facts["player"], t.facts["partner"]
    m = t.mark()
    t.cmd("select list", "menustate")
    t.wait(r"menustate: open (\d)", 8, since=m)
    people = t.seen(r"^\s+[0-9A-F]{16} [0-9A-F]{16}\s+([\d.]+) m", m)
    t.facts["people"] = len(people)
    t.note("the player is %s; %s; %d people within 40 m"
           % (player, "%s is %.1f m away" % (other, t.facts["partner_m"]) if other in at else other + " is not here", len(people)))
    # (1.3.4, the lead's X2) a runner's saved options left from looks, in the report (an older core: not known)
    changed = t.ask("option changed", r"option changed: (?!no such option)(.*)|option changed: no such option")
    t.note("options away from their defaults: %s" % (changed.group(1) or "not known (an older core)"))
    # the options every item starts from, the same in every run whatever the runner's options file says (put back
    # at the end as they were): Auto play, the Director's view, no bonus after a finish (the mod's own defaults); (X2)
    # Three people, Furniture with anyone, Hookers round the map and the fit off (BASE_OPTIONS: their defaults)
    t.cmd("hcauto 1", "select clear", "cuddle force 0", "camsig 0", "cam %d" % BASE_CAM, "option bonus 0",
          *["option %s %s" % kv for kv in sorted(BASE_OPTIONS.items())])


@item("menu", "the menu opens with its key, its pages draw, it closes")
def i_menu(t):
    name, vk = t.menu_key()
    st = t.ask("menustate", r"menustate: open (\d)")
    if st.group(1) == "1":
        t.ask("key " + vk, r"menu closed")
    t.ask("key " + vk, r"menu opened")
    t.g.sleep(0.6)
    t.shot("main page", "the menu in its fonts: clean letters, no \"?\" and no boxes; the title, the quick-key line, the rows")
    t.cmd("key 0D")   # Enter on the first row: Hot coffee
    page = t.ask("menustate", r"menustate: open 1, page \"(.*?)\", cursor (\d+)")
    if "hot coffee" not in page.group(1).lower():
        raise Miss("Enter on the first row opened \"%s\", not Hot coffee" % page.group(1))
    t.g.sleep(0.5)
    t.shot("hot coffee page", "the partner row and the scenes listed, readable")
    t.cmd("key " + " ".join(["28"] * 40))   # Down to the options under the scenes
    t.g.sleep(0.5)
    t.shot("hot coffee options", "the options under the scenes: Cinematic, Where, Camera, Auto play, Dev")
    t.cmd("key 08")
    page = t.ask("menustate", r"menustate: open 1, page \"(.*?)\", cursor (\d+)")
    t.cmd("key 28 28 0D")   # two rows down: Animations
    anim = t.ask("menustate", r"menustate: open 1, page \"(.*?)\", cursor (\d+)")
    if "animations" not in anim.group(1).lower():
        raise Miss("the third row opened \"%s\", not Animations" % anim.group(1))
    t.g.sleep(0.5)
    t.shot("animations page", "with the animation library (setup builds it): its categories")
    t.cmd("key 08")
    t.ask("key " + vk, r"menu closed")
    t.note("opened and closed with %s" % name)


@item("clothes", "the clothing tools: an area off, everything off, put back; on the partner and on the player")
def i_clothes(t):
    bad = r"not accepted|the game did not build it|is not around|the game code is not what this build has"

    def tool(command, want, more_bad=""):
        m = t.mark()
        t.cmd(command)
        got = t.wait(want, 12, bad=bad + more_bad, since=m)
        t.g.sleep(1.5)   # the game builds the look: one change at a time, spaced (many at once took the game down)
        return got
    done = []
    for who in ([t.partner_name().lower()] if t.facts.get("partner_near") else []) + ["player"]:
        t.cmd("who " + who)
        # from the game's own outfit (a scene before this item has undressed them)
        tool("putback", r"^Put back: (done|no outfit from the game recorded)")
        look = t.ask("list", r"look of (.+?): (\d+) items")
        if who != "player":
            tool("remove shirt", r"^Shirt: (done|nothing worn there)|clothing item\(s\) have no names")
        tool("remove everything", r"^Everything: done", "|nothing worn there")
        if who == "player":   # the game's camera is on the player: the picture shows the tools' work
            t.shot("everything off", "the player undressed: the body whole (no missing or doubled parts), skin and face as before")
        tool("putback", r"^Put back: done", "|no outfit from the game recorded")
        again = t.ask("list", r"look of (.+?): (\d+) items")
        if again.group(2) != look.group(2):
            raise Miss("put back on %s: %s items before, %s after" % (look.group(1), look.group(2), again.group(2)))
        if who == "player":
            t.shot("put back", "the player dressed again as before")
        done.append("%s (%s items)" % (look.group(1), look.group(2)))
    t.cmd("who player")
    t.note("on %s: the same look after Put back" % " and ".join(done))


BODY_CAT = (r"bodydetails: catalogue: (\d+) records; (\d+) genital variants; (\d+) detail variants; (\d+) morph presets "
            r"in (\d+) categories; (\d+) style kinds")
def parse_survey(lines):
    """Order 20 A: one `bodydetails survey` block from the mod's log lines (their texts, without the time) as
    {who, model, sex, native: [item:variant], tries: [{family, source, item, style, verdict}], done}, or None when there
    is none. The table of Order 20 B is built from these."""
    out = None
    for line in lines:
        m = re.match(r"bodydetails survey ([0-9A-F]{16} [0-9A-F]{16}): model ([0-9A-F]{8})(?: \(\w+\))?, (\w+), (\d+) item", line)
        if m:
            out = {"who": m.group(1), "model": m.group(2), "sex": m.group(3), "native": [], "tries": [], "done": None}
            continue
        if out is None:
            continue
        m = re.match(r"bodydetails survey: worn natively: .*? ([0-9A-F]{8}:[0-9A-F]{8}) ", line)
        if m:
            out["native"].append(m.group(1))
            continue
        m = re.match(r"bodydetails survey: (\w+), (her profile's|Lucia's) (.*? ([0-9A-F]{8}):[0-9A-F]{8} .*?): (.+)$", line)
        if m:
            out["tries"].append({"family": m.group(1), "source": m.group(2), "style": m.group(3), "item": m.group(4),
                                 "verdict": m.group(5)})
            continue
        m = re.match(r"bodydetails survey [0-9A-F]{16} [0-9A-F]{16}: done: (.+)$", line)
        if m:
            out["done"] = m.group(1)
    return out


def parse_carseats(lines):
    """Order 19: `carseats`'s lines (their texts, without the time) as {vehicle, how, model, at, heading, pitch, roll,
    box: (min, max) or None, seats, passengers, seat: {n: {free} or {who, ped_model, pelvis, heading}}, bones: {name:
    (x, y, z)}} in the car's own axes (x right, y forward, z up), or None when there is no vehicle line."""
    out = None
    num = r"(-?[\d.]+)"
    for line in lines:
        m = re.match(r"carseats: vehicle ([0-9A-F]{16} [0-9A-F]{16}) \((.*?)\), model ([0-9A-F]{16}) .*?; at %s %s %s heading "
                     r"%s, pitch %s roll %s" % ((num,) * 6), line)
        if m:
            out = {"vehicle": m.group(1), "how": m.group(2), "model": m.group(3),
                   "at": tuple(float(m.group(i)) for i in (4, 5, 6)), "heading": float(m.group(7)),
                   "pitch": float(m.group(8)), "roll": float(m.group(9)), "box": None, "seats": None, "passengers": None,
                   "seat": {}, "bones": {}}
            continue
        if out is None:
            continue
        m = re.match(r"carseats: box min %s %s %s, max %s %s %s" % ((num,) * 6), line)
        if m:
            v = [float(m.group(i)) for i in range(1, 7)]
            out["box"] = (tuple(v[:3]), tuple(v[3:]))
            continue
        m = re.match(r"carseats: seats (-?\d+) \(the model\), passengers (-?\d+)", line)
        if m:
            out["seats"], out["passengers"] = int(m.group(1)), int(m.group(2))
            continue
        m = re.match(r"carseats: seat (-?\d+) \(.*?\): (free|not free.*)$", line)
        if m:
            out["seat"][int(m.group(1))] = {"free": m.group(2) == "free"}
            continue
        m = re.match(r"carseats: seat (-?\d+) \(.*?\): ([0-9A-F]{16} [0-9A-F]{16}), model ([0-9A-F]{8}).*?; pelvis at %s %s %s "
                     r"\(the car's axes\), heading ([+-]?\d+) against the car(?:; entity at %s %s %s)?" % ((num,) * 6), line)
        if m:
            out["seat"][int(m.group(1))] = {"who": m.group(2), "ped_model": m.group(3),
                                            "pelvis": tuple(float(m.group(i)) for i in (4, 5, 6)), "heading": int(m.group(7)),
                                            "entity": tuple(float(m.group(i)) for i in (8, 9, 10)) if m.group(8) else None}
            continue
        m = re.match(r"carseats: bones \(the car's axes\): (.*)$", line)
        if m:
            for name, x, y, z in re.findall(r"(\w+) %s %s %s;" % ((num,) * 3), m.group(1)):
                out["bones"][name] = (float(x), float(y), float(z))
    return out


def parse_carscene(lines):
    """Order 25: one `carscene <name>` run from its lines (texts without the time) as {name, played, vehicle, refused,
    seated: {"player", "her"}, playing: {"player", "her"} (1 s in), stopped, after, seated_after: {"player", "her"}},
    or None when there is none."""
    out = None
    for line in lines:
        m = re.match(r"carscene (\w+): played seated in vehicle ([0-9A-F]{16} [0-9A-F]{16})", line)
        if m:
            out = {"name": m.group(1), "played": True, "vehicle": m.group(2), "refused": None, "seated": {}, "playing": {},
                   "stopped": None, "after": None, "seated_after": {}}
            continue
        m = re.match(r"carscene (\w+): (the player is not|nobody in|the front passenger|refused|its patches|one is on|not while)(.*)$", line)
        if m and out is None:
            return {"name": m.group(1), "played": False, "refused": m.group(2) + m.group(3)}
        if out is None:
            continue
        m = re.match(r"carscene \w+: 1 s in: the player seated (yes|no), our clip (playing|not playing); \S+ \S+ seated (yes|no), "
                     r"our clip (playing|not playing)", line)
        if m:
            out["seated"] = {"player": m.group(1) == "yes", "her": m.group(3) == "yes"}
            out["playing"] = {"player": m.group(2) == "playing", "her": m.group(4) == "playing"}
            continue
        m = re.match(r"carscene \w+: stopped \((.*?)\) after ([\d.]+) s; seated after: the player (yes|no), \S+ \S+ (yes|no)", line)
        if m:
            out["stopped"], out["after"] = m.group(1), float(m.group(2))
            out["seated_after"] = {"player": m.group(3) == "yes", "her": m.group(4) == "yes"}
    return out


BODY_FOR = (r"bodydetails: (.+?): (?:(\d+) style\(s\) on what they wear, (\d+) base detail\(s\), (\d+) catalogue style\(s\), "
            r"(\d+) morph preset\(s\): (\d+) in all|(not around|not an adult.*))")


@item("body", "body details: the catalogue and what the Body details page offers the story partner (the mod's "
      "`bodydetails`), the page itself", place="home")
def i_body(t):
    """Body details (Encrypted's pull request #8, rebuilt): new, not yet required: a mod without them is "not tried"."""
    m = t.mark()
    t.cmd("bodydetails")
    if t.wait(BODY_CAT + r"|unknown command: bodydetails", 8, since=m).group(0).startswith("unknown"):
        raise NotTried("this mod has no body details (no `bodydetails` command)")
    t.need_partner()
    name = t.partner_name()
    try:
        m = t.mark()
        t.cmd("who %s" % name.lower(), "bodydetails")
        cat = t.wait(BODY_CAT, 8, since=m)
        offer = t.wait(BODY_FOR, 8, since=m)
        zero = [what for what, v in zip(("records", "genital variants", "detail variants", "morph presets", "morph categories",
                                         "style kinds"), cat.groups()) if int(v) == 0]
        if zero:
            raise Miss("the body catalogue has no %s: %s" % (", ".join(zero), cat.group(0)))
        if offer.group(7):
            raise Miss("%s: %s" % (offer.group(1), offer.group(7)))
        if int(offer.group(6)) == 0:
            raise Miss("the Body details page offers %s nothing: %s" % (offer.group(1), offer.group(0)))
        # the page: the root's last row (Up from the first wraps to it), its "Refresh available styles" (the first row)
        key_name, vk = t.menu_key()
        if t.ask("menustate", r"menustate: open (\d)").group(1) == "1":
            t.ask("key " + vk, r"menu closed")
        t.ask("key " + vk, r"menu opened")
        t.cmd("key 26 0D")
        page = t.ask("menustate", r"menustate: open 1, page \"(.*?)\", cursor (\d+)")
        if "body details" not in page.group(1).lower():
            raise Miss("the root's last row opened \"%s\", not Body details" % page.group(1))
        t.cmd("key 0D")
        t.g.sleep(1.0)
        t.shot("body details page", "the Body details page for %s: Refresh available styles, then her styles and the "
               "categories with their counts, readable" % name)
        t.cmd("key 08")
        t.ask("key " + vk, r"menu closed")
    finally:
        t.cmd("who player")
    # one style put on the player and seen: their own item in another variant, what the game wears every time
    # (2026-12-13: Jason's 7D49E472 Base / 339EBDBA, Lucia's 5BA5864B v2..v4); the look put back after
    applied = None
    try:
        m = t.mark()
        t.cmd("remove everything")
        t.wait(r"^Everything: done", 10, since=m)
        t.g.sleep(1.5)
        m = t.mark()
        t.cmd("bodydetails tryworn any")
        got = t.wait(r"bodydetails tryworn: .*-> .*?([0-9A-F]{8}:[0-9A-F]{8})|bodydetails tryworn: no alternative", 8, since=m)
        if not got.group(1):
            raise Miss("the player wears no detail with another variant to put on: %s" % " | ".join(t.tail(m, 3)))
        part = t.seen(r"bodydetails tryworn: part (pelvis|chest)", m)
        applied = got.group(1)
        t.g.sleep(2.5)   # the mod checks it 1.5 s after (and puts the look back if the game dropped it)
        m = t.mark()
        t.cmd("bodydetails worn")
        t.wait(r"bodydetails worn: .*: \d+ detail\(s\)", 8, since=m)
        if not t.seen(r"bodydetails worn: .*%s" % re.escape(applied), m):
            raise Miss("the player's look does not hold %s 2.5 s after it was put on: %s" % (applied, " | ".join(t.tail(m, 4))))
        t.cmd("bodydetails look %s 0.7" % (part[-1].group(1) if part else "pelvis"))
        t.g.sleep(1.5)
        t.shot("body detail on", "the player's %s, close, from the front: the variant just put on (%s), the skin one tone"
               % (part[-1].group(1) if part else "pelvis", applied))
    finally:
        t.cmd("bodydetails look off", "putback")
        t.g.sleep(1.5)
    t.note("%s; %s: %s in all (%s on what they wear, %s base details, %s catalogue styles, %s morph presets); on the player: "
           "%s held" % (cat.group(0).replace("bodydetails: ", ""), offer.group(1), offer.group(6), offer.group(2),
                        offer.group(3), offer.group(4), offer.group(5), applied))


@item("scene", "a scene with the story partner where they stand: it starts, undresses, the HUD, the keys, it stops", tries=3,
      place="home")
def i_scene(t):
    t.need_partner()
    m = t.start_scene(0)
    if not t.seen(r"hotcoffee: partner (%s)," % "|".join(STORY), m):
        raise Miss("the scene's partner is not the story character: %s" % " | ".join(t.tail(m, 3)))
    if len(t.seen(r"hotcoffee: (player|partner): \d+ item\(s\) taken off", m)) < 2:
        raise Miss("the scene did not undress the pair (no \"taken off\" lines)")
    t.patches_whole(m, "the first scene")
    t.g.sleep(3)
    t.shot("the HUD", "the scene's HUD: the button rows at the bottom right as the game's own prompts (its font, the "
           "runner's key art; the mod's own rows only if Prompts is set to The mod's), the meters at the top left, no "
           "\"?\", no message that is not for players at the top right; the pair together, nobody in the air or in the floor")
    lvl = int(t.ask("hcstate", r"hcstate: on 1 state 0 level (\d+)").group(1))
    t.cmd("key 68")   # numpad 8: intensity up
    up = int(t.ask("hcstate", r"hcstate: on 1 state 0 level (\d+)").group(1))
    t.cmd("key 62")   # numpad 2: down
    down = int(t.ask("hcstate", r"hcstate: on 1 state 0 level (\d+)").group(1))
    if not (up == lvl + 1 or lvl == up == 2) or down != up - 1:
        raise Miss("the intensity keys: level %d, after up %d, after down %d" % (lvl, up, down))
    cam = t.mark()
    t.cmd("key 43")   # C: the next camera view
    t.wait(r"^Camera: ", 6, since=cam)
    off = t.broken_off(m)
    if off:
        raise Miss("the game broke the scene off: %s" % off, again=True)
    why = t.stop_scene("key 60")   # numpad 0: the stop key
    if why != "stopped":
        raise Miss("the stop key ended it as \"%s\"" % why, again=True)
    t.cmd("cam %d" % BASE_CAM)
    t.note("with %s; intensity %d -> %d -> %d; stopped with its key" % (t.partner_name(), lvl, up, down))


# (1.3.3) core_engine.inl kRefusedModels: every one must answer "adult 0 ... the refused list"
REFUSED_MODELS = ("EA64BD339FBED457", "ABF0779886518A80", "180F4A1FCBA671D1", "1E0657D18FECFD68", "6203A0911EC9ED9F",
                  "7A7C358777E165AC", "D10733BEEE09DDD1", "6F31987FFD4073CA", "EE4624AD49E2A916")


@item("adults", "adults only: with the story partner denied (the mod's `adultcheck deny`), the scene start, Bring and the "
      "clothing tools refuse; cleared, a scene starts again", tries=2, place="home")
def i_adults(t):
    """The mod's adult check (core_engine.inl AdultPed) and its gates. The game has no non-adult ped to try them on
    (2026-12-13: 40 humans at three places, all adult): the test switch `adultcheck deny` makes the story partner
    answer not-adult, which every gate must then refuse with its status line. A mod without the command FAILS: a
    release must have the adult check (asked first: without the partner it is still a failure)."""
    m = t.mark()
    t.cmd("adultcheck")
    if t.wait(r"adultcheck: \d+ denied|unknown command: adultcheck", 8, since=m).group(0).startswith("unknown command"):
        raise Miss("this mod has no adult check (unknown command: adultcheck)")
    # (1.3.3) the refused list: children's model names another mod's gate lists, not in this game build, refused by key
    for key in REFUSED_MODELS:
        got = t.ask("adultcheck model " + key, r"adultcheck model %s: adult (\d)(.*)" % key, 8)
        if got.group(1) != "0" or "the refused list" not in got.group(2):
            raise Miss("adultcheck model %s (a child's model name) is not refused by the refused list: %s" % (key, got.group(0)))
    t.need_partner()
    name = t.partner_name()
    m = t.mark()
    t.cmd("adultcheck deny %s" % name.lower())
    got = t.wait(r"adultcheck: denied |adultcheck: no such ped", 8, since=m)
    if "no such ped" in got.group(0):
        raise Miss("adultcheck deny %s: the mod found no such ped" % name.lower())
    begun = m
    refused = []
    try:
        for what, commands, status, wrong in (
                ("the scene start", ("cinema 0", "hcwhere 0", "hotcoffee 0"), r"^Hot coffee: that person is not available",
                 r"hotcoffee: .* started \(\d+ beats|item\(s\) taken off"),
                ("Bring", ("bring",), r"^Bring: that person is not available", r"^bring: ped to"),
                ("the clothing tools (%s, remove shirt)" % name, ("who %s" % name.lower(), "remove shirt"),
                 r"^Clothing: that person is not available", r"^Shirt: (done|nothing worn there)|clothing item\(s\) have no names")):
            t.g.sleep(1.2)   # a gate's status shows at most once a second
            m = t.mark()
            t.cmd(*commands)
            t.wait(status, 10, bad=wrong, since=m)
            refused.append(what)
        if not t.seen(r"adult check: refused model [0-9A-F]{8} \(", begun):
            raise Miss("the gates refused, but no \"adult check: refused model\" line was logged")
    finally:
        t.cmd("who player", "adultcheck clear")
    t.wait(r"adultcheck: cleared", 8)
    m = t.start_scene(0)
    if not t.seen(r"hotcoffee: partner (%s)," % "|".join(STORY), m):
        raise Miss("cleared, the scene's partner is not the story character: %s" % " | ".join(t.tail(m, 3)))
    t.g.sleep(2)
    t.stop_scene()
    t.note("%s denied: refused by %s; cleared: a scene with %s started" % (name, ", ".join(refused), name))


@item("consent", "with \"People can say no\" on, a scene with someone from the street who has not said yes is refused; once "
      "they have (`partner agree`) it starts; the script's Ask answers", place="home")
def i_consent(t):
    """The consent gate (core_anim.inl ConsentGate) and the scripts' relationships (scripts/lib/hotcofvie_relationships.luau).
    New, not yet required: a mod without `hcconsent` leaves it "not tried"."""
    m = t.mark()
    t.cmd("hcconsent 1")
    if t.wait(r"hcconsent: on|unknown command: hcconsent", 8, since=m).group(0).startswith("unknown"):
        raise NotTried("this mod has no consent option (no `hcconsent`)")
    started = None
    try:
        m = t.mark()
        t.cmd("nearby 40")
        t.wait(r"nearby: \d+ adult", 8, since=m)
        t.g.sleep(0.3)
        street = [n for n in t.seen(r"nearby: ([0-9A-F]{16}) ([0-9A-F]{16}) ([\d.]+) m (\w+) ([0-9A-F]{8})( \w+)?$", m)
                  if not n.group(6)]
        if not street:
            raise NotTried("nobody from the street within 40 m")
        lo, hi, model = street[0].group(1), street[0].group(2), street[0].group(5)
        t.rest()   # nobody moved just out of a scene
        m = t.mark()
        t.cmd("select id %s %s" % (lo, hi), "cinema 0", "hcwhere 0", "hotcoffee 0")
        t.wait(r"^Hot coffee: they have not said yes", 10, bad=r"hotcoffee: .* started \(\d+ beats", since=m)
        if not t.seen(r"consent: refused model %s" % model, m):
            raise Miss("refused, but no \"consent: refused model %s\" line" % model)
        t.cmd("partner agree %s %s" % (lo, hi))
        started = t.start_scene(0)
        t.g.sleep(2)
        t.stop_scene()
    finally:
        t.cmd("partner agree clear", "hcconsent 0", "select clear")
    # the option off (its default): nobody says no; the same person, asked by the script (she is near: the scene was)
    # A yes is told to the core by the script (`partner agree`, `select id`): she is the selected partner after it.
    # Cleared again, or every item that follows plays with her instead of the story partner (2026-12-13: the
    # Cinematic and the edge scene then played on the floor, and Lucia walked off for good).
    m = t.mark()
    try:
        t.cmd("script ask %s %s" % (lo, hi))
        ask = t.wait(r"script ask: (yes|no): (.*)", 10, since=m)
        t.g.sleep(0.5)   # the script's `select id` after its answer
    finally:
        t.cmd("partner agree clear", "select clear")
        t.person = None
    if ask.group(1) != "yes":
        raise Miss("with \"People can say no\" off the script's Ask answered: %s" % ask.group(0))
    t.note("a person (model %s) refused without a yes, the scene started once they agreed; with the option off the "
           "script's Ask: \"%s\"" % (model, ask.group(0)))


CAMERAS = ("Game", "Close", "Wide", "Orbit", "Free", "Portrait", "Director", "First person")
BASE_CAM = 6   # Director: the view the battery's scenes are pictured in


@item("cameras", "every camera view in a scene", tries=3, place="open")
def i_cameras(t):
    t.open_partner()
    m = t.start_scene(0)
    t.g.sleep(1.5)
    for n, name in enumerate(CAMERAS):
        c = t.mark()
        t.cmd("cam %d" % n)
        t.wait(r"cam: %s," % re.escape(name), 6, bad=r"Camera: could not be made", since=c)
        t.g.sleep(1.4)
        off = t.broken_off(m)
        if off:
            raise Miss("the game broke the scene off: %s" % off, again=True)
        t.shot(name, "%s: the pair in the frame; the camera not in a wall, a head or hair" % name)
    made = t.seen(r"camera: made \d+ as script", m)
    t.cmd("cam %d" % BASE_CAM)
    t.stop_scene()
    if t.seen(r"Camera: could not be made", m):
        raise Miss("a camera could not be made")
    t.note("%d views, the scene camera made %d time(s)" % (len(CAMERAS), len(made)))


def contact_view(t, at=None):
    """(1.3.3) A position's picture from a contact shot (core_contact.inl: his part and hers in view, past the bodies):
    `contact shot` holds the best view and says "ready" two frames after the cut (no push-in), so the picture is taken
    at the same moment each time. True when the mod holds one. A mod without the command, or no view that sees her part:
    the Director's picture as before (False). at (1.3.4): `contact shot at <phase>`, "ready" once the scene's loop
    reaches that point (before / after pictures of the same stroke; a loop is under 9 s at the slowest level)."""
    m = t.mark()
    t.cmd("contact shot" if at is None else "contact shot at %.2f" % at)
    try:
        got = t.wait(r"contact: (ready|no clear view|not now)|unknown command: contact", 4 if at is None else 12, since=m)
    except Miss:
        return False
    if got.group(1) == "ready":
        return True
    if got.group(1):
        t.cmd("contact off")
    return False


FIT_SCENE = "Standing, hand"   # (1.3.4) the street services' scene with fit = hand-on-chain (packs/street_services)
FIT_PHASE = 0.25               # the loop's point both pictures are taken at
FIT_LIMITS = {"mean": 1.0, "worst": 2.0, "pass": 50.0}   # cm, cm, microseconds a skeleton (the lead, 2026-12-16)
FIT_LINE = re.compile(r"^fit: (\d+) s: (\d+) limb\(s\): .*?\(mean ([\d.]+), worst ([\d.]+);.*?read back as written (\d+) of (\d+); "
                      r"the pass ([\d.]+) us a skeleton")


def fit_numbers(lines):
    """(1.3.4) The fit's lines a second -> what is wrong with them (empty: all within FIT_LIMITS), and a summary."""
    wrong, worst = [], {"mean": 0.0, "worst": 0.0, "pass": 0.0}
    for line in lines:
        m = FIT_LINE.search(line)
        if not m:
            wrong.append("a line not read: %s" % line[:120])
            continue
        secs, limbs, mean, peak, kept, read, us = (int(m.group(1)), int(m.group(2)), float(m.group(3)), float(m.group(4)),
                                                   int(m.group(5)), int(m.group(6)), float(m.group(7)))
        worst["mean"], worst["worst"], worst["pass"] = max(worst["mean"], mean), max(worst["worst"], peak), max(worst["pass"], us)
        if limbs < 1:
            wrong.append("%d s: no limb fitted" % secs)
        if mean >= FIT_LIMITS["mean"] or peak >= FIT_LIMITS["worst"]:
            wrong.append("%d s: the hand %.1f cm from the chain on the mean, %.1f at worst (under %.0f and %.0f wanted)"
                         % (secs, mean, peak, FIT_LIMITS["mean"], FIT_LIMITS["worst"]))
        if read < 1 or kept != read:
            wrong.append("%d s: read back as written %d of %d" % (secs, kept, read))
        if us >= FIT_LIMITS["pass"]:
            wrong.append("%d s: the pass %.1f us a skeleton (under %.0f wanted)" % (secs, us, FIT_LIMITS["pass"]))
    return wrong, worst


@item("fit", "(1.3.4) Fit to partner on \"%s\": her left hand held on his chain; the line a second within its limits (mean "
      "under %.0f cm, worst under %.0f cm, read back as written, the pass under %.0f us); before and after pictures of the "
      "same stroke" % (FIT_SCENE, FIT_LIMITS["mean"], FIT_LIMITS["worst"], FIT_LIMITS["pass"]), place="open")
def i_fit(t):
    sc = next((s for s in t.scenes() if s["name"] == FIT_SCENE and not s["car"]), None)
    if not sc:
        raise NotTried("no \"%s\" (the street services' scene pack is not installed)" % FIT_SCENE)
    got = t.ask("option fit 0", r"option fit(=0|: no such option)")
    if got.group(1) != "=0":
        raise NotTried("this mod has no option \"Fit to partner\" (`option fit`)")
    t.open_partner()
    m = t.start_scene(sc["index"])
    try:
        t.g.sleep(1.5)
        off = t.broken_off(m)
        if off:
            raise Miss("the game broke the scene off: %s" % off, again=True)
        if contact_view(t, FIT_PHASE):
            t.shot("before", "%s with the fit OFF, a contact shot at phase %.2f: her left hand as the clip has it (it may miss "
                   "his shaft)" % (FIT_SCENE, FIT_PHASE))
        else:
            t.note("no contact shot sees his part and her hand: the pictures are the Director's")
            t.shot("before", "%s with the fit OFF: her left hand as the clip has it" % FIT_SCENE)
        f = t.mark()
        t.cmd("option fit 1")
        t.wait(r"^fit: on: ", 12, bad=r"^fit: (refused|off \()", since=f)
        lines = []
        for _ in range(4):   # the first second is the ease-in: three lines after it
            lines.append(t.wait(r"^fit: \d+ s: ", 4, bad=r"^fit: off \(").string)
        wrong, worst = fit_numbers(lines[1:])
        t.note("the fit's worst of three seconds: mean %.1f cm, worst %.1f cm, the pass %.1f us a skeleton"
               % (worst["mean"], worst["worst"], worst["pass"]))
        for line in lines[1:]:
            if ", capped" in line or "cut short" in line:
                t.note("seen: %s" % line[:200])
                break
        held = contact_view(t, FIT_PHASE)
        t.shot("after", "%s with the fit ON%s: her left hand round his shaft (fingers closed on it, not through it), "
               "the same stroke as \"before\"; nothing else of the two moved" % (FIT_SCENE, ", the same view" if held else ""))
        if held:
            t.cmd("contact off")
        o = t.mark()
        t.cmd("option fit 0")
        t.wait(r"^fit: off \(the option is off\)", 6, since=o)
        if wrong:
            raise Miss("; ".join(wrong[:4]))
    finally:
        t.cmd("option fit 0", "contact off")
        if not t.broken_off(m):
            t.stop_scene()


def look_count(t, who="player"):
    """(1.3.4, X3) How many items the mod reads on `who` (`who <who>`, `list`: "look of ...: N items (M persistent)")."""
    m = t.mark()
    t.cmd("who " + who, "list")
    return int(t.wait(r"^look of .*?: (\d+) items", 8, since=m).group(1))


@item("positions", "every scene of hotcoffee.ini and of the installed scene packs plays: each started or swapped to, its "
      "patches whole, a picture of each (from a contact shot when one sees where they meet)", place="open")
def i_positions(t):
    t.open_partner()
    # (Order 25) the scenes in a car play only with the player at the wheel and the partner beside him: not here (the
    # open place, on foot); said in a note
    scenes = [s for s in t.scenes() if not s["car"] and not s["wall"]]
    cars = [s["name"] for s in t.scenes() if s["car"]]
    if cars:
        t.note("left out (they play in a car only): %s" % ", ".join(cars))
    walls = [s["name"] for s in t.scenes() if s["wall"]]   # (1.3.4) the wall item plays them, at the save's wall place
    if walls:
        t.note("left out (they play at a wall only: the wall item): %s" % ", ".join(walls))
    swap = t.key_of("Y", "46")   # the next position: the runner's key for the pad's Y (F)
    before = look_count(t)       # (X3) the player dressed as before after the walk (a quick restart once left him bare)
    t.cmd("camsig 1")            # the Director's signature shot of each scene
    todo, breaks, played = list(scenes), 0, []
    try:
        while todo:
            first = todo[0]
            m = t.start_scene(first["index"])
            current = first
            while True:
                t.patches_whole(m, current["name"])
                t.g.sleep(1.8)
                if t.seen(r"hotcoffee: the partner was pulled off", m):
                    t.g.sleep(2.0)   # the game pulled at the partner: the clip puts them back; the picture after that
                off = t.broken_off(m)
                if off:
                    break
                held = contact_view(t)
                if held:
                    t.shot(current["name"], "%s, a contact shot: his part and hers both in view, close (his chain and "
                           "her opening, mouth or palm, or his mouth and her opening, as the scene's contact = says); the "
                           "chain meets her there, nothing through a body" % current["name"])
                    t.cmd("contact off")
                else:
                    t.shot(current["name"], "%s: the two bodies as the position's name says, joined where they should be, "
                           "heads the right way round, hands on (not through) each other" % current["name"])
                played.append(current["name"])
                todo.remove(current)
                nxt = next((s for s in todo if s["group"] == current["group"] and s["index"] > current["index"]), None)
                if not nxt:
                    break
                m = t.mark()
                t.cmd("key " + swap)
                got = t.wait(r"hotcoffee: swapped to (.+?) \(pleasure|hotcoffee: next position: (.*)|hotcoffee: ended \((.*?)\)",
                             10, since=m)
                if got.group(3):
                    off = got.group(3)
                    t.ended()
                    break
                if got.group(2) or got.group(1) != nxt["name"]:
                    raise Miss("after %s the next position was \"%s\", not %s"
                               % (current["name"], got.group(1) or got.group(2), nxt["name"]))
                current = nxt
                off = None
            if off:
                breaks += 1
                if breaks > 3:
                    raise Miss("the game broke the scenes off %d times (the last: %s); played: %d of %d"
                               % (breaks, off, len(played), len(scenes)))
                t.rest()
            else:
                t.stop_scene()
    finally:
        t.cmd("camsig 0")
    t.note("%d scenes played%s" % (len(played), ", the game broke in %d time(s)" % breaks if breaks else ""))
    after, until = look_count(t), time.time() + 14 * max(t.g.speed, 0.2)   # the last dress-back may still be loading
    while after != before and time.time() < until:
        t.g.sleep(1.0)
        after = look_count(t)
    if after != before:
        raise Miss("the player's look after the walk: %d items, %d before it (a quick restart left him undressed)" % (after, before))
    t.note("the player's look after the walk: %d items, as before it" % after)


@item("wall", "the scenes against a wall (the wall_positions pack): at the save's wall place by day, with a made partner "
      "(Valeria: `script meet make valeria body`) and Furniture with anyone on for this item only: `wallfind` says a wall, each "
      "wall scene started or swapped to and pictured; the clock, the option and the partner put back", tries=2, place="wall")
def i_wall(t):
    """(1.3.4, the lead's X2) The wall scenes are their own swap family and need a wall, which the open place has not
    (the positions item leaves them out). The save's battery.ini names a place by a plain wall (`wall = x y z heading`);
    none: not tried. A person (not the story partner) is put at a wall only with Furniture with anyone on (the core's
    gate): on here, put back after. Nobody is moved by the item: the scene's own start places the pair."""
    walls = [s for s in t.scenes() if s["wall"]]
    if not walls:
        raise NotTried("no wall scene is installed (the wall_positions pack: setup builds it)")
    if not t.places.get("wall"):
        raise NotTried("no wall place in the save's battery.ini (`wall = x y z heading`: by a plain wall, outside)")
    if t.at != "wall":
        raise NotTried("the player was not put at the wall place")
    clock = t.ask("clock", r"clock: (\d+):(\d+)")
    was = "%s %s" % (clock.group(1), clock.group(2))
    t.cmd("clock 12 0")   # by day (the place was looked at by day)
    t.cmd("select clear")
    t.person = None
    made = None
    try:
        m = t.mark()   # Furniture with anyone is on for this item (ITEM_OPTIONS: run_items sets it and puts it back)
        t.cmd("script meet make valeria body")
        got = t.wait(r"^meet: Valeria \(([0-9A-F]{16}) ([0-9A-F]{16})\) passed the adult check|^meet make: valeria: not among"
                     r"|^meet: Valeria (?:refused|was not made)|^unknown command: script", 40, since=m)
        if not got.group(1):
            raise NotTried("no made partner: " + got.group(0))
        made = (got.group(1), got.group(2))
        t.wait(r"^meet: Valeria joined the player", 30, since=m)
        sel = t.mark()
        t.cmd("select id %s %s" % made)
        t.wait(r"^Selected (.+?) \(by id\)", 8, since=sel)
        found = t.ask("wallfind", r"wallfind: (the wall: .*|no wall.*)", 10)
        if not found.group(1).startswith("the wall:"):
            raise Miss("wallfind at the wall place: " + found.group(1))
        t.note("wallfind: " + found.group(1)[:160])
        swap = t.key_of("Y", "46")
        todo, played = list(walls), []
        m = t.start_scene(todo[0]["index"])
        if not t.seen(r"hotcoffee: plays .* against a wall", m):
            raise Miss("the wall scene did not find its wall: %s" % " | ".join(t.tail(m, 3)))
        current = todo[0]
        while True:
            t.patches_whole(m, current["name"])
            t.g.sleep(1.8)
            off = t.broken_off(m)
            if off:
                raise Miss("%s ended by itself: %s" % (current["name"], off))
            t.shot(current["name"], "%s at the wall: her and him as the position says, the wall behind (or before) her, "
                   "nothing through the wall or through each other" % current["name"])
            played.append(current["name"])
            todo.remove(current)
            if not todo:
                break
            nxt = todo[0]
            m = t.mark()
            t.cmd("key " + swap)
            got = t.wait(r"hotcoffee: swapped to (.+?) \(pleasure|hotcoffee: next position: (.*)|hotcoffee: ended \((.*?)\)", 10, since=m)
            if got.group(1) != nxt["name"]:
                raise Miss("after %s the next position was \"%s\", not %s" % (current["name"], got.group(1) or got.group(2) or got.group(3),
                                                                             nxt["name"]))
            current = nxt
        t.stop_scene()
        t.note("%d wall scene(s) played with Valeria: %s" % (len(played), ", ".join(played)))
    finally:
        if t.ask("hcstate", r"hcstate: on (\d)").group(1) == "1":
            t.stop_scene()
        t.cmd("select clear")
        if made:
            t.cmd("script meet home")
        t.cmd("clock " + was)


@item("cinematic", "the Cinematic flow on the nearest furniture, played to its finish: fade, enter, loop, ending, exit", tries=3,
      place="home")
def i_cinematic(t):
    t.need_partner()
    # (1.3.1) bonuses after a finish are off by default: on for this item's finish (its bonus line checked), the
    # start's value (off) back after it; the edge item finishes one with it off
    t.ask("option bonus 1", r"option bonus=1")
    try:
        cinematic_run(t)
    finally:
        t.cmd("option bonus 0")


def cinematic_run(t):
    m = t.start_scene(0, where=4, cinema=1)
    on = t.seen(r"hotcoffee: plays (?:on|at the edge of) (bed|sofa|bench)", m)
    t.facts["furniture"] = on[-1].group(1) if on else None
    black = r"cinema: black for \d+ ms"
    t.wait(r"cinema: .* -> loop", 40, bad=black, since=m)
    t.g.sleep(2.5)
    off = t.broken_off(m)
    if off:
        raise Miss("the game broke the scene off: %s" % off, again=True)
    t.shot("the loop", "the Cinematic look: black bars, the pair on the %s (on its surface, not over or in it), the HUD"
           % (t.facts["furniture"] or "floor"))
    t.cmd("hcpleasure 96")   # with Auto play it finishes on the next beat
    try:
        t.wait(r"hotcoffee: finished \(", 25, bad=black + r"|hotcoffee: ended \((?!finished)", since=m)
        t.g.sleep(2.5)
        t.shot("the ending", "the ending clip: the two together, faces not blank, the camera close")
        t.wait(r"hotcoffee: ended \(finished\)", 90, bad=black + r"|hotcoffee: ended \((?!finished)", since=m)
    except Miss as e:
        t.ended()
        raise Miss("the game broke the scene off: %s" % e, again="hotcoffee: ended" in str(e))
    t.ended()
    t.wait(r"cinema: .* -> off", 40, bad=black, since=m)
    t.g.sleep(4)   # the fade out runs on a little after the last stage
    t.shot("after the finish", "the game's own view again: no black left on the screen, the pair where they were")
    if not t.seen(r"bonus: \d+ filled", m):
        raise Miss("the bonus after the finish did not come with the option on (no \"bonus: ... filled\")")
    if not t.seen(r"voice: sound \d+ .* on ", m) and t.options.get("voice", "1") == "1":
        raise Miss("no voice sound was played in the whole scene")
    if not on:
        why = t.seen(r"^Hot coffee: (no .* within .*|the furniture names are not ready.*)", m)
        raise NotTried("the Cinematic flow passed, but on the floor: %s"
                       % (why[-1].group(1) if why else "no furniture was taken") + " (give a home place, or use a save by a bed or sofa)")
    t.note("on the %s, to the finish" % t.facts["furniture"])


@item("edge", "a scene at the edge of the furniture (one on the floor in front of it), played to its finish with the "
      "bonus option at its default (off): no bonus", tries=3, place="home")
def i_edge(t):
    t.need_partner()
    # at the other kind of furniture than the Cinematic scene took (a sofa after a bed, a bed after a sofa), else the nearest
    first = t.facts.get("furniture")
    plans = [(2, "(sofa, bench)")] if first == "bed" else [(1, "(bed)")] if first in ("sofa", "bench") else []
    plans.append((4, "(bed)" if first == "bed" else "(sofa, bench)"))
    played = None
    for where, want in plans:
        sc = next((s for s in t.scenes() if s["edge"] and want in s["name"]), None)
        if not sc:
            continue
        m = t.start_scene(sc["index"], where=where, cinema=0)
        on = t.seen(r"hotcoffee: plays at the edge of (\S+)", m)
        t.g.sleep(2.5)
        off = t.broken_off(m)
        if off:
            raise Miss("the game broke the scene off: %s" % off, again=True)
        if on:
            t.shot(sc["name"], "at the %s's edge: one on it, one on the floor in front, their heights matching" % on[-1].group(1))
            # (1.3.1) finished with Auto play, the bonus option at its default (off, the start's): no bonus may come
            t.cmd("hcpleasure 96")
            t.wait(r"hotcoffee: ended \(finished\)", 90, bad=r"hotcoffee: ended \((?!finished)", since=m)
            t.ended()
            if t.seen(r"bonus: \d+ filled", m):
                raise Miss("a bonus came after the finish with the option off (its default)")
        else:
            t.stop_scene()
        if on and not t.seen(r"hotcoffee: the pair let go where they are", m):
            raise Miss("the pair was not let go at the end (no \"let go where they are\")")
        if on:
            played = "%s at the %s" % (sc["name"], on[-1].group(1))
            break
        why = t.seen(r"^Hot coffee: (no .* within .*)", m)
        t.note("%s played on the floor: %s" % (sc["name"], why[-1].group(1) if why else "no furniture was taken"))
    if not played:
        raise NotTried("no furniture near for an edge scene (give a home place, or use a save by a bed or sofa)")
    t.note(played)


@item("person", "Select a ped: someone from the street selected, a scene with them where the player stands", tries=3,
      place="open")
def i_person(t):
    t.cmd("select clear")
    t.person = None
    who = t.pick_person()
    if not who:
        raise NotTried("nobody from the street within 40 m to select")
    t.ask("select info", r"select info: ")
    keep = t.at == "open" and not t.hold   # the open place's scenes that follow are played with them
    try:
        try:
            m = t.start_scene(0)
        except Miss as e:
            # (1.3.3) the game took the selected person away during the start (the core pins her and refuses; before,
            # the other story character took her place): the next try takes somebody else
            if "the pair did not start" in str(e) and t.picked:
                t.left.add(t.picked)
                raise Miss("%s left during the start: %s" % (who, e), again=True)
            raise
        if not t.seen(r"hotcoffee: partner (a man|a woman)", m):
            raise Miss("the scene did not take the selected person: %s" % " | ".join(t.tail(m, 3)))
        t.g.sleep(3)
        off = t.broken_off(m)
        if off:
            # someone from the street can be busy with something of the game's own (their clip never starts: task
            # status 7 at the scene's start): the next try takes somebody else
            if t.picked:
                t.left.add(t.picked)
            raise Miss("the scene with %s ended by itself: %s" % (who, off), again=True)
        t.shot("with a selected person", "the player with %s, where the player stood (not on furniture); both whole" % who)
        t.stop_scene()
        if keep:
            t.person = who
    finally:
        if not t.person:
            t.cmd("select clear")
    t.note("with %s from the street%s" % (who, "; kept for the open place's other scenes" if keep else ""))


@item("cuddle", "the cuddle on the nearest bed (Dev page)", tries=2, place="home")
def i_cuddle(t):
    t.need_partner()
    t.rest()
    m = t.mark()
    t.cmd("cuddle")
    got = t.wait(r"cuddle: on (.+?) \(|^Cuddle: (no bed near|with the other story character only.*|the pair did not start)", 15, since=m)
    if got.group(2):
        if got.group(2) == "no bed near":
            raise NotTried("no bed near the player (give a home place beside the bed, or use a save made there)")
        raise Miss("Cuddle: " + got.group(2))
    t.g.sleep(3)
    t.shot("the cuddle", "the two lying on the bed, on its surface (not in the air over it, not in it)")
    pulled = t.seen(r"cuddle: ended \((.*?)\)", m)
    if pulled:
        t.ended()
        raise Miss("the cuddle ended by itself: %s" % pulled[-1].group(1), again=True)
    t.cmd("cuddle stop")
    t.wait(r"cuddle: ended \(", 10, since=m)
    t.ended()
    t.note("on %s" % got.group(1))


@item("reload", "the options are kept in their file; the core reloads while the game runs and keeps them")
def i_reload(t):
    # two options to values of our own, and the file the game writes when one changes
    t.cmd("hcwhere 2", "cinema 1")
    p = os.path.join(t.g.mod, "hotcoffee_options.ini")
    end = time.time() + 15
    while True:
        text = open(p, encoding="utf-8", errors="replace").read() if os.path.isfile(p) else ""
        if re.search(r"(?m)^where=2\s*$", text) and re.search(r"(?m)^cinema=1\s*$", text):
            break
        if time.time() > end:
            raise Miss("hotcoffee_options.ini was not written with where=2 and cinema=1 within 15 s")
        time.sleep(0.3)
    name, vk = t.menu_key()
    m = t.mark()
    os.utime(os.path.join(t.g.mod, "hotcofvie_core.dll"), None)   # a changed file: the host reloads it
    t.wait(r"core: the file changed; reloading", 20, since=m)
    t.wait(r"core shut down", 20, bad=r"the core faulted", since=m)
    t.wait(r"core loaded: Hot CofVIe ", 30, bad=r"core: cannot|did not start", since=m)
    key = t.wait(r"menu key: (F\d+)", 20, since=m)
    t.wait(r"Hot CofVIe \S+ loaded \(build", 30, since=m)
    if key.group(1) != name:
        raise Miss("after the reload the menu key is %s, keys.ini says %s" % (key.group(1), name))
    t.g.sleep(1.0)
    cin = t.ask("cinema", r"cinema: (on|off)")
    if cin.group(1) != "on":
        raise Miss("the Cinematic option was lost over the reload")
    t.ask("key " + vk, r"menu opened")
    t.ask("key " + vk, r"menu closed")
    t.note("the menu key %s; the options kept" % name)


@item("animations", "the Animations page with the library (setup builds it, Order 53): animations from it play")
def i_animations(t):
    if not os.path.isfile(os.path.join(t.g.mod, "animations.tsv")):
        raise NotTried("no animation library here (setup installs it: run setup again)")
    n = t.seen(r"animations\.tsv: (\d+) animations", 0)
    if not n or int(n[-1].group(1)) < 1000:
        raise Miss("the library loaded with %s animations" % (n[-1].group(1) if n else "no count of"))
    played = []
    # a standing one (a bed clip played where they stand hangs in the air at the bed's height; pairs are played by
    # every scene's start)
    for text, pair in (("arms crossed", False),):
        m = t.mark()
        t.cmd("animplay " + text)
        got = t.wait(r"animplay: (nothing matches.*|.+)", 20, since=m)
        if got.group(1).startswith("nothing matches"):
            raise Miss("with the library installed: %s" % got.group(0))
        name = got.group(1).split(" (")[0]
        did = t.wait(r"^(Together: .+ · .+|Playing on you and .+|Playing: .+)|^(Together: .*|Me \+ partner: .*|Animation: .*)", 15, since=m)
        if did.group(2):
            raise Miss("%s: %s" % (name, did.group(2)))
        t.g.sleep(2.5)
        if not pair:
            t.shot("a library animation", "the player in the game's own animation (%s), standing on the floor" % name)
        t.ask("animstop", r"animstop: done")
        t.ended()
        played.append(name)
    t.note("%s animations in the library; played: %s" % (n[-1].group(1), "; ".join(played)))


def club_spot(name):
    """A club's spot in the people data (scripts/lib/hotcofvie_people.luau, its `spots`): inside, where the player stands."""
    text = open(os.path.join(ROOT, "scripts", "lib", "hotcofvie_people.luau"), encoding="utf-8").read()
    m = re.search(r'\["%s"\] = \{ ([-\d.]+), ([-\d.]+), ([-\d.]+) \}' % re.escape(name), text)
    return " ".join(m.groups()) if m else None


CLUB = "Jack of Hearts"


@item("club", "the club (%s, at night): its dancers found; `script club vip test`: the nearest dancer of the scan "
      "taken as the game's VIP's, its $1,000 taken as the game takes it, Tip for more offered (the 45 s skipped), her "
      "double made and dressed as her, the dancer hidden, the seat's or the floor's scene started with the double and "
      "$500 charged, stopped, the dancer shown, the double removed 20 s later (or, no double: the scene on her, both put "
      "back), nobody left hidden, the money given back" % CLUB)
def i_club(t):
    """The club (scripts/lib/hotcofvie_club.luau on the core's `hotcoffee pick seat|floor`, `looklike`, `hide`, `show`).
    The player is put in the club at its spot in the people data with the game's clock at 23:00 (put back after); the
    dancers come once the player is inside: up to 15 s. None at that hour: not tried, with the game time. A mod without
    the club (no answer to `script club scan`): not tried. The page's own visit (talk, the private dance) was taken out
    on 2026-12-14 (Order 23): `club vip test` is the club's test; it needs no dancer near, plain or held."""
    m = t.mark()
    t.cmd("script club scan")
    try:
        t.wait(r"^club scan: ", 8, since=m)
    except Miss:
        raise NotTried("this mod has no club (no answer to `script club scan`)")
    spot = club_spot(CLUB)
    if not spot:
        raise Miss("the people data has no spot for %s" % CLUB)
    clock = t.ask("clock", r"clock: (\d+):(\d+)")
    was = "%s %s" % (clock.group(1), clock.group(2))
    if t.ask("hcstate", r"hcstate: on (\d)").group(1) == "1":
        t.stop_scene()
    t.rest()   # nobody just out of a scene is moved
    t.cmd("select clear")
    t.person = None
    m = t.mark()
    t.cmd("who player", "putback")   # dressed for the pictures (the items before leave the player undressed)
    t.wait(r"^Put back: (done|no outfit from the game recorded.*)", 12, since=m)
    tested = False
    try:
        t.cmd("clock 23 0")
        m = t.mark()
        got = t.ask("goto " + spot, r"goto: (the player from|not now).*")
        if "not now" in got.group(0):
            raise Miss(got.group(0))
        t.at = None
        # inside: the script says the club once the game puts the player in its interior (2 s, 2026-12-13); the
        # dancers come in the next seconds (3 at 4 s, 5 at 8 s): up to 15 s for one
        scan, end = None, time.time() + 15 * max(t.g.speed, 0.2)
        while True:
            scan = t.ask("script club scan", r"club scan: (.*)", 10)
            n = re.match(r"(.+?), (\d+) dancer\(s\), game time (\S+)", scan.group(1))
            if n and int(n.group(2)) > 0:
                break
            if time.time() > end:
                if not n:
                    raise Miss("not in the club 15 s after the goto: " + scan.group(0))
                break
            t.g.sleep(2)
        t.note(scan.group(0))
        if int(n.group(2)) == 0:
            raise NotTried("no dancers at %s at game time %s" % (CLUB, n.group(3)))
        # the game's VIP without hands: the nearest dancer of the scan taken as the VIP's, the $1,000 as the game takes
        # it, the 45 s skipped; the double made at the offer, the tip's scene with her, stopped, the double removed
        # 20 s after the scene (the test waits for it)
        m = t.mark()
        tested = True
        t.cmd("cam 6", "script club vip test")
        got = t.wait(r"club: tip for more: the scene (.+?) started|club vip test: (ok|failed|not tried): (.*)", 60, since=m)
        if got.group(1):
            t.g.sleep(1.5)
            t.shot("the tip", "the club at night: the player and the VIP dancer's double in the tip's scene where he stands")
        vip = t.wait(r"club vip test: (ok|failed|not tried): (.*)", 60, since=m)
        t.ended()
        if vip.group(1) == "not tried":
            raise NotTried(vip.group(2))
        if vip.group(1) != "ok":
            raise Miss(vip.group(0))
        t.note(vip.group(0))
        # (Order 22) with her double: she hidden, shown after it, the double hidden then removed 20 s later; no double (a
        # step failed): the scene on her. (Order 57) Either way the core dresses both as before the scene at its end
        dbl = t.seen(r"^club: tip: .+? hidden; her double ([0-9A-F]{16}) ([0-9A-F]{16}) plays the scene", m)
        if dbl:
            lo, hi = dbl[0].group(1), dbl[0].group(2)
            t.wait(r"club: after the tip's scene \(.*\): .* shown, her double hidden", 5, since=m)
            done = dressed_again(t, m)
            t.note("after the tip's scene with her double: she shown, the double hidden; " + done)
            gone = t.wait(r"^club: the double %s %s removed \((.*)\)" % (lo, hi), 10, since=m)
            t.note("the tip's double removed (%s)" % gone.group(1))
        else:
            why = t.seen(r"^club: tip: no double \((.*)\): the tip plays on", m)
            t.note("no double (%s): the tip played on her" % (why[0].group(1) if why else "the reason not logged"))
            t.wait(r"club: after the tip's scene \(.*\): the player and .* dressed by the core", 5, since=m)
            t.note("after the tip's scene on her: " + dressed_again(t, m))
        # nobody is left hidden (the core's list: `show all` answers "nobody hidden"); a mod before Order 22: no answer
        hid = t.ask("show all", r"show all: (nobody hidden|\d+ shown.*)|unknown command: show")
        if hid.group(1) and hid.group(1) != "nobody hidden":
            raise Miss("someone was left hidden after the VIP test: " + hid.group(0))
        if hid.group(1):
            t.note("show all: nobody hidden")
    finally:
        t.cmd("who selected", "putback", "who player", "select clear", "partner agree clear")
        # out of the club before the clock goes back (the game once failed 1.9 s after the night-to-day jump inside it,
        # 2026-12-13), and so that tidy pictures the player, not the club's own camera: the 20 s rule after the test's
        # scene, then the open place (when the run has one)
        if tested:
            t.ended()   # the test's scene stopped just now (or it failed part way: assume one did)
            t.rest()
        if t.places.get("open"):
            try:
                t.go("open")
            except Miss as e:
                t.note("not put back at the open place: %s" % e)
        t.cmd("clock " + was)
        t.g.sleep(3)       # the time jump apart from what comes next (tidy's look rebuild)


APP_PAGES = (("palmline", "the Palmline page: a profile's portrait, her name, Like profile, Next, Previous"),
             ("market", "the After Dark (market) page: a profile's portrait, her name and price, Text to book"))


@item("apps", "the phone apps: `script apps test` books the first Palmline and the first After Dark (market) profile \"here\": "
      "made, the adult check passed, joined (the escort's charge confirmed, and given back), sent home, removed; a "
      "picture of each page", place="open")
def i_apps(t):
    """scripts/lib/hotcofvie_meet.luau and hotcofvie_apps.luau on the bridge. Each app's page pictured (`script page`
    shows it for 6 s without the phone), then the test. Nobody could be made for either: not tried, with the reason. A
    mod without the apps (no meetup booked within 10 s): not tried."""
    m = t.mark()
    t.cmd("script page palmline")
    got = t.wait(r"script: sent|unknown command: script", 8, since=m)
    if got.group(0).startswith("unknown"):
        raise NotTried("this mod has no bridge to VISE scripts (no `script` command)")
    for n, (name, look) in enumerate(APP_PAGES):
        if n:
            t.cmd("script page " + name)
        t.g.sleep(1.5)
        t.shot("the %s page" % name, look)
    t.g.sleep(5)   # the test page goes after 6 s
    m = t.mark()
    t.cmd("script apps test")
    try:
        t.wait(r"meet: .+ booked|apps test: palmline: not tried", 10, since=m)
    except Miss:
        raise NotTried("no meetup booked within 10 s: a mod without the phone apps")
    results = {}
    end = time.time() + 220 * max(t.g.speed, 0.2)
    since = m
    while len(results) < 2:
        got = t.wait(r"apps test: (palmline|market): (ok|failed|not tried): (.*)", max(1, end - time.time()), since=since)
        since = None
        results[got.group(1)] = got
    t.ended()   # someone was moved about near the player: the next item waits as after a scene
    for got in results.values():
        t.note(got.group(0))
    failed = [g.group(0) for g in results.values() if g.group(2) == "failed"]
    # (2026-12-14, the lead) her profile's body details (one style a build): the line says what held and why the rest
    # did not. It passes with what held. A fail: no answer from the core, or her look not as it was at the end (it could
    # not be put back, or her CLOTHES still changed after the put-back: the core counts only the items that are not
    # persistent body items, which the look read after a keeper's put-back under-reports). None held but her look kept
    # (refused by the build, or the look reset and put back as she was): passes, with a note read at the look-over.
    for g in results.values():
        if g.group(2) != "ok":
            continue
        body = re.search(r"body details: ([^,;]+)", g.group(3))
        said = body.group(1) if body else ""
        # (2026-12-14 evening, the lead, `lookcheck` on Pricilla Pace) "still changed after the put-back" is true: the
        # game's copy and her own equipped state (IS_META_PED_USING_COMPONENT, which the core's checks now read) agreed
        # that a build of ours took 13 of her own items off for good and her keeper did not bring them back (body items
        # and her areola, unseen in wide pictures). Her clothes left changed after the put-back fail again, as a look
        # that could not be put back does.
        if re.search(r"no answer|could not be put back|still changed after the put-back", said):
            failed.append("%s: her profile's body details: %s" % (g.group(1), said))
        elif said.startswith("none of"):
            t.note("%s: her profile's body details: %s (none held; her look kept)" % (g.group(1), said))
    if failed:
        raise Miss("; ".join(failed))
    if all(g.group(2) == "not tried" for g in results.values()):
        raise NotTried("; ".join(g.group(3) for g in results.values()))


def door_spot(name):
    """A club's door in the people data (its `doors`: outside, where the street hookers stand)."""
    text = open(os.path.join(ROOT, "scripts", "lib", "hotcofvie_people.luau"), encoding="utf-8").read()
    doors = re.search(r"local doors = \{(.*?)\n\}", text, re.S)
    m = doors and re.search(r'\["%s"\] = \{ ([-\d.]+), ([-\d.]+), ([-\d.]+) \}' % re.escape(name), doors.group(1))
    return " ".join(m.groups()) if m else None


# (1.3.4, the lead's X2) The core's RESULT line at a scene's end: "dressed again: N of M as before the scene (why)", at once or
# once the last items are on (the dress-back's own limit is 12 s, the result right after it: 14 s here). A core before 1.3.4
# said "N of M dressed again as before the scene (why)", a result only without its ", K still loading" tail (with it, the
# result came later): the release check of 2026-12-16 read that first line as one and failed the club and the street.
DRESSED_RESULT = (r"^hotcoffee: (?:dressed again: (\d+) of (\d+) as before the scene \((.*)\)"
                  r"|(\d+) of (\d+) dressed again as before the scene \(([^)]*)\))$")


def dressed_again(t, m):
    """(Order 57) The core's result at a scene's end: everyone it undressed dressed again as before the scene. A Miss when
    it does not come or not all were dressed; the line otherwise (for the note)."""
    got = t.wait(DRESSED_RESULT, 14, since=m)
    done, of = (got.group(1), got.group(2)) if got.group(1) is not None else (got.group(4), got.group(5))
    if done != of:
        raise Miss("after the scene: " + got.group(0))
    return got.group(0)


@item("street", "street services (by %s's door, at night): a hooker made there; `script street test`: her first service (Hand) "
      "paid (the price in the wallet, the adult check), the scene of that service starts by itself and is then charged, "
      "stopped, the selection cleared, the money given back; a picture of the scene" % CLUB)
def i_street(t):
    """Street services (scripts/lib/hotcofvie_street.luau). The player is put at the club's door (a measured spot, outside)
    with the game's clock at 23:00 (put back after); the script makes a hooker near him there: up to 40 s. A mod without
    street services (no answer to `script street scan`): not tried. It leaves nothing selected, agreed or held, and the
    clock as it was."""
    m = t.mark()
    t.cmd("script street scan")
    try:
        t.wait(r"^street scan: ", 8, since=m)
    except Miss:
        raise NotTried("this mod has no street services (no answer to `script street scan`)")
    spot = door_spot(CLUB)
    if not spot:
        raise Miss("the people data has no door for %s" % CLUB)
    clock = t.ask("clock", r"clock: (\d+):(\d+)")
    was = "%s %s" % (clock.group(1), clock.group(2))
    if t.ask("hcstate", r"hcstate: on (\d)").group(1) == "1":
        t.stop_scene()
    t.rest()   # nobody just out of a scene is moved
    t.cmd("select clear")
    t.person = None
    m = t.mark()
    t.cmd("who player", "putback")
    t.wait(r"^Put back: (done|no outfit from the game recorded.*)", 12, since=m)
    tested = False
    try:
        t.cmd("clock 23 0")
        got = t.ask("goto " + spot, r"goto: (the player from|not now).*")
        if "not now" in got.group(0):
            raise Miss(got.group(0))
        t.at = None
        end, scan = time.time() + 40 * max(t.g.speed, 0.2), None
        while True:
            scan = t.ask("script street scan", r"street scan: (.*)", 10)
            if scan.group(1).startswith("offer ") or time.time() > end:
                break
            t.g.sleep(2)
        t.note(scan.group(0))
        if not scan.group(1).startswith("offer "):
            raise NotTried("no hooker near %s's door within 40 s: %s" % (CLUB, scan.group(1)))
        m = t.mark()
        tested = True
        t.cmd("cam 6", "script street test")
        sc = t.wait(r"street: scene (.+) started with|street test: (failed|not tried): ", 75, since=m)
        if sc.group(1):
            t.g.sleep(1.0)
            t.shot("the scene", "the player and the person from the street in a scene, on the pavement by the club")
        res = t.wait(r"street test: (ok|failed|not tried): (.*)", 30, since=m)
        t.ended()
        if res.group(1) == "not tried":
            raise NotTried(res.group(2))
        if res.group(1) != "ok":
            raise Miss(res.group(0))
        t.note(res.group(0))
        t.note("after the scene: " + dressed_again(t, m))   # (Order 57) the core, not the script's put back
    finally:
        t.cmd("who selected", "putback", "who player", "select clear", "partner agree clear")
        if tested:
            t.ended()
            t.rest()
        if t.places.get("open"):
            try:
                t.go("open")
            except Miss as e:
                t.note("not put back at the open place: %s" % e)
        t.cmd("clock " + was)
        t.g.sleep(3)
    left = t.ask("select info", r"select info: (nobody selected|(.+?);)")
    if left.group(2):
        raise Miss("the item left someone selected: %s" % left.group(0))


@item("tidy", "everything put back: clothes, options, nothing selected, no scene, the menu closed")
def i_tidy(t):
    m = t.mark()
    bad = r"not accepted|the game did not build it|the game code is not what this build has"
    t.locate()
    for who in ["player"] + ([t.partner_name().lower()] if t.facts.get("partner_near") else []) + (["selected"] if t.person else []):
        c = t.mark()
        t.cmd("who " + who, "putback")
        t.wait(r"^Put back: (done|no outfit from the game recorded.*)", 12, bad=bad, since=c)
        t.g.sleep(1.2)
    t.person = None
    t.release_partner()
    o = t.options
    t.cmd(*["option %s %s" % (k, o[k]) for k in sorted(BASE_OPTIONS) if k in o and k != "fit"])   # (X2) as the runner had them
    t.cmd("who player", "select clear", "camsig 0", "animstop", "option bonus %s" % o.get("bonus", "0"), "option fit %s" % o.get("fit", "0"),
          "cinema %s" % o.get("cinema", "1"), "hcwhere %s %s" % (o.get("where", "4"), o.get("flip", "0")),
          "cam %s" % o.get("camera", "6"), "hcauto %s" % o.get("auto", "1"), "cuddle force %s" % o.get("cuddle", "0"))
    st = t.ask("hcstate", r"hcstate: on (\d)")
    menu = t.ask("menustate", r"menustate: open (\d)")
    if st.group(1) != "0" or menu.group(1) != "0":
        raise Miss("left behind: a scene on %s, the menu open %s" % (st.group(1), menu.group(1)))
    t.g.sleep(1.0)
    t.shot("at the end", "the game as it was before: both dressed, standing, no HUD of ours, no black, nothing stuck")
    del m


BAD_LINES = (r"faulted", r"natives: .* has no id", r"\(the call failed\)", r"Camera: could not be made",
             r"dictionary .* did not load", r"not accepted \(items did not load", r"the game did not build it",
             r"the game code is not what this build has", r"is not where it was", r"cinema: black for \d+ ms",
             r"core: cannot", r"did not start \(", r"hotcoffee\.ini: .* left out",
             r"not worn: the build would leave her without",   # (2026-12-14) a build stopped before it lost her body items
             # (2026-12-15) the game's own prompts fell back to the mod's rows on the tested build (core_nprompt.inl); the
             # text setter's fault ("the game's text setter faulted") is caught by "faulted" above
             r"nprompt: .* is not where this game build has it", r"nprompt: \".*\" was not made",
             r"unknown command(?!: partner |: adultcheck\b|: bodydetails\b|: script\b|: hcconsent\b|: show\b)")
# (a mod without `adultcheck` fails the adults item for it, one without `bodydetails` or `script` leaves the body or
# the scripts item not tried:
# the log item does not count either a second time)


@item("log", "nothing in the mod's log of this run that should not be there")
def i_log(t):
    bad = re.compile("|".join(BAD_LINES))
    found = [l for _a, l in t.g.lines(t.began) if bad.search(l)]
    if found:
        raise Miss("%d line(s): %s" % (len(found), " | ".join(found[:6])))
    t.note("%d log lines read" % len(t.g.lines(t.began)))


# The order. The items with the story partner first, at the home place (the save's own: beside the bed): the game
# walks the partner off once a scene has let them go and takes them away for good some minutes after the start. The
# items that need no partner (menu, clothes, reload, animations) fill the waits the mod asks for after a scene
# (REST) before something that moves the pair. Then one move to the open place, for what is judged by its pictures:
# every camera view and every position. The story partner is held for that (the mod's `partner hold`) and brought
# over after the item with someone from the street; a mod without the command plays them with that person. A run
# without places plays everything where the player stands, with the story partner.
ORDER = ("load", "scripts", "where", "scene", "adults", "consent", "menu", "clothes", "body", "cinematic", "reload", "edge", "animations",
         "cuddle", "person", "cameras", "positions", "wall", "fit", "club", "apps", "street", "tidy", "log")
ITEMS.sort(key=lambda it: ORDER.index(it["id"]))


# ---------------------------------------------------------------- running it, and what it writes
# The release check plays the battery in two games (the lead, 2026-12-14): the full run died at the club about one time
# in two (a device removal, cause unknown: logged in each run's stderr, not chased), so the club and what follows play
# in a fresh game of their own. The first game: every item not in the second (up to positions and the fit, 1.3.4), then
# its own tidy and log; the second: where, club, apps, street, tidy, log. Results and pictures merge in one work
# folder, as they do for --only. A new item lands in the first game unless it is named here.
SECOND_GAME = ("where", "club", "apps", "street", "tidy", "log")


def release_games():
    """[the first game's items, the second's] (item ids, in the battery's order)."""
    ids = [it["id"] for it in ITEMS]
    first = [i for i in ids if i not in SECOND_GAME or i == "where"] + ["tidy", "log"]
    return [first, [i for i in ids if i in SECOND_GAME]]


def item_options(t, item_id):
    """(X2) An item's own options (ITEM_OPTIONS) set for it: {option: the value before} for those changed (an option the
    core does not know is left out). Put back by item_options_back after the item, however it ended."""
    back = {}
    for k, v in sorted(ITEM_OPTIONS.get(item_id, {}).items()):
        got = t.ask("option %s" % k, r"option %s(?:=(-?\d+)|: no such option)" % k)
        if got.group(1) is None or got.group(1) == v:
            continue
        t.ask("option %s %s" % (k, v), r"option %s=" % k)
        back[k] = got.group(1)
    if back:
        t.item["notes"].append("for this item: %s (put back after it)" % ", ".join("%s %s" % (k, ITEM_OPTIONS[item_id][k]) for k in back))
    return back


def item_options_back(t, back):
    for k, v in sorted(back.items()):
        t.cmd("option %s %s" % (k, v))


def run_items(t, only=None, skip=None):
    chosen = [it for it in ITEMS if (not only or it["id"] in only) and not (skip and it["id"] in skip)]
    # the preflight's facts are needed by most items
    if only and not any(it["id"] == "where" for it in chosen):
        chosen.insert(0, next(it for it in ITEMS if it["id"] == "where"))
    gone = None
    for it in chosen:
        rec = {"id": it["id"], "title": it["title"], "shots": [], "notes": [], "tries": 0}
        t.item = rec
        t0, since = time.time(), t.g.size()
        if gone:
            rec.update(status="not tried", why="the game stopped taking commands: %s" % gone)
        for attempt in range(it["tries"] if not gone else 0):
            rec["tries"] = attempt + 1
            back = {}
            try:
                if it["place"]:
                    t.go(it["place"])
                back = item_options(t, it["id"])
                it["fn"](t)
                rec.update(status="ok", why="")
                break
            except NotTried as e:
                rec.update(status="not tried", why=str(e))
                break
            except Miss as e:
                rec.update(status="FAILED", why=str(e))
                try:   # whatever the item left running or open
                    t.cmd("hcstop", "cuddle stop", "camsig 0", "select clear", "who player")
                    t.ended()
                    if t.ask("menustate", r"menustate: open (\d)").group(1) == "1":
                        t.cmd("key " + t.menu_key()[1])
                except GameGone as g:
                    gone = str(g)
                    break
                if not (e.again and attempt + 1 < it["tries"]):
                    break
                rec["notes"].append("try %d: %s" % (attempt + 1, e))
                t.rest()
            except GameGone as e:
                gone = str(e)
                rec.update(status="FAILED", why=gone)
                break
            finally:
                if back and not gone:   # (X2) the item's own options as they were, however it ended
                    try:
                        item_options_back(t, back)
                    except GameGone as e:
                        gone = str(e)
        if it["id"] == "scene" and not gone:
            # The game parks the story partner about two and a half minutes after the start (at home), and with all
            # the items the home ones no longer fit before (2026-12-13: cinematic, edge and cuddle not tried). The
            # scene item plays them as the game has them, unheld; from then on they are held (`partner hold`) through
            # the home items and the open place, and given back in tidy. A mod without the command: as before.
            try:
                t.hold_partner("from the scene item on (the game parks them about 2.5 minutes after the start)")
            except Miss as e:
                rec["notes"].append("the story partner not held after the scene item: %s" % e)
            except GameGone as e:
                gone = str(e)
        rec["seconds"] = round(time.time() - t0, 1)
        rec["log"] = t.tail(since, 12) if rec["status"] != "ok" else []
        t.results.append(rec)
        say("  [%s] %-10s %s%s" % ({"ok": "ok", "FAILED": "!!", "not tried": "--"}[rec["status"]], rec["id"], rec["title"],
                                   ("\n       " + rec["why"]) if rec["why"] else ""))
    return t.results


LOOK_INTRO = ("Look each picture over once. The log cannot see these: a letter drawn as \"?\" or a box, a body in the air or "
              "in the floor, a camera inside a wall or a head, a black screen that stayed, a HUD piece missing.")


def write_results(out, results, facts, title):
    """battery.json (kept between runs: an item run again replaces its last result), battery.md and shots.html."""
    path = os.path.join(out, "battery.json")
    old = json.load(open(path, encoding="utf-8")) if os.path.isfile(path) else {"items": []}
    order = [it["id"] for it in ITEMS]
    merged = {r["id"]: r for r in old.get("items", [])}
    for r in results:
        r["at"] = time.strftime("%Y-%m-%d %H:%M")
        merged[r["id"]] = r
    items = sorted(merged.values(), key=lambda r: order.index(r["id"]) if r["id"] in order else 99)
    doc = {"title": title, "facts": facts, "items": items, "written": time.strftime("%Y-%m-%d %H:%M")}
    with open(path, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1)
    md = ["# The battery: %s" % title, "", "- " + ran_with(facts), ""]
    for r in items:
        md.append("- [%s] **%s**: %s%s (%s s%s)" % ("x" if r["status"] == "ok" else " ", r["id"], r["title"],
                                                    "" if r["status"] == "ok" else ": **%s**: %s" % (r["status"], r["why"]),
                                                    r.get("seconds", "?"), ", %d tries" % r["tries"] if r.get("tries", 1) > 1 else ""))
        md += ["  - %s" % n for n in r.get("notes", [])]
        md += ["  - log: `%s`" % l.replace("`", "'") for l in r.get("log", [])]
    with open(os.path.join(out, "battery.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(md) + "\n")
    h = ["<!doctype html><meta charset=utf-8><title>Battery shots: %s</title>" % html.escape(title),
         "<style>body{font:14px Segoe UI,sans-serif;background:#16181c;color:#e8e8e8;margin:24px}"
         "h2{margin:28px 0 6px;font-size:16px}.bad{color:#ff8a8a}.grid{display:grid;grid-template-columns:repeat(auto-fill,"
         "minmax(420px,1fr));gap:14px}figure{margin:0;background:#22252b;padding:8px;border-radius:6px}"
         "img{width:100%;display:block;border-radius:3px}figcaption{padding:6px 2px 0;color:#bfc4cc}b{color:#fff}</style>",
         "<h1>%s</h1><p>%s</p>" % (html.escape(title), html.escape(LOOK_INTRO))]
    for r in items:
        if not r.get("shots"):
            continue
        h.append("<h2%s>%s: %s%s</h2><div class=grid>" % ("" if r["status"] == "ok" else " class=bad", html.escape(r["id"]),
                                                          html.escape(r["title"]),
                                                          "" if r["status"] == "ok" else " (%s)" % html.escape(r["status"])))
        for s in r["shots"]:
            h.append("<figure><a href=\"shots/%s\"><img loading=lazy src=\"shots/%s\"></a><figcaption><b>%s</b>: %s</figcaption>"
                     "</figure>" % (s["file"], s["file"], html.escape(s["tag"]), html.escape(s["look"])))
        h.append("</div>")
    with open(os.path.join(out, "shots.html"), "w", encoding="utf-8") as f:
        f.write("\n".join(h) + "\n")
    doc["sheets"] = contact_sheets(out, [("%s: %s" % (r["id"], s["tag"]), os.path.join(out, "shots", s["file"]))
                                         for r in items for s in r.get("shots", [])])
    with open(path, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1)
    return doc


def passed(doc, need=None):
    """Did every item pass (need: the ids that must be there; all of ITEMS when None)?"""
    by = {r["id"]: r["status"] for r in doc.get("items", [])}
    return all(by.get(i) == "ok" for i in (need or [it["id"] for it in ITEMS]))


PLACES_FILE = "battery.ini"   # in a kept saves folder: where the battery plays with that save


PLACE_NAMES = ("open", "home", "wall")   # the places a save's battery.ini may name (Run.go)


def read_places(save, given=None):
    """{"open": "x y z [heading]", "home": ...}: the save's battery.ini, then what the command line gave (it wins).
    A place that is not three or four numbers is an error said at once (GameGone: before anything is started)."""
    places = {}
    path = os.path.join(save, PLACES_FILE) if save else None
    if path and os.path.isfile(path):
        for line in open(path, encoding="utf-8", errors="replace"):
            line = line.split(";")[0].strip()
            if "=" in line:
                k, v = (x.strip() for x in line.split("=", 1))
                if k.lower() in PLACE_NAMES and v:   # (1.3.4, X3) the wall place too (it was dropped here)
                    places[k.lower()] = v
    for k, v in (given or {}).items():
        if v:
            places[k] = v
    for k, v in places.items():
        try:
            n = [float(x) for x in v.split()]
        except ValueError:
            n = []
        if len(n) not in (3, 4):
            raise GameGone("the %s place \"%s\" is not \"x y z [heading]\"" % (k, v))
    return places


def put_save(runner, save):
    """The runner's saves replaced by a copy of the folder `save` (a copy of a runner's data\\<title>\\saves, made
    when the save was right). The game saves by itself while it runs, so the save it would continue drifts: the story
    partner leaves, and the next start finds them gone."""
    if not os.path.isdir(save) or not any(files for _d, _s, files in os.walk(save)):
        raise GameGone("--save %s: no saves there" % save)
    for data in (os.path.join(runner, "data"), os.path.join(os.path.dirname(runner), "data")):
        for title in (os.listdir(data) if os.path.isdir(data) else []):
            saves = os.path.join(data, title, "saves")
            if os.path.isdir(saves):
                shutil.rmtree(saves)
                shutil.copytree(save, saves, ignore=shutil.ignore_patterns(PLACES_FILE))
                return saves
    raise GameGone("%s has no data\\<title>\\saves folder to put the save in (start the game there once)" % runner)


def someone_playing(g):
    """Is the game window in front (someone may be in it)?"""
    hwnd = g.window()
    return bool(hwnd) and user32.GetForegroundWindow() == hwnd


def battery(runner, exe, out, game=None, attach=False, keep=False, only=None, skip=None, version=None,
            places=None, cache=None, settle=20, title=None, save=None):
    """The whole battery in one runner folder; returns the results document (see write_results)."""
    g = Game(runner, exe)
    os.makedirs(out, exist_ok=True)
    places = read_places(save, places)
    running = bool(game_pids(runner))
    if attach and not running:
        raise GameGone("--attach: no game is running from %s" % runner)
    if not attach and running:
        raise GameGone("a game is already running from %s: close it, or use --attach" % runner)
    if attach and someone_playing(g):
        raise GameGone("the game window is in front: someone may be playing. Put another window in front first")
    if not attach:
        if not game:
            raise GameGone("--game <game folder> is needed to start the game")
        if save:
            say("== The save put back: %s" % put_save(runner, save))
        say("== Starting the game (%s)" % exe)
        secs, presses = g.start(game, out, cache, version)
        say("  in the world after %d s (%d presses of Enter / Space)" % (secs, presses))
        # the game's own opening (an animation can play before the player has control) is over, the partner comes
        # close: a scene started earlier can go wrong (the owner, 2026-12-13: wait at least 15 s)
        time.sleep(settle)
    say("== The battery%s" % ("".join(" (%s place: %s)" % kv for kv in sorted(places.items())) if places
                              else " (where the player stands: no places given)"))
    t = Run(g, out, version=version, attached=attach, places=places)
    # the VISE plugin ABI the host was loaded with: read here for every run, not only by the load item (a run with
    # --only that leaves load out wrote "ABI not seen" into the report's header, 2026-12-14)
    t.facts["vise_abi"] = host_abi(g)
    t.facts["switches"] = g.switches   # None when attached: not started here
    t.facts["stderr"] = g.stderr       # the runner's own lines (None when attached)
    t0 = time.time()
    try:
        results = run_items(t, only, skip)
    finally:
        took = time.time() - t0
        if not attach and not keep:
            say("== Stopping the game (Ctrl+C in its console)")
            if not g.stop():
                say("  the game did not stop on Ctrl+C: stop it by hand (Ctrl+C in its console; never kill it)")
    t.facts["seconds"] = round(took)
    doc = write_results(out, results, t.facts, title or "Hot CofVIe %s in %s" % (t.facts.get("version", "?"), runner))
    n = {s: len([r for r in doc["items"] if r["status"] == s]) for s in ("ok", "FAILED", "not tried")}
    say("== %d passed, %d failed, %d not tried, in %d s. %s" % (n["ok"], n["FAILED"], n["not tried"], took,
                                                               os.path.join(out, "battery.md")))
    say("   the pictures to look over: %s (or %s there: nine to an image)"
        % (os.path.join(out, "shots.html"), "sheet_1.jpg to sheet_%d.jpg" % len(doc["sheets"]) if doc.get("sheets") else "no sheets"))
    return doc


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "_ctrlc":
        ctrl_c_helper(int(sys.argv[2]))
        return 0
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runner", help="the runner folder (vodka.exe, or a LarpCity folder: larp.exe in its bin)")
    ap.add_argument("--game", help="the game folder (to start the game)")
    ap.add_argument("--out", help="where the results go (default: battery-out beside the runner)")
    ap.add_argument("--attach", action="store_true")
    ap.add_argument("--keep", action="store_true")
    ap.add_argument("--only")
    ap.add_argument("--skip")
    ap.add_argument("--open", help="\"x y z [heading]\": open, level ground for the scenes where the pair stand")
    ap.add_argument("--home", help="\"x y z [heading]\": beside the bed or sofa, for the furniture scenes")
    ap.add_argument("--save", help="a copy of the runner's saves folder, put back before the game starts; its "
                    "battery.ini names the places the battery plays in")
    ap.add_argument("--version")
    ap.add_argument("--cache", help="the runner's shader cache folder (LARP_CACHE_DIR)")
    ap.add_argument("--settle", type=int, default=20, help="seconds in the world before the first item (20)")
    ap.add_argument("--list", action="store_true", help="the items, and stop")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.list:
        for it in ITEMS:
            say("%-10s %s" % (it["id"], it["title"]))
        return 0
    if a.selftest:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # -I leaves the script's folder out
        import battery_selftest
        return battery_selftest.main()
    if not a.runner:
        ap.error("--runner is needed")
    found = runner_exe(os.path.abspath(a.runner))
    if not found:
        say("BATTERY STOPPED: %s has no vodka.exe or larp.exe (nor its bin\\)" % a.runner)
        return 1
    runner, exe = found
    split = lambda s: [x.strip() for x in s.split(",") if x.strip()] if s else None  # noqa: E731
    known = [it["id"] for it in ITEMS]
    for x in (split(a.only) or []) + (split(a.skip) or []):
        if x not in known:
            ap.error("no item \"%s\" (--list shows them)" % x)
    out = os.path.abspath(a.out or os.path.join(runner, "..", os.path.basename(runner) + "-battery"))
    try:
        doc = battery(runner, exe, out, game=a.game, attach=a.attach, keep=a.keep, only=split(a.only), skip=split(a.skip),
                      version=a.version, places={"open": a.open, "home": a.home}, cache=a.cache,
                      settle=a.settle, save=a.save)
    except GameGone as e:
        say("\nBATTERY STOPPED: %s" % e)
        return 1
    ran = split(a.only) or [i for i in known if i not in (split(a.skip) or [])]
    status = {r["id"]: r["status"] for r in doc["items"]}
    if any(status.get(i) == "FAILED" for i in ran):
        return 1
    return 0 if passed(doc, ran) else 2


if __name__ == "__main__":
    sys.exit(main())
