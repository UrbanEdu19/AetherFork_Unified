# More positions

Positions made for Hot CofVIe's builder (`tools/pose_builder.py`), each lined up with the game's bodies from the
start: her opening is 6 to 14 cm from his chain's base over the whole stroke, so the chain goes into her.

- **Standing carry** (`standingcarry`): he stands, leaning back a little, and holds her up by the waist; her legs are
  round his waist and her hands on his shoulders. He lifts and lowers her and tucks his hips up into her. Parameters:
  `stroke` (0.07 m), `depth` (0.04 m: her vulva up his shaft at the deepest), `shaft` (50 degrees: his shaft's line
  from his front toward his up), `lean` (10: his chest back), `herlean` (8: hers toward him).
- **Side by side, face to face** (`sidefacing`): both lie on their sides facing each other, the hips together and the
  chests leaned apart; her top leg is over his, her top hand on his arm, his on her hip. He thrusts. Parameters:
  `stroke` (0.06 m), `depth` (0.04 m), `shaft` (30 degrees), `apart` (40: each chest leaned back from the other),
  `tuck` (8: his pelvis's tuck each stroke).
- **Prone, from behind** (`prone`; on a bed): she lies flat on her front, legs apart, her forearms by her head; he
  is over her from behind on straight arms, his legs between hers on his toes, and thrusts down and forward into her.
  Parameters: `stroke` (0.07 m), `dive` (55 degrees below level), `depth` (0.056 m), `arch` (10: her bottom tipped
  up), `spread` (0.17 m: her feet from her middle), `feet` (0.07 m: his), `tilt` (-24: his hips tucked under).
- **On his lap, facing away (sofa)** (`edgereverse`; at a sofa or bench): he sits on the edge, his knees near
  together; she sits on his lap facing away, her feet on the floor outside his, leaning forward with her hands on his
  knees, and rides; his hands on her hips. Parameters: `ride` (0.04 m), `lean` (40 degrees), `up` (0.05 m: her vulva
  up his shaft at the bottom), `shaft` (30 degrees), `fs` (0.40 m: her feet from the middle), `feet` (0.20 m: ahead
  of her hips), `surface` (0.45 m: the seat's height).
- **Standing, face to face** (`standingface`; anywhere, on the floor): both stand; her left leg is lifted round his
  hip and she stands on the ball of her other foot, her hands on his shoulders; his right hand is under her thigh,
  his left on her lower back; he stands wide with his knees bent to her height and thrusts. Parameters: `stroke`
  (0.06 m), `depth` (0.04 m), `shaft` (35 degrees), `toe` (0.08 m: her heel up), `lift` (0.2: her thigh up),
  `fw` (0.30 m: his feet from the middle).

Each scene has its own Director shots in `pack.ini` (no stock scene shares its position) and `aim = pelvis`
where Aim should go for her opening. See CONTRIBUTING.md,
"Contributing a scene", to make your own.
