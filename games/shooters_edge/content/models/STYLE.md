# The forge style: how every model of ours looks

One look for everything Shooter's Edge makes: weapons, their ammunition, and later the items, tools
and fittings around them. A model that breaks a rule here is changed, or the rule is changed for
all of them in the same pull request. `forge.py` is this page as code: builders take their materials
and shared parts from it and mix no colour of their own.

**The idea.** These are the warden's own things (`../players/warden`): what he wears and what he
carries came from one smith. Black iron beaten into shape, red-hot work left rough, mended with
rope and leather after every fight, painted once and fought in since. A weapon beside his helmet
must look as if the same hands had made both.

## Shape

- **Forged, not moulded.** Bodies are thick iron with their long corners cut off (`hull`), every
  outline a millimetre or two from true, hammer marks in the faces. Only what turns, or what a shot
  passes through, is round.
- **Plates in rims** (`plate`): a painted field let into a raised iron rim, a brass rivet in each
  corner, as on his shoulder.
- **The crest** (`crest`): along the top of every gun runs what runs over his helmet: the painted
  band of the brow with a row of rivets down each side, and an iron ridge down its middle.
- **The visor** (`slits`): openings are upright slits in a low lip, side by side.
- **Bound, not bolted:** iron straps with rivets, rope wound turn against turn with its ends left
  hanging (`lashing`), leather strips lapped over each other (`wrap`), a leather belt with an iron
  buckle (`buckle`). Each weapon has one or two of these, where it would have broken.
- **What a hand holds** is leather wound over wood, or wood; what a shoulder takes is a wooden stock
  shod with iron.
- **Bold first.** One outline that says what the thing does, three to five big parts, then the
  small ones. In grey, at 40 pixels, no two may be mistaken for each other.
- **The ammunition can be seen**, in the weapon and in its box, and it is the same shell, nail,
  rocket and cell in both.

## Colour

| Name | Where | Linear RGB |
| --- | --- | --- |
| iron, dark | bodies, rims, straps | 0.088, 0.084, 0.084; 0.042, 0.040, 0.041 |
| bare | where iron or paint is rubbed through | 0.42, 0.40, 0.37 |
| steel | barrels, blades, hammers, buckles | 0.30, 0.29, 0.275 |
| rust | in the hollows | 0.150, 0.050, 0.018 |
| leather | grips, wraps, belts | 0.088, 0.047, 0.025 |
| wood | stocks, fore-ends, hafts | 0.190, 0.098, 0.044 |
| cord | rope, sackcloth | 0.330, 0.275, 0.195 |
| planks, straw | an ammunition box's boards, and what its rounds are packed in | 0.235, 0.120, 0.052; 0.270, 0.180, 0.072 |
| brass | rivets, the heads of shells, contacts | 0.43, 0.275, 0.095 |
| shells | oxblood red | 0.330, 0.036, 0.022 |
| nails | ochre | 0.440, 0.245, 0.036 |
| rockets | olive green | 0.070, 0.104, 0.034 |
| cells | deep blue | 0.040, 0.105, 0.270 |
| bullets | bone | 0.420, 0.370, 0.270 |
| slugs | plum | 0.150, 0.035, 0.115 |
| bombs | the rockets' green: both burst | 0.070, 0.104, 0.034 |
| mines, charges | verdigris: both lie and wait | 0.055, 0.185, 0.150 |
| heavy rounds | slate | 0.115, 0.150, 0.200 |
| rifle rounds | moss | 0.215, 0.235, 0.050 |
| fuel | burnt orange | 0.440, 0.130, 0.018 |

- **Paint is the ammunition's**: the crest, the plates and one band where the weapon is loaded, and
  the same paint on its box. The axe, the saw and the pistol take none, so they have none.
- **What lights itself has the colour of what flies out**: blue in a cell and in what throws its
  lightning or its plasma, green in the room clearer's ball, whose shot is green in every game.
- **Paint flakes.** A third of it is gone, most of all along the edges, with a rusty line round each
  patch; the round of ammunition itself is fresher.
- **Nothing is lit** but what burns or sparks: the glass of a cell, the lightning gun's coil, the great
  ball in the room clearer's cage a bomb's fuse, the flamethrower's pilot flame and the night rifle's glass, and there as thin forking threads in dark glass, never a flat bright field. No lamps, no screens. The warden's ember belongs to health.
- Shape comes first: with the colour taken away, everything must still be told apart.

## How it takes the light

Every model carries its colour, its relief (a normal map) and how the light meets it (occlusion,
roughness, metal), baked from the same materials: blackened iron half dull, bright along its worn
edges and in its scratches; rust, soot and leather matt; brass a warm mirror. Soot lies in every
hollow. Every edge is rounded, so it catches a light. The classic look (`r_quality 0`) reads the
colour alone, so the colour must stand by itself.

## Seen from every side

A player may hold a weapon to the right, in the middle or to the left (the picture mirrored), and
higher or lower. So each weapon is finished on its top and both its sides, reads from straight
behind (its crest, its ammunition or its coil show over the top), and its arms stay out of the
picture's edges at every one of those places. The arms: a brown leather glove, stitched along its fingers,
patched where the thumb forks, rubbed pale on its knuckles and tips and strapped at the wrist; a
leather bracer laced on its inner side, splinted with iron along its back and buckled twice; a
creased sackcloth sleeve.

## Never

Smooth pale panels, lamps, glass screens, plastic, bolts with six sides, straight-cut vents,
camouflage, hazard stripes, letters, numbers, emblems, skulls, or spikes for show.
