---
type: Added
title: replay merge makes one series of a match's single-view demos
---

`replay merge <series.geds> <demo>...` in a game's CLI reads single-view demos of one match (a file a player a level), places each level's views on one timeline by the server's clock, the events they share and the players seen in two of them, and writes one series of views with how surely each stretch is synced. A game offers it by listing its readers (`replay::ViewReader`) in its CLI's spec.
