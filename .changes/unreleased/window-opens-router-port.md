---
type: Added
title: A match hosted in the window can open its port on the home router
---

`sv_open_port 1` in the game window asks the home router (PCP, NAT-PMP or UPnP; `sv_gateway` names it) to forward the hosted match's port, and the console says the address friends join at. The forward follows the match through map changes and a new `sv_port`, and is taken down when hosting stops. `secli host --open-port` now works for the window too, not only with `--dedicated`.
