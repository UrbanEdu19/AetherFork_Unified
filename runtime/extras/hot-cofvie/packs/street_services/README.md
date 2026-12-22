# Street services

Two positions made for Hot CofVIe's builder (`tools/pose_builder.py`), both on foot on level ground with no furniture
(floor = on: they play where you stand). Not seen in the game yet.

- **Standing, hand** (`standinghand`): he stands upright, feet a little apart; she stands at his right side, a little in
  front, turned toward him. Her left hand is round his shaft and strokes along it (6 a loop), her right hand rests on
  his chest, his right hand on her shoulder and his left at his side. Aim points at her stroking hand. Parameters:
  `stroke` (0.05 m), `angle` (25 degrees: his shaft's line up from his front), `gat` (0.05 m: her palm's lowest place
  up it), `ahead` (0.30 m) and `side` (0.42 m): where she stands, `turn` (80 degrees: toward him).
- **Kneeling, oral** (`kneelingoral`): he stands upright, one hand on the back of her head, the other at his side; she
  kneels in front of him on both knees, her hands on the outsides of his thighs, and takes him in her mouth, her head
  moving forward and back along his shaft (6 a loop). Aim points at her head. Parameters: `bob` (0.055 m), `deep`
  (0.062 m: her mouth from his shaft's base at the deepest), `angle` (22 degrees), `fw` (0.16 m: his feet from the
  middle).

Each scene has `service = hand` or `service = oral` in `pack.ini`, written into `scenes.ini`: the core reads it (1.3.2),
and the street's paid Hand and Oral services (hold the focus key on a vagrant or a hooker) start these two. Without the
pack only Sex is offered a scene. See CONTRIBUTING.md, "Contributing a scene".
