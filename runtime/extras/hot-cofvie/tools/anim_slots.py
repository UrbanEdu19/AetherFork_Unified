"""Second animation slots (tooling for an experiment, 2026-12-15; nothing in the game uses it yet).

Every built scene is encoded onto ONE template pair of the game's clips (setup.py: b_makeout_loop_jason / _lucia, the
stage clips b_ending_01, a_to_am, am_to_a). A swap of position then replays the same clip from phase 0. This module
lets a scene's loop be encoded onto another pair clip of the same dictionary instead (a "slot"), so a swap could patch
the idle slot and play it with the game's own blend.

What a clip is: a window (start..end, in seconds) of up to three layer animations; many clips of the dictionary are
windows of the SAME animation (b_makeout_loop_jason and cm_kiss_double_02_jason are two windows of one 36.6 s body
animation). A patch rewrites a whole animation, so a slot clip that shares an animation with today's scene files cannot
be patched beside them: the core refuses an animation it has patched already ("layer N is patched already", the whole
file then does nothing). plan() therefore

  * refuses a slot clip whose layer 0 (the body) is also a layer of today's clips,
  * leaves out of the slot's patch the other layers it shares (the game keeps its own motion there: fingers, face),
  * refuses a slot clip whose animations lack a track the scene moves (and the template's own animation has),
  * maps the loop onto the clip: the loop (4.2333 s, 6 strokes) is stretched to the clip's length, repeated k times
    when the clip is about k loops long (k = round(clip / loop), at least 1): each repeat is the clip's length / k.
    The beat phases stay the same fractions of the loop (a 4.333 s clip gets the 6 strokes 2.4 % slower, at the same
    phases); with k loops the beats repeat k times, each at the loop's phases divided by k.
"""
import os
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import anim_patch  # noqa: E402
import vi_anim  # noqa: E402

JASON, LUCIA = "_jason", "_lucia"


class SlotError(Exception):
    pass


def name_of(clip):
    return (clip.get("name") or "").replace("pack:/", "").replace(".clip", "")


class Dictionary:
    """The template dictionary: clips by name, animations by offset."""

    def __init__(self, template, mandy):
        self.ac, self.s, self.d = anim_patch.load(template, mandy)
        self.clips = {name_of(c): c for c in self.d["clips"]}
        self.anims = {an["offset"]: an for pk in self.d["packs"] for an in pk["animations"]}

    def pair_bases(self):
        return sorted(k[:-len(JASON)] for k in self.clips if k.endswith(JASON) and k[:-len(JASON)] + LUCIA in self.clips)

    def layers(self, clip):
        """[(animation offset, start, end)] of a clip."""
        return [(r["animation"], r["start"], r["end"]) for r in self.clips[clip]["animations"]]

    def seconds(self, clip):
        off, start, end = self.layers(clip)[0]
        return end - start

    def frames(self, clip):
        """Frames of the clip's window of its first layer (at that animation's own rate)."""
        off, start, end = self.layers(clip)[0]
        total, duration = self.s.u16(off + 0x24), self.s.f32(off + 0x28)
        return int(round((end - start) * (total - 1) / duration)) + 1 if duration else total

    def tracks(self, off):
        """The animation's track list: {(bone hash, track type hash)}."""
        return {(b, t) for b, t, _f in self.anims[off]["tracks"]}

    def crc(self, off):
        tl, n = self.s.array(off + 0x60)
        return zlib.crc32(bytes(self.s.d[tl:tl + 12 * n]))


def today_clips(loop_base, stage_clips):
    """The clips today's scene files write (base names): the template loop and the stage clips."""
    return [loop_base] + [c for c in stage_clips]


