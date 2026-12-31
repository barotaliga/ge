// What the QuakeWorld match's counters (qw_hits.cpp, qw_stats.cpp) read off the QC server's
// entities: a float field, an entity field, the missile an entity is, and how far a point lies
// outside a player's box.
//
// - A field number below zero is a field the loaded progs lacks: it reads as 0 (an entity, −1).
// - A missile is told by its class name; a spike with the heavy nail's model is the heavy nail.
//
// ge:summary The QC server's entity fields, missile kinds and box gap the QW match counters share
// ge:keywords missile nail grenade rocket entity-field gap-to-box hits stats
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_stats_test.cpp
#pragma once

#include <cstdint>

#include "shooter/entity.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"

namespace shooters_edge::net::missiles {

enum Kind : uint8_t { kNone, kNail, kHeavyNail, kGrenade, kRocket };

// Entity `e`'s float field `f`, or 0 when the progs has no such field.
float field(const server::QcServer& s, int e, int f);
// The entity number entity `e`'s field `f` names, or -1 when the progs has no such field.
int entity_of(const server::QcServer& s, int e, int f);
// The missile entity `e` is, or kNone (a free entity, anything else).
Kind kind_of(const server::QcServer& s, int e);
// How far `at` lies outside player `p`'s box along its furthest axis (0 inside), units.
float gap_to_box(const ge::shooter::Edict& p, ge::shooter::Vec3f at);

}  // namespace shooters_edge::net::missiles
