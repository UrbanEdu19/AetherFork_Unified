"""The car scenes on a measured car (Order 25, 2026-12-14): hotcoffee.ini's `car = front` scenes (setup builds them
with the defaults; not in the packs or the release check's positions).

  python -I tools/car_build.py [--from-log <hotcofvie.log>] [--pelvis-d X Y Z] [--pelvis-p X Y Z] [--entity-d X Y Z]
                              [--entity-p X Y Z] [--wheel X Y Z] [--roof H] [--apart A] [--scenes carlap,caroral]
                              [--out DIR]
  python -I tools/car_build.py --selftest

Every position is in the car's own axes (x to its right, y forward, z up, metres from its origin) as `carseats` prints
them: the seated driver's and passenger's pelvises (--pelvis-d, --pelvis-p) and their own places (--entity-d,
--entity-p: "entity at ..." on each seat's line), the steering wheel's centre (--wheel), the roof over the driver's
pelvis (--roof: the box's top less a headliner). The defaults are the Karin Asterope GZ (3E06C57806FDECD2) the lead
measured on 2026-12-14, its seated people's entities with them (the build the lead saw right in the game); a car given
without its entities has its clips built from the pelvises (a guess: the line says so). Two builds of the same inputs
differ in a few dozen bytes (the patch writer's own noise), not in the poses.
--from-log takes them all from the last `carseats` in the mod's log, both front seats taken: the pelvises and entities
(a seat's bone, seat_dside_f / seat_pside_f, when its line has no entity: a seated person's entity is her seat's bone),
the wheel (the steeringwheel bone), the roof (the box's top over the driver's pelvis, less 0.06 m of headliner); the
options given beside it win. A car read standing tilted (over 5 degrees of pitch or roll) before the core took its full
rotation is refused (its seats read skewed); since then a tilted car reads as on the flat.

What it does, per scene (pose_builder's CarLap, CarOral, CarLapReverse and CarHand; CarBackSeat waits for the back
bench to be measured):
  - the cabin from the measurements: the builder's own seated driver's pelvis (its rig, the seat at its usual place)
    stands for the measured one, so the wheel's centre is `wheelx` from his seat's bight and `wheelz` over his cushion
    as measured from his pelvis, the roof `roof` over the cushion, the seats `apart` (0.80), the passenger's cushion
    `plift` higher (her pelvis as measured over his, the rigs' own difference taken out);
  - the seats where the game has them: no slide and no recline (a game seat does not move);
  - each part from its own seat (a seated ped is held in its seat and plays a clip from its own place): the driver's
    clip from his entity, the passenger's from hers, her body carried across to him by the clip itself
    (gtav_pair.py --origin-a / --origin-b);
  - the patches onto the scenes' own loop clip (the bed's makeout pair, as every scene): data/<scene>_a.viap (his)
    and _b.viap (hers); the builder's report (and its cabin lines) in <out>/<scene>.txt, a drawing <out>/<scene>.png.
Install: setup copies each scene's data/<scene>_a.viap and _b.viap into the mod's folder; the Hot coffee page offers
them ("Car: on his lap", "Car: oral", "Car: on his lap, facing away", "Car: her hand") while the player sits at the
wheel with the partner beside him (the core's `carscene <scene>` is the first test's way).
"""
import argparse
import math
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data")
TEMPLATE = os.path.join(DATA, "templates", "scripted_safehouse_partner_interactions_ch1_bed_jason.bin")
sys.path.insert(0, HERE)

# the Karin Asterope GZ (sedan), the lead's `carseats` 2026-12-14 (the car's axes); the seated people's entities (where
# each plays from) are the evening's entity-from-pelvis offsets on the afternoon's pelvises: the build the lead saw right
# in the game (v2 pictures, 2026-12-14); setup builds these. A seated person's entity is her seat's bone: the next
# `carseats` on a flat car (--from-log) gives them as read.
SEDAN = {"pelvis_d": (-0.41, 0.01, 0.08), "pelvis_p": (0.40, 0.03, 0.14), "wheel": (-0.42, 0.49, 0.46),
         "roof": 0.90, "apart": 0.80, "entity_d": (-0.37, 0.16, 0.01), "entity_p": (0.47, 0.15, 0.14)}