def table(dic, today, loop_base):
    """Rows (base, seconds, frames, [(side, layer, tracks, crc, shared with today's)], tracks match the loop's)."""
    shared = set()
    for b in today:
        for side in (JASON, LUCIA):
            shared |= {o for o, _s, _e in dic.layers(b + side)}
    rows = []
    for base in dic.pair_bases():
        lay = []
        for side in (JASON, LUCIA):
            for i, (off, _s, _e) in enumerate(dic.layers(base + side)):
                lay.append((side[1:], i, len(dic.tracks(off)), dic.crc(off), off in shared))
        same = all(dic.crc(o1) == dic.crc(o2) for side in (JASON, LUCIA)
                   for (o1, _a, _b), (o2, _c, _d) in zip(dic.layers(base + side), dic.layers(loop_base + side)))
        rows.append((base, dic.seconds(base + JASON), dic.frames(base + JASON), lay, same))
    return rows


def plan(dic, loop_base, slot, today, src_a, src_b, loop_seconds):
    """What a scene needs to go onto the pair clip `slot` (a base name: <slot>_jason / <slot>_lucia). src_a / src_b:
    the scene's tracks {(bone, type): frames} (his, hers). Returns {"k", "stretch", "skip": {"a": {offsets}, "b": ...},
    "notes": [lines]}; raises SlotError (the message says why) when the clip cannot take the scene."""
    pairs = dic.pair_bases()
    if slot + JASON not in dic.clips or slot + LUCIA not in dic.clips:
        raise SlotError("--slot %s: no pair clip %s%s / %s%s in the dictionary (pair clips: %s)"
                        % (slot, slot, JASON, slot, LUCIA, ", ".join(pairs)))
    if slot == loop_base:
        raise SlotError("--slot %s is the template's own loop: leave --slot out" % slot)
    shared = set()
    for b in today:
        for side in (JASON, LUCIA):
            shared |= {o for o, _s, _e in dic.layers(b + side)}
    k = max(1, int(round(dic.seconds(slot + JASON) / loop_seconds)))
    notes = ["slot %s: %.4f s, %d frames in its window; the loop of %.4f s is stretched to %.4f s x %d repeat(s) (x%.4f)"
             % (slot, dic.seconds(slot + JASON), dic.frames(slot + JASON), loop_seconds,
                dic.seconds(slot + JASON) / k, k, dic.seconds(slot + JASON) / k / loop_seconds)]
    skip = {}
    for tag, side, src in (("a", JASON, src_a), ("b", LUCIA, src_b)):
        mine, tmpl = dic.layers(slot + side), dic.layers(loop_base + side)
        if len(mine) != len(tmpl):
            raise SlotError("%s%s has %d layers, the template loop's %s has %d" % (slot, side, len(mine), loop_base + side, len(tmpl)))
        skip[tag] = set()
        for i, ((off, _s, _e), (toff, _ts, _te)) in enumerate(zip(mine, tmpl)):
            have, want = dic.tracks(off), dic.tracks(toff)
            if off in shared:
                if i == 0:
                    raise SlotError(
                        "--slot %s: its %s body layer (animation 0x%x) is also a layer of today's scene clips (%s): a patch "
                        "of it would be refused beside theirs, or undo theirs" % (slot, side[1:], off, ", ".join(today)))
                skip[tag].add(off)
                notes.append("%s layer %d: animation 0x%x is shared with today's scene clips, left to the game" % (tag, i, off))
            # what the scene moves on the template's animation must be there on this one
            lost = sorted(key for key in want & set(src) if key not in have and not anim_patch.still(src[key]))
            if lost:
                raise SlotError("--slot %s: its %s layer %d (animation 0x%x, %d tracks) lacks %d track(s) the scene moves "
                                "and the template's has (first: bone %08x type %08x)"
                                % (slot, side[1:], i, off, len(have), len(lost), lost[0][0], lost[0][1]))
            gone = sorted(want - have)
            if gone:
                notes.append("%s layer %d: %d track(s) of the template's animation are not on this one (the scene holds them "
                             "still: dropped)" % (tag, i, len(gone)))
    return {"k": k, "stretch": dic.seconds(slot + JASON) / k / loop_seconds, "skip": skip, "notes": notes}
