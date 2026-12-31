// QUAKE'S QC SERVER'S HALF OF THE RULES' WORLD (server/rules_world.hpp): what a program's entity
// shows (its model, see-through share, size and tint), and the lists, clients and entity rows the
// runner fills from the program's fields.
//
// ge:summary Quake's QC server's half of the rules' world: what an entity shows, fill_world
// ge:keywords rules-world fill_world model_shown entity_alpha entity_scale entity_colormod
// ge:keywords qc-server
// ge:skill quakec shooter
// ge:test tests/shooters_edge_rules_world_test.cpp
#pragma once

#include "shooters_edge/server/rules_world.hpp"

namespace shooters_edge::server {

struct QcServer;

// True when entity `e` is shown: drawn by a window and sent to clients. It needs a model index
// AND a model text: a program hides a taken item by emptying its `model` (keeping the index, so
// setting the text again brings it back), and such an entity is drawn and sent by no one.
bool model_shown(const QcServer& s, int e);

// How much of entity `e` shows, 0..1 (1 solid): the mod's `alpha` field when it sets one above 0
// (DP_ENT_ALPHA), else the map's `alpha` key, else 1.
float entity_alpha(const QcServer& s, int e);
// Entity `e`'s size: the mod's `scale` field, 1 when it is 0 or the program has none.
float entity_scale(const QcServer& s, int e);
// Entity `e`'s tint: the mod's `colormod` field when not '0 0 0', else the map's key, else 1 1 1.
void entity_colormod(const QcServer& s, int e, float out[3]);

// The runner's half for the QC server: the lists, then the clients and every entity row. The lists
// are copied only at the map's start (`full`); a frame's fill rewrites the rest in place.
void fill_world(const QcServer& s, RulesWorld& w, bool full);

}  // namespace shooters_edge::server
