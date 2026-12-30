// WHAT THE GAMES HERE SAY OF RECORDINGS ON THE NET, for the engine's sites
// (replay/recording_site.hpp): the endings of the loaded game's recordings, its name at a hub, what
// a file's name tells of a match (classic/content/recording_name.hpp), and the games' own archives
// (demo_archive.hpp) looked into where they lie, one recording taken out by its own range.
//
// ge:summary The loaded game's words for recordings on the net, its archives read where they lie
// ge:keywords demo-sites site-reading demo_sources game-archive archive-kind net-demos
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_sites_test.cpp
#pragma once

#include <string>
#include <vector>

#include "replay/recording_site.hpp"

namespace shooters_edge::client {

struct DemoArchive;

// `endings` as vfs::named_as takes them.
ge::replay::SiteReading site_reading(const std::string& game, std::vector<std::string> endings);
// `archive`, which outlives the answer, as the engine's.
ge::replay::ArchiveKind archive_kind(const DemoArchive& archive);

}  // namespace shooters_edge::client
