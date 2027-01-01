---
title: What a page fetches by hash goes in paks, and a guard's own program says whether a visit is banned
date: 2027-01-01
scope: engine/web/file_pak.hpp,engine/hub/content_pak.cpp
concepts: [hub, pak, crawler, crowdsec, fail2ban, request-count]
---

A browser fetching a few hundred files one by one is banned as a crawler: CrowdSec's
`http-crawl-non_statics` fills at 40 different names, leaking two a second, and `.zst` is not on its
list of static endings. So a new kind of file a page needs goes through `pak_asks`, never a loop of
fetches, and a normal answer ("there are none") is 204, not 404, since refusals are counted too.

To settle whether traffic trips it, run the program, not a reading of its rules: apt's `crowdsec`
with a config of its own and no online client, `-dsn file://<nginx log> -type nginx`, the published
rule files beside it (drop each `classification` list, which the packaged version cannot read).

A visit to one page is no proof: the second map, with a single pak lacking, froze the page (workers
started until three ran, each ending at once with nothing to do). Walk several maps in one browser.