# (Order 25 item 4) A second car: the Buckingham Windsor Drop (E35F4C932B2E9C3F). (Order 40) The lead's `carseats`
# 2026-12-14 22:19 with both front seats taken (the car stood tilted, pitch -12.3 roll 6.9; carseats reads in the car's
# own axes): driver pelvis -0.41 -0.19 0.19, entity -0.42 -0.08 0.19; passenger pelvis 0.41 -0.16 0.21, entity 0.49
# -0.09 0.22; the wheel -0.41 0.33 0.53; the box's top 1.11. Its pelvises sit 0.11 m behind the seat bones (the sedan's
# 0.16; the estimate before was 0.18 from the sedan's offset). The roof as --from-log takes it (the box's top over the
# driver's pelvis less 0.06 m of headliner), the seats as far apart as the pelvises.
WINDSOR = {"pelvis_d": (-0.41, -0.19, 0.19), "pelvis_p": (0.41, -0.16, 0.21), "wheel": (-0.41, 0.33, 0.53),
           "roof": round(1.11 - 0.19 - 0.06, 3), "apart": 0.82, "entity_d": (-0.42, -0.08, 0.19), "entity_p": (0.49, -0.09, 0.22)}
CARS = {"sedan": SEDAN, "windsor": WINDSOR}
# (Order 30) each measured car's model (the vehicle's 64-bit model, as `carseats` prints it): hotcoffee.ini's
# `car = front <model>` names the car a scene's build is for. The sedan's build is the default (any car not measured).
CAR_MODELS = {"sedan": "3E06C57806FDECD2", "windsor": "E35F4C932B2E9C3F"}
DEFAULT_CAR = "sedan"
SCENES = ("carlap", "caroral", "carlapreverse", "carhand")
# Each scene's own settings on the measured sedan, its seats where the game has them (2026-12-14, a search with the
# builder's report): carlap with her lean 36 (its mock-up's) put the heads and chests 54-88 mm into each other against
# his upright back: at 24 nothing past 19 mm, nothing into the car (the wheel 8 mm, the roof 33 mm off), wrists in
# range. caroral at angle 35 put his hand on her head and her shoulders 29-41 mm into the wheel and his forearm through
# her neck: at 58, his right hand on the wheel at one o'clock, no clipping past 15 mm at all, nothing into the car.
# carlapreverse (2026-12-14, the same search): her chest forward 40 (its mock-up's, with the driver's seat slid back
# 0.22 m, which a game seat is not) put her chest 59 mm into the wheel; at 30, her hands on the wheel, nothing into the car
# (her forearms on the wheel by design, his upper arms 18 mm into his padded seat back), her head 24 mm under the roof.
# carhand: her elbow on the armrest 0.12 m forward and 0.07 m in, his hips not moved toward the console: her forearm
# out of his belly (37 mm in 45 % of the frames before), the worst her fingers 18 mm into his thigh by his shaft, wrists
# in range, the cabin clean.
# (Order 46, 2026-12-15) against the game's own chain base and her opening: carlap's vulva 7 cm up his shaft (9: 11.6 cm
# from the chain's base at the deepest, past its 10.6; 6 put their chests 22 mm into each other), caroral's mouth deeper
# (deep 0.08: 9.4..15.0 cm, from 11.4..17.0; at 0.05, within 12 cm, her chest went 42 mm into his shoulder); the
# facing-away (9.1 cm) and the Windsor's lap (8.6) were near enough and kept.
SCENE_PARAMS = {"carlap": {"lean": 24.0, "up": 0.07}, "caroral": {"angle": 58.0, "rhold": 2.0, "rclock": 30.0, "deep": 0.08},
                "carlapreverse": {"lean": 30.0}, "carhand": {"ea": 0.12, "es": 0.07, "hisin": 0.0}}
