---
title: A page over lists made elsewhere looks its picked row up in the old list before it takes the new one
date: 2026-12-27
scope: engine/replay/recordings_page.cpp, engine/replay/recordings_page_net.cpp
concepts: [recordings-page, net-recordings, selection, list, index]
---

`Found` is a row's number in a list, so a new list makes every `Found` of the old one wrong: note the
picked path first, then swap the list, then find it again (`take_net`). A list made again every frame
must also keep every row's place: `list_folders` held the picked row to the rows it had before ADD
FROM THE NET was one, and the page test alone showed that it could not be reached.
