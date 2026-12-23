---
title: The standalone bots' brain shares namespace ge::shooterbots, so a new type here can clash with it
date: 2026-12-23
scope: kits/shooterbots
concepts: [namespace, odr, bot-brain, name-clash]
---

`bot/brain/` is in namespace `ge::shooterbots` too and has a `WayStep` and a `WayBody` of its own. Two
types of one name in two libraries linked together are an ODR clash that no compiler names. Before
naming a type here, `grep -rn "struct <Name>" bot kits`.
