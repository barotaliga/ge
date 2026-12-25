---
title: Ripples fit for glints fold a mirrored wall into rings when seen aslant
date: 2026-12-24
scope: engine/render/portal_water.wgsl
concepts: [portal-water, mirror, ripple, slant, reflection, wood-grain, figure]
---

- One surface normal for everything looks right straight on and wrong at a slant: short ripples fold the
  mirrored and the bent room over itself, and bricks turn into wood grain. Read the rooms by a normal with
  part of the short ripples taken out, more so aslant (`n_read`), and keep the full one for glints,
  rims and the magic.
- A figure's image looked up a fixed way along the ray (`with_figures`) wavers too much close up, since
  one's own image stands only as far behind the sheet as the eye is before it: scale its lean by that.
- Before calling a figure's image unreadable, draw the view with and without the figure: at one reported
  spot the two were the same, the image fell behind the frame's post.
