---
type: Added
title: A game's own server filters and a second question to each server
---

A list page of a game's own takes server filters through `ge::serverlist::FilterSet` (`serverlist/game_filter.hpp`). A game's `net::ServerQuery` may name a second question (`more`, `read_more`), whose words join what a server first answered. Neither does anything until a game gives it.
