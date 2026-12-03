---
title: A content row that lands before its game row must not be playable by accident
date: 2026-12-02
scope: games/shooters_edge/classic/content/profile.hpp
concepts: [content-row, game-row, plays, install-of, kprofiles, third-row, palette-less]
---

Everything that lists the classic games walks `kProfiles`, and whatever finds no game row falls
back to Quake's (`game_or_quake`). So a third content row added alone made a Quake III Arena
folder a game SELECT GAME would open with Quake's rules, classic remix would borrow from, and
classic enhance would chew through as a palette game. Adding a row means reading every loop over
`kProfiles` (`grep -rn kProfiles games genres`) and deciding each: found and listed (`install_of`,
`installs_near`, the `fs_basedir_<id>` setting), or played (`plays`: the game row exists; the
take-in, `choose_folder`, `game_rows`, remix), or read by a stage that exists (classic enhance's
`reads`: a palette). The guards answer from the rows, so they lift themselves when the game row
lands. Also: a kind of file a game lacks needs a kind that matches nothing (`asset_name` with no
ending once matched every path), and code that picked "the other game" by `!= q1` or
`kProfiles[1]` must name its row by id.
