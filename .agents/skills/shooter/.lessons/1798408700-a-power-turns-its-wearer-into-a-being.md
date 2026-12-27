---
title: A power's look turns the body into something, a coating of it reads as a costume
date: 2026-12-27
scope: genres/shooter/app
concepts: [powerup, look, carrier, body-effect, colour]
---

The first pentagram was a body of mirror metal: well lit, and it read as a chrome costume. The one
that worked was a burnt, horned demon with a fire inside. So for each kind ask what the wearer
becomes (a cage of ribs round a beating heart, crystal grown out of the skin, a front that glows
with its fire torn back) and give him a shape that is seen in outline; a tint, a gloss or a noise
over the skin is not a look. Three that failed on the way:

- A pattern of soft noise blotches on a body reads as camouflage. Let the heat run by a direction
  (his facing, the way he goes, the way from his heart).
- A heart drawn as the card's heart is a toy; the organ behind ribs is not.
- A tint in `classic/power_looks.cpp` is LINEAR: 0.36 green in an orange shows as gold, 0.13 is
  orange. Judge it in the picture, never by the numbers.

What needs a head or a way he faces asks `GpuPowerBody::head` and `::face`; items and weapons in
the hand have none (`has_head`), and every look needs a form for them too.

Look at the weapon in the viewer's own hands in EVERY game, with the power on the viewer: Quake III
draws its gun through the materials, not the view model, and there the look was never handed on and
then lay behind the gun. A demo whose other players carry the powers shows none of it.
