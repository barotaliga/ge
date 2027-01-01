---
type: Fixed
title: "Every player gets in through the near and far proxy: packets over 1440 bytes are no longer dropped, which held some at joining for good"
---

The link between the two proxies dropped a game's largest packets without a word. It now takes every
packet a socket can hand it, and sends one that would not fit with the link's own bytes as two halves.
