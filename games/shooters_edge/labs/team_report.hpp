// A TEAM MATCH, REPORTED (se-team): what the lab writes of a match it has run, in the order the
// report shows it: the tables a row a player, the metrics, the pictures.
//
// ge:summary se-team's report of a match: its tables, its metrics and its pictures
// ge:keywords report_tables report_counts report_pictures se-team
// ge:skill shooter bots labs
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "bot/q1/match.hpp"
#include "lab/lab.hpp"

namespace shooters_edge::labs::se_team {

// What a picture was made from: the settings shown under it.
using In = std::vector<std::pair<std::string, std::string>>;

// Each player's tables; `o` the options the match ran on.
void report_tables(ge::lab::Lab& lab, const shooters_edge::net::TeamMatchReport& r,
                   const shooters_edge::net::TeamMatchOptions& o);

// The match's metrics and notes; `secs` its length.
void report_counts(ge::lab::Lab& lab, const shooters_edge::net::TeamMatchReport& r, double secs);

// The map from above, the roles and the frags; `o` the options the match ran on.
void report_pictures(ge::lab::Lab& lab, const shooters_edge::net::TeamMatchReport& r,
                     const shooters_edge::net::TeamMatchOptions& o, const std::string& name,
                     const In& in);

}  // namespace shooters_edge::labs::se_team
