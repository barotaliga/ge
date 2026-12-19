// A PROGS FROM A PATH: the program file a compiler wrote, read from disk (the command line's
// `--progs`, the `sv_progs` cvar), with its line table read from `<path>.lines` beside it when
// there (kits/progs/file.hpp), so faults name source lines. A file that is missing, a progs the
// loader refuses or a line table that does not parse fails with the reason and what to do. Shared
// by the window's game folder and Quake's mod match, so neither reaches into the other.
//
// ge:summary A progs file read from a path with its line table beside it, refused with the reason
// ge:keywords progs-path load_progs_path sv_progs lines-file progs-file
// ge:skill progs shooter
// ge:test tests/shooters_edge_mod_match_test.cpp
#pragma once

#include <string>

#include "progs/file.hpp"

namespace shooters_edge::server {

// Reads the progs at `path` (never empty) into `out`, and its `<path>.lines` when there.
bool load_progs_path(const std::string& path, ge::progs::Progs& out, std::string& error);

}  // namespace shooters_edge::server
