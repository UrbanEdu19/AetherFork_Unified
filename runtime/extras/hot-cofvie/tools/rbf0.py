"""RBF0, the game's binary UI scene format (GTA VI 1.0.2.1): read, write and print it (the phone pages, 1.3.4: the core
writes our scene with the same writer, plugin/core_rphone.inl; the research build's scene dumps are read with `dump`).

The phone's app screens are RBF0 files the game reads with its parRbfReader. The format, as read from the one packed
scene on disk next to its source text (bbc-mods custom-radio, assets/phone_player_screen.rbf and .xml, GPL-3.0-or-later,
packed by the vicerpf tool, which is not on disk), is a stream of 16-bit tokens, little-endian:

  "RBF0" FB FF 01 00                       the header (FB FF 01 00: fixed in every file seen)
  element:  u16 name index                 index == the number of names so far: a new name follows,
            [u16 length, name bytes]       u16 length + its bytes (no NUL), and joins the name table
            u32 0                          (always 0 in the file seen)
            u16 attribute count
            per attribute: u16 (name index | 0x6000) [u16 length, name bytes when new], u16 value length, value bytes
  number:   u16 (name index | 0x4000) [u16 length, name bytes when new], f64: a whole element with a number value, no
            end token (seen in the game's own SCRN_App_Weather: <width> 864, <height> 1536; written "f64:864" here)
  others:   flag 0x1000 + 8 bytes (<Alpha>), flag 0x3000 with none (<HintVisible>): kept as "raw1000:<hex>" /
            "raw3000:" (meaning not known); any other flag stops the reader
  text:     FD FF, u32 length (with the NUL), the bytes, NUL
  end:      FF FF                          closes the innermost open element

Other values are text: enum names, hash names ("CELLPHONE"), binding paths ("UiHomeScreenApp._wallpaperTiledTextureId");
the game's parser converts them by each member's type. A token with another flag stops the reader with its value.

  python -I tools/rbf0.py dump <file>          the tree as indented text (a partial file, as the probe dumps the first
                                               4 KB of a scene, prints what it has and says where it stops)
  python -I tools/rbf0.py pack <xml> <out>     an XML tree (vicerpf's layout: <rbf version="1"> around the root) to RBF0
"""
import struct
import sys
import xml.etree.ElementTree as ET

MAGIC = b"RBF0"
HEADER = MAGIC + b"\xfb\xff\x01\x00"
TEXT, END, ATTR, NUM = 0xFFFD, 0xFFFF, 0x6000, 0x4000


class Num(float):
    """A number element's value (the 0x4000 token): written as f64."""


class Raw:
    """A typed element whose meaning is not known yet, kept as it is: flag 0x1000 with 8 bytes (seen: <Alpha>, all
    zero, in SCRN_App_Weather), flag 0x3000 with none (seen: <HintVisible> in the notification centre; a boolean?)."""

    SIZE = {0x1000: 8, 0x3000: 0}

    def __init__(self, flag, payload):
        self.flag, self.payload = flag, bytes(payload)

    def __eq__(self, other):
        return isinstance(other, Raw) and (self.flag, self.payload) == (other.flag, other.payload)

    def __repr__(self):
        return "raw%04X:%s" % (self.flag, self.payload.hex())

    @staticmethod
    def parse(text):
        head, _, hexpart = text.partition(":")
        return Raw(int(head[3:], 16), bytes.fromhex(hexpart))


class Node:
    """An element: name, attributes [(key, value)], children (Node or str: a text value)."""

    def __init__(self, name, attrs=None, children=None):
        self.name = name
        self.attrs = list(attrs or [])
        self.children = list(children or [])

    def __eq__(self, other):
        return isinstance(other, Node) and (self.name, self.attrs, self.children) == (other.name, other.attrs, other.children)

    def __repr__(self):
        return "Node(%r, %r, %r)" % (self.name, self.attrs, self.children)


def leaf(name, text):
    return Node(name, [], [text])


class Writer:
    def __init__(self):
        self.out = bytearray(HEADER)
        self.names = {}

    def _name(self, name, flag=0):
        b = name.encode("utf-8")
        if name in self.names:
            self.out += struct.pack("<H", self.names[name] | flag)
            return
        idx = len(self.names)
        if idx >= 0x1000:
            raise ValueError("more than 4096 names")
        self.names[name] = idx
        self.out += struct.pack("<HH", idx | flag, len(b)) + b

    def node(self, n):
        self._name(n.name)
        self.out += struct.pack("<IH", 0, len(n.attrs))
        for k, v in n.attrs:
            self._name(k, ATTR)
            vb = v.encode("utf-8")
            self.out += struct.pack("<H", len(vb)) + vb
        for c in n.children:
            if isinstance(c, Node) and len(c.children) == 1 and isinstance(c.children[0], Num) and not c.attrs:
                self._name(c.name, NUM)
                self.out += struct.pack("<d", float(c.children[0]))
            elif isinstance(c, Node) and len(c.children) == 1 and isinstance(c.children[0], Raw) and not c.attrs:
                self._name(c.name, c.children[0].flag)
                self.out += c.children[0].payload
            elif isinstance(c, Node):
                self.node(c)
            else:
                tb = c.encode("utf-8") + b"\0"
                self.out += struct.pack("<HI", TEXT, len(tb)) + tb
        self.out += struct.pack("<H", END)


def write(root):
    w = Writer()
    w.node(root)
    return bytes(w.out)


class Truncated(Exception):
    pass


