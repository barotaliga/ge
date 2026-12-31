// QUAKE III ARENA'S DELTAS: how its protocol sends an entity's state, the player's state and a
// client's command (games/shooters_edge/games/q3/defs/q3_state.hpp), each as what changed since a
// record both ends hold.
//
// The codec is the kit's (gen3/delta.hpp); this file holds Quake III Arena's tables and records.
//
// A RECORD'S FIELDS go by a fixed table (`q3_entity_fields`, `q3_player_fields`), ordered by how
// often a field changes: a byte says how many of the table's leading fields the delta covers (up
// to the last one that changed), then one bit a field, set when it changed, and the new value
// after a set bit. An INTEGER field goes in its table's bit count (a negative count: signed). A
// FLOAT that is a whole number from -4096 to 4095 goes as a 0 bit and 13 bits (the number plus
// 4096), any other as a 1 bit and its 32 bits. An ENTITY's changed field first spends one more bit:
// 0 for a value of zero (nothing follows), 1 for any other; the player's state has no such bit.
// Fields are compared and copied as 32-bit patterns, so a float that changes sign of zero counts.
//
// AN ENTITY's delta begins after its number (10 bits, written here, read by the caller, which
// needs it to pick the record to delta from): a 1 bit removes it; else a 0 bit says nothing
// changed, a 1 bit that the fields follow. An entity equal to its `from` is not written at all
// unless forced.
//
// THE PLAYER'S STATE has no number and is always written. After its fields: one bit for "any of
// the four lists changed", then for the stats, the persistant values, the ammo and the powerups in
// turn a bit, a 16-bit mask of the entries that changed and those entries (16 bits signed each;
// the powerups 32).
//
// A COMMAND: its time as a 1 bit and 8 bits when it is less than 256 ms past the one before, else
// a 0 bit and 32 bits. Then, plain: each of the three angles (16 bits), forward, right and up (8
// each), the buttons (16) and the weapon (8) behind a changed bit. KEYED, as a client sends them:
// one bit says whether any of those changed; if so each goes behind its changed bit XORed with
// the key's low bits, the key first XORed with the command's time (the key is the link's, worked
// out by both ends from what they last exchanged). Angles and buttons are read back as their
// sent bits alone.
//
// DAMAGE: a field count above the table's size sets the reader's `damaged`; the record is then
// the `from` one.
//
// ge:summary Quake III Arena's deltas: entity, player state and command against a known record
// ge:keywords q3 delta entity-state player-state usercmd field-table netfield q3_entity_fields
// ge:keywords q3_player_fields q3_write_entity q3_read_entity q3_write_player q3_read_player
// ge:keywords q3_write_command q3_read_command keyed small-float snapshot protocol-68
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_delta_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gen3/bits.hpp"
#include "gen3/delta.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace shooters_edge::net {

using ge::classic::kQ3EntityBits;
using ge::classic::kQ3EntityNone;
using ge::classic::kQ3EntityWorld;
using ge::classic::kQ3MaxEntities;
using ge::classic::Q3Command;
using ge::classic::Q3EntityState;
using ge::classic::Q3PlayerState;

std::span<const ge::gen3::Field> q3_entity_fields();  // 51: every word but the number
std::span<const ge::gen3::Field> q3_player_fields();  // 48

// `to` against `from`, its number first; null `to`: `from` removed. Nothing is written for an
// entity that did not change unless `force` (then its number and two 0 bits).
void q3_write_entity(ge::gen3::BitWriter& w, const Q3EntityState& from, const Q3EntityState* to,
                     bool force);
// The delta after an entity's `number` read into `to`; false when it removes the entity (`to` is
// then zeros with the number kQ3EntityNone).
bool q3_read_entity(ge::gen3::BitReader& r, const Q3EntityState& from, Q3EntityState& to,
                    int number);

// Null `from`: against a record of zeros.
void q3_write_player(ge::gen3::BitWriter& w, const Q3PlayerState* from, const Q3PlayerState& to);
void q3_read_player(ge::gen3::BitReader& r, const Q3PlayerState* from, Q3PlayerState& to);

void q3_write_command(ge::gen3::BitWriter& w, const Q3Command& from, const Q3Command& to);
void q3_read_command(ge::gen3::BitReader& r, const Q3Command& from, Q3Command& to);
void q3_write_command_keyed(ge::gen3::BitWriter& w, uint32_t key, const Q3Command& from,
                            const Q3Command& to);
void q3_read_command_keyed(ge::gen3::BitReader& r, uint32_t key, const Q3Command& from,
                           Q3Command& to);

}  // namespace shooters_edge::net
