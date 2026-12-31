---
title: A hooked canvas texture must ignore destroy(), and a hub trial needs only seconds for the files
date: 2026-12-31
scope: engine/web/unlock.cpp, engine/web/own_files.cpp, engine/hub/files_page.cpp
concepts: [hub, playwright, swiftshader, screenshot, lock, own-files, opfs]
---

A trial that hands the game its own texture from a hooked `getCurrentTexture` came out black with
"Destroyed texture used in a submit": the page destroys the canvas's texture after each frame, so
give the stand-in a `destroy` that does nothing. The picture takes five minutes; whether the files
came (`N files, M bytes from the hub, K kept`) is in the console after two seconds, so check every
combination of lock, own folder and `hub_download 2` by that line and draw one picture of each at the
end. `caches.open("ge-locked")` read back from another page of the same profile shows that what is
kept starts with `GELOCK01`. A folder is picked headless with `setInputFiles(<folder>)`.
