// THE RULES' WORLD: the world's types are the shooter plugin's (shooter/rules_world.hpp, named here
// by using-declarations); each runner fills them its own way (Quake's QC server:
// games/q1/server/qc_world.hpp, which copies its lists at the map's start and its entities and
// clients at the end of each frame). Shared here: a static entity's row, and the loop's pool
// rewritten from the rows (docs/shooters-edge.md § The rules runner).
//
// ge:summary The rules' world (the plugin's types): a static's row, the pool from the rows
// ge:keywords rules-world rules-runner runner world-view entity-rows client-rows player-numbers
// ge:keywords fill_world model-list sound-list vwep statics lightstyles serverinfo frags stats
// ge:keywords model-shown taken-item hidden-item model-text world-shot shot-in-flight missiles
// ge:skill quakec shooter
// ge:test tests/shooters_edge_rules_world_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "shooter/client.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

// The world's types are the shooter plugin's (shooter/rules_world.hpp); this file is the QC
// server's half that fills them.
using sh::kWorldLightStyles;
using sh::PlayerNumbers;
using sh::RulesWorld;
using sh::WorldClient;
using sh::WorldEntity;
using sh::WorldShot;
using sh::WorldStatic;

struct StaticEntity;

// A static entity as the world shows it: its see-through share and tint from the extras.
WorldStatic world_static(const StaticEntity& st);

// THE POOL FROM THE ROWS, for rules that keep their own world (Quake II's, Quake III Arena's): each
// row of `w` copied into the loop's pool slot of the same number (`sv.edicts`, which the bots, the
// QuakeWorld endpoint and the hit tests read by slot), as the world shows it and solid to nothing;
// the rules then add what blocks. The pool keeps its size: rows past it are left out.
void pool_from_rows(const RulesWorld& w, sh::Server& sv);

}  // namespace shooters_edge::server