# (Order 30) per car: its own settings where the sedan's do not fit it (2026-12-14, the Windsor's fit: a roof 5 cm lower,
# the wheel 11 cm farther and 7 cm lower). carlap: her head 17 mm into its roof at the sedan's; lean 28, his hips 0.16 m
# forward, her 0.06 m up: the roof 25 mm clear, the worst her hips 20 mm into his knee (the sedan's 19). carlapreverse:
# 26 mm into the roof at lean 30; at 42, 25 mm clear and nothing else into the car. caroral and carhand: the sedan's,
# built on its own wheel. (Order 40) On the measured seats (6 cm nearer the wheel than the estimate) the facing-away at
# 42 put her chest 20 mm into the wheel and 11 into the column; at 38: wheel -2 mm (her forearm), column +8, roof +16
# (34: her head on the roof), as the sedan's (-3, -1, +24). carlap kept: wheel -7, the driver's door -5, roof +35.
SCENE_PARAMS_BY_CAR = {"sedan": SCENE_PARAMS,
                       "windsor": dict(SCENE_PARAMS, carlap={"lean": 28.0, "slouch": 0.16, "up": 0.06},
                                       # (Order 61) her hands on the dashboard: on the wheel her forearm went through its rim
                                       carlapreverse={"lean": 38.0, "hold": 2.0, "eout": 0.6},
                                       # (Order 46) 8.4..14.0 cm, her thigh 17 mm into his chest (the sedan's 0.07: her chest 31 mm into his shoulder)
                                       caroral={"angle": 58.0, "rhold": 2.0, "rclock": 30.0, "deep": 0.07})}


# hotcofvie.ini's names of the car scenes
TITLES = {"carlap": "Car: on his lap", "caroral": "Car: oral", "carlapreverse": "Car: on his lap, facing away",
          "carhand": "Car: her hand"}


def patch_prefix(name, car):
    """A scene's patches for a car: data/<scene>_a.viap for the default car (the sedan), data/<scene>_<car>_a.viap for
    another (hotcoffee.ini's `car = front <model>` variant)."""
    return name if car == DEFAULT_CAR else "%s_%s" % (name, car)


def neutral_pelvis(params, scene_name="caroral"):
    """The builder's own seated driver's and passenger's pelvis bones (scene coordinates: along, side, up from the
    driver's bight on his cushion) on a car with `params`: {"driver": (a, s, h), "passenger": (a, s, h)}."""
    import pose_builder as PB
    spec = scene_name + "," + ",".join("%s=%s" % kv for kv in sorted(params.items()))
    scene = PB.parse(spec)
    rig_a = PB.Rig(os.path.join(DATA, "vi_skeleton_male.json"), scene.p["scale_a"])
    rig_b = PB.Rig(os.path.join(DATA, "vi_skeleton_female.json"), scene.p["scale_b"])
    scene.setup(rig_a, rig_b)
    out = {}
    for seat, rig in (("driver", rig_a), ("passenger", rig_b)):
        body = scene.seated(rig, seat, chest=20.0)
        body.pop("legs", None)
        pos = PB.build(rig, body)[2]
        out[seat] = scene.loc(pos[rig.index["SKEL_Pelvis"]])
    return out, scene


def car_params(m):
    """The builder's cabin parameters from the measurements m (the car's axes)."""
    base = {"slide": 0.0, "recline": 0.0, "apart": m["apart"], "plift": 0.0}
    nps, _scene = neutral_pelvis(base)
    a_d, _s, h_d = nps["driver"]
    h_p0 = nps["passenger"][2]
    pd, pp, w = m["pelvis_d"], m["pelvis_p"], m["wheel"]
    params = dict(base)
    params["wheelx"] = round(a_d + (w[1] - pd[1]), 3)
    params["wheelz"] = round(h_d + (w[2] - pd[2]), 3)
    params["roof"] = round(h_d + m["roof"], 3)
    # her pelvis over his as measured, less the rigs' own difference on equal cushions
    params["plift"] = round((pp[2] - pd[2]) - (h_p0 - h_d), 3)
    if m.get("plift") is not None:   # given by hand (--plift): it wins
        params["plift"] = m["plift"]
    return params


def origins(m, params, scene):
    """Each part's own seated place in the scene's frame (world metres): the builder's neutral pelvis of that seat
    plus the measured entity-from-pelvis offset (x -> the car's right hl, y -> forward hd, z up)."""
    nps, _s = neutral_pelvis(params)
    out = {}
    for seat, pk, ek in (("driver", "pelvis_d", "entity_d"), ("passenger", "pelvis_p", "entity_p")):
        a, s, h = nps[seat]
        e, p = m.get(ek), m[pk]
        d = (e[0] - p[0], e[1] - p[1], e[2] - p[2]) if e else (0.0, 0.0, 0.0)
        out[seat] = scene.P(a + d[1], s + d[0], h + d[2])
    return out


