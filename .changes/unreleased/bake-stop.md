---
type: Added
title: A light bake can be told to stop
---

`bake::Options::leg` (a `core::SideJob`) gives a running `bake_scene` up from another thread within a few luxels, and the map it returns says `stopped` and holds nothing, so a window that closes need not wait for the bake.
