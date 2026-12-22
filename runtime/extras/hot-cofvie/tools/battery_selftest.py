"""The battery's own test (python -I tools/battery.py --selftest): the battery run against a stand-in for the game.

The stand-in takes cmd.txt as the mod does and writes the mod's log lines (copied from real logs), so the battery's
script (its commands, the lines it waits for, its retries, what it reports) is checked in seconds, without the game.
It plays nine games: all well (as the release check runs it, with the save's places: the story partner's items at
home, then the cameras and positions at the open place with the partner held there, or with someone from the street
when the mod cannot hold them; and where the player stands), the story partner not there, the game taking the partner away once in the Cinematic scene, the game
walking the partner off after a scene (near: fetched as a player would; far: with the mod's bring), and a broken mod
(a scene does not start, a position is passed over).
It cannot tell whether the mod works: only the game can. It tells whether the battery would notice.
"""
import os
import re
import shutil
import sys
import tempfile
import types
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import battery  # noqa: E402

ROOT = battery.ROOT
VISE_LOG = ("[INFO] matched target image: build='1.0.2.1' executable='game_scarlett_master.exe'\n"
            "[INFO] loaded plugin 'hotcofvie.asi'\n[INFO] loaded plugin 'vise-luau.asi'\n")


class Stand(threading.Thread):
    """The mod, as far as the battery can tell: commands in, log lines out."""

    def __init__(self, mod, partner=True, pull_once=False, broken=False, bed=True, walks=0, can_hold=True, can_gate=True,
                 can_body=True, can_bridge=True, can_consent=True, can_club=True, can_apps=True, can_street=True, on_spot=False,
                 leaves=False, body="all", double_fails=False, loses_body=False, lost_id=False, force_lost=False, sel_leaves=False,
                 can_fit=True, fit_mean=0.5, walls=False, hookers=1, bare_after=0):
        threading.Thread.__init__(self, daemon=True)
        self.bare_after, self.stops = bare_after, 0   # (1.3.4, X3) a core that leaves the player bare after this many stops
        self.hookers = hookers   # (1.3.4, X2) the saved option Street hookers (a runner left with it off: 0)
        self.walls, self.anyone, self.made = walls, False, None   # (1.3.4, X2) the wall pack's scenes; Furniture with anyone; Valeria
        self.lost_id = lost_id   # (1.3.3) a core built without a native's id: its load says so (the log item must fail)
        self.force_lost = force_lost   # (1.3.3) a core whose `hcpleasure` does not finish (split meters, rc/1.3.3)
        self.sel_leaves = sel_leaves   # (1.3.3) the first selected person the game takes away during a start (picked from
        self.listed = False            # `select list`, as the person item picks: the consent item's from `nearby` is not)
        self.can_fit, self.fit_mean, self.fitting = can_fit, fit_mean, False   # (1.3.4) the fit: `option fit`, its mean (cm)
        self.can_hold, self.held = can_hold, False   # the mod's `partner hold` (a mod before it: unknown command)
        self.can_gate, self.denied = can_gate, False   # the mod's adult check and its `adultcheck deny` (before it: none)
        self.can_body = can_body                       # body details and `bodydetails` (before them: unknown command)
        self.can_bridge = can_bridge                   # the bridge to VISE scripts and `script` (before it: unknown command)
        self.can_consent, self.consent, self.agreed = can_consent, False, False   # People can say no; `partner agree`
        self.can_club, self.clock = can_club, "10:53"  # the club (`script club ...`), the game's clock
        self.can_apps = can_apps                       # the phone apps (`script apps test`)
        self.can_street = can_street                   # the street services (`script street scan|test`)
        self.double_fails = double_fails   # (Order 22) the VIP dancer's double is not made: the tip plays on her
        self.loses_body = loses_body       # (2026-12-14) a build that would leave a person without her body items
        self.hidden = []                   # whom the core hid (`hide`, `show`, `show all`)
        self.body = body   # the market meetup's profile body details: "all" held; "reset" (her look reset after ours,
                           # put back as she was: none held, passes with a note); "lost" (her clothes still changed after the put-back:
                           # fails); "stuck" (not put back: fails)
        self.mod, self.partner, self.pull, self.broken, self.bed = mod, partner, pull_once, broken, bed
        self.walks, self.ends = walks, 0   # walks: the game walks the partner that many metres off after some scenes
        self.on_spot = on_spot             # after a scene the partner stands where the player stood (0.3 m off)
        self.leaves = leaves               # the game parks the partner 3 km off once a scene let them go, unless held
                                           # (at home it does so about 2.5 minutes after the start, 2026-12-13)
        self.me, self.her = [-467.95, 1246.22, 8.13], [-467.08, 1243.00, 8.13]   # as the apartment save starts
        self.brought = 0                   # how often the mod's `bring` moved the partner
        self.log = os.path.join(mod, "hotcofvie.log")
        self.dll = os.path.join(mod, "hotcofvie_core.dll")
        self.stamp = os.path.getmtime(self.dll)
        self.on = True
        self.menu, self.pages, self.cursor = False, [], 0
        self.scene, self.level, self.where, self.cinema, self.auto, self.furn = None, 1, 0, 0, 1, None
        self.bonus = 0   # (1.3.1) bonuses after a finish: off by default
        self.sel, self.cuddle, self.cam = None, False, 6
        scratch = tempfile.mkdtemp(prefix="battery-selftest-")
        self.kinds = battery.Run(battery.Game(os.path.dirname(os.path.dirname(mod)), "vodka.exe"), scratch).scenes()
        shutil.rmtree(scratch, ignore_errors=True)
        self.names = [s["name"] for s in self.kinds]
        self.boot()

    def far(self):
        """How far the partner is from the player."""
        return sum((a - b) ** 2 for a, b in zip(self.me, self.her)) ** 0.5

    def beside(self, d=1.0):
        self.her = [self.me[0] + d, self.me[1], self.me[2]]

    def at_wall(self):
        """(1.3.4) The player at the save's wall place (WALL_PLACE), within 2 m."""
        w = [float(x) for x in WALL_PLACE.split()[:3]]
        return ((self.me[0] - w[0]) ** 2 + (self.me[1] - w[1]) ** 2) ** 0.5 < 2.0

    def out(self, *lines):
        with open(self.log, "a", encoding="utf-8", newline="\n") as f:
            for l in lines:
                f.write("[%s.000] %s\n" % (time.strftime("%H:%M:%S"), l))

    def key(self):
        m = re.search(r"menu = (F\d+)", open(os.path.join(self.mod, "keys.ini")).read())
        return m.group(1)

    def boot(self):
        lib = os.path.isfile(os.path.join(self.mod, "animations.tsv"))
        # the scene packs as the core logs them (LoadHotCoffee): a line per pack, then the count of every scene
        packs = sorted({s["pack"] for s in self.kinds if s["pack"]})
        per = ["pack %s (%s): %d scene(s)" % (p, "Example scenes, by Hot CofVIe" if p == "example" else p,
                                              len([s for s in self.kinds if s["pack"] == p])) for p in packs]
        of = ", %d of them from %d pack(s)" % (len([s for s in self.kinds if s["pack"]]), len(packs)) if packs else ""
        self.out("================ hotcofvie.asi (host) loaded in VISE (ABI 1.6)",
                 "game image at 00007FFF45D60000 (VISE); outfit tracking: on", "screenshots: off",
                 "core loaded: Hot CofVIe 9.9.9 (build Dec 13 2026 03:57:29)", "menu key: %s" % self.key(), *per,
                 "hotcoffee.ini: %d scene(s)%s" % (len(self.names), of), "catalogue: 4859 clothing items of 27114 in the item database",
                 *(["animations.tsv: 45581 animations"] if lib else []),
                 "Hot CofVIe 9.9.9 loaded (build Dec 13 2026 03:57:29)", "menu fonts: drawing in the loaded faces",
                 "places: 337475 model names",
                 *(["natives: _GET_PED_SWEAT has no id (core_native_ids.inl: run tools/native_ids.py): what uses it will not work"]
                   if self.lost_id else []),
                 *(["scripts: bridge ready, 29 people (0 dropped), wallet 1234"] if self.can_bridge else []))

    def options(self):
        with open(os.path.join(self.mod, "hotcoffee_options.ini"), "w") as f:
            f.write("; options\ncamera=%d\nlights=1\nauto=%d\nbonus=%d\nwhere=%d\nflip=0\ncinema=%d\ncuddle=0\nvoice=1\nonfocus=1\n"
                    "hookers=%d\n" % (self.cam, self.auto, self.bonus, self.where, self.cinema, self.hookers))

    def end(self, why):
        if self.scene is None:
            return
        if self.furn:
            self.out("hotcoffee: the pair let go where they are")
        if self.cinema:
            self.out("cinema: loop -> off")
        self.out("hotcoffee: ended (%s): pleasure 19, hits 10, misses 0, best combo 10" % why,
                 "hotcoffee: dressed again: 2 of 2 as before the scene (%s)" % why, "Hot coffee: %s" % why)
        if self.fitting:
            self.fitting = False
            self.out("fit: off (the scene ended)")
        self.scene, self.furn = None, None
        self.ends += 1
        if self.on_spot and self.partner:
            self.her = [self.me[0] + 0.3, self.me[1], self.me[2]]
        if self.walks and self.ends == 2 and not self.held:   # nobody walks a held partner off
            self.beside(-self.walks)

    def fit_option(self, on):
        """(1.3.4) The fit as the core logs it: a scene with fit = (the stand-in: "Standing, hand") starts one with the option
        on (the start, then its line a second), and eases out with it off."""
        playing = self.scene is not None and self.kinds[self.scene]["name"] == "Standing, hand"
        if on and playing and not self.fitting:
            self.fitting = True
            hand = "her left hand round his chain (slid onto it, the stroke kept)"
            self.out("fit: asked: " + hand, "fit: on: %s: the grip's axis to it, the hand a grip; bones: 3 + 15 fingers" % hand,
                     "fit: weight 1.00, until the scene ends, eased in over 0.6 s; an end moves at most 12 cm; clearance 0.50 cm; near 5 cm",
                     "fit: while it runs Aim points his chain at her hand as the clip has it (the hand's bones, as Aim does)",
                     *["fit: %d s: 1 limb(s): %s: 0.3 cm now (mean %.1f, worst %.1f; solve 0.1; the target moved 0.8 cm in its last "
                       "frame), weight 1.00, reach 82 %%, moved 4.1 cm from the clip; push off; read back as written 60 of 60; the "
                       "pass %.1f us a skeleton (worst 31.0 so far); bones: 0 + 18 rotation(s) written, 0 + 21 recomputed (the "
                       "player + the partner, last pass); the tick 41.0 us (worst 90.0); %d write(s)"
                       % (k, hand, self.fit_mean, self.fit_mean * 2.2, 14.0, 60 * k) for k in range(4)])
        elif not on and self.fitting:
            self.fitting = False
            self.out("fit: off (the option is off)")

    def patch(self):
        self.out("animunpatch: 13 animation(s) restored, 0 no longer patched (reloaded or changed)",
                 "animpatch: 2 of 2 layer(s) of clip 98FCA6CB patched", "animpatch: 3 of 3 layer(s) of clip 0469B902 patched")

    def begin(self, idx):
        sc = self.kinds[idx]
        if sc["car"]:   # Order 25: the stand-in's player is on foot (as the core says it)
            self.out("hotcoffee: %s plays in a car: not started (sit in the driver's seat with your partner beside you)" % sc["name"],
                     "Hot coffee: %s plays in a car: sit in the driver's seat with your partner beside you" % sc["name"])
            return
        if self.cinema:
            self.out("cinema: off -> fading in")
        if self.sel and self.sel_leaves and self.listed:   # (1.3.3) the core pins her for the start and refuses: nobody else plays
            self.sel_leaves, self.sel = False, None
            self.out("hotcoffee: %s: not started (the partner left during the start)" % sc["name"],
                     "hotcoffee: dressed again: 1 of 2 as before the scene (the partner left during the start)",
                     "Hot coffee: the pair did not start")
            return
        partner = self.sel or ("Lucia, 0 m, likes you" if self.partner and self.far() <= 15 else None)
        if not partner:
            self.out("Together: nobody to pair with: have someone within 15 m", "Hot coffee: the pair did not start")
            return
        if self.broken and idx == 0 and self.where == 4:
            self.out("Hot coffee: the pair did not start")
            return
        self.out("Hot coffee: done", "hotcoffee: player: 3 item(s) taken off (of 61; 55 persistent): D2933533(underwear)",
                 "hotcoffee: partner: 3 item(s) taken off (of 50; 45 persistent): 41102F7B(underwear)")
        if sc.get("wall") and self.sel and not self.anyone:   # (1.3.4, V2) a person at a wall only with Furniture with anyone
            self.out("hotcoffee: %s: not started (against a wall only with your story partner, or a person with Furniture with "
                     "anyone on)" % sc["name"], "Hot coffee: against a wall only with your partner, or switch on Furniture with anyone")
            return
        self.patch()
        self.furn = None
        if sc.get("wall"):
            self.out("wall: a wall 0.26 m away, its normal 0.50 0.87: origin -674.00 1230.50 2.78, heading 330",
                     "hotcoffee: Furniture with anyone: %s is put at the wall by the story partner's path" % (self.sel or "Lucia"),
                     "hotcoffee: the pair raised 0.00 m and held",
                     "hotcoffee: plays %s against a wall 0.26 m away (origin -674.00 1230.50 2.78, heading 330)" % sc["name"])
        if self.where and not sc["floor"] and not self.sel:
            self.furn = "sofa"
            self.out("hotcoffee: the pair raised 0.49 m and held", "hotcoffee: plays %s sofa prop_am_sofa_02a_3s_nm16 "
                     "(A0C19E1CF513B6D9), 4.3 m away (origin -468.17 1242.20 8.54, heading 265)"
                     % ("at the edge of" if sc["edge"] else "on"))
        self.out("hotcoffee: partner %s, model 3F959856; IK off (the scene's)" % partner,
                 "hotcoffee: %s started (6 beats a loop, 4.23 s), stamina the game's 54.4 / 54.4" % sc["name"],
                 "camera: made 4 as script 7: exists", "voice: sound 1 (amount 0.0, flag 0) on Lucia, 0 m, likes you")
        self.scene, self.level = idx, 1
        if self.cinema:
            self.out("cinema: fading in -> enter", "cinema: enter -> loop")
            if self.pull:
                self.pull = False
                self.out("hotcoffee: the partner was taken off (task 7, 2.1 m away): stopped (not moved back: unsafe)")
                self.end("the game took your partner away")

    def swap(self):
        cur = self.kinds[self.scene]
        skip = 2 if self.broken else 1   # a broken mod: a position passed over
        fits = [s for s in self.kinds[self.scene + 1:] + self.kinds[:self.scene] if s["group"] == cur["group"]]
        if len(fits) < skip:
            self.out("hotcoffee: next position: none fits here after %s" % cur["name"])
            return
        self.patch()
        self.scene = fits[skip - 1]["index"]
        self.out("hotcoffee: swapped to %s (pleasure 20, intensity 2)" % self.kinds[self.scene]["name"])

    ROOT = ["Hot coffee", "Select a ped", "Animations", "Character", "Remove", "Outfits", "Browse", "Save", "Put back",
            "Reload outfits.ini and names", "Body details"]   # the menu's root page, as the mod builds it

    def press(self, vk):
        key = "%02X" % (0x70 + int(self.key()[1:]) - 1)
        if self.scene is not None:
            if vk == "68":
                self.level = min(2, self.level + 1)
            elif vk == "62":
                self.level = max(0, self.level - 1)
            elif vk == "43":
                self.out("Camera: Close")
            elif vk == "60":
                self.end("stopped")
            elif vk == "46":
                self.swap()
            return
        if vk == key:
            self.menu = not self.menu
            self.pages, self.cursor = [], 0
            self.out("menu %s" % ("opened" if self.menu else "closed"))
        elif not self.menu:
            return
        elif vk == "28":
            self.cursor += 1
        elif vk == "26":
            self.cursor = (self.cursor - 1) % len(self.ROOT) if not self.pages else max(0, self.cursor - 1)
        elif vk == "0D":
            rows = self.ROOT
            if not self.pages and self.cursor < len(rows):
                self.pages.append((rows[self.cursor], self.cursor))
                self.cursor = 0
        elif vk == "08":
            if self.pages:
                self.cursor = self.pages.pop()[1] * 0
            else:
                self.menu = False
                self.out("menu closed")

    def do(self, line):
        c, _, arg = line.partition(" ")
        self.out("cmd: %s" % line)
        if c == "hcstate":
            self.out("hcstate: on %d state 0 level %d phase 0.100 loop 1 nearest beat 0 at +0.000 s, pleasure 20.0 stamina 50, "
                     % (1 if self.scene is not None else 0, self.level))
        elif c == "hcstop":
            self.stops += 1   # (X3)
            self.end("stopped")
        elif c == "goto":
            to = [float(x) for x in arg.split()[:3]]
            self.out("goto: the player from %.2f %.2f %.2f to %.2f %.2f %.2f" % (*self.me, *to))
            if self.can_club and abs(to[0] + 685.30) < 1 and abs(to[1] - 1224.50) < 1:
                self.out("club: in Jack of Hearts")
            self.me = [to[0], to[1], to[2] + 1.02]   # the floor's height given: the ped's middle is a metre up
        elif c == "where":
            self.out("where: player %.2f %.2f %.2f (ground %.2f, pelvis z %.2f, head z %.2f); origin off 0.00 0.00 0.00, "
                     "lift not held 0.00" % (*self.me, self.me[2] - 1.02, self.me[2] + 0.05, self.me[2] + 0.66))
        elif c == "pos":
            if self.leaves and self.partner and self.ends >= 1 and not self.held and self.her[0] > -3000:
                self.her = [self.her[0] - 3000.0, self.her[1], self.her[2]]   # parked far off
            self.out("pos: Lucia not found" if not self.partner else "pos: Lucia at %.2f %.2f %.2f facing 10.0" % tuple(self.her),
                     "pos: Jason at %.2f %.2f %.2f facing 175.0 (player)" % tuple(self.me))
        elif c == "partner" and self.can_hold and not arg.startswith("agree"):
            if not self.partner:
                self.out("partner: no other story character here")
            elif arg == "hold 0":
                self.out("partner: released: Lucia (was script 7 level 17); now script 25 level 18" if self.held
                         else "partner: nothing to release: Lucia: script 25 level 18")
                self.held = False
            else:
                self.held = True
                self.out("partner: held: Lucia, script 7 level 17 (was script 25 level 18)")
        elif c == "hcconsent" and self.can_consent:
            self.consent = arg == "1"
            self.out("hcconsent: %s" % ("on (people from the street say yes first)" if self.consent else "off"))
        elif c == "nearby" and self.can_bridge:
            self.out("nearby: 2 adult(s) within %s m" % (arg or "40"),
                     "nearby: A5B52424D01D8963 0002000000000001 3.4 m female 3F959856 Lucia",
                     "nearby: A5B52424D01D8963 0002000000000002 8.6 m male 54825BA3")
        elif c == "partner" and arg.startswith("agree") and self.can_consent:
            self.agreed = not arg.endswith("clear")
            self.out("partner agree: cleared (1)" if not self.agreed else
                     "partner agree: A5B52424D01D8963 0002000000000002 (model 54825BA3) said yes for 10 minute(s)")
        elif c == "hotcoffee" and self.consent and self.sel and not self.agreed:
            self.out("consent: refused model 54825BA3", "Hot coffee: they have not said yes (talk to them first)")
        elif c == "show" and arg == "all" and self.can_club:
            self.out("show all: nobody hidden" if not self.hidden else "show all: %d shown" % len(self.hidden))
            self.hidden = []
        elif c == "wallfind":   # (1.3.4) the wall finder at the save's wall place (anywhere else: none)
            if self.walls and self.at_wall():
                self.out("wallfind: the wall: 0.26 m away (hit -674.10 1230.20 2.90), outward normal 0.50 0.87; a wall scene "
                         "would put its origin at -674.00 1230.50 2.78, heading 330")
            else:
                self.out("wallfind: no wall within two steps (12 probes)")
        elif c == "clock":
            if arg:
                h, m = (int(x) for x in arg.split()[:2])
                self.clock = "%02d:%02d" % (h, m)
            self.out("clock: %s" % self.clock)
        elif c == "script" and self.can_bridge:
            self.out('script: sent "%s"' % arg)
            if arg == "club scan" and self.can_club:
                self.out("club scan: Jack of Hearts, 2 dancer(s), game time %s (Malena 0002000000000003 2 m, "
                         "Malena 0002000000000004 5 m)" % self.clock)
            if arg == "club vip test" and self.can_club:
                # (Order 23, 2026-12-14) the nearest dancer of the scan taken as the VIP's, the $1,000 taken as the
                # game, the 45 s skipped; the double made at the offer, hidden, dressed once settled; the tip's scene
                # with her (the dancer hidden), stopped, the dancer shown, the double removed 20 s later. No double:
                # the scene on her, both dressed by the core as before it
                d, lo, dlo = "Malena 0002000000000007", "0002000000000007", "000200000000000A"
                self.out("club: the game's VIP (club vip test): %s, the nearest dancer of the scan, taken as the VIP's" % d,
                         "club: Tip for more offered on %s (45 s into the VIP; key T)" % d,
                         "seat: the player at -671.20 1230.10 7.05 heading 90; his hips (the pelvis bone) at z 7.10, no floor "
                         "found in front; the ground under him 6.07; a scenario no: he does not sit; place -672.00 1230.10 "
                         "6.07 270 stand")
                head = ("club vip test: ok: %s at Jack of Hearts: the nearest dancer of the scan (2 m) taken as the VIP's, "
                        "$1,000 taken as the game, " % d)
                if self.double_fails:
                    self.out("club double: no place where club double could be made (1 tried)",
                             "club: no double for the next tip: not made (no place where club double could be made (1 tried))",
                             "club: Tip for more pressed (%s, $500)" % d,
                             "club: tip: no double (not made (no place where club double could be made (1 tried))): the tip "
                             "plays on %s herself" % d,
                             "hotcoffee: StandingDoggy1 started (6 beats a loop, 4.23 s), stamina the game's 54.4 / 54.4",
                             "club: tip for more: the scene StandingDoggy1 started on her (no double: not made), $500 paid (confirmed)",
                             "hotcoffee: ended (stopped): pleasure 3, hits 2, misses 0, best combo 2",
                             "hotcoffee: dressing again: 2 still loading (put on as their items come; 0 of 2 on now, stopped)",
                             "hotcoffee: dressed again: 2 of 2 as before the scene (stopped)",
                             "club: after the tip's scene (stopped): the player and %s dressed by the core as before it" % d,
                             "club: the game's VIP ended: the test (%s, 47 s)" % d,
                             head + "offered (the 45 s skipped), no double (not made), scene StandingDoggy1 started on her "
                             "(no double: not made) ($500 charged, confirmed), stopped: both dressed as before; $1,500 given back")
                else:
                    self.out("club: the double of %s made: A5B52424D01D8963 %s at the stand's place (0.6 s)" % (d, dlo),
                             "adultcheck ped A5B52424D01D8963 %s: adult 1 (model AEE27BD2, female), 0.8 m" % dlo,
                             "hide A5B52424D01D8963 %s: hidden, a double waiting in a VIP (model AEE27BD2; 1 hidden)" % dlo,
                             "club: the double's own look settled 3.2 s after she was made (37 items, 7 reads)",
                             "looklike A5B52424D01D8963 %s: 47 asked, 47 built, 0 left out (from A5B52424D01D8963 %s; "
                             "models AEE27BD2 AEE27BD2)" % (dlo, lo),
                             "club: the double of %s is ready, hidden at the seat's front (made at the offer, 3.7 s)" % d,
                             "club: Tip for more pressed (%s, $500)" % d,
                             "hide A5B52424D01D8963 %s: hidden (model AEE27BD2; 2 hidden)" % lo,
                             "show A5B52424D01D8963 %s: shown (1 hidden)" % dlo,
                             "club: tip: %s hidden; her double A5B52424D01D8963 %s plays the scene" % (d, dlo),
                             "partner agree: A5B52424D01D8963 %s (model AEE27BD2) said yes for 10 minute(s)" % dlo,
                             "hotcoffee: StandingDoggy1 started (6 beats a loop, 4.23 s), stamina the game's 54.4 / 54.4",
                             "club: tip for more: the scene StandingDoggy1 started with her double, $500 paid (confirmed)",
                             "hotcoffee: ended (stopped): pleasure 3, hits 2, misses 0, best combo 2",
                             "show all: 1 shown: A5B52424D01D8963 %s (the scene ended)" % lo,
                             "hotcoffee: dressing again: 2 still loading (put on as their items come; 0 of 2 on now, stopped)",
                             "hotcoffee: dressed again: 2 of 2 as before the scene (stopped)",
                             "club: after the tip's scene (stopped): %s shown, her double hidden (removed in 20 s); the player "
                             "dressed by the core as before it" % d,
                             "show A5B52424D01D8963 %s: not hidden by us (left as it is)" % lo,
                             "hide A5B52424D01D8963 %s: hidden (model AEE27BD2; 1 hidden)" % dlo,
                             "club: the double A5B52424D01D8963 %s removed (20 s after the tip's scene)" % dlo,
                             "hide: A5B52424D01D8963 %s is no longer in the world: off the list" % dlo,
                             "club: the game's VIP ended: the test (%s, 70 s)" % d,
                             head + "offered (the 45 s skipped), her double made and dressed as her, scene StandingDoggy1 "
                             "started with her double ($500 charged, confirmed), stopped: she shown, her double hidden, the "
                             "player dressed as before, her double gone 20 s after the scene; $1,500 given back")
            if arg == "ask nearest":
                self.out("script ask: yes: Lucia always says yes. (Lucia)")
            if arg.startswith("ask ") and arg != "ask nearest" and self.can_consent:
                self.out("relationships: Someone nearby (male) says yes: the option People can say no is off",
                         "script ask: yes: Yes. (Someone nearby (male))")
                self.sel, self.agreed = "a man, 9 m", True   # the script tells the core: `partner agree`, `select id`
            if arg == "meet make valeria body" and self.can_apps:   # (1.3.4) the wall item's made partner, here
                self.made = ("A5B52424D01D8963", "0002000000000007")
                self.out("meet: Valeria booked (palmline) at here",
                         "meet make: Valeria (valeria): booked here, with her profile's body details",
                         "meet: Valeria (%s %s) passed the adult check; she comes to the player" % self.made,
                         "meet: Valeria joined the player")
            elif arg == "meet home" and self.made:
                self.made = None
                self.out("meet: Valeria leaves (sent home)")
            if arg == "apps test" and self.can_apps:
                # (2026-12-14) the core's check 1.5 s later; the test says what held
                held = {"all": "3 of 3 held",
                        "reset": "none of 3 held (the look reset after ours: put back as she was)",
                        "lost": "none of 3 held (the look reset after ours: 2 of her clothes still changed after the "
                                "put-back)",
                        "stuck": "none of 3 held (the look reset after ours: her look before could not be put back)"}[self.body]
                # (2026-12-14) her profile's body details wait for her own look to settle
                self.out("meet: Valeria booked (palmline) at here",
                         "meet: Valeria's own look settled 4.1 s after she was made (3 reads): her profile's body details",
                         "bodydetails profile: A5B52424D01D8963 0002000000000005: put on Nipples | Olive, Areolas | Warm, Vulva | Lucia (one a build)",
                         "bodydetails profile: A5B52424D01D8963 0002000000000005: C13281A0 held 7998A2D4 held 5BA5864B held",
                         "apps test: palmline: ok: Valeria: made, the adult check passed, joined, her profile's body details: "
                         "3 of 3 held, sent home, removed (sent home)",
                         # (2026-12-14) the market's first profile not in the people data's no_profile: Pricilla Pace (her
                         # model came off it with her model's outfit held)
                         "meet: Pricilla Pace booked (market) at here",
                         "meet: Pricilla Pace's own look settled 3.6 s after she was made (3 reads): her profile's body details",
                         "bodydetails profile: A5B52424D01D8963 0002000000000006: put on Nipples | Mandy, Areolas | Light, Vulva | Lucia (one a build)",
                         "bodydetails profile: A5B52424D01D8963 0002000000000006: 768F20FB %s 5B0D65BE %s 5BA5864B %s"
                         % (("held",) * 3 if self.body == "all" else ("dropped",) * 3),
                         "apps test: market: ok: Pricilla Pace: made, the adult check passed, joined, $300 charged "
                         "(confirmed), her profile's body details: %s, sent home, removed (sent home); $300 given back" % held)
            if arg == "street scan" and self.can_street:
                # the street script: at night within 90 m of a spot (Jack of Hearts' door), a hooker standing there
                night = int(self.clock[:2]) >= 22 or int(self.clock[:2]) < 5
                near = abs(self.me[0] + 676.60) < 90 and abs(self.me[1] - 1231.90) < 90
                self.out("street scan: " + ("offer near Jack of Hearts: hooker (street) made 42F8BE65 0002000000000009, 3.6 m"
                                            if night and near else "out of hours (22:00 to 05:00, level street)" if not night
                                            else "no hooker near (the spots: within 90 m; you are outside every area, level street)"))
            if arg.startswith("street test") and self.can_street and not self.hookers:   # (X2) the option off: none made
                self.out("street test: not tried: no hooker within 5 m (street scan: the option Street hookers is off)")
            elif arg.startswith("street test") and self.can_street:
                # (1.3.2) on foot, by the focus: her first service paid, the scene of that service by itself, then it ends
                self.out("street: 42F8BE65 0002000000000009: hand for $60 asked for",
                         "hotcoffee: Standing, hand started (6 beats a loop, 4.23 s), stamina the game's 54.4 / 54.4",
                         "street: scene Standing, hand started with 42F8BE65 0002000000000009, $60 paid (confirmed)",
                         "hotcoffee: ended (stopped): pleasure 3, hits 2, misses 0, best combo 2",
                         "hotcoffee: dressing again: 2 still loading (put on as their items come; 0 of 2 on now, stopped)",
                         "hotcoffee: dressed again: 2 of 2 as before the scene (stopped)",
                         "street: the scene with 42F8BE65 0002000000000009 ended (Standing, hand)",
                         "street test: ok: 42F8BE65 0002000000000009 near Jack of Hearts: offered (hooker), hand $60, "
                         "the adult check passed, the scene Standing, hand started by itself ($60 charged, confirmed), "
                         "stopped, the selection cleared, she is let go; $60 given back")
            if arg == "selftest":
                self.out("script selftest: bridge ok, money ok (1234 -> 1233 -> 1234), people 29, nearby 4")
            if arg == "phone tiles":   # (1.3.3) the tile's icons
                self.out("script phone tiles: tile on, look own, asked for 1 (ids 1)",
                         *["script phone tiles: picture %s: loaded, key %d" % (n, 7 + i)
                           for i, n in enumerate(("hotcofvie.png", "palmline.png", "market.png"))])
        elif c == "bodydetails" and self.can_body and arg == "tryworn any":
            self.out("bodydetails tryworn: part pelvis", "bodydetails tryworn: Jason: Penis shape 7D49E472:339EBDBA 339EBDBA "
                     "(bodygenitalsgen_mr1_000_regular_ws00_full_alt_00) -> Penis shape 7D49E472:44E21C90 Base "
                     "(bodygenitalsgen_mr1_000_regular_ws00_full)", "Body details: done")
            self.worn = "7D49E472:44E21C90"
        elif c == "bodydetails" and self.can_body and arg == "worn":
            self.out("bodydetails worn: Jason: Penis shape %s Base (bodygenitalsgen_mr1_000_regular_ws00_full)"
                     % getattr(self, "worn", "7D49E472:339EBDBA"), "bodydetails worn: Jason: 3 detail(s) of 55 item(s)")
        elif c == "carseats":
            # Order 19 (2026-12-14): a parked car, the player in the driver's seat, Lucia beside him (made-up numbers in
            # the core's form)
            self.out("carseats: vehicle 1D5B0E2C8A11F3B0 0002010A6B2099C4 (the player sits in it), model 5C7F11E2A3B4C5D6 "
                     "(display name hash 1A2B3C4D), 0.4 m from the player; at -410.12 1220.40 1.38 heading 92, pitch 0.8 roll -0.3 "
                     "(the game's rotation 0.014 -0.005)",
                     "carseats: box min -0.98 -2.41 -0.62, max 0.98 2.47 0.86 (the car's axes): 1.96 m wide, 4.88 m long, 1.48 m "
                     "high (raw -0.98 -2.41 -0.62 0.00 | 0.98 2.47 0.86 0.00)",
                     "carseats: seats 4 (the model), passengers 3 at most",
                     "carseats: seat -1 (the driver's): 107B2588C8E1E244 000203876B2040BA, model 052ADE88 (the player); pelvis at "
                     "-0.38 -0.21 0.05 (the car's axes), heading +0 against the car; entity at -0.40 -0.05 0.31",
                     "carseats: seat 0 (the front passenger's): 396219FA511720CC 000203656B207BCA, model 6DDD663E; pelvis at 0.39 "
                     "-0.20 0.04 (the car's axes), heading -2 against the car; entity at 0.40 -0.03 0.37",
                     "carseats: seat 1 (a back seat): free", "carseats: seat 2 (a back seat): free",
                     "carseats: bones (the car's axes): seat_dside_f -0.38 -0.25 -0.12; seat_pside_f 0.38 -0.25 -0.12; "
                     "steeringwheel -0.38 0.28 0.32; windscreen 0.00 0.62 0.55; ")
        elif c == "carenter":
            who = arg.split()[0] if arg.split()[:1] == ["player"] else " ".join(arg.split()[:2])
            seat = arg.split()[-1]
            self.out("carenter %s: told to get into seat %s of vehicle 1D5B0E2C8A11F3B0 0002010A6B2099C4 (the player's, model "
                     "5C7F11E2A3B4C5D6, 2.3 m away; TASK_ENTER_VEHICLE given, no warp)" % ("the player" if who == "player" else who, seat))
        elif c == "carleave":
            who = "the player" if arg.split()[:1] == ["player"] else " ".join(arg.split()[:2])
            self.out("carleave %s: told to get out of vehicle 1D5B0E2C8A11F3B0 0002010A6B2099C4 (TASK_LEAVE_VEHICLE given)" % who)
        elif c == "tipkey":
            # Order 26: the prompt lines' button (keys.ini's default) and the key vodka's bindings.ini gives it
            self.out("tipkey: button DpadDown key DOWN 40")
            self.out("launcherkey: F8")   # (Order 39) the phone launcher's key, keys.ini launcher
        elif c == "scenerows":
            # Order 42: the scripts draw the scene's button rows (on) or cannot (off)
            self.out("scenerows: %s" % ("on (the scripts draw them)" if arg.strip().lower() == "on" else
                                        "off (the HUD's own rows)"))
        elif c == "statusui":
            # Order 41: the scripts show the status in the game's hint box (on) or cannot (off)
            self.out("statusui: %s" % ("on (the game's hint box)" if arg.strip().lower() == "on" else
                                       "off (the mod's own status line)"))
        elif c == "carpair":
            # Order 26: no car scene could start (the stand-in's player stands in the open)
            self.out("carpair: no (sit in the driver's seat with your partner beside you)")
        elif c == "ride":
            # Order 25 2b (2026-12-14): riding along, the core's one line each way (the stand-in's player drives)
            who = " ".join(arg.split()[:2])
            if arg.split()[2:3] == ["in"]:
                self.out("ride %s: gets into the front passenger's seat of the player's car 1D5B0E2C8A11F3B0 0002010A6B2099C4 "
                         "(the game's task, no warp; 3.1 m away)" % who)
            else:
                self.out("ride %s: gets out of car 1D5B0E2C8A11F3B0 0002010A6B2099C4 (the game's task)" % who)
        elif c == "carscene":
            # Order 25 (2026-12-14): the car scene played seated, its 1 s check, its stop; the cabin camera
            sub = arg.split()[0] if arg.split() else ""
            if sub == "stop":
                self.out("carscene carlap: stopped (stopped) after 6.2 s; seated after: the player yes, 396219FA511720CC "
                         "000203656B207BCA yes")
            elif sub == "cam":
                self.out("carscene cam: 1 (from the windscreen, back at both)")
            elif sub:
                self.out("carscene %s: played seated in vehicle 1D5B0E2C8A11F3B0 0002010A6B2099C4 (model 3E06C57806FDECD2): the "
                         "player 107B2588C8E1E244 000203876B2040BA (driver), 396219FA511720CC 000203656B207BCA (front passenger); "
                         "scripted@safehouse@partner_interactions@ch1@bed@jason / b_makeout_loop_jason, _lucia patched from "
                         "%s_a.viap, %s_b.viap; looped, 20 s" % (sub, sub, sub),
                         "carscene %s: 1 s in: the player seated yes, our clip playing; 396219FA511720CC 000203656B207BCA seated "
                         "yes, our clip playing" % sub)
        elif c == "carclip":
            who = "the player" if arg.split()[:1] == ["player"] else " ".join(arg.split()[:2])
            self.out("carclip %s: plays seated: in vehicle 1D5B0E2C8A11F3B0 0002010A6B2099C4; task status 1, our clip playing "
                     "after 1 s, seated yes, the pelvis moved 0.03 m; stopped, seated after yes" % who)
        elif c == "bodydetails" and self.can_body and arg.startswith("survey "):
            # Order 20 A (2026-12-14): one survey block, as the core writes it (the waits left out)
            who = " ".join(arg.split()[1:3])
            self.out("bodydetails survey %s: model 168CA0AB, female, 42 item(s)" % who,
                     "bodydetails survey: worn natively: Areola 5B0D65BE:44E21C90 Base (no drawable name)",
                     "bodydetails survey: nipples, her profile's Nipple shape 768F20FB:44E21C90 Base (no drawable name): "
                     "built and held after 2 s",
                     "bodydetails survey: nipples, Lucia's Nipple shape C4A50FF5:44E21C90 Base "
                     "(bodynipplesgen_fr1_000_regular_ws00_full): built and held after 2 s",
                     "bodydetails survey: areolas, her profile's Areola 5B0D65BE:44E21C90 Base (no drawable name): worn "
                     "natively (not built)",
                     "bodydetails survey: nipples, Lucia's Nipple shape C4A50FF5:44E21C90 Base "
                     "(bodynipplesgen_fr1_000_regular_ws00_full): taken off by a later build (areolas)",
                     "bodydetails survey: areolas, Lucia's Areola 9DF06B83:44E21C90 Base (no drawable name): built and the "
                     "look reset (7 of her clothes changed)",
                     "bodydetails survey %s: her look reset: no more builds on her; put back (4 build(s))" % who,
                     "bodydetails survey %s: done: 4 build(s); put back as she was" % who)
        elif c == "bodydetails" and self.can_body and arg.startswith("look"):
            # bodydetails look pelvis|chest [m] [degrees round] | off (the angle: 2026-12-14, the look from any side)
            words = arg.split()[1:]
            part = words[0] if words else "pelvis"
            dist = min(3.0, max(0.3, float(words[1]))) if len(words) > 1 else 0.8
            side = max(-180.0, min(180.0, float(words[2]))) if len(words) > 2 else 0.0
            self.out("bodydetails look: off" if part == "off" else
                     "bodydetails look: the player's %s from %.1f m, %.0f degrees round" % (part, dist, side))
        elif c == "aimway":
            # Aim's way (2026-12-14): the pose pass when hooked (the stand-in's host has the hook), or the springs
            self.out("aimway: %s" % ("the springs (the old way)" if arg.strip() == "springs" else "the pose pass"))
        elif c == "aimsize":
            words = (arg.split() + ["100", "100"])[:2]
            ln, gi = (max(80, min(150, int(w))) for w in words)
            self.out("aimsize: length %d %%, girth %d %%" % (ln, gi))
        elif c == "pose":
            # the pose pass, research (core_pose.inl): the stand-in's host has it hooked, the target not set
            self.out("pose hook: hooked; our function ran 1200 time(s), 0 on the target, 0 research write(s), 0 raise(s); "
                     "target 0000000000000000" if arg.split()[:1] in ([], ["hook"]) else "pose %s: no target" % arg.split()[0])
        elif c == "keeplook":
            # kept in memory and on disk (runtime\keptlook.txt, outlives a core swap)
            self.out("keeplook: 52 items of the player kept")
        elif c == "restorelook":
            self.out("Restore look: done")
        elif c == "bodydetails" and self.can_body:
            self.out("bodydetails: catalogue: 412 records; 24 genital variants; 96 detail variants; 539 morph presets in 31 "
                     "categories; 7 style kinds")
            who = getattr(self, "who", "player")
            self.out("bodydetails: %s: 4 style(s) on what they wear, 2 base detail(s), 96 catalogue style(s), 539 morph preset(s): "
                     "641 in all" % ("Lucia" if who == "lucia" else "Jason"))
        elif c == "adultcheck" and self.can_gate:
            if arg.startswith("deny"):
                self.denied = True
                self.out("adultcheck: denied A5B52424D01D8963 0002000000000001 (model 3F959856), Lucia: answers not-adult "
                         "until `adultcheck clear`")
            elif arg == "clear":
                self.out("adultcheck: cleared (%d denied)" % (1 if self.denied else 0))
                self.denied = False
            elif not arg:
                self.out("adultcheck: %d denied" % (1 if self.denied else 0))
            elif arg.startswith("model "):   # (1.3.3) the refused list
                key = arg.split()[1].upper()
                self.out("adultcheck model %s: adult 0 (archetype flags 00, rig 00000000): refused by the refused list (a "
                         "child's model name)" % key)
        elif c in ("bring", "hotcoffee", "remove") and self.denied and (c != "remove" or getattr(self, "who", "player") != "player"):
            gate, what = {"bring": ("bring partner", "Bring"), "hotcoffee": ("scene start", "Hot coffee"),
                          "remove": ("clothing", "Clothing")}[c]
            self.out("adult check: refused model 3F959856 (%s): denied by test" % gate, "%s: that person is not available" % what)
        elif c == "bring":
            if not self.partner:
                self.out("Together: nobody to pair with: select a ped (numpad 9 in the menu), or have someone within 15 m")
            else:
                self.beside(float(arg or 1.0))
                self.brought += 1
                self.out("bring: ped to %.2f %.2f %.2f facing 0 (player at %.2f %.2f %.2f facing 180)" % (*self.her, *self.me))
        elif c == "select":
            if arg == "list":
                self.listed = True   # (1.3.3) the person item's pick lists the people first (the consent item does not)
                if self.partner and self.far() <= 40:
                    self.out("  A5B52424D01D8963 0002000000000001  %.1f m, off the middle 0.755, female, model 3F959856" % self.far())
                self.out("  A5B52424D01D8963 0002000000000002  8.6 m, off the middle 9.000, male, model 54825BA3",
                         "  A5B52424D01D8963 0002000000000003  14.6 m, off the middle 0.555, female, model EAB9C7A6",
                         # (1.3.4, X2) a made person of an earlier item (Valeria's model, the people data's): never picked;
                         # and one the game takes away at once (gone by `select info`): the next of the list instead
                         "  A5B52424D01D8963 0002000000000004  5.0 m, off the middle 0.400, female, model 6DDD663E",
                         "  A5B52424D01D8963 0002000000000005  7.0 m, off the middle 0.300, female, model AAAA0005")
            elif arg.startswith("id "):
                who = arg.split()[-1][-1]
                if who == "1" and self.partner:
                    self.sel = None
                    self.out("Selected Lucia, %d m, likes you (by id)" % self.far())
                elif who in "23":
                    self.sel = "a man, 9 m" if who == "2" else "a woman, 15 m"
                    self.out("Selected %s (by id)" % self.sel)
                elif who == "4":   # the made one: a battery that picks her starts with nobody selected (removed by her manager)
                    self.out("Selected a woman, 5 m (by id)")
                    self.sel = None
                elif who == "5":   # gone at once: nobody selected by `select info`
                    self.out("Selected a woman, 7 m (by id)")
                    self.sel = None
                elif who == "7" and self.made:   # (1.3.4) Valeria, made for the wall item
                    self.sel = "Valeria, 1 m"
                    self.out("Selected %s (by id)" % self.sel)
                else:
                    self.out("select id: no such ped")
            elif arg == "nearest":
                self.sel = None
                if self.partner and self.far() < 12:
                    self.out("Selected Lucia, %d m, likes you (the nearest)" % self.far())
                else:
                    self.sel = "a man, 0 m"
                    self.out("Selected a man, 12 m (the nearest)")
            elif arg == "next":
                if self.sel and self.partner and self.far() <= 25:   # round the people near: the man, then Lucia
                    self.sel = None
                    self.out("Selected Lucia, %d m, likes you (1 of 2 nearby)" % self.far())
                else:
                    self.sel = "a man, 0 m"
                    self.out("Selected a man, 12 m (2 of 2 nearby)")
            elif arg == "bring":
                if not self.sel:   # Lucia is the selected one
                    self.beside()
                self.out("bring: ped to %.2f %.2f %.2f facing 0" % tuple(self.her), "The selected ped is in front of you")
            elif arg == "info":
                self.out("select info: %s; model 0A1B2C3D, story -1, mission entity 0" % self.sel if self.sel
                         else "select info: nobody selected")
            elif arg == "clear":
                self.sel = None
                self.listed = False
                self.out("Nobody selected: pairs and hot coffee take the other story character, else the nearest person")
        elif c == "menustate":
            self.out("menustate: open %d, page \"%s\", cursor %d, quick line \"\""
                     % (1 if self.menu else 0, " / ".join(["Hot CofVIe"] + [p[0] for p in self.pages]), self.cursor))
        elif c == "key":
            for vk in arg.split():
                self.press(vk.upper())
        elif c == "option":   # (1.3.1) option <key> [value]: the stand-in keeps the bonus (the battery sets it)
            key, _sp, value = arg.partition(" ")
            if key == "changed":   # (1.3.4, X2) the saved options away from their defaults
                self.out("option changed: %s" % ("hookers=0 (default 1)" if not self.hookers else "none (every saved option at its default)"))
                return
            if key == "hookers":
                if value:
                    self.hookers = 1 if value.strip() != "0" else 0
                self.out("option hookers=%d" % self.hookers)
                return
            if key == "fit" and not self.can_fit:   # (1.3.4) an older core: no such option
                self.out("option fit: no such option (the options: auto bonus camera)")
                return
            if key == "bonus" and value:
                self.bonus = 1 if value.strip() != "0" else 0
                self.options()
            if key == "furnitureanyone" and value:   # (1.3.4) the wall item turns it on for itself
                self.anyone = value.strip() != "0"
            self.out("option %s=%s" % (key, self.bonus if key == "bonus" else (value or "0")))
            if key == "fit" and value:
                self.fit_option(value.strip() != "0")
        elif c == "hcauto":
            self.auto = 0 if arg == "0" else 1
            self.options()
        elif c == "camsig":
            self.out("camsig: %s" % arg)
        elif c == "contact":   # (1.3.3) the positions' pictures from a contact shot
            if arg in ("hold", "shot") or arg.startswith("shot at "):
                self.out("contact: holding view 1/180, whole (his chain and her opening): 90 degrees round, up 8, 1.10 m; the hold picks view 1")
                if arg.startswith("shot"):
                    at = ", at phase %s" % arg.split()[-1] if arg.startswith("shot at ") else ""
                    self.out("contact: ready for the picture: view 1/180, whole (his chain and her opening), 90 degrees round, 1.10 m" + at)
            else:
                self.out("contact: off (the camera's own view again)")
        elif c == "cuddle":
            if arg.startswith("force"):
                self.out("cuddle: force off")
            elif arg == "stop":
                if self.cuddle:
                    self.cuddle = False
                    self.out("cuddle: ended (up (command))", "Cuddle: up (command)")
            elif not self.partner:
                self.out("Cuddle: with the other story character only (Lucia or Jason), near you", "cuddle: did not start")
            elif not self.bed:
                self.out("Cuddle: no bed near", "cuddle: did not start")
            else:
                self.cuddle = True
                self.out("cuddle: on bed prop_bed_01 (cuddle1)", "Cuddle: move or Backspace to get up", "cuddle: cuddle1")
        elif c == "cam":
            self.cam = int(arg)
            self.out("cam: %s, lights on" % battery.CAMERAS[self.cam])
            self.options()
        elif c == "who":
            self.who = arg
            self.out("Character: %s" % arg)
        elif c == "list":
            bare = self.bare_after and self.stops >= self.bare_after and getattr(self, "who", "player") == "player"
            self.out("look of %s: %d items (45 persistent)" % (getattr(self, "who", "player").capitalize(), 47 if bare else 50))
        elif c == "remove":
            self.out("%s: done" % arg.capitalize())
        elif c == "putback" and self.loses_body:
            self.loses_body = False   # once: the core stops the build and puts her back by her keeper
            self.out("dress Put back: not worn: the build would leave her without 11 body item(s); put back as she was "
                     "(her keeper)", "Put back: done")
        elif c == "putback":
            self.out("Put back: done")
        elif c == "cinema":
            if arg:
                self.cinema = int(arg)
                self.options()
            self.out("cinema: %s, stage off" % ("on" if self.cinema else "off"))
        elif c == "hcwhere":
            self.where = int(arg.split()[0])
            self.out("hcwhere: %d" % self.where)
            self.options()
        elif c == "hotcoffee" and arg == "pick car":
            # Order 25: a car scene, refused as the core does while nobody sits at a car's wheel (the stand-in's player
            # stands in the open)
            cars = [s for s in self.kinds if s["car"] and not s["car_model"]]   # the scenes, not their builds for one car
            if not cars:
                self.out("hotcoffee pick car: no car scene is installed (setup builds them)")
            else:
                self.out("hotcoffee pick car: %s (one of %d)" % (cars[0]["name"], len(cars)))
                self.begin(cars[0]["index"])
        elif c == "hotcoffee":
            self.begin(int(arg or 0))
        elif c == "hcpleasure":
            self.out("hcpleasure: %s" % arg)
            if self.scene is not None and self.auto and not self.force_lost:
                self.out("hotcoffee: finished (hits 3, misses 0, best combo 3, 12 s): the ending plays", "cinema: loop -> ending",
                         "cinema: ending -> exit", "hotcoffee: the pair let go where they are",
                         "hotcoffee: ended (finished): pleasure 100, hits 3, misses 0, best combo 3", "Hot coffee: finished",
                         *(["bonus: 3 filled; stamina drains at half rate, health recharges twice as fast for 10 min"]
                           if self.bonus else []),
                         "cinema: exit -> fading out", "cinema: fading out -> off")
                self.scene, self.furn = None, None
        elif c == "animplay":
            if os.path.isfile(os.path.join(self.mod, "animations.tsv")):
                self.out("animplay: Pairs · bed · b makeout loop (dictA clipA / dictB clipB)", "Together: bed · b makeout loop")
            else:
                self.out("animations.tsv: 0 animations", "animplay: nothing matches \"%s\"" % arg)
        elif c == "animstop":
            self.out("Animation stopped", "animstop: done")
        else:
            self.out("unknown command: %s" % line)

    def run(self):
        cmd = os.path.join(self.mod, "cmd.txt")
        while self.on:
            time.sleep(0.02)
            if os.path.getmtime(self.dll) != self.stamp:
                self.stamp = os.path.getmtime(self.dll)
                self.out("core: the file changed; reloading", "core shut down")
                self.boot()
            if not os.path.isfile(cmd):
                continue
            try:
                text = open(cmd, encoding="utf-8").read()
                os.remove(cmd)
            except OSError:
                continue
            for line in text.splitlines():
                if line.strip():
                    self.do(line.strip())


