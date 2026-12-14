---
type: Fixed
title: Quake II's figures cast shadows in the modern look
---

Quake II's rooms are lit by their lamp panels more than by light entities, so in the modern look no light near a player threw his shadow. Each lamp panel now throws the figures' shadows, and with `r_raytrace` on the rays meet the bodies nearest the eye, so the player's own shadow is no longer crowded out by the items around him.
