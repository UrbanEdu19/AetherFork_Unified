"""Builds Hot CofVIe's animation library from anim_catalogue.tsv (written by anim_catalogue.py).

Picks the playable animations out of the 312k clips and sorts them into categories a player understands:
Intimate (the game's own adult sets), Together (two people), Dancing, Standing, Sitting, Leaning, Lying down, Kneeling & crouching, Exercise,
Using things, Selfie poses, Talking & gestures, Poses. Writes a tab-separated file the Hot CofVIe menu reads:

    category  group  label  who  mode  dict  clip  dict2  clip2  seconds  place  search-only

who:  a anyone, m male, f female, j Jason only, l Lucia only,
      p a pair (dict/clip: Jason's part or person A; dict2/clip2: Lucia's part or person B).
mode: loop or once (once plays through and holds the last frame).
For m/f entries, dict2/clip2 is the same animation for the other gender when the game has one (used when two
people play it side by side).
place (pairs): face (partner in front, turned round), side (beside), same (one shared spot: the clips carry
their own offsets, as mission scenes do).

The story pack's catalogue (anim_catalogue.story000.tsv) adds the missions, safehouse and activities.

Usage: python -I anim_library.py <anim_catalogue.tsv> [<more catalogues>...] <animations.tsv>
"""
import collections
import re
import sys

CATEGORY_ORDER = [
    "Intimate", "Together: Jason & Lucia", "Together: couples", "Dancing", "Standing", "Sitting", "Leaning", "Lying down",
    "Kneeling & crouching", "Exercise", "Using things", "Selfie poses", "Talking & gestures", "Poses",
    "Story: safehouse", "Story: missions", "Story: activities & world",
]
STORY_MISSIONS = {"story", "contact_missions", "complex_character_strands", "simple_character_strands", "switch_scenes",
                  "flow_task", "contact"}
STORY_WORLD = {"activities", "open_world", "explorable_content", "hang_outs", "interactive_events", "contact_interaction",
               "performances", "worldscript", "mini_game", "respawns", "contact_tips", "common"}
SKIP_WORDS = re.compile(r"(^|_)(cam|camera|door|phone|prop|veh|vehicle|chair|attach|attachment|helper|bag|weapon|"
                        r"gun|car|bike|boat|object|obj|cig|bottle|cup|tablet|laptop)(_|\d|$)")

EXERCISE = {"latpulldown", "legpress", "pectoralfly", "workoutbench", "benchpress", "pullupbar", "treadmill",
            "exercisebike", "cablecrossovers", "barbell", "burpee", "pushups", "situps", "yoga", "stretch",
            "jumpingjacks", "kettlebell", "dumbbell", "squats", "jog"}
SKIP_POSES = {"creatures", "carry", "vehicle"}  # need props or a vehicle the menu cannot give


