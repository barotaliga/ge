---
type: Added
title: A light bake can be watched and given up
---

`bake::Options::leg`, a leg of a `core::SideJob`, says how far a running `bake_scene` is and gives it up from another thread within a few luxels. The map it returns says `stopped` and holds nothing, so a window that closes need not wait for the bake.
