"""The GTA VI skeleton reader of mandy's tools/anim_glb.py (load_resource, drawable_at, read_skeleton and the helpers
they use), copied without the rest of that module (its glTF writer and mesh readers are not needed here).

Source: https://github.com/ProjectLeonida/mandy, tools/anim_glb.py at commit a917c54d6aff8c9ef5dda2d8ebf938cb5c693902.
Copyright the mandy contributors. GPL-3.0-or-later (see LICENSE in this folder). The function bodies are unchanged;
only the module around them is new (this docstring and the imports).
"""
import math
import struct

import skin_streams


class ExportError(ValueError):
    pass


SYSTEM = 0x50000000
GRAPHICS = 0x60000000
MAX_BONES = 4096
BONE_STRIDE = 0x50


def require(condition, message):
    if not condition:
        raise ExportError(message)


def u16(b, o):
    return struct.unpack_from("<H", b, o)[0]


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def u64(b, o):
    return struct.unpack_from("<Q", b, o)[0]


def sys_at(b, field, size, what):
    """A system pointer field resolved to an offset in the system pages, with `size` bytes in range."""
    p = u64(b, field)
    require(SYSTEM <= p < GRAPHICS, f"{what}: not a system pointer")
    off = p - SYSTEM
    require(off + size <= len(b), f"{what}: points past the system pages")
    return off


def c_string(b, field):
    p = u64(b, field)
    if not SYSTEM <= p < GRAPHICS or p - SYSTEM >= len(b):
        return None
    at = p - SYSTEM
    end = b.find(b"\0", at, at + 256)
    if end < 0:
        return None
    return b[at:end].decode("latin-1")


def load_resource(m, at):
    """(system pages, graphics pages) of the resource whose first zlib stream starts at `at`."""
    size = len(m)
    require(0 <= at < size, f"offset 0x{at:x} is outside the archive")
    data, used = skin_streams.inflate_at(m, at, size)
    require(data is not None and len(data) >= 192, f"no resource stream at 0x{at:x}")
    directory = sys_at(data, 8, 16, "page directory")
    system_pages, graphics_pages = data[directory + 8], data[directory + 9]
    require(0 < system_pages <= 32 and graphics_pages <= 32, "page directory counts")
    parts, fp = [data], at + used
    for _ in range(system_pages - 1 + graphics_pages):
        nxt = skin_streams.next_stream(m, fp, size)
        require(nxt is not None, "a page stream of the resource is missing")
        parts.append(nxt[0])
        fp = nxt[1] + nxt[2]
    return b"".join(parts[:system_pages]), b"".join(parts[system_pages:])


def drawable_at(sys, child):
    """System offset of the drawable to read: a dictionary child, a fragment's drawable or the drawable itself."""
    kind = skin_streams.resource_kind(sys)
    require(kind is not None, "not a drawable, fragment or drawable dictionary")
    found = list(skin_streams.drawable_offsets(sys, kind))
    if child is None:
        require(len(found) == 1, f"{kind} with {len(found)} drawables: pick one with :<child>")
        child = 0
    require(0 <= child < len(found), f"child {child} is not in 0..{len(found) - 1}")
    return found[child]


def quat_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def quat_rotate(q, v):
    x, y, z, w = q
    vx, vy, vz = v
    tx, ty, tz = 2 * (y * vz - z * vy), 2 * (z * vx - x * vz), 2 * (x * vy - y * vx)
    return (vx + w * tx + y * tz - z * ty, vy + w * ty + z * tx - x * tz, vz + w * tz + x * ty - y * tx)


def read_skeleton(sys, drawable):
    """-> list of joints {hash, name, parent, rotation, translation, scale, inverse_bind (16 floats)}.

    Also returns the largest distance between a joint's model-space position composed from the default
    transforms and the one its inverse bind matrix gives; `export` refuses a skeleton where they disagree."""
    header = sys_at(sys, drawable + 0x18, 0x70, "skeleton")
    count = u16(sys, header + 0x6C)
    require(0 < count <= MAX_BONES and count == u16(sys, header + 0x6E), "skeleton bone count")
    records = sys_at(sys, header + 0x28, count * BONE_STRIDE, "bone records")
    inverse = sys_at(sys, header + 0x30, count * 64, "inverse bind matrices")
    parents = sys_at(sys, header + 0x40, count * 2, "parent indices")
    joints = []
    for i in range(count):
        r = records + i * BONE_STRIDE
        parent = u16(sys, parents + 2 * i)
        require(u16(sys, r + 0x48) == i and u16(sys, r + 0x46) == parent, f"bone record {i} index/parent")
        require(parent == 0xFFFF or parent < i, f"bone {i} parent {parent} is not an earlier bone")
        m = struct.unpack_from("<16f", sys, inverse + 64 * i)
        require(all(math.isfinite(v) for v in m) and m[3] == m[7] == m[11] == 0, f"inverse bind matrix {i}")
        # RageSkeleton.cs:109 also refuses a degenerate matrix. The stored last column is (0, 0, 0, 1),
        # so the 4x4 determinant is the determinant of the upper-left 3x3 linear part. As in the C#,
        # abs() keeps mirrored binds; the epsilon rejects clearly non-invertible ones, not just float32 zero.
        det = (m[0] * (m[5] * m[10] - m[6] * m[9])
               - m[1] * (m[4] * m[10] - m[6] * m[8])
               + m[2] * (m[4] * m[9] - m[5] * m[8]))
        require(math.isfinite(det) and abs(det) >= 1e-12, f"inverse bind matrix {i} determinant")
        joints.append({
            "hash": u32(sys, r + 0x1C), "name": c_string(sys, r + 0x30), "parent": None if parent == 0xFFFF else parent,
            "rotation": struct.unpack_from("<4f", sys, r), "translation": struct.unpack_from("<3f", sys, r + 0x10),
            "scale": struct.unpack_from("<3f", sys, r + 0x20), "inverse_bind": list(m[:15]) + [1.0],
        })
    # Compose the default transforms; compare each joint's origin with the one its inverse bind matrix gives.
    world, worst = [], 0.0
    for j in joints:
        q, t = j["rotation"], j["translation"]
        if j["parent"] is None:
            world.append((q, t))
        else:
            pq, pt = world[j["parent"]]
            world.append((quat_mul(pq, q), tuple(a + b for a, b in zip(pt, quat_rotate(pq, t)))))
        m = j["inverse_bind"]
        rows, t_inv = (m[0:3], m[4:7], m[8:11]), m[12:15]
        origin = tuple(-sum(t_inv[k] * rows[c][k] for k in range(3)) for c in range(3))
        worst = max(worst, max(abs(a - b) for a, b in zip(origin, world[-1][1])))
    return joints, worst
