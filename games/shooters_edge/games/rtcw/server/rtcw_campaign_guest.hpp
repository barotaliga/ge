// QUAKE'S AND QUAKE II'S MONSTERS OVER THE CAMPAIGN'S CHARACTERS (the server's `sv_monsters`): how
// a character that stands as a guest (rtcw_worn_casts.hpp has the monsters as rows) fights, feels,
// falls and is shown.
//
// - **Its place** is the character's: its spawner, name, side, script and what it uses as it dies;
//   it sees, hears, looks into noises, takes its orders and finds its way as every character does,
//   in the character's box. So whatever a level waits for still happens.
// - **It fights** as at home: it goes straight for its enemy and asks itself ten times a second
//   whether to attack, and what it does then is its own game's code (rtcw_guest_acts.hpp), a step
//   each tenth of a second of the character's own move, `RtcwCastFunc::kOwnMove`. Here are its
//   legs, its leap's flight and landing, and its frames. It takes no cover, throws no grenade and
//   does not reload.
// - **It feels** by its row's rule: a cry, and a flinch that stops it. It falls apart at its row's
//   health. A guest of the zombie's falls and gets up as the zombie does.
// - **It is as hard** as the character it stands for (`cr_monsters_match`, rtcw_cast_might.hpp):
// that
//   one's health, and each of its hits worth a share of its own points. Without the setting it has
//   its own.
// - **It is shown** by two numbers in its entity: `model2` the guest and `frame` its model's frame,
//   stepped ten times a second; of one blown apart, how hard it was. The figure under it goes on
//   playing, unseen, since scripts wait for its clips; what those clips sound is hushed. A script's
//   own words are heard.
//
// ge:summary Quake's and Quake II's monsters fighting, feeling, falling and shown in the campaign
// ge:keywords rtcw classic-remix cr_monsters sv_monsters guest own-move monster-attack flinch leap
// ge:skill classic shooter
// ge:test tests/rtcw_campaign_guest_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// The older game whose monsters a level takes in, of the setting's `wanted`: none on the maps whose
// characters are all the story's (its scenes, and the two that end in a single great fight).
std::string_view rtcw_guests_on(std::string_view map, std::string_view wanted);

// The character `cast` becomes the guest that stands for it in `game`, if one does: its speeds and
// temper, and its health, or with `match` the character's own health and harm
// (rtcw_cast_might.hpp). False when it stays itself.
bool rtcw_campaign_takes_guest(RtcwCampaignCast& cast, std::string_view game, bool match = true);
// It has joined: its slot starts as that guest, or as no one's.
void rtcw_campaign_guest_joins(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast);

// The guest in `slot`; null when what stands there is itself.
const gc::RtcwGuest* rtcw_campaign_guest(const RtcwCampaign& c, int32_t slot);

// What a hit of `points` by whoever is in `slot` is worth: a guest's, matched to the one it stands
// for, with the part of a point it left over last time; 0 while it is short of a whole one.
int32_t rtcw_campaign_guest_deals(RtcwCampaign& c, int32_t slot, int32_t points);

// Its enemy in sight, it faces him and may begin an attack: true when it does.
bool rtcw_campaign_guest_attacks(const RtcwThinker& t);
// One think of the attack under way.
void rtcw_campaign_guest_goes_on(const RtcwThinker& t);

// `shooter` has sent a missile from `from` with `speed`: the first guest on its line may duck.
void rtcw_campaign_guest_offered(RtcwGame& game, RtcwCampaign& c, int32_t shooter,
                                 ge::shooter::Vec3f from, ge::shooter::Vec3f speed);
// One think of its duck, which goes before all else it does: false when it is in none.
bool rtcw_campaign_guest_ducks(const RtcwThinker& t);

void rtcw_campaign_guest_feels(const RtcwThinker& t, const RtcwHurt& hurt);
// `hit` left it no health: which of its deaths it dies, or that it comes apart.
void rtcw_campaign_guest_falls(RtcwGame& game, RtcwCampaign& c, int32_t slot, const RtcwFatal& hit,
                               bool bursts);
// A cry of its own from the row's `names`: one of those there are.
void rtcw_campaign_guest_cries(RtcwGame& game, int32_t slot,
                               std::span<const std::string_view> names);

// Each guest's model and frame, told in its entity.
void rtcw_campaign_guests_shown(RtcwGame& game, RtcwCampaign& c);

}  // namespace shooters_edge::server
