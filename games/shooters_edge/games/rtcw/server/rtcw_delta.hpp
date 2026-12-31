// RETURN TO CASTLE WOLFENSTEIN'S DELTAS: how each release sends an entity's state, the player's
// state and a client's command (games/rtcw/defs/rtcw_state.hpp), each as what changed since a
// record both ends hold. The codec is the kit's (gen3/delta.hpp); this file holds the game's tables
// and the order its records go in. The two releases share the records and differ in three ways: a
// few fields' widths, which fields exist, and how an entity's and the player's changed fields are
// named.
//
// A RECORD'S FIELDS go by a fixed table per release (`rtcw_entity_fields`, `rtcw_player_fields`),
// in the record's own order (not by how often a field changes). An INTEGER field goes in its bit
// count (negative: signed). A FLOAT that is a whole number from -4096 to 4095 goes as a 0 bit and
// 13 bits (the number plus 4096), any other as a 1 bit and its 32 bits. An entity's changed field
// first spends one more bit: 0 for a value of zero (nothing follows), 1 for any other.
//
// AN ENTITY's delta begins after its number (10 bits, written here, read by the caller): a 1 bit
// removes it; else a 0 bit says nothing changed, a 1 bit that the fields follow. An entity equal to
// its `from` is not written at all unless forced. Then:
//  - single player: a CHANGE VECTOR names the changed fields up front, either whole (a 1 bit and
//    the 71 fields' bits) or as one of 32 common vectors (a 0 bit and its 5-bit index: the table
//    below, of which a writer uses the first 31), then the changed values;
//  - multiplayer: a byte says how many of the table's leading fields the delta covers, then a bit a
//    covered field and the value after a set bit.
//
// THE PLAYER'S STATE has no number and is always written: single player sends a bit for every
// field of its table (no count), multiplayer a count byte first, as for an entity; neither has the
// zero bit. Then one bit for "any of stats, kept values, held items and powerups changed", and for
// each of those four in turn a list (a bit, a 16-bit mask of the entries that changed and those
// entries: 16 bits signed, the powerups 32). Then one bit for "any ammo changed" and the ammo as
// four lists of 16 weapons; then the clips as four lists, with no bit before them.
//
// A COMMAND: its time as a 1 bit and 8 bits when it is less than 256 ms past the one before, else
// a 0 bit and 32 bits. Then one bit says whether any value changed; if so each value goes behind
// its changed bit XORed with the key's low bits, the key first XORed with the command's time: the
// three angles (16 bits), forward, right and up, the buttons, the weapon buttons, the weapon, the
// held item and the kick (8 each), then single player's reported damage (16) or multiplayer's
// setup flag and identified client (8 each).
//
// DAMAGE: a field count above the table's size or a common vector past the table sets the reader's
// `damaged`; the record is then the `from` one.
//
// ge:summary Return to Castle Wolfenstein's deltas: entity, player state and command, both releases
// ge:keywords rtcw delta entity-state player-state usercmd field-table change-vector common-vectors
// ge:keywords rtcw_entity_fields rtcw_player_fields rtcw_write_entity rtcw_read_entity keyed
// ge:keywords rtcw_write_player rtcw_read_player rtcw_write_command rtcw_read_command snapshot
// ge:keywords protocol-49 protocol-60 ammo-lists
// ge:skill net shooter
// ge:test tests/rtcw_delta_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gen3/bits.hpp"
#include "gen3/delta.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::net {

using ge::classic::kRtcwEntityBits;
using ge::classic::kRtcwEntityNone;
using ge::classic::kRtcwMaxEntities;
using ge::classic::RtcwCommand;
using ge::classic::RtcwEntityState;
using ge::classic::RtcwPlayerState;
using ge::classic::RtcwRelease;

std::span<const ge::gen3::Field> rtcw_entity_fields(RtcwRelease release);  // 71: all but the number
std::span<const ge::gen3::Field> rtcw_player_fields(
    RtcwRelease release);  // 76 single player, 77 multiplayer
// Single player's common change vectors (32 rows of 10 bytes, a writer uses the first 31).
ge::gen3::ChangeVectors rtcw_common_vectors();

// `to` against `from`, its number first; null `to`: `from` removed. Nothing is written for an
// entity that did not change unless `force` (then its number and two 0 bits).
void rtcw_write_entity(RtcwRelease release, ge::gen3::BitWriter& w, const RtcwEntityState& from,
                       const RtcwEntityState* to, bool force);
// The delta after an entity's `number` read into `to`; false when it removes the entity (`to` is
// then zeros with the number kRtcwEntityNone).
bool rtcw_read_entity(RtcwRelease release, ge::gen3::BitReader& r, const RtcwEntityState& from,
                      RtcwEntityState& to, int number);
// Null `from`: against a record of zeros.
void rtcw_write_player(RtcwRelease release, ge::gen3::BitWriter& w, const RtcwPlayerState* from,
                       const RtcwPlayerState& to);
void rtcw_read_player(RtcwRelease release, ge::gen3::BitReader& r, const RtcwPlayerState* from,
                      RtcwPlayerState& to);
// A command keyed as a client sends it (the key is the link's, worked out by both ends).
void rtcw_write_command(RtcwRelease release, ge::gen3::BitWriter& w, uint32_t key,
                        const RtcwCommand& from, const RtcwCommand& to);
void rtcw_read_command(RtcwRelease release, ge::gen3::BitReader& r, uint32_t key,
                       const RtcwCommand& from, RtcwCommand& to);

}  // namespace shooters_edge::net