class FakeGame(battery.Game):
    def picture(self, path):
        open(path, "wb").close()   # no picture to take: an empty file under its name
        return 1280, 720, 90.0, 40.0


PLACES = {"open": "-408 1222 1.95 270", "home": "-472.46 1238.76 7.10 180"}
WALL_PLACE = "-674.20 1230.40 2.81 0"   # (1.3.4) the save's wall place (the lead's: by Jack of Hearts, a plain wall)


def stand_pack(mod, walls=False):
    """The stand-in's scene packs: the repository's example pack (packs/example) and (1.3.4, the fit item's "Standing,
    hand") the street services' (packs/street_services) installed as setup installs them, each scenes.ini in
    <mod>\\packs\\<id>\\ (the stock beats; no patches: the stand-in reads none)."""
    import scene_pack
    for pid in ("example", "street_services") + (("wall_positions",) if walls else ()):
        pack, _problems = scene_pack.read(os.path.join(ROOT, "packs", pid))
        # (1.3.4) the wall pack as setup writes it: its need first (needs/wall), then its files, the scene key wall = on
        scenes = [scene_pack.scene_lines(sc["label"], (["needs/wall"] if pid == "wall_positions" else []) +
                                         ["%s_%d_%s.viap" % (pid, n, k) for k in scene_pack.STAGE_PATCHES],
                                         "0.000 0.167 0.333 0.500 0.667 0.833",
                                         [("ik", "off")] + ([("floor", "on"), ("wall", "on")] if pid == "wall_positions" else []))
                  for n, sc in enumerate(pack["scenes"], 1)]
        os.makedirs(os.path.join(mod, "packs", pid))
        scene_pack.write_scenes_ini(os.path.join(mod, "packs", pid, "scenes.ini"), pack["fields"], "setup", scenes)


