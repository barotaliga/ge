// WHAT THE GAMES HERE SAY OF RECORDINGS ON THE NET, for the engine's sites
// (replay/recording_site.hpp): the endings of the loaded game's recordings, its name at a hub, what
// a file's name tells of a match (classic/content/recording_name.hpp), and the games' own archives
// (demo_archive.hpp) looked into where they lie, one recording taken out by its own range; the
// public archives of its demos a player can add, and the kinds of site that are its own
// (`ClientModule::demo_sites`).
//
// ge:summary The loaded game's words for recordings on the net, its archives read where they lie
// ge:keywords known_sites public-archives demo-sites site-reading demo_sources game-archive
// ge:keywords archive-kind net-demos
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_sites_test.cpp
#pragma once

#include <string>
#include <vector>

#include "replay/recording_site.hpp"
#include "shooters_edge/client/demos/part2_temp.hpp"

namespace shooters_edge::client {

struct DemoArchive;

// `endings` as vfs::named_as takes them.
ge::replay::SiteReading site_reading(const std::string& game, std::vector<std::string> endings);
// The public sites known to keep `game`'s recordings.
std::vector<ge::replay::KnownSite> known_sites(const std::string& game);
// `archive`, which outlives the answer, as the engine's.
ge::replay::ArchiveKind archive_kind(const DemoArchive& archive);

}  // namespace shooters_edge::client
