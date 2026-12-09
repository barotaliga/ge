// THE HUB'S RIVALS PAGE (docs/accounts.md § The hub's pages): who damaged whom, for every player
// the master has counted, logged in or not, bots too, across every game or under a filter
// (account/matches.hpp's `pairs_sum`, `damage_by_player`). Served by a hub run with `--accounts`
// through stats_page.hpp's routing.
//
//   /rivals?game=&map=&mode=&without=&days=   the pairs who traded the most damage (each way
//                    beside the other), then every player by damage given with damage taken,
//                    who they damaged most and who damaged them most
//   /v1/rivals?...   the same as JSON
//
// A logged-in player is named by their account (and links to their Player page); a guest or a
// bot by the name they played under. The page's ping choice is not kept per pair and changes
// nothing here.
//
// ge:summary The hub's Rivals page: who damaged whom across every game, every player, as JSON
// ge:keywords hub rivals-page who-damaged-whom damage-pairs most-damaged rivals_answer
// ge:skill net
// ge:test tests/hub_stats_page_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "account/service.hpp"
#include "hub/api.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

constexpr int kRivalPairsShown = 20;
constexpr int kRivalPlayersShown = 50;

// The Rivals page or its JSON (`api`) for `target`; `unix_s` dates `days`.
Answer rivals_answer(const HubSpec& spec, const account::Service& svc, std::string_view target,
                     int64_t unix_s, bool api);

}  // namespace ge::hub