def build(m, names, out_dir, log=print, patches=True, car=DEFAULT_CAR):
    params = car_params(m)
    import pose_builder as PB
    spec0 = "carlap," + ",".join("%s=%s" % kv for kv in sorted(params.items()))
    scene = PB.parse(spec0)
    rig_a = PB.Rig(os.path.join(DATA, "vi_skeleton_male.json"), scene.p["scale_a"])
    rig_b = PB.Rig(os.path.join(DATA, "vi_skeleton_female.json"), scene.p["scale_b"])
    scene.setup(rig_a, rig_b)
    org = origins(m, params, scene)
    log("the car: %s" % ", ".join("%s=%s" % kv for kv in sorted(params.items())))
    if not (m.get("entity_d") and m.get("entity_p")):
        log("the seated places (entities) were not given: each part from its seat's pelvis (a guess; give --entity-d "
            "and --entity-p from `carseats`)")
    log("seated places in the scene's frame: driver %.3f %.3f %.3f, passenger %.3f %.3f %.3f" % (org["driver"] + org["passenger"]))
    os.makedirs(out_dir, exist_ok=True)
    vm, vf = os.path.join(DATA, "vi_skeleton_male.json"), os.path.join(DATA, "vi_skeleton_female.json")
    rc = 0
    for name in names:
        own = SCENE_PARAMS_BY_CAR.get(car, SCENE_PARAMS).get(name, {})
        spec = name + "," + ",".join("%s=%s" % kv for kv in sorted(dict(params, **own).items()))
        report = os.path.join(out_dir, name + ".txt")
        with open(report, "w", encoding="utf-8") as f:
            r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "pose_builder.py"), vm, vf, spec, "--preview",
                                os.path.join(out_dir, name + ".png"), "--phases", "0,0.04167,0.08333,0.125"],
                               stdout=f, stderr=subprocess.STDOUT, cwd=ROOT)
        cabin = [l.strip() for l in open(report, encoding="utf-8") if l.startswith("cabin")]
        log("%s: the builder %s; %s" % (name, "ran" if r.returncode == 0 else "FAILED", " | ".join(cabin)))
        if not patches:   # --report-only: the builder's report and drawing, no patches (data/ keeps what is built)
            rc |= r.returncode
            continue
        args = [sys.executable, "-I", os.path.join(HERE, "gtav_pair.py"), TEMPLATE, "-", os.path.join(DATA, patch_prefix(name, car)),
                "--a", "b_makeout_loop_jason", "pose:" + spec, "-", vm, "--b", "b_makeout_loop_lucia", "pose:" + spec, "-",
                vf, "--beats", "b-pelvis", "--check", "--origin-a"] + ["%.4f" % x for x in org["driver"]] + \
               ["--origin-b"] + ["%.4f" % x for x in org["passenger"]]
        with open(os.path.join(out_dir, name + "_patch.txt"), "w", encoding="utf-8") as f:
            r2 = subprocess.run(args, stdout=f, stderr=subprocess.STDOUT, cwd=ROOT)
        written = [l.strip() for l in open(os.path.join(out_dir, name + "_patch.txt"), encoding="utf-8") if l.startswith("patch ")]
        log("%s: patches %s" % (name, "; ".join(written) if r2.returncode == 0 and written else "NOT written (see %s_patch.txt)" % name))
        rc |= r.returncode | r2.returncode
    return rc


