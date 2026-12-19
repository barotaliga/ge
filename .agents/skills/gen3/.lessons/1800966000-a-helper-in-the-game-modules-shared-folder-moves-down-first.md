---
title: A helper the kit needs from the game modules' shared folders moves down to a kit first
date: 2026-12-19
scope: kits/gen3/packs.cpp, kits/brush/md4.hpp
concepts: [md4, plugins, check-plugins, packs, move, dependency]
---

A kit never includes `games/`, so a part that calls a helper living in
`games/shooters_edge/server/` (the packs' ids are MD4 words) cannot move until the helper does.
Move the helper to the lowest GPL kit every user already links (MD4 went to `kits/brush`: every
classic map checksum and the gen3 pack ids use it; the game modules reach it through
`ge_shooter`), declare the kit's new plugin in `ge_add_genre(... PLUGINS brush)`, take it out of
the game's hand-made library lists, and give it its own kit test. A forward declaration
`struct ge::gen3::Pack;` inside another namespace declares nothing (GCC errors under -Werror):
open `namespace ge::gen3 { struct Pack; }` above the game's namespace instead.
