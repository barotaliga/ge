---
type: Changed
title: A server's sv_protocol chooses the protocols it speaks
---

`sv_protocol` replaces `sv_native` on Shooter's Edge's QuakeWorld server: `hybrid`, the default, serves Shooter's Edge's players on the native protocol and classic clients on their own beside them on the same port; `classic` offers only the classic protocol; `native` takes Shooter's Edge's players alone and turns a classic client away with a line that says why.
