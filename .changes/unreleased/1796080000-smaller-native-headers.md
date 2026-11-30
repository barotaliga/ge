---
type: Changed
title: A native link's classic header is smaller
---

A classic stream carried by the native protocol's node keeps a 4-byte header with no qport instead of 8 bytes from the server and 10 from a client: the low bits of the sequence and the acknowledgement, widened back by the receiver. The native version is now 4, so older native clients join the classic way.
