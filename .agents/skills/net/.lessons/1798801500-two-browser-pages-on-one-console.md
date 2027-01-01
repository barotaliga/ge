---
title: A search run on the browser's page needs its own fields tied to settings another page registered
date: 2027-01-01
scope: engine/serverlist, engine/cli/game
concepts: [server-browser, sb-settings, cvar-bind, gamecli, servers-find, second-page]
---

Binding a setting that the same console layer already has returns the first one and leaves the new field
alone, so a second `ServerBrowser` on a console ran on its defaults: `--lan=0` and a rendezvous were set and
read by nobody. `ServerBrowser::attach` now adds its field to the setting's `also`. A test with a made-up game
passes either way (its console is empty); only a game whose CLI registers the page's settings shows it.
