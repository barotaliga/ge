---
type: Added
title: Water can be told to show no player in its reflections or through its surface from below
---

`WaterQuality::screen` off keeps players, rockets and items out of every reflection in the water: the room's cube stands in for the screen, else the room's light and the sky. What is seen through the water stays. `WaterQuality::window` off closes Snell's window: seen from under it the surface keeps its waves and its light and mirrors the water below, and nothing over it shows (`wants_view_up` says whether the game's view up is to be drawn).
