---
type: Fixed
title: blood on the floor no longer shows through smoke
---

A pool or splash of blood (and a scorch) is drawn under everything see-through again: the beams pass can draw its marks on their own (`encode_beams(..., BeamParts::burns)`, a "burns" pass) right after the opaque world and its ribbons later (`BeamParts::ribbons`). Shooter's Edge drew the whole pass after its explosions, so blood bled before a grenade went off showed through the grenade's smoke that hid the monster that bled it. The `gpu-explosion` lab's new `stain` view holds the order.
