// A MATCH'S REPORT IN THE STANDARD'S WORDS (docs/demo-metadata): what a classic game's server adds
// to the description of a match in its recording (`ServerGame::demo_match`), beside what the engine
// takes from any report: the statistics its columns hold, under the standard's names.
//
// A figure the standard counts another way is left out: a blast here counts enemies alone, there
// team mates too.
//
// ge:summary A match report's columns written as demo metadata
// ge:keywords demo-metadata demo_match match-report stats columns weapons items
// ge:keywords report_metadata add_report_stats
// ge:skill net shooter replay
// ge:test tests/shooters_edge_match_stats_test.cpp
#pragma once

#include <array>

#include "net/report.hpp"
#include "replay/metadata.hpp"
#include "shooters_edge/server/match_stats.hpp"

namespace shooters_edge::server {

struct ReportNames {
  std::array<const char*, kStatWeaponsMost> weapons{};  // the standard's, in the game's order
  std::array<const char*, 7> items{};                   // by `StatItem`; null: it has none
  // Damage is what the blow was worth, past the health and armour the victim had left.
  bool raw_damage = false;
  bool armed = false;  // the standard knows damage to one who carried a big gun in this game
};

// The columns of `r` (its players in `match.players`' order) as their statistics. Nothing when the
// report has no such columns.
void add_report_stats(const StatsGame& g, const ReportNames& names, const ge::net::MatchReport& r,
                      ge::replay::metadata::Match& match);

}  // namespace shooters_edge::server
