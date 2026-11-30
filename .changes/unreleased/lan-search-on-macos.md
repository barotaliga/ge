---
type: Fixed
title: JOIN A GAME finds servers on your LAN on macOS
---

On macOS the LAN search found no servers, because macOS refuses the broadcast it was sent to. The search now goes out as each network interface's own broadcast, so servers on your LAN show up on macOS. On a machine connected to more than one network, it also reaches every one of them.
