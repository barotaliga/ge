---
type: Changed
title: A recording names its game once, no longer with a `variant` beside it
---

The header of a `.ged` recording names the game it is of, so the `variant` word is gone from the format,
from what a server writes (`ServerGame::variant`) and from the hub's archive (`DemoRow::variant`). A program
that serves several games sets `ServerGame::recorded_game`.