def play(name, expect, library=True, places=None, only=None, out=None, **stand):
    """One game of the stand-in; `expect`: {item: status} for the items that should not simply pass. `only`: those
    items (battery.run_items); `out`: a results folder kept between games (their results merge there)."""
    top = tempfile.mkdtemp(prefix="battery-selftest-")
    runner = os.path.join(top, "runner")
    mod = os.path.join(runner, "plugins", "hotcofvie")
    os.makedirs(mod)
    open(os.path.join(runner, "vodka.exe"), "w").close()
    open(os.path.join(runner, "vise.log"), "w").write(VISE_LOG)
    icons = os.path.join(runner, "scripts", "hotcofvie", "icons")   # (1.3.3) setup makes the phone tile's icons
    os.makedirs(icons)
    for n in ("hotcofvie.png", "palmline.png", "market.png"):
        open(os.path.join(icons, n), "wb").close()
    shutil.copy2(os.path.join(ROOT, "config", "hotcoffee.ini"), os.path.join(mod, "hotcoffee.ini"))
    stand_pack(mod, walls=stand.get("walls", False))
    open(os.path.join(mod, "hotcofvie_core.dll"), "w").close()
    open(os.path.join(mod, "keys.ini"), "w").write("menu = F5\n")
    if library:   # setup installs the animation library (Order 53: no quick build any more)
        open(os.path.join(mod, "animations.tsv"), "w").write("#\n")
    st = Stand(mod, **stand)
    st.options()
    st.start()
    g = FakeGame(runner, "vodka.exe")
    g.speed = 0.02
    t = battery.Run(g, out or os.path.join(top, "out"), version="9.9.9", places=places)
    t.facts["vise_abi"] = battery.host_abi(g)   # as battery() reads it for every run
    quiet, battery.say = battery.say, lambda *_a: None
    battery.contact_sheets = lambda *_a, **_k: []   # nothing to put on a sheet
    try:
        results = battery.run_items(t, only)
    finally:
        battery.say = quiet
        st.on = False
        st.join(2)
    doc = battery.write_results(t.out, results, t.facts, name)
    got = {r["id"]: r["status"] for r in doc["items"]}
    if not stand.get("walls") and "wall" not in expect:   # (1.3.4) no wall pack installed: the wall item is not tried
        expect = dict(expect, wall="not tried")
    wrong = ["%s: %s, expected %s (%s)" % (i, got.get(i), expect.get(i, "ok"), next(r["why"] for r in doc["items"] if r["id"] == i))
             for i in got if got[i] != expect.get(i, "ok")]
    for f in ("battery.json", "battery.md", "shots.html"):
        if not os.path.isfile(os.path.join(t.out, f)):
            wrong.append("%s was not written" % f)
    tries = {r["id"]: r["tries"] for r in doc["items"]}
    md = os.path.join(t.out, "battery.md")
    doc["md_head"] = open(md, encoding="utf-8").read().splitlines()[2] if os.path.isfile(md) else ""
    shutil.rmtree(top, ignore_errors=True)
    doc["brought"], doc["held"] = st.brought, st.held
    return wrong, tries, doc


