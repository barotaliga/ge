// THE `replay` GROUP: a replay file's contents taken out for other programs.
//
//   replay export <file> [--player=<name|id>] [--as=<extension>] [--out=<dir>] [--list]
//       a replay file (.ged) or a demo series (.geds) written as single-view demos in the game's
//       own format: one a level a player (every player, or the one --player names), a series'
//       entries and a file's levels each their own set; --as picks another of the game's formats
//       than its default; --list names the files and writes none
//   replay merge <series.geds> <demo> <demo>... [--title=<text>]
//       single-view demos of one match (a file a player a level) written as one series of
//       views: each read by its game, a level's views placed on one timeline (the server's
//       clock, events they share, players seen in two), and a line a view saying how it was
//       placed and how much of it an eye may switch into
//   replay inputs <file.ged|file.geds> [--player=<slot>] [--out=<file.tsv>]
//       what every player pressed (replay/commands.hpp's track): a line a player with its
//       commands, their rate, how far the view turned and how often each button was held; --out
//       writes every command as a line of tab-separated text. Needs no game: every front door
//       lists it
//
//   replay metadata <demo>... [--write]
//       what demos say about themselves (docs/demo-metadata, replay/metadata.hpp): a few lines
//       each, all of it with --json; --write keeps it in a file beside each demo
//   replay index <folder> [--out=<file.json>] [--summary] [--again]
//       every demo in a folder and below it in one index, brought up to date when it is there
//       already. Both read a `.ged` at every front door, and other demos where a game's readers are
//       linked (`Call::demo_readers`, `Spec::demo_readers`)
//
// The cut and the names are the engine's (replay/export.hpp); the demos' bytes are each game's
// own writer, which a front door hands the call as `Call::demo_formats`. A game's CLI lists the
// game's writers (its `Spec::demo_formats`) and offers the row ("demo-export"); a front door that
// links no game's writer says so and names where the command runs. `replay merge` is the same
// with the games' readers (`Call::view_readers`, `Spec::view_readers`, "demo-merge"; the sync and
// the series are replay/sync.hpp and replay/merge.hpp).
//
// ge:summary The replay command group: a .ged or .geds exported as a game's single-view demos
// ge:keywords toolkit replay export demo single-view pov player level series geds ged
// ge:keywords inputs commands player-input keys buttons tsv
// ge:keywords replay_rows demo_formats demo-export merge views sync view_readers demo-merge
// ge:skill agent-interface replay
// ge:test tests/toolkit_replay_test.cpp
#pragma once

#include <span>

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

std::span<const Row> replay_rows();

}  // namespace ge::toolkit
