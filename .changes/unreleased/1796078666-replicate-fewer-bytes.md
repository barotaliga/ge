---
type: Changed
title: Replication sends fewer bytes each way
---

A replicated client no longer resends inputs the server has said it heard (each snapshot names the newest one), and the oldest it sends is a change against that one; the snapshot header packs its kind and flags into one byte and its numbers into varints, about half its old size. Clients and servers of earlier versions do not understand each other.