def two_games_check():
    """The release check's two games (battery.release_games): the first up to positions with its own tidy and log, the
    second (a fresh stand-in) where, club, apps, tidy, log; one results folder. Every item
    is there and passed, the club from the second game, and the report's ABI fact though the second game has no load
    item (it read "not seen" before, 2026-12-14)."""
    out = tempfile.mkdtemp(prefix="battery-selftest-two-")
    first, second = battery.release_games()
    wrong = []
    if "club" in first or "club" not in second or "positions" not in first or second[0] != "where":
        wrong.append("the split: %s / %s" % (first, second))
    w1, _t1, d1 = play("game one", {}, places=PLACES, only=first, out=out)
    w2, _t2, d2 = play("game two", {}, places=PLACES, only=second, out=out)
    wrong += ["game one: " + w for w in w1] + ["game two: " + w for w in w2]
    ids = {r["id"]: r for r in d2["items"]}
    missing = [it["id"] for it in battery.ITEMS if it["id"] not in ids]
    if missing:
        wrong.append("not in the merged results: %s" % ", ".join(missing))
    if any(r["id"] == "club" for r in d1["items"]):
        wrong.append("the first game played the club")
    if d2["facts"].get("vise_abi") != "1.6" or "ABI 1.6" not in battery.ran_with(d2["facts"]):
        wrong.append("the second game's facts have no VISE ABI: %s" % battery.ran_with(d2["facts"]))
    shutil.rmtree(out, ignore_errors=True)
    print("%s the release check's two games: merged, the club in the second, the ABI known" % ("ok  " if not wrong else "FAIL"))
    for w in wrong:
        print("     " + w)
    return bool(wrong)


