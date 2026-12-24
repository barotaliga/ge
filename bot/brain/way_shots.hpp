// The way through's shot buttons on a bridge (way_through.hpp): a shot button whose node lies on
// a bridge still in, shot from off it at its face.
//
// ge:summary A shot button whose node is on a bridge still in: shot at its face from off it
// ge:keywords way_face_shot_buttons way_shot_in_time timed-door e3m3 shot-button button-face
// ge:keywords bridge func_button health r1m4 way_shot_teleports trigger_teleport e3m7
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#pragma once

#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"

namespace ge::shooterbots {

// (`complete`) A shot button given a node on a bridge still in (where nothing stands until the
// button runs it out) is shot instead from the nearest node within kWayShotAcross at its face
// (the other side from its `push`; no more than 60 degrees off straight out), seeing it, off any
// mover and any such bridge. r1m4's, across the lava from the start, slides out the bridge it was
// given a node on: he stood at the start for the whole map. Any other node is kept (one he does
// not reach is sought as the plan goes: `shotplace`, way_gates.hpp).
void way_face_shot_buttons(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s);

// (`complete`) A ramp a shot button swings up into a way (MapNav::Hatch::span) counts among its
// doors, up for its wait: train's red key lies past one that stands for 6 s, and he shot its button
// from the ramp itself, which threw him off.
void way_shot_spans(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                    const std::vector<EntityBlock>& blocks);

// (`complete`) A shot button whose door shuts again by itself (`open_s`) is shot from where he can
// still get to the door while it stands open: every node within kShotFrom that sees it, off
// movers and out of lava and slime, no further from the door by the links than that time,
// goes into `press_nodes`, and the one the map's start gets to soonest is `node`. e3m3's,
// over a door open for 3 s, was shot from the lava below and from across the room, and the door
// was shut again long before he got there. None in time: left as it was.
void way_shot_in_time(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s);

// (`complete`) A shot button that does nothing but turn on a teleporter with a name (it carries
// off whoever stands in it that moment, and nobody after) is shot from inside that teleporter:
// `press_nodes` are the nodes that stand in it and see the button. e3m7's, at the bottom of a pit,
// was shot from the water outside; he went down later and stood there for good. None inside sees
// it: left as it was.
void way_shot_teleports(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                        const ge::shooter::MapSpec& spec, const std::vector<EntityBlock>& blocks);

}  // namespace ge::shooterbots
