---
title: A phone plays a film only from a server that answers byte ranges
date: 2027-01-01
scope: engine/hub/movies.cpp, engine/hub/http.cpp
concepts: [hub, movie, film, range, http, safari, iphone, browser]
---

Safari asks `Range: bytes=0-1` first and gives up on a film unless it gets a 206 with a
`Content-Range`. Two more that cost a try: a file still being copied in looks like a film, so the scan
waits for an unchanged size (a new file appears one scan later, about 10 s); and an mp4 cut before its
`mdat` still parses, so a whole file is one with `moov`, `mdat` and boxes that end at the file's end.
To see the "cannot play" line and the fallback to a second file, make an HEVC mp4 (`libx265 -tag:v
hvc1`): the container's Chromium plays H.264 but not that.