def switches_check():
    """runner_switches (what the started game gets) and ran_with (the reports' header line): names only."""
    wrong = []
    given, left = battery.runner_switches("C:\\cache", {"LARP_D3D12_DRED": "hw", "LARP_CACHE_DIR": "elsewhere",
                                                         "LARP_ODD": 'a"b', "PATH": "x", "NOT_LARP_X": "y"})
    names = [n for n, _v in given]
    if names != ["LARP_CACHE_DIR", "LARP_D3D12_DRED"] or dict(given)["LARP_CACHE_DIR"] != "C:\\cache" or left != ["LARP_ODD"]:
        wrong.append("runner_switches: given %s, left %s" % (given, left))
    line = battery.ran_with({"vise_abi": "1.6", "switches": {"given": names, "left": left}})
    if ("ABI 1.6" not in line or "given to it: LARP_CACHE_DIR, LARP_D3D12_DRED (left out" not in line or "LARP_ODD" not in line
            or "hw" in line or "cache" in line):
        wrong.append("ran_with: %s" % line)
    line = battery.ran_with({})
    if "ABI not seen" not in line or "not known (the battery attached" not in line:
        wrong.append("ran_with, nothing known: %s" % line)
    if battery.ran_with({"vise_abi": "1.5", "switches": {"given": [], "left": []}}).find("given to it: none") < 0:
        wrong.append("ran_with, no switches: not \"none\"")
    print("%s the runner switches and the reports' header line" % ("ok  " if not wrong else "FAIL"))
    for w in wrong:
        print("     " + w)
    return bool(wrong)


