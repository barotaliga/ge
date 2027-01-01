// QUAKEWORLD HUB'S ARCHIVE OF MATCHES AS A SITE WITH DEMOS: two hundred thousand matches, so it is
// asked for what a player looks for and never for its whole list.
//
// - THE WAY IN (`read_hub_way`): the hub's own page is read as a browser would, and from the
// scripts
//   it names come the address its matches are asked at, the key it gives every visitor and the
//   address its demos lie at. None of the three is kept in this tree, and the key goes in the
//   requests' headers alone: no answer, line or file here ever holds it. A page that no longer says
//   them is a site that did not answer.
// - THE QUESTION (`hub_question`): a player's search words (core/search_words.hpp) as one request.
//   `a vs b` asks for the two teams or the two players, map: mode: team: player: server: event: and
//   date: each for its column, a plain word in every one of them. It asks for no less than the
//   search itself would find; what it finds too much, the search leaves out.
// - THE ANSWER (`read_hub_games`): each match with its map, mode, teams, players, scores, tag and
//   day. Its address is the match's own page at the hub.
//
// ge:summary QuakeWorld Hub's matches asked with a player's search words, as recordings of a site
// ge:keywords quakeworld-hub hub-archive demo-source demo_sources match-archive read_hub_way
// ge:keywords hub_question read_hub_games find_at_hub mvd demos-from-the-net
// ge:skill replay shooter
// ge:test tests/shooters_edge_qw_hub_site_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/recording_site.hpp"

namespace shooters_edge::client {

inline constexpr std::string_view kHubPage = "https://hub.quakeworld.nu";
inline constexpr size_t kMostHubGames = 300;  // the newest of those that fit

// One request; the headers are for it alone.
using HubGet = std::function<bool(const std::string& url,
                                  const std::vector<std::pair<std::string, std::string>>& headers,
                                  std::string& body, std::string& why)>;

struct HubWay {
  std::string asked_at, key, demos;
};

bool read_hub_way(const HubGet& get, HubWay& out, std::string& why);
// "" when the words say nothing the hub could be asked.
std::string hub_question(const HubWay& way, std::string_view words, int64_t today);
bool read_hub_games(std::string_view body, const HubWay& way,
                    std::vector<ge::replay::SiteRecording>& out, std::string& why);
// All three. Waits for the net.
bool find_at_hub(const HubGet& get, std::string_view words, int64_t today,
                 std::vector<ge::replay::SiteRecording>& out, std::string& why);

}  // namespace shooters_edge::client
