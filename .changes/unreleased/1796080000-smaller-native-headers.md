---
type: Changed
title: A native link's headers are smaller
---

A classic stream carried by the native protocol's node keeps a 4-byte header with no qport instead of 8 or 10 bytes, and a replication snapshot's header packs its kind and flags into one byte, writes its tick and applied input as varints and leaves out an empty own entity. A Shooter's Edge server's bytes out to a native client fall about 7%; the native version is now 4, so older native clients join the classic way.
