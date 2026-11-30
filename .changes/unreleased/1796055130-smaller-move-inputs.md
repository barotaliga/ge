---
type: Changed
title: Replication's input message is a third smaller
---

A replicated client's input message codes each redundant input as a change against the one before it (a mask of the bytes that differ, then those bytes) and its header and view lags as varints, so a held input costs a few bytes instead of a whole copy; clients and servers of earlier versions do not understand each other's input messages.
