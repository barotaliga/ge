---
type: Fixed
title: Quake's centre print in the console's letters, shallow pools as enhanced water, cl_sbar_fill
---

Quake's centre print (a trigger's words) is drawn in the console's own letters and size, crisp and
without a dark band, as the notify lines are. A map's water whose texture name says no liquid (dm2's
`*04mwat2`) is now read as water from the pools it lies in, so the enhanced look draws it as a water
body instead of a flat warped texture. New Quake setting `cl_sbar_fill` tiles the screen beside the
centred status bar with the game's backtile (on in the classic picture by default).
