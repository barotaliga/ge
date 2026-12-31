---
type: Changed
title: Three libraries have clearer names
---

For a game built on the engine: `ge::brush` is now `ge::bsp`, `ge::progs` is now `ge::quakec` and `ge::browser` is now `ge::serverlist`, with their namespaces and include folders (`"bsp/..."`, `"quakec/..."`, `"serverlist/..."`). `ge use bsp` and `ge use quakec` add them. Players' settings, commands and files keep their names.