NAMES = {
    "beachchair": "beach chair", "noarms": "no arms", "hiphop": "hip-hop", "edm": "EDM", "stripperpole": "stripper pole",
    "cabanabed": "cabana bed", "chainlinkfence": "chain-link fence", "armchairplastic": "plastic armchair",
    "chairmuskoka": "Muskoka chair", "officechair": "office chair", "barstool": "bar stool", "latpulldown": "lat pulldown",
    "legpress": "leg press", "pectoralfly": "pec fly", "workoutbench": "workout bench", "benchpress": "bench press",
    "pullupbar": "pull-up bar", "exercisebike": "exercise bike", "cablecrossovers": "cable crossovers",
    "squatrack": "squat rack", "anglegrinder": "angle grinder", "cellphone": "phone", "armscrossed": "arms crossed",
    "checkmap": "check map", "applysuntanlotion": "sunscreen", "cashregister": "cash register",
    "cashdrawer": "cash drawer", "djbooth": "DJ booth", "hottub": "hot tub", "flattopgrill": "flat-top grill",
    "posiscreen": "POS screen", "vendingmachine": "vending machine", "beachshower": "beach shower", "bbqgas": "gas BBQ",
    "hostessbooth": "hostess booth", "pressurewasher": "pressure washer", "viewingscope": "viewing scope",
    "onpicnictable": "on picnic table", "ontable": "on table", "atedgeofpool": "pool edge", "stripclub": "strip club",
    "parkingmeterdigital": "parking meter", "parkingmeter": "parking meter", "atm": "ATM", "gangvibe": "gang vibe",
    "payterminal": "pay terminal", "handheldfood": "hand-held food", "fishbowl": "fishbowl", "recliner": "recliner",
    "jackhammer": "jackhammer", "workout": "workout", "lod": "far",
}
VOCAB = sorted(set("""at on off with without in of to and the hands hand feet foot together table bar back front left
right thigh thighs knee knees down up fwd open drawer register arms arm crossed head chair stool pole beach cabana bed
chain link fence plastic office pull press leg fly bench bike cable squat rack angle grinder phone check map cash flat
top grill scope hostess booth hot tub sit stand lie edge pool gang vibe pay terminal food parking meter digital
interested bored relaxed timid tough legs crossed spread wide apart lean leaning lap lying side elbow elbows chin face
rest resting hold holding drink smoke eat sandwich cup bottle glass can laptop tablet book read write look looking
over under behind high med low medium cigarette joint beer coffee wine ground grass sand wall railing counter post
steps step curb ledge sofa couch armchair stairs window door car truck boat dock pier tree
file nails waiting wait seat seated cross""".split()), key=len, reverse=True)
SIDES = {"l": "left", "r": "right", "b": "both"}


def split_word(w):
    """Splits the game's run-together words (atbar, handsontable, lhandonlthigh) with a small vocabulary."""
    if w in NAMES:
        return NAMES[w]
    if len(w) < 5 or not w.isalpha():
        return w
    out, i = [], 0
    while i < len(w):
        side = w[i] in SIDES and i + 1 < len(w) and any(w.startswith(v, i + 1) for v in ("hand", "foot", "knee", "thigh", "leg", "arm", "elbow"))
        if side:
            out.append(SIDES[w[i]])
            i += 1
            continue
        for v in VOCAB:
            if w.startswith(v, i):
                out.append(v)
                i += len(v)
                break
        else:
            return w  # not all known: leave it whole
    return " ".join(out)


def pretty(s):
    s = re.sub(r"\bvar_?0?(\d+)\b", r"var \1", s.replace("@", " · "))
    words = [split_word(w) for w in re.split(r"[_ ]+", s) if w]
    s = " ".join(words).replace(" · ", " · ").strip()
    s = re.sub(r"\b(lf)\b", "(left foot)", s)
    s = re.sub(r"\b(rf)\b", "(right foot)", s)
    return s[:1].upper() + s[1:] if s else s


BONES = {}  # (dict, clip) -> bones the clip moves (catalogues with the bones column); -1 unknown
FLAGS = {}  # (dict, clip) -> the catalogue's flags: P pelvis, L left thigh, H head tracks (VI's bone-name hashes)
MIN_BONES = 40  # a person's clip moves ~110 bones; props (tables, glasses, straws...) 1-11, partial clips a few dozen


def read(path):
    clips = collections.defaultdict(dict)  # dict -> {clip name: seconds}
    for line in open(path, encoding="utf-8"):
        if line.startswith("#"):
            continue
        p = line.rstrip("\n").split("\t")
        if len(p) < 6 or p[3] != "clip":
            continue
        name = p[4]
        if name.startswith("pack:/"):
            name = name[6:]
        if name.endswith(".clip"):
            name = name[:-5]
        try:
            secs = float(p[5]) if p[5] else 0.0
        except ValueError:
            secs = 0.0
        clips[p[0]][name] = secs
        if len(p) > 6 and p[6].lstrip("-").isdigit():
            BONES[(p[0], name)] = int(p[6])
        if len(p) > 7:
            FLAGS[(p[0], name)] = p[7]
    return clips


