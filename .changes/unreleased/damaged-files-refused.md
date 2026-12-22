---
type: Fixed
title: Damaged JPEG, TGA, gzip, LHA and RAR files are refused, not followed
---

A damaged JPEG could read a table that is not there, and a damaged size in a JPEG, a TGA picture, a `.gz`, an LHA or a RAR archive could ask for gigabytes of memory and end the game. Each is now refused with its reason, and a gzip or zip file stops unpacking at the size it said.
