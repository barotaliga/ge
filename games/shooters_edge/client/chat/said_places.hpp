// PLACES PLAYERS NAMED WHERE THEY STOOD, read off recordings, for the bots' training and for
// place-name files of our own (kits/shooterbots, docs/goals/M82.md § M82h).
//
// A team line that says where its speaker is ("water safe", "took ra", a status bind's
// "0/100/rl:5 [tele]") names the spot the speaker stands on as the line is said. Each such line in
// a recording, with the speaker seen (a multiview recording sees every player; a client recording
// its own player and those in view), gives a `SaidPlace`: the map, the speaker, the name as typed
// and where the speaker stood.
//
// `build_locs` makes a map's place-name file of them: names folded (letters and digits, lower
// case), the points of one name within `radius` units of one another one place at their middle,
// a place kept when `least` lines of at least `speakers` players name it (one player's status
// bind said over and over from one spot is not yet a name a team uses) and it has at least
// `share` of the lines of the name's most-said spot (a line said on the run from elsewhere is no
// second place). A name the known file has is left to it (its points stand; ours fill its gaps).
// `names_in_known` answers what a name players use is in a known file: the known places nearest
// where they stood, by how many of their lines.
//
// voice: agent (the training tools' reports, never in front of a player)
//
// ge:summary Places players named where they stood, off team lines; place-name files built of them
// ge:keywords said-places build_locs status-teamsay loc-file place-names locs-store team-lines
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_said_places_test.cpp
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooter/places.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

struct SaidPlace {
  std::string map, speaker;
  std::string
      name;  // as typed, its numbers taken out (the line's place, else its item), lower case
  ge::shooter::Vec3f at;
  double t = 0;
  std::string line;  // the line's text, for a report
};

// The places `opened` (a client or multiview recording as `open_demo` left it) holds, added to
// `out`, every level. A name is the line's place with its numbers and scores taken out ("200.mega"
// a status's armour before the place: "mega"); a name that is only a thing anyone may pick up
// anywhere (a pack, health, ammunition) is none, and an item taken is a place only when it stands
// in one spot for the match (the armours, the mega, the powerups). False with the reason when a
// frame does not read.
bool said_places(const Demo& opened, std::vector<SaidPlace>& out, std::string& error);

// A name as place names are matched: letters and digits, lower case ("RA-water" "rawater").
std::string fold_place(std::string_view name);

// A place's name with its words that are no part of it taken out: numbers ("200.mega", "150
// tele"), scores ("1v0"), marks ("%"); its words joined by spaces, lower case.
std::string clean_place(std::string_view name);

// `map`'s places in `said` as a place-name file's points (names as most lines typed them), with
// the counts kept for a report.
struct BuiltPlace {
  ge::shooter::Loc loc;
  int lines = 0;     // lines that named it
  int speakers = 0;  // players who did
};
std::vector<BuiltPlace> build_locs(const std::vector<SaidPlace>& said, const std::string& map,
                                   const ge::shooter::Locs& known, float radius = 256,
                                   int least = 2, int speakers = 2, float share = 0.25f);

// For each name players used on `map` that `known` has no point of: the known places nearest
// where they stood, by lines, most first.
struct NameInKnown {
  std::string name;
  std::vector<std::pair<std::string, int>> known;  // (known place, lines)
  int lines = 0;
};
std::vector<NameInKnown> names_in_known(const std::vector<SaidPlace>& said, const std::string& map,
                                        const ge::shooter::Locs& known);

}  // namespace shooters_edge::client
