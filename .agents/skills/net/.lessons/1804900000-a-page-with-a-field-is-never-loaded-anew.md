---
title: A hub page somebody types in takes its news by script, never by a meta refresh
date: 2027-01-02
scope: engine/hub
concepts: [hub, meta-refresh, search, play-page, noscript, replace-state]
---

A meta refresh throws away what stands in a field, the focus and a phone's keyboard, and a phone's
scroll place with them. The Play page's list (`map_groups.cpp`) asks for its own address by `fetch`
instead, and puts what is new into the page that stands; the meta refresh is kept in a `<noscript>`.
Writing what was typed into the address (`history.replaceState`) is no cure for a refresh already
on its way: the address it loads was read before. Safari refuses more than 100 such writes in 30 s,
so they wait for a pause in the typing.