def read(data):
    """(root Node, None) or, for a partial file, (what was read, "where it stopped")."""
    if data[:8] != HEADER:
        raise ValueError("not RBF0 (header %r)" % data[:8])
    pos = [8]
    names = []

    def take(fmt):
        size = struct.calcsize(fmt)
        if pos[0] + size > len(data):
            raise Truncated()
        v = struct.unpack_from(fmt, data, pos[0])
        pos[0] += size
        return v

    def name(flag):
        (tok,) = take("<H")
        idx = tok & 0x0FFF
        if tok & 0xF000 != flag:
            raise ValueError("token %04X at %d (flag %04X expected)" % (tok, pos[0] - 2, flag))
        if idx == len(names):
            (ln,) = take("<H")
            if pos[0] + ln > len(data):
                raise Truncated()
            names.append(data[pos[0]:pos[0] + ln].decode("utf-8", "replace"))
            pos[0] += ln
        if idx >= len(names):
            raise ValueError("name index %d of %d at %d" % (idx, len(names), pos[0] - 2))
        return names[idx]

    root = None
    stack = []
    try:
        while True:
            (tok,) = struct.unpack_from("<H", data, pos[0]) if pos[0] + 2 <= len(data) else (None,)
            if tok is None:
                raise Truncated()
            if tok == END:
                pos[0] += 2
                done = stack.pop()
                if not stack:
                    return done, None if pos[0] == len(data) else "%d bytes after the root" % (len(data) - pos[0])
                continue
            if tok == TEXT:
                pos[0] += 2
                (ln,) = take("<I")
                if pos[0] + ln > len(data):
                    raise Truncated()
                stack[-1].children.append(data[pos[0]:pos[0] + ln].rstrip(b"\0").decode("utf-8", "replace"))
                pos[0] += ln
                continue
            if tok & 0xF000 == NUM:
                n = Node(name(NUM))
                (v,) = take("<d")
                n.children.append(Num(v))
                stack[-1].children.append(n)
                continue
            if tok & 0xF000 in Raw.SIZE:
                flag = tok & 0xF000
                n = Node(name(flag))
                size = Raw.SIZE[flag]
                if pos[0] + size > len(data):
                    raise Truncated()
                n.children.append(Raw(flag, data[pos[0]:pos[0] + size]))
                pos[0] += size
                stack[-1].children.append(n)
                continue
            if tok & 0xF000:
                raise ValueError("unknown token %04X at %d" % (tok, pos[0]))
            n = Node(name(0))
            take("<I")
            (count,) = take("<H")
            for _ in range(count):
                k = name(ATTR)
                (ln,) = take("<H")
                if pos[0] + ln > len(data):
                    raise Truncated()
                n.attrs.append((k, data[pos[0]:pos[0] + ln].decode("utf-8", "replace")))
                pos[0] += ln
            if stack:
                stack[-1].children.append(n)
            else:
                root = n
            stack.append(n)
    except Truncated:
        return root, "cut at byte %d of %d (open: %s)" % (pos[0], len(data), " > ".join(s.name for s in stack))


def from_xml(text):
    """vicerpf's XML (<rbf version="1"><Root>...</Root></rbf>) or a bare root element, to a Node."""
    el = ET.fromstring(text)
    if el.tag == "rbf":
        el = list(el)[0]

    def conv(e):
        n = Node(e.tag, list(e.attrib.items()))
        kids = list(e)
        if kids:
            n.children = [conv(k) for k in kids]
        elif e.text is not None and e.text.strip().startswith("f64:"):
            n.children = [Num(float(e.text.strip()[4:]))]
        elif e.text is not None and e.text.strip().startswith("raw") and ":" in e.text:
            n.children = [Raw.parse(e.text.strip())]
        elif e.text is not None and e.text.strip() != "":
            n.children = [e.text.strip()]
        return n

    return conv(el)


def dump(n, depth=0, out=None):
    out = out if out is not None else []
    pad = "  " * depth
    attrs = "".join(' %s="%s"' % kv for kv in n.attrs)
    if len(n.children) == 1 and isinstance(n.children[0], Num):
        out.append("%s<%s%s>f64:%s</%s>" % (pad, n.name, attrs, repr(float(n.children[0])), n.name))
    elif len(n.children) == 1 and isinstance(n.children[0], Raw):
        out.append("%s<%s%s>%r</%s>" % (pad, n.name, attrs, n.children[0], n.name))
    elif len(n.children) == 1 and isinstance(n.children[0], str):
        out.append("%s<%s%s>%s</%s>" % (pad, n.name, attrs, n.children[0], n.name))
    elif not n.children:
        out.append("%s<%s%s/>" % (pad, n.name, attrs))
    else:
        out.append("%s<%s%s>" % (pad, n.name, attrs))
        for c in n.children:
            if isinstance(c, Node):
                dump(c, depth + 1, out)
            else:
                out.append("%s  %s" % (pad, c))
        out.append("%s</%s>" % (pad, n.name))
    return out


def main(argv):
    if len(argv) == 2 and argv[0] == "dump":
        with open(argv[1], "rb") as f:
            data = f.read()
        root, note = read(data)
        if root is not None:
            print("\n".join(dump(root)))
        print("-- %d bytes%s" % (len(data), "; " + note if note else ", complete"))
        return 0
    if len(argv) == 3 and argv[0] == "pack":
        with open(argv[1], encoding="utf-8") as f:
            data = write(from_xml(f.read()))
        with open(argv[2], "wb") as f:
            f.write(data)
        print("rbf0: %s, %d bytes%s" % (argv[2], len(data), "" if len(data) <= 0x1000 else
                                        " (over the 4096 the phone swap can take)"))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