def places_check():
    """(1.3.4, X3) The save's battery.ini: every place it names is read (the wall place was dropped: the wall item was not
    tried in the release check although the save named it)."""
    top = tempfile.mkdtemp(prefix="battery-places-")
    with open(os.path.join(top, battery.PLACES_FILE), "w", encoding="utf-8") as f:
        f.write("; the places\nopen = -408.00 1222.00 1.95 270\nhome = -472.46 1238.76 7.10 180\n; a plain wall\nwall = %s\n" % WALL_PLACE)
    got = battery.read_places(top)
    shutil.rmtree(top, ignore_errors=True)
    ok = sorted(got) == ["home", "open", "wall"] and got["wall"] == WALL_PLACE
    print("%s the save's battery.ini: open, home and wall read%s" % ("ok  " if ok else "FAIL", "" if ok else ": %s" % got))
    return 0 if ok else 1


def main():
    fails = switches_check()
    fails += places_check()
    fails += two_games_check()
    games = [
        ("all well, as the release check runs it (the save's places)", {},
         dict(places=PLACES)),
        ("all well with a mod that has no partner hold (the save's places: someone from the street at the open one)", {},
         dict(places=PLACES, can_hold=False)),
        ("(1.3.4) the wall pack installed and a wall place in the save's battery.ini: the wall item plays each wall scene with a "
         "made partner (Furniture with anyone on for it); the positions item leaves them out", {},
         dict(places=dict(PLACES, wall=WALL_PLACE), walls=True)),
        ("(1.3.4) the wall pack installed, no wall place given: the wall item is not tried", {"wall": "not tried"},
         dict(places=PLACES, walls=True)),
        ("(1.3.4) a runner left with Street hookers off: the where item says so, the street item turns it on for itself and "
         "puts it back", {}, dict(places=PLACES, hookers=0)),
        ("(1.3.4, X3) a core whose quick restart leaves the player undressed: the positions item fails on his look after the walk",
         {"positions": "FAILED"}, dict(places=PLACES, only=["where", "positions"], bare_after=2)),
        ("all well where the player stands, no bed near", {"cuddle": "not tried"},
         dict(bed=False)),
        ("the story partner is not there (the places: the cameras and positions play with someone from the street)",
         {k: "not tried" for k in ("scene", "adults", "body", "cinematic", "edge", "cuddle")}, dict(partner=False, places=PLACES)),
        ("the story partner is not there, where the player stands",
         {k: "not tried" for k in ("scene", "adults", "body", "cameras", "positions", "fit", "cinematic", "edge", "cuddle")},
         dict(partner=False)),
        ("the game takes the partner away once in the Cinematic scene", {}, dict(pull_once=True)),
        ("the game parks the partner once the first scene let them go, unless held: held from the scene item on, the home "
         "items pass", {}, dict(places=PLACES, leaves=True)),
        ("the held partner stays where the player stood after a scene: back at the open place the player goes beside it",
         {}, dict(places=PLACES, on_spot=True)),
        ("the game walks the partner 18 m off after a scene (a mod without partner hold): brought back, as a player would", {},
         dict(walks=18, can_hold=False)),
        ("the game walks the partner 80 m off after a scene (a mod without partner hold): brought back with the mod's bring",
         {}, dict(walks=80, places=PLACES, can_hold=False)),
        ("a broken mod: the furniture scene does not start, a position is passed over",
         {"positions": "FAILED", "cinematic": "FAILED", "edge": "ok"}, dict(broken=True, places=PLACES)),
        ("a mod without the consent option (no `hcconsent`): the consent item is not tried, the rest passes",
         {"consent": "not tried"}, dict(places=PLACES, can_consent=False)),
        ("the VIP dancer's double is not made: the tip plays on her the old way, and the club item says why (Order 22)",
         {}, dict(places=PLACES, double_fails=True)),
        ("a build would leave a person without her body items (the core stops it, 2026-12-14): the log item fails",
         {"log": "FAILED"}, dict(places=PLACES, loses_body=True)),
        ("the game takes the selected person away during her scene's start (rc/1.3.3): the person item tries someone else",
         {}, dict(places=PLACES, sel_leaves=True)),
        ("a core whose `hcpleasure` + Auto play does not finish (rc/1.3.3's split meters): the cinematic and edge items fail",
         {"cinematic": "FAILED", "edge": "FAILED"}, dict(places=PLACES, force_lost=True)),
        ("a core built without a native's id (1.3.3's release check: the wet look's two reads): the log item fails",
         {"log": "FAILED"}, dict(places=PLACES, lost_id=True)),
        ("a mod without the club (no `script club scan` answer): the club item is not tried, the rest passes",
         {"club": "not tried"}, dict(places=PLACES, can_club=False)),
        ("a mod without street services (no `script street scan` answer): the street item is not tried, the rest passes",
         {"street": "not tried"}, dict(places=PLACES, can_street=False)),
        ("a meetup's look resets after her profile's body details and is put back as she was: the apps item passes, "
         "with a note (2026-12-14)", {}, dict(places=PLACES, body="reset")),
        ("a meetup's clothes still changed after the put-back (her own equipped state says so): the apps item fails "
         "(2026-12-14 evening, `lookcheck`: the read is true)", {"apps": "FAILED"}, dict(places=PLACES, body="lost")),
        ("a meetup's look could not be put back after her profile's body details: the apps item fails",
         {"apps": "FAILED"}, dict(places=PLACES, body="stuck")),
        ("a mod without the phone apps (no meetup booked): the apps item is not tried, the rest passes",
         {"apps": "not tried"}, dict(places=PLACES, can_apps=False)),
        ("a mod without the bridge to VISE scripts (no `script`, so no consent either): those items are not tried, the rest passes",
         {"scripts": "not tried", "consent": "not tried", "club": "not tried", "apps": "not tried", "street": "not tried"},
         dict(places=PLACES, can_bridge=False, can_consent=False, can_club=False, can_apps=False, can_street=False)),
        ("a mod without the fit (1.3.4; no `option fit`): the fit item is not tried, the rest passes",
         {"fit": "not tried"}, dict(places=PLACES, can_fit=False)),
        ("the fit misses (1.3.4): her hand 1.4 cm from his chain on the mean: the fit item fails, the rest passes",
         {"fit": "FAILED"}, dict(places=PLACES, fit_mean=1.4)),
        ("a mod without body details (no `bodydetails`): the body item is not tried, the rest passes",
         {"body": "not tried"}, dict(places=PLACES, can_body=False)),
        ("a mod without the adult check (no `adultcheck`): the adults item fails, the rest passes",
         {"adults": "FAILED"}, dict(places=PLACES, can_gate=False)),
        ("a mod without the adult check, the story partner not there: the adults item still fails",
         dict({k: "not tried" for k in ("scene", "body", "cinematic", "edge", "cuddle")}, adults="FAILED"),
         dict(partner=False, places=PLACES, can_gate=False)),
    ]
    # Order 20 A: the stand-in's survey block read by battery.parse_survey (the table Order 20 B builds)
    sv_dir = tempfile.mkdtemp(prefix="battery-selftest-survey-")
    sv_lines = []
    sv = types.SimpleNamespace(out=lambda *lines: sv_lines.extend(lines), can_body=True)
    Stand.do(sv, "bodydetails survey A5B52424D01D8963 0002000000000006 768f20fb 5b0d65be 1ee1efb2")
    shutil.rmtree(sv_dir, ignore_errors=True)
    got = battery.parse_survey([l for l in sv_lines if not l.startswith("cmd: ")])
    want_tries = [("nipples", "her profile's", "768F20FB", "built and held after 2 s"),
                  ("nipples", "Lucia's", "C4A50FF5", "built and held after 2 s"),
                  ("areolas", "her profile's", "5B0D65BE", "worn natively (not built)"),
                  ("nipples", "Lucia's", "C4A50FF5", "taken off by a later build (areolas)"),
                  ("areolas", "Lucia's", "9DF06B83", "built and the look reset (7 of her clothes changed)")]
    sv_wrong = []
    if not got or got.get("model") != "168CA0AB" or got.get("native") != ["5B0D65BE:44E21C90"]:
        sv_wrong.append("the survey's head (model, worn natively) was not read")
    elif [(t["family"], t["source"], t["item"], t["verdict"]) for t in got["tries"]] != want_tries:
        sv_wrong.append("the survey's tries were not read as written: %s" % got["tries"])
    elif got.get("done") != "4 build(s); put back as she was":
        sv_wrong.append("the survey's end was not read: %s" % got.get("done"))
    print("%s Order 20's survey block read back (the stand-in's)" % ("ok  " if not sv_wrong else "FAIL"))
    fails += len(sv_wrong)
    for w in sv_wrong:
        print("     " + w)
    # Order 20 B's table from the log (tools/survey_table.py)
    import survey_table
    fails += survey_table.selftest()
    # Order 19: the stand-in's car commands, `carseats` read back
    car_lines = []
    car = types.SimpleNamespace(out=lambda *lines: car_lines.extend(lines))
    for command in ("carseats", "carenter 396219FA511720CC 000203656B207BCA 0", "carleave player", "carclip player",
                    "carscene carlap", "carscene cam 1", "carscene stop", "ride 396219FA511720CC 000203656B207BCA in",
                    "ride 396219FA511720CC 000203656B207BCA out", "tipkey", "carpair"):
        Stand.do(car, command)
    seats = battery.parse_carseats([l for l in car_lines if not l.startswith("cmd: ")])
    car_wrong = []
    if not seats or seats["model"] != "5C7F11E2A3B4C5D6" or seats["heading"] != 92.0 or seats["passengers"] != 3:
        car_wrong.append("the vehicle's head was not read: %s" % seats)
    elif seats["box"] != ((-0.98, -2.41, -0.62), (0.98, 2.47, 0.86)) or seats["seat"].get(1) != {"free": True}:
        car_wrong.append("the box or a free seat was not read: %s" % seats)
    elif seats["seat"].get(0, {}).get("pelvis") != (0.39, -0.20, 0.04) or seats["seat"][-1].get("heading") != 0:
        car_wrong.append("a seated person was not read: %s" % seats["seat"])
    elif seats["bones"].get("steeringwheel") != (-0.38, 0.28, 0.32) or len(seats["bones"]) != 4:
        car_wrong.append("the bones were not read: %s" % seats["bones"])
    elif seats["seat"][0].get("entity") != (0.40, -0.03, 0.37) or seats["seat"][-1].get("entity") != (-0.40, -0.05, 0.31):
        car_wrong.append("the seated places (entities) were not read: %s" % seats["seat"])
    scene = battery.parse_carscene([l for l in car_lines if not l.startswith("cmd: ")])
    if not scene or not scene["played"] or scene["name"] != "carlap" or scene["seated"] != {"player": True, "her": True} or \
            scene["playing"] != {"player": True, "her": True} or scene["stopped"] != "stopped" or \
            scene["seated_after"] != {"player": True, "her": True}:
        car_wrong.append("carscene was not read back: %s" % scene)
    if battery.parse_carscene(["carscene caroral: the front passenger 1 2 is not the selected person (select her first)"]) != \
            {"name": "caroral", "played": False, "refused": "the front passenger 1 2 is not the selected person (select her first)"}:
        car_wrong.append("a refused carscene was not read as refused")
    if not any(l.startswith("carenter 396219FA511720CC 000203656B207BCA: told to get into seat 0") for l in car_lines) or \
            not any(l.startswith("carclip the player: plays seated") for l in car_lines):
        car_wrong.append("carenter or carclip did not answer as the core does")
    if not any(l.startswith("ride 396219FA511720CC 000203656B207BCA: gets into the front passenger's seat") for l in car_lines) or \
            not any(l.startswith("ride 396219FA511720CC 000203656B207BCA: gets out of car") for l in car_lines):
        car_wrong.append("ride did not answer as the core does (one line each way)")
    if "tipkey: button DpadDown key DOWN 40" not in car_lines or not any(l.startswith("carpair: no (") for l in car_lines):
        car_wrong.append("tipkey or carpair did not answer as the core does (Order 26)")
    print("%s Order 19's car commands and Order 25's carscene (the stand-in's), read back" % ("ok  " if not car_wrong else "FAIL"))
    fails += len(car_wrong)
    for w in car_wrong:
        print("     " + w)
    for name, expect, kw in games:
        wrong, tries, doc = play(name, expect, **kw)
        notes = [n for r in doc["items"] for n in r.get("notes", [])]
        if "takes the partner away" in name and tries.get("cinematic") != 2:
            wrong.append("the Cinematic item took %s tries, expected 2" % tries.get("cinematic"))
        if "18 m off" in name and not any("brought back (Select a ped, Bring)" in n for n in notes):
            wrong.append("no item says the partner was brought back as a player would")
        if "80 m off" in name and not any("brought back (the mod's bring)" in n for n in notes):
            wrong.append("no item says the partner was brought back with the mod's bring")
        if "save's places" in name:
            for place in ("home", "open"):
                if not any("put at the %s place" % place in n for n in notes):
                    wrong.append("no item says the player was put at the %s place" % place)
        if "as the release check runs it" in name:
            for want in ("the story partner held from the scene item on", "(held: partner hold) brought here",
                         "given back to the game"):
                if not any(want in n for n in notes):
                    wrong.append("no item's note says: %s" % want)
            if any("kept for the open place" in n for n in notes) or doc["held"]:
                wrong.append("the open place's scenes were played with the person from the street, or the hold was left on")
        if "no partner hold" in name or "partner is not there (the places" in name:
            if not any("kept for the open place's other scenes" in n for n in notes):
                wrong.append("no item says the open place's scenes were played with someone from the street")
        whys = {r["id"]: r.get("why", "") for r in doc["items"]}
        if "without the adult check" in name and "this mod has no adult check" not in whys.get("adults", ""):
            wrong.append("the adults item did not say \"this mod has no adult check\" (%s)" % whys.get("adults"))
        if "as the release check runs it" in name and not any(
                "refused by the scene start, Bring, the clothing tools" in n for n in notes):
            wrong.append("no adults note says the scene start, Bring and the clothing tools refused")
        if "put back as she was: the apps item passes" in name and not any(
                n.startswith("market: her profile's body details: none of 3 held") and "(none held; her look kept)" in n for n in notes):
            wrong.append("no apps note says none of the market meetup's body details held, her look kept")
        if "as the release check runs it" in name and not any("her profile's body details: 3 of 3 held" in n for n in notes):
            wrong.append("no apps note says what of the meetup's profile body details held")
        if "as the release check runs it" in name and not any(n.startswith("script selftest: bridge ok, money ok") for n in notes):
            wrong.append("no scripts note gives the script selftest's line")
        if "as the release check runs it" in name and not any("7D49E472:44E21C90 held" in n for n in notes):
            wrong.append("no body note says the style put on the player held")
        if "as the release check runs it" in name and not any("Lucia: 641 in all" in n for n in notes):
            wrong.append("no body note gives what the page offers Lucia")
        if "as the release check runs it" in name and not any(n.startswith("street test: ok:") and "$60 given back" in n
                                                             and "started by itself" in n and "the selection cleared" in n
                                                             for n in notes):
            wrong.append("no street note gives the street test's line (the scene by itself, the selection cleared), the money given back")
        if "as the release check runs it" in name:   # the stand-in's scene pack: counted, and each scene pictured
            pictured = [s["tag"] for r in doc["items"] if r["id"] == "positions" for s in r.get("shots", [])]
            for label in ("Missionary, legs wide", "Doggy, arched"):
                if label not in pictured:
                    wrong.append("the positions item has no picture of the pack's scene %s" % label)
            if not any("(4 from the pack(s) example, street_services)" in n for n in notes):   # (1.3.4) both stand-in packs
                wrong.append("the load item's note does not count the pack's scenes")
        if "as the release check runs it" in name:
            if not any(n.startswith("club vip test: ok:") and "taken as the VIP's" in n and "her double made and dressed" in n
                       and "with her double" in n and "she shown, her double hidden" in n and "her double gone" in n
                       and "$1,500 given back" in n for n in notes):
                wrong.append("no club note gives the VIP test's line (the nearest dancer taken as the VIP's, her double, "
                             "the scene with her, she shown, the double gone, the money given back)")
            for want in ("after the tip's scene with her double: she shown, the double hidden; hotcoffee: dressed again: 2 of 2 "
                         "as before the scene (stopped)",
                         "the tip's double removed (20 s after the tip's scene)", "show all: nobody hidden"):
                if want not in notes:
                    wrong.append("no club note says: " + want)
        if "the VIP dancer's double is not made" in name:
            if not any(n.startswith("no double (not made (no place where club double could be made") for n in notes):
                wrong.append("no club note says why there was no double")
            if not any(n.startswith("after the tip's scene on her: hotcoffee: dressed again: 2 of 2") for n in notes):
                wrong.append("no club note says both were dressed again after the tip's scene on her")
            if "show all: nobody hidden" not in notes:
                wrong.append("no club note says nobody was left hidden")
        if "back at the open place the player goes beside it" in name and not any(
                "(1.5 m beside it: Lucia stood 0.3 m from it)" in n for n in notes):
            wrong.append("no note says the player was put 1.5 m beside the open place")
        if ("held from the scene item on, the home items pass" in name or "as the release check runs it" in name) and not any(
                n.startswith("the story partner held from the scene item on") for n in notes):
            wrong.append("no note says the story partner was held from the scene item on")
        if "back at the open place" not in name and any("m beside it:" in n for n in notes):
            wrong.append("the player was put beside a place nobody stood on")
        if "where the player stands" in name and any("put at the" in n for n in notes):
            wrong.append("the pair was moved though the run had no places")
        if doc["facts"].get("vise_abi") != "1.6" or "VISE plugin ABI 1.6" not in doc.get("md_head", ""):
            wrong.append("the VISE ABI the host saw is not in the facts and battery.md's header (%s; %s)"
                         % (doc["facts"].get("vise_abi"), doc.get("md_head")))
        print("%s %s" % ("ok  " if not wrong else "FAIL", name))
        for w in wrong:
            print("     " + w)
        fails += bool(wrong)
    print("battery selftest: %s" % ("passed" if not fails else "%d game(s) FAILED" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
