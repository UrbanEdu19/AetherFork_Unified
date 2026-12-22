# Against the wall

Three standing positions made for Hot CofVIe's builder (`tools/pose_builder.py`), each against a wall on level ground
(`floor = on`, `wall = on`). Not seen in the game yet.

- **Wall: her back to it** (`wallback`): she stands with her back and bottom on the wall, on the ball of one foot, her
  other leg lifted round his hip; he stands facing her, his right hand under her raised thigh, his left palm flat on the
  wall beside her head; her arms are round his neck, her hands on his shoulders behind it. Parameters: `stroke`
  (0.05 m), `depth` (0.04 m: her opening up his shaft's line at the deepest), `shaft` (35 degrees), `toe` (0.08 m: her
  standing heel up), `fw` (0.30 m: his feet from the middle), `beside` (0.40 m) and `above` (0.06 m): where his hand is
  on the wall from her head.
- **Wall: facing it** (`wallface`): she faces the wall, her forearms and palms flat on it, her elbows at the height of
  her shoulders, her back arched, her feet apart; he stands behind her, feet wider, knees bent to her height, his hands
  on her hips. Parameters: `stroke` (0.06 m), `gap` (0.06 m: short of full depth), `arch` (34 degrees: her pelvis
  forward), `lean` (30 degrees: her chest), `fs` (0.14 m: her feet from the middle), `hfs` (0.36 m: his), `edz` (-0.06
  m: her elbows under her shoulder joints).
- **Wall: lifted** (`walllift`): he stands facing the wall and holds her up with her back and bottom on it, both her
  legs round his waist, his hands under her thighs; her arms are round his neck. He lifts and lowers her along the wall
  (7 cm) and tucks his hips up into her. Parameters: `stroke` (0.07 m), `depth` (0.04 m), `shaft` (50 degrees), `hfs`
  (0.17 m: his feet from the middle), `under_at` (0.50: where under her thigh his hands are, from her hip to her knee).

The wall is the plane y = -0.45 m of each scene's frame (0.45 m in front of the scene's origin), facing the pair. The
builder's report checks it: nothing of either body may pass through the plane, and what should touch it (her back and
bottom, her palms, his hand) is within 1 cm of it in every frame; a position that breaks that does not build.

In the game each scene has `wall = on` in `scenes.ini`: when it starts, the core looks for a wall near the player
(twelve line probes from his chest, 2.5 m out: an upright surface at least 1.2 m wide and 1.8 m high with nothing in
front of it, level ground at its foot), puts the scene's origin 0.45 m out from it and the pair there. With no wall
within two steps the scene is refused ("No wall close enough: stand within two steps of one"). `wallfind` shows what the
core would pick without starting anything. The camera shots keep to the open side of the wall. A core before 1.3.4 does
not read `wall = on`: build the pack with the core's own repository (setup does both). See CONTRIBUTING.md,
"Contributing a scene".
