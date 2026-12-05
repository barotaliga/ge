---
type: Changed
title: Quake III servers are noname by default and change their seats at a map
---

A Quake III dedicated server started without a name shows `noname` in browsers, and an `sv_maxclients` changed while it runs takes effect at the next map: new seats open after the last, and seats are taken away only while nobody sits in them, otherwise the server says why they stay.