def selftest():
    """The cabin from the lead's sedan, without the game: the numbers this tool must give."""
    if not all(os.path.isfile(os.path.join(DATA, n)) for n in ("vi_skeleton_male.json", "vi_skeleton_female.json")):
        print("not tried: the car scenes' selftest needs data/ (run setup's data step first)")
        return 0
    wrong = []
    bare = {k: v for k, v in SEDAN.items() if not k.startswith("entity")}   # the pelvises alone
    p = car_params(dict(SEDAN))
    if not (0.45 <= p["wheelx"] <= 0.53 and 0.52 <= p["wheelz"] <= 0.60 and 1.03 <= p["roof"] <= 1.13):
        wrong.append("the wheel or roof: %s" % p)
    if not (0.03 <= p["plift"] <= 0.12) or p["slide"] != 0.0 or p["recline"] != 0.0 or p["apart"] != 0.80:
        wrong.append("the seats: %s" % p)
    # the entities 0.10 m ahead of and 0.05 m under the pelvises: the places move with them, 1:1
    m = dict(bare, entity_d=(-0.41, 0.11, 0.03), entity_p=(0.40, 0.13, 0.09))
    import pose_builder as PB
    scene = PB.parse("carlap," + ",".join("%s=%s" % kv for kv in sorted(p.items())))
    rig_a = PB.Rig(os.path.join(DATA, "vi_skeleton_male.json"), scene.p["scale_a"])
    rig_b = PB.Rig(os.path.join(DATA, "vi_skeleton_female.json"), scene.p["scale_b"])
    scene.setup(rig_a, rig_b)
    o0, o1 = origins(dict(bare), p, scene), origins(m, p, scene)
    for seat in ("driver", "passenger"):
        d = tuple(round(o1[seat][k] - o0[seat][k], 4) for k in range(3))
        if d != (0.0, 0.1, -0.05):
            wrong.append("%s's place moved by %s, not (0, 0.1, -0.05)" % (seat, d))
    if abs((o0["passenger"][0] - o0["driver"][0]) - 0.80) > 0.01:
        wrong.append("the seats' places are not 0.80 apart: %s" % o0)
    # the log: an older line of a car tilted (raw radians) is refused; the new one (degrees, its own axes) is read, and
    # the seat bones stand in for the entities when the seat lines have none
    head = ("carseats: vehicle 0000000000000001 0000000000000002 (the player sits in it), model 3E06C57806FDECD2 (display "
            "name hash 00000000), 0.0 m from the player; at 1.00 2.00 3.00 heading 90, pitch %s roll %s%s")
    seats = ["carseats: seats 4 (the model), passengers 3 at most",
             "carseats: seat -1 (the driver's): 0000000000000003 0000000000000004, model 0000000A (the player); pelvis at "
             "-0.41 0.01 0.08 (the car's axes), heading +0 against the car",
             "carseats: seat 0 (the front passenger's): 0000000000000005 0000000000000006, model 0000000B; pelvis at "
             "0.40 0.03 0.14 (the car's axes), heading +0 against the car",
             "carseats: bones (the car's axes): seat_dside_f -0.37 0.16 0.01; seat_pside_f 0.47 0.15 0.14; "
             "steeringwheel -0.42 0.49 0.46; "]
    old = from_lines([head % ("-0.1", "-0.6", "")] + seats)
    if not (isinstance(old, str) and "tilted" in old):
        wrong.append("an older line of a tilted car was not refused: %s" % old)
    new = from_lines([head % ("-2.0", "-34.0", " (tilted) (the game's rotation -0.035 -0.593)")] + seats)
    if isinstance(new, str) or new.get("entity_d") != (-0.37, 0.16, 0.01) or new.get("entity_p") != (0.47, 0.15, 0.14):
        wrong.append("the new line, the seat bones for the entities: %s" % (new,))
    print("%s the car scenes' cabin and seated places from the measured sedan" % ("ok  " if not wrong else "FAIL"))
    for w in wrong:
        print("     " + w)
    return 1 if wrong else 0


HEADLINER = 0.06   # the box's top less this: the roof's inside (the lead's sedan: box top 1.04, roof about 0.90 over the pelvis)


TILTED = 5.0   # degrees of pitch or roll over which a car stands tilted


def from_lines(lines):
    """The last `carseats` block of these log lines (their texts, the time taken off or not): what from_log gives, or a
    string saying why not."""
    import battery
    block = []
    for raw in lines:
        text = raw.split("] ", 1)[1] if raw.startswith("[") and "] " in raw else raw
        if text.startswith("carseats: vehicle "):
            block = []
        if text.startswith("carseats: "):
            block.append(text)
    got = battery.parse_carseats(block)
    if not got:
        return "no `carseats` in it"
    # (2026-12-14, the lead) a car standing tilted (up a low wall) read skewed while the core took its heading alone;
    # since then the line gives degrees and "(the game's rotation" after them, and the seats are in its own axes. An
    # older line gave the game's raw rotation (radians) as degrees.
    full = "(the game's rotation" in block[0]
    pitch, roll = (got["pitch"], got["roll"]) if full else (math.degrees(got["pitch"]), math.degrees(got["roll"]))
    if max(abs(pitch), abs(roll)) > TILTED and not full:
        return ("the car stood tilted (pitch %.0f, roll %.0f degrees) and was read before the core took its full "
                "rotation: its seats read skewed; read it again (`carseats`) with this mod" % (pitch, roll))
    if max(abs(pitch), abs(roll)) > TILTED:
        print("note: the car stood tilted (pitch %.0f, roll %.0f degrees); read in its own axes" % (pitch, roll))
    d, p = got["seat"].get(-1, {}), got["seat"].get(0, {})
    if "pelvis" not in d or "pelvis" not in p:
        return "the last `carseats` has nobody in the driver's or the front passenger's seat"
    out = {"pelvis_d": d["pelvis"], "pelvis_p": p["pelvis"]}
    # a seated person's entity is her seat's bone (the lead, 2026-12-14: they read the same): the bones when a line
    # has no "entity at" (a log from before it)
    ent_d = d.get("entity") or got["bones"].get("seat_dside_f")
    ent_p = p.get("entity") or got["bones"].get("seat_pside_f")
    if ent_d and ent_p:
        out["entity_d"], out["entity_p"] = ent_d, ent_p
    if "steeringwheel" in got["bones"]:
        out["wheel"] = got["bones"]["steeringwheel"]
    if got["box"]:
        out["roof"] = round(got["box"][1][2] - d["pelvis"][2] - HEADLINER, 3)
    out["model"] = got["model"]
    return out


