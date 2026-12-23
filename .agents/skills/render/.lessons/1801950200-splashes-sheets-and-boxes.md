---
title: A splash needs thin necks with beads, and a sheet seen edge on needs the screen's own derivative
date: 2026-12-23
scope: engine/render/splats.wgsl, engine/render/swipes.wgsl, engine/render/gathers.wgsl
concepts: [splat, splash, fingers, swipe, edge-on, fwidth, comb, cull, depth-box, halo, card, saw, stream]
---

- A splash made of ten even fingers reads as a hand. Thirteen of very uneven length (`h^3`), each
  drawn thin on its way to a bead at its end, with beads torn loose past every other one, reads as
  liquid. Bend the whole field with one coarse and one fine noise.
- A flat wet film faces the eye, so any constant share of mirrored room washes it out to pastel. Keep
  the mirror to the fresnel and let the glint do the wetness.
- A thin line across a sheet (a blade's edge) breaks into dots when the sheet is seen edge on: its
  width must be the larger of its own and `fwidth` of the coordinate it lies on, taken before any
  discard; and streaks along the sheet are faded to their mean there.
- A box drawn to lay a mark by the depth behind it keeps its near faces with `CullMode::Front`; with
  `Back` nothing at all is drawn when the wall is nearer than the box's far side.
- A glow on a card fades by its own round distance, never only by the card's sides, or the card shows
  as a box at night. A light's 1/r tail fills the card too: square it.
- A wet thing in a brown room must mirror brown: light there is white but the walls are not, and a
  white mirror makes meat look like purple glass. Judge every substance in a real dark room.
- Fire over about 2 whites goes salmon through the tone curve: keep the body under that and give the
  heart a yellow of its own.
- A stream made of events a tenth of a second apart pulses unless each piece takes its own moment of
  that tenth. The mark of a held thing belongs to the first event: later ones refresh it, for a new
  mark an event flickers with its seed.
- A calm wet film under one lamp turns a whole side white: crease its skin with noise and let the
  glint through in spots (`GooRow::broken`). Look at it with the lamp behind the eye.
- Claws drawn as thin lines read as threads of wire. Each claw is a blur as wide as itself, scored
  along its way, that begins softly behind the claw and thins to nothing.
- An even sheet with a bright line along its whole edge reads as a pane of glass. Let the inside
  narrow with age to a crescent, let streaks carry it, and light the edge only where it is new.
- A film's normal that turns past the eye gives a fresnel of 1 over a whole side: hold `dot(n, v)`
  over 0.4 there.
