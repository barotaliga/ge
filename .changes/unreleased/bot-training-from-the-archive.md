---
type: Added
title: The bots' training reads recordings straight from the Internet Archive, and keeps its rows eight times smaller
---

`secli bots train archive:<item>` reads an archive.org item's QuakeWorld client recordings and server recordings one at a time into memory, members of a big `.tar` or zip fetched alone and zipped recordings unpacked, so a store of thousands of recordings is turned into training rows without ever being kept on disk. `--most=<n>` reads n new recordings a run, so a daily job walks a large item. The training rows themselves are now packed column by column as half floats and deflated: about eight times smaller than before.

A bot with the trained net at its hands now eases its turn toward each new decision over about 50 ms instead of snapping to it, so its view bends smoothly between decisions.
