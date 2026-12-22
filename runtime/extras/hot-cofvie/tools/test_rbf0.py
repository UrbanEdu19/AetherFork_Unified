"""The RBF0 tool (tools/rbf0.py; RESEARCH, research/phone-native): its writer and reader agree, give the bytes the
core's writer gives (plugin/selftests/rphone.inl holds the same bytes), and a cut file reads as far as it goes.
"""
# selftest: the UI scene format (tools/rbf0.py)
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("rbf0", os.path.join(HERE, "rbf0.py"))
rbf0 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rbf0)
Node, leaf = rbf0.Node, rbf0.leaf

# The same 68 bytes as the core selftest's (plugin/selftests/rphone.inl): <A t="x"><B>y</B><B>z</B></A>
MICRO = bytes([
    0x52, 0x42, 0x46, 0x30, 0xFB, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x41, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x01, 0x60, 0x01, 0x00, 0x74, 0x01, 0x00, 0x78, 0x02, 0x00, 0x01, 0x00, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFD, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x79, 0x00, 0xFF, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFD,
    0xFF, 0x02, 0x00, 0x00, 0x00, 0x7A, 0x00, 0xFF, 0xFF, 0xFF, 0xFF])

SCREEN = """<rbf version="1"><UIScreen>
  <BehaviorSet><Behaviors><Item type="uiScreenHotkeyBehavior"><Name>back</Name>
    <ScriptEventOp><EventChannel>CELLPHONE</EventChannel><HashParameter>EXIT</HashParameter></ScriptEventOp>
    <Message>rage__fwuiInputMessageBack</Message></Item></Behaviors></BehaviorSet>
  <Name>SCRN_Test</Name>
  <Children>
    <Item type="UIRectangle"><Name>RECT_A</Name><Color>COLOR_BLACK</Color></Item>
    <Item type="UIImage"><Name>IMG_A</Name><TiledTextureId>some_picture</TiledTextureId></Item>
  </Children>
</UIScreen></rbf>"""


def main():
    fails = []
    micro = Node("A", [("t", "x")], [leaf("B", "y"), leaf("B", "z")])
    if rbf0.write(micro) != MICRO:
        fails.append("the writer's bytes for <A t=x><B>y</B><B>z</B></A> are not the core's")
    root, note = rbf0.read(MICRO)
    if root != micro or note is not None:
        fails.append("reading the micro scene back: %r, %r" % (root, note))
    tree = rbf0.from_xml(SCREEN)
    data = rbf0.write(tree)
    back, note = rbf0.read(data)
    if back != tree or note is not None or rbf0.write(back) != data:
        fails.append("a screen does not survive write, read, write")
    if tree.name != "UIScreen" or data.count(b"Item") != 1 or data.count(b"Name") != 1:
        fails.append("names are not written once and referred to after (Item %d, Name %d)" % (data.count(b"Item"), data.count(b"Name")))
    part, note = rbf0.read(data[:len(data) // 2])
    if part is None or note is None or "cut at byte" not in note:
        fails.append("a cut scene: %r" % note)
    dumped = "\n".join(rbf0.dump(tree))
    if '<Item type="UIImage">' not in dumped or "<TiledTextureId>some_picture</TiledTextureId>" not in dumped:
        fails.append("the dump does not show the picture element")
    try:
        rbf0.read(b"RBF1" + data[4:])
        fails.append("a file that is not RBF0 was read")
    except ValueError:
        pass
    # the typed tokens the game's own screens carry (SCRN_App_Weather, the notification centre): a number (0x4000 + f64:
    # <width>864), 8 kept bytes (0x1000: <Alpha>) and a payload-free flag (0x3000: <HintVisible>), as the stock bytes
    # have them (0x4011 "width" then the f64 0x408B000000000000), surviving write, read, write and the XML form
    typed = Node("LayoutParams", [], [Node("width", [], [rbf0.Num(864.0)]), Node("Alpha", [], [rbf0.Raw(0x1000, bytes(8))]),
                                      Node("HintVisible", [], [rbf0.Raw(0x3000, b"")]), leaf("Name", "IMG_A")])
    tdata = rbf0.write(typed)
    tback, tnote = rbf0.read(tdata)
    if tback != typed or tnote is not None or b"\x01\x40\x05\x00width\x00\x00\x00\x00\x00\x00\x8b\x40" not in tdata:
        fails.append("typed tokens: %r" % (tback,))
    again = rbf0.from_xml("<rbf>" + "\n".join(rbf0.dump(typed)) + "</rbf>")
    if rbf0.write(again) != tdata:
        fails.append("typed tokens do not survive the dump's XML form")
    try:
        rbf0.read(rbf0.HEADER + b"\x00\x00\x01\x00A\x00\x00\x00\x00\x00\x00\x01\x50\x01\x00B")
        fails.append("an unknown token flag (0x5000) was read")
    except ValueError:
        pass
    for f in fails:
        print("FAIL " + f)
    print("rbf0 test: %s" % ("FAILED" if fails else "passed"))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
