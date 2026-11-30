---
type: Changed
title: The node's packets carry fewer bytes of their own
---

A node's payload header is 17 bytes instead of 21 (the session key's and a sealed packet counter's low 32 bits on the wire), the packet's last message carries no length, and a tunneled datagram that fits one message costs one byte of tunnel header instead of four; nodes of this version and earlier ones do not understand each other's payloads.