def main(srcs, dst):
    clips = collections.defaultdict(dict)
    story_dicts = set()
    for i, src in enumerate(srcs):
        for d, cs in read(src).items():
            clips[d].update(cs)
            if i > 0:
                story_dicts.add(d)
    out = []

    skipped = collections.Counter()

    def add(cat, group, label, who, mode, d, c, d2="", c2="", secs=0.0, place="", hidden=""):
        # only clips that move a whole person: the hips and a leg (props, soft-body rigs such as pillows and
        # mattresses, and partial clips play wrong on a ped)
        for key in ((d, c), (d2, c2)) if d2 else ((d, c),):
            n, f = BONES.get(key, -1), FLAGS.get(key)
            if (0 <= n < MIN_BONES) or (f is not None and n >= 0 and not ("P" in f and "L" in f)):
                skipped[cat] += 1
                return
        out.append((cat, group, label, who, mode, d, c, d2, c2, "%.1f" % secs, place, hidden))

    # ---- Together: Jason & Lucia (their own paired interactions; the 0-degree versions). One group per
    # interaction; the leader, variant and phase go in the label.
    groups = [
        (r"kissing@tender_kiss|kissing@tender", "Kiss (tender)"), (r"kissing@passionate", "Kiss (passionate)"),
        (r"supportive_hug", "Hug (supportive)"), (r"playful_hugging", "Hug (playful)"), (r"hugging", "Hug (holding)"),
        (r"fist_bump", "Fist bump"), (r"celebrate", "Celebrate"), (r"cheers", "Cheers"), (r"playful_jab", "Playful jab"),
        (r"playful", "Playful"), (r"danc(e|ing)_sexy", "Sexy dance"), (r"dance@edm", "Dance: EDM"),
        (r"dance@hiphop", "Dance: hip-hop"), (r"dance@rock", "Dance: rock"),
    ]
    for d in sorted(clips):
        m = re.match(r"gameplay@locomotion@(male|female)_character@(?:interactions@)?(?:jason|lucia)@(?:special@)?(.*)$", d)
        if not m or ("with_lucia" not in d and "with_jason" not in d and "relationship@interaction" not in d):
            continue
        leader = "Jason leads" if m.group(1) == "male" else "Lucia leads"
        rest = m.group(2)
        group = next((g for pat, g in groups if re.search(pat, rest)), None)
        if not group:
            continue
        extra = []
        if "@hold" in rest or "relationship_hold" in rest or "_hold@" in rest:
            if group not in ("Hug (holding)",):
                extra.append("holding")
        for v in re.findall(r"(?:var_?|var)(\w+)$|@(var_?\w+)@", rest):
            pass
        mv = re.search(r"var_?0?(\w+)$", rest)
        if mv and mv.group(1) not in ("1", "01", "a"):
            extra.append("var " + mv.group(1).lstrip("0"))
        if "oneshot" in rest:
            extra.append("one-shot")
        cs = clips[d]
        for c, secs in sorted(cs.items()):
            mj = re.match(r"jason_(.*)$", c)
            if not mj:
                continue
            tail = mj.group(1)
            if "lucia_" + tail not in cs:
                continue
            if re.match(r"-?\d+_", tail) and not tail.startswith("0_"):
                continue  # other approach angles
            phase = tail[2:] if tail.startswith("0_") else tail
            mode = "loop" if "loop" in phase else "once"
            ph = phase.replace("intro_action", "start").replace("outro_action", "end").replace("exit_action", "end")
            label = " · ".join([leader] + extra + [pretty(ph)])
            add("Together: Jason & Lucia", group, label, "p", mode, d, c, d, "lucia_" + tail, secs,
                "same" if group == "Hug (supportive)" else "face")
            if group.startswith("Kiss") or group == "Sexy dance":
                add("Intimate", "Jason & Lucia: " + group.lower(), label, "p", mode, d, c, d, "lucia_" + tail, secs, "face")

    # ---- Intimate: the game's own adult sets (2026-12-09), first in the menu. Pairs list person A (Jason's part)
    # first: the man, or the strip club's customer. Which of ped_00 / ped_01 is the man differs from set to set
    # so each set says which to swap; checked in game on Jason and Lucia 2026-12-09 (side views of every clip). The pole dancer's customer moves come from seven sides of the
    # pole (p0-p6): the front one (p0) is listed; in Lucia's, ped_00 is the dancer (play them as Lucia, with a
    # woman as the partner).
    nd = "scripted@non_interactive_events@"

    def pairs(d, group, pick=None, swap=False, rename=None):
        # swap: True for every clip, or a pattern: the clips whose name matches it
        cs = clips.get(d, {})
        for c, secs in sorted(cs.items()):
            m = re.match(r"(.*)_ped_?00$", c)
            if not m or "attach" in c or "chair" in c:
                continue
            stem = m.group(1)
            other = stem + "_ped_01"
            if other not in cs or (pick and not re.search(pick, stem)):
                continue
            sw = bool(re.search(swap, stem)) if isinstance(swap, str) else swap
            a, b = (other, c) if sw else (c, other)
            mode = "loop" if re.search(r"loop|idle|base", stem) else "once"
            add("Intimate", group, pretty(rename(stem) if rename else stem), "p", mode, d, a, d, b, secs, "same")

    pole = nd + "club@delights@single_pole_dancer_player_interaction"
    pairs(pole, "Pole dancer & Jason (a pole is not placed)", r"^p0_jason_",
          rename=lambda t: re.sub(r"^p0_jason_bm_[ab]_|_[ab]$", "", t))
    pairs(pole, "Pole dancer & Lucia (play as Lucia, a woman as partner)", r"^p0_lucia_",
          rename=lambda t: re.sub(r"^p0_lucia_bm_[ab]_|_[ab]$", "", t))
    pairs(nd + "club@delights@private_dance@dancer_private_dance", "Private dance (he sits: no seat is placed)",
          r"_1m_1f$", swap=True, rename=lambda t: t[:-6])
    for pose, name, sw in (("stand", "standing", True), ("stand_lean", "standing, leaning", False), ("sit", "sitting", False),
                           ("sit_lean", "sitting, leaning", True), ("lounger", "on a lounger", False)):
        pairs(nd + "interaction@couples@lewd@" + pose, "Couple: " + name, swap=sw)
    pairs(nd + "club@vip@hangout@handsy", "VIP: handsy", swap=True, rename=lambda t: t.replace("handsy_", ""))
    pairs(nd + "club@vip@hangout@engaged", "VIP: engaged", r"^engaged_", swap=True, rename=lambda t: t.replace("engaged_", ""))
    pairs(nd + "club@vip@dancer_give_massage", "VIP: massage", r"_1m_1f$", rename=lambda t: t[:-6])
    pairs(nd + "ped_twerk@showoff_twerk_duo", "Twerk for him", r"1m_?1f", rename=lambda t: re.sub(r"_?1m_?1f", "", t))
    pairs(nd + "influencer@video_duo@booty-shake_short@1f_1m", "Booty shake for a video", swap=True)
    pairs(nd + "ped@influencer@lewd_video@2f", "Lewd video (two women)", r"_2f$", rename=lambda t: t[:-3])
    for c, secs in sorted(clips.get(nd + "ped@lewd@gestures", {}).items()):
        m = re.match(r"1(m|f)_(.*)_ped_0[01]$", c)
        if m:
            add("Intimate", "Lewd gestures", pretty(m.group(2)), m.group(1), "once", nd + "ped@lewd@gestures", c, "", "", secs)
    d = "scripted@businesses@strip_club@delights@big_stage@clothing_removal"
    for c, secs in sorted(clips.get(d, {}).items()):
        m = re.match(r"(.*)_cloth_top_off_ped_00$", c)
        if m:
            add("Intimate", "Striptease: top off", pretty(m.group(1).replace("-", " ")), "f", "once", d, c, "", "", secs)
    for d in sorted(clips):
        m = re.match(r"gameplay@locomotion@female_character@lucia@sexy@(idle(?:_var\d)?)@stance_neutral$", d)
        if m:
            for c, secs in sorted(clips[d].items()):
                add("Intimate", "Lucia: sexy idles", pretty(m.group(1).replace("_", " ")), "l", "loop", d, c, "", "", secs)

    # ---- Together: couples (any two people: person A / person B)
    for d in sorted(clips):
        m = re.match(r"scripted@non_interactive_events@(interaction@couples|party@couples_taking_selfies|tourist@couples_taking_selfies)@(.*)$", d)
        if not m:
            continue
        kind, rest = m.groups()
        if kind == "interaction@couples":
            tone, _, pose = rest.partition("@")
            if tone == "lewd":
                continue  # listed under Intimate
            group = "%s (%s)" % (pretty(pose.replace("_", " ")), tone)
        else:
            group = "Selfie together (%s)" % rest.replace("_", " ")
        cs = clips[d]
        for c, secs in sorted(cs.items()):
            if not c.endswith("_ped_00"):
                continue
            other = c[:-7] + "_ped_01"
            if other not in cs or "attach" in c or "chair" in c:
                continue
            stem = c[:-7]
            mode = "loop" if "loop" in stem or "idle" in stem else "once"
            add("Together: couples", group, pretty(stem), "p", mode, d, c, d, other, secs, "same")

    # ---- Selfie poses (story characters; the buddy ones are pairs)
    for d in sorted(clips):
        m = re.match(r"ambient@iteminteraction@cellphone@rh@portrait@camera@selfie@poses@storyped@(male|female)$", d)
        if not m:
            continue
        who = "j" if m.group(1) == "male" else "l"
        me = "jason" if who == "j" else "lucia"
        cs = clips[d]
        for c, secs in sorted(cs.items()):
            b = re.match(r"(jason|lucia)_buddy_(.*)_(jason|lucia)$", c)
            if b:
                if b.group(3) != "jason":
                    continue
                partner = c[: -len("jason")] + "lucia"
                if partner in cs:
                    add("Together: Jason & Lucia", "Selfie together", "%s's phone: %s" % (me.title(), pretty(b.group(2))),
                        "p", "loop", d, c, d, partner, secs, "side")
                continue
            if c.endswith("_base"):
                add("Selfie poses", "Jason" if who == "j" else "Lucia", pretty(c[:-5]), who, "loop", d, c, "", "", secs)

    # ---- Solo dances of the story characters
    for d in sorted(clips):
        m = re.match(r"gameplay@locomotion@(male|female)_character@(jason|lucia)@special@dance@(\w+)@solo@(standing|headbobbing)@idle@stance_neutral(@oneshot)?$", d)
        if not m:
            continue
        _, who_name, style, stance, oneshot = m.groups()
        who = "j" if who_name == "jason" else "l"
        group = "%s's dances: %s" % (who_name.title(), {"edm": "EDM", "hiphop": "hip-hop", "stripclub": "strip club"}.get(style, style))
        for c, secs in sorted(clips[d].items()):
            if not c.endswith("_lf") and not c.endswith("_rf") and c not in ("idle",):
                continue
            if c.endswith("_rf"):
                continue  # the left-foot version is enough
            label = ("Head bob" if stance == "headbobbing" else "Groove") if not oneshot else "Move " + c.split("_")[2].upper()
            add("Dancing", group, label, who, "once" if oneshot else "loop", d, c, "", "", secs)

    # ---- Scenarios: the looping base pose of each, by body position
    base_dicts = [d for d in clips if d.startswith("ambient@scenarios@") and d.endswith("@base") and "base" in clips[d]]
    gender_re = re.compile(r"^(male|female)_([a-z])$")
    index = set(base_dicts)
    for d in sorted(base_dicts):
        parts = d.split("@")[2:-1]  # pose ... gender variant [intensity]
        pose = parts[0]
        if pose in SKIP_POSES:
            continue
        gi = next((i for i, x in enumerate(parts) if gender_re.match(x)), None)
        if gi is None:
            continue
        g, letter = gender_re.match(parts[gi]).groups()
        act = parts[1:gi]
        if pose in ("itemuse", "shared", "lite") and act:
            pose, act = act[0], act[1:]
            if pose == "on_ground":
                pose, act = "sit", ["ground"] + act
            if pose == "crouch":
                pose = "kneel"
        if not act:
            act = ["generic"]
        after = [x for x in parts[gi + 1:] if x != "average"]
        acts = set(act)
        if any("dance" in a for a in act):
            cat = "Dancing"
            act = [a for a in act if a != "dance"] or ["dance"]
        elif acts & EXERCISE:
            cat = "Exercise"
        elif pose == "stand":
            cat = "Standing"
        elif pose in ("sit", "beachchair", "beachchair_noarms"):
            cat = "Sitting"
            if pose != "sit":
                act = [pose] + act
        elif pose == "lean":
            cat = "Leaning"
        elif pose == "lying":
            cat = "Lying down"
        elif pose in ("kneel", "squat", "cower"):
            cat = "Kneeling & crouching"
            act = ([pose] if pose != "kneel" else []) + act
        elif pose == "prop":
            cat = "Using things"
        elif pose == "swim":
            cat = "Sitting"
            act = ["pool edge"] + act[1:]
        else:
            continue
        group = pretty(act[0])
        label = " · ".join(pretty(a) for a in act[1:] + after)
        # an ASCII dash: the overlay's fonts hold Basic Latin and Latin-1 only, a long dash drew as "?" (2026-12-13)
        label = (label + " - " if label else "") + "%s %s" % ("Man" if g == "male" else "Woman", letter.upper())
        # the same scenario for the other gender, same letter if there is one
        twin = ""
        other = "female" if g == "male" else "male"
        for l2 in [letter] + list("abcdefgh"):
            cand = d.replace("@%s_%s@" % (g, letter), "@%s_%s@" % (other, l2))
            if cand != d and cand in index:
                twin = cand
                break
        add(cat, group, label, "m" if g == "male" else "f", "loop", d, "base", twin, "base" if twin else "", clips[d]["base"])

    # ---- Talking & gestures of the story characters (full-body and upper-body conversation idles)
    for d in sorted(clips):
        m = re.match(r"gameplay@gestures@amb@(jason|lucia)@conversational_idles@(fullbody|upperbody)@(var_\d+)$", d)
        if not m:
            continue
        name, body, var = m.groups()
        c = "idle" if "idle" in clips[d] else ("loop" if "loop" in clips[d] else None)
        if c:
            add("Talking & gestures", name.title(), "%s talking, %s" % (body.replace("body", " body").capitalize(), pretty(var)),
                "j" if name == "jason" else "l", "loop", d, c, "", "", clips[d][c])

    # ---- Poses: mannequin poses (single-frame) and the human reference poses
    d = "standard_poses@mannequin"
    for c, secs in sorted(clips.get(d, {}).items()):
        m = re.match(r"(fashion|sports)_(low|mid|high)_(male|female)_(regular|obese)_(fist_)?(\d+)$", c)
        if not m or m.group(4) != "regular":
            continue
        group = "%s poses" % m.group(1).title()
        label = "%s %s%s" % (m.group(2), "fist " if m.group(5) else "", m.group(6))
        add("Poses", group, label, "m" if m.group(3) == "male" else "f", "once", d, c, "", "", secs)
    d = "standard_poses@human@gen_male"
    for c, secs in sorted(clips.get(d, {}).items()):
        if c.startswith("pose_"):
            add("Poses", "Reference poses", pretty(c[5:]), "a", "once", d, c, "", "", secs)

    # ---- Story (the story pack): loops, idles and base poses of the safehouse, missions and the open world.
    # Clips named ..._jason / ..._lucia with both present are pairs (a shared spot); one alone is that character's;
    # ped_00/ped_01 and ped_a/ped_b are pairs too. Props, cameras, doors and vehicles are left out.
    for d in sorted(story_dicts):
        parts = d.split("@")
        if len(parts) < 3 or parts[0] != "scripted":
            continue
        area = parts[1]
        if area == "safehouse":
            cat = "Story: safehouse"
        elif area in STORY_MISSIONS:
            cat = "Story: missions"
        elif area in STORY_WORLD:
            cat = "Story: activities & world"
        else:
            continue
        if area == "story" or area == "safehouse":
            group = pretty(parts[2])
            scene = parts[3:]
        else:
            group = pretty(area) + " · " + pretty(parts[2])
            scene = parts[3:]
        where = " · ".join(pretty(x) for x in scene)
        cs = clips[d]
        for c, secs in sorted(cs.items()):
            if SKIP_WORDS.search(c):
                continue
            # loops, idles and base poses are browsed; the one-shot scene clips ("action", "enter", "exit"...) are
            # many (45k), so they are found by search only
            loopish = bool(re.search(r"(loop|idle|base)", c))
            who, c2, stem = "a", "", c
            m = re.match(r"(.*)_(jason|lucia)$", c)
            mp = re.match(r"(.*)_ped_?(00|01|a|b)$", c)
            if m:
                stem = m.group(1)
                if m.group(2) == "jason":
                    if stem + "_lucia" in cs:
                        who, c2 = "p", stem + "_lucia"
                    else:
                        who = "j"
                else:
                    if stem + "_jason" in cs:
                        continue  # the pair is listed from Jason's clip
                    who = "l"
            elif "jason" in scene or "lucia" in scene or any(x in ("jason", "lucia") for x in parts[2:]):
                # the character is named in the dictionary path (…@partner@lucia@…)
                named = [x for x in parts[2:] if x in ("jason", "lucia")]
                who = "j" if named and named[-1] == "jason" else "l"
            elif mp:
                stem = mp.group(1)
                first = mp.group(2) in ("00", "a")
                other = stem + "_ped_" + {"00": "01", "a": "b"}.get(mp.group(2), "") if first else ""
                other2 = stem + "_ped" + {"00": "01", "a": "b"}.get(mp.group(2), "") if first else ""
                if not first:
                    continue
                if other in cs:
                    who, c2 = "p", other
                elif other2 in cs:
                    who, c2 = "p", other2
            stem = re.sub(r"^(jason_and_lucia|lucia_and_jason)_", "", stem)
            label = pretty(stem)
            if where:
                label = where + " · " + label
            add(cat, group, label, who, "loop" if loopish else "once", d, c, d if c2 else "", c2, secs,
                "same" if who == "p" else "", "" if loopish else "1")

    order = {c: i for i, c in enumerate(CATEGORY_ORDER)}
    out.sort(key=lambda r: (order.get(r[0], 99), r[1].lower(), r[2].lower()))
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Hot CofVIe animation library, built by tools/anim_library.py from anim_catalogue.tsv\n")
        f.write("# category\tgroup\tlabel\twho (a m f j l p)\tmode (loop once)\tdict\tclip\tdict2\tclip2\tseconds\tplace (face side same)\tsearch only (1)\n")
        for r in out:
            f.write("\t".join(r) + "\n")
    hidden = sum(1 for r in out if r[11])
    print("search only (story one-shot scenes): %d" % hidden)
    cats = collections.Counter(r[0] for r in out if not r[11])
    groups = collections.Counter((r[0], r[1]) for r in out)
    print("%d animations in %d groups (left out as props or partial: %s)" % (len(out), len(groups), dict(skipped)))
    for c in CATEGORY_ORDER:
        print("  %-26s %5d in %3d groups" % (c, cats.get(c, 0), sum(1 for g in groups if g[0] == c)))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1:-1], sys.argv[-1])