def from_log(path):
    """The last `carseats` block of the mod's log, both front seats taken: {pelvis_d, pelvis_p, entity_d, entity_p,
    wheel, roof} (what it has), or sys.exit with why."""
    got = from_lines(open(path, encoding="utf-8", errors="replace").read().splitlines())
    if isinstance(got, str):
        sys.exit("%s: %s" % (path, got))
    model = got.pop("model")
    print("from the log: model %s; %s" % (model, ", ".join("%s=%s" % kv for kv in sorted(got.items()))))
    got["_model"] = model
    return got


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for k, n in (("pelvis-d", 3), ("pelvis-p", 3), ("entity-d", 3), ("entity-p", 3), ("wheel", 3)):
        ap.add_argument("--" + k, type=float, nargs=n, metavar=("X", "Y", "Z"))
    ap.add_argument("--roof", type=float, help="the roof (headliner) over the driver's pelvis (default 0.90)")
    ap.add_argument("--apart", type=float, help="the front seats apart (default 0.80)")
    ap.add_argument("--plift", type=float, help="the passenger's cushion over the driver's, metres (default: from the "
                                                "pelvises, the rigs' own difference taken out)")
    ap.add_argument("--from-log", help="the mod's log: the last `carseats` in it (both front seats taken)")
    ap.add_argument("--car", choices=sorted(CARS), default="sedan", help="the measured car the defaults are (sedan, windsor)")
    ap.add_argument("--name", help="the build's name for a car read --from-log (its patches <scene>_<name>_a.viap; its "
                                   "model goes in hotcofvie.ini's car = front <model>)")
    ap.add_argument("--report-only", action="store_true", help="the builder's reports and drawings only, no patches")
    ap.add_argument("--scenes", default=",".join(SCENES))
    ap.add_argument("--out", default=os.path.join(DATA, "logs", "cars"))
    a = ap.parse_args()
    if not os.path.isfile(TEMPLATE):
        sys.exit("no template clip (%s): run setup first" % TEMPLATE)
    m = dict(CARS[a.car])
    car, model = a.name or a.car, CAR_MODELS.get(a.name or a.car)
    if a.from_log:   # another car's: the sedan's entities only with its own pelvises
        got = from_log(a.from_log)
        model = got.pop("_model")
        if "entity_d" not in got:
            m.pop("entity_d", None), m.pop("entity_p", None)
        m.update(got)
    for key, val in (("pelvis_d", a.pelvis_d), ("pelvis_p", a.pelvis_p), ("entity_d", a.entity_d), ("entity_p", a.entity_p),
                     ("wheel", a.wheel), ("roof", a.roof), ("apart", a.apart), ("plift", a.plift)):
        if val is not None:
            m[key] = tuple(val) if isinstance(val, list) else val
    names = [s.strip() for s in a.scenes.split(",") if s.strip()]
    rc = build(m, names, a.out, patches=not a.report_only, car=car)
    if car != DEFAULT_CAR and model and not a.report_only:
        # (Order 30) what hotcoffee.ini takes for this car: one variant per scene, after the scene's own entry (the page
        # lists the scene once; the core plays the variant whose model is the car's)
        print("hotcoffee.ini, at its end (the beats as the scene's own):")
        for n in names:
            print("[%s]\ncar = front %s\npatch = %s_a.viap\npatch = %s_b.viap" % (TITLES.get(n, n), model, patch_prefix(n, car),
                                                                                patch_prefix(n, car)))
    return rc


if __name__ == "__main__":
    sys.exit(main())
