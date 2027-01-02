---
title: A hub table that borrows another's class also borrows the columns a phone hides
date: 2027-01-02
scope: engine/hub/style.cpp, engine/hub/relay_demos.cpp
concepts: [hub, phone-width, demos-page, relay-demos, nth-child, watch-button]
---

The relays' recordings wore `table.demos`, whose phone rule hides columns 3 and 5 by number: there
those were the map and the Watch button, so nothing could be opened on a phone while every test on
the HTML passed. A new table with that class has its own columns: give it its own class and phone
rules, and look at it at 390 px with rows in it (the `hub-pages` lab shows no relay rows). A whole
row is a link by `.watch::after{position:absolute;inset:0}` over a `position:relative` row; a
`filter` on the link (our `.btn.watch:hover`) makes the link itself the box, so take it off there.
