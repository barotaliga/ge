// QUAKE'S CAMPAIGN IN THE WINDOW: the campaign host (campaign_host.hpp) Quake's client row makes
// for the listen. Its single-player program plays on Quake's campaign host
// (q1/server/campaign.hpp), each next map read through the listen's loader (`campaign_map`), its
// saves are the campaign's own (q1/server/campaign_save.hpp) and the classic text save
// (q1/server/q1_save.hpp), and the companions beside the player are its co-op party
// (q1_coop_party.hpp).
//
// ge:summary Quake's campaign host for the listen: the campaign, its saves and its co-op party
// ge:keywords q1-campaign campaign-host campaign-row single-player coop-party companions
// ge:keywords q1_campaign_row q1_campaign text-save
// ge:skill shooter progs
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include "shooters_edge/client/campaign_host.hpp"

namespace shooters_edge::server {
struct Campaign;
}  // namespace shooters_edge::server

namespace shooters_edge::client {

struct Party;

// Quake's campaigns: a new game, and a game loaded from our save or the classic text (its client
// row's `campaign`).
extern const CampaignRow kQ1CampaignRow;

// Quake's campaign the listen plays (null: none plays, or another game's).
server::Campaign* q1_campaign(Listen& l);
const server::Campaign* q1_campaign(const Listen& l);
// Its co-op party (null: none plays, or no companion was ever seated).
Party* q1_party(Listen& l);

}  // namespace shooters_edge::client
