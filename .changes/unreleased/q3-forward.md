---
type: Added
title: Quake III Arena through forwarders
---

`cl_proxyaddr` (or a route in `connect`) takes a Quake III Arena client through a chain of `sefwd` forwarders to one of our servers, and a client that only speaks the game's own protocol reaches it through a forwarder started with a fixed route. A route a forwarder refuses says why. The client's ping is now measured by the client (the `se-q3-forward` lab).
