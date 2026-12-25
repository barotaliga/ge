// The way through's bosses and puzzles (way_through.hpp): a Quake trigger only a shot fires, and
// the boss only the map's lightning hurts (e1m7's Chthon), with the buttons that work it; a
// breakable that switches off a current, and a door a shot opens.
//
// ge:summary The way through's shot triggers and the lightning boss: its electrodes, bolt, bridge
// ge:keywords way_shot_triggers way_bolt_init way_bolt_pick shot-trigger event-lightning chthon
// ge:keywords boss electrode lightning bolt way_shot_currents way_calmed_push
// ge:keywords way_shot_door way_stops_push way_fires_nobody
// ge:keywords breakable-chain computer-glass force-field way_blown_names way_blows_a_wall
// ge:keywords way_drops_field
// ge:keywords way_shot_sees startsolid shot-node r2m5
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp tests/shooterbots_way_bosses_test.cpp
#pragma once

#include <string>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_through.hpp"
#include "shooter/hull.hpp"
#include "shooter/map_spec.hpp"

namespace ge::shooterbots {

// Whether a sight line from a node's eye to a shot target, traced as `tr`, sees the target `e`:
// clear to it or stopped on it, and not started inside a solid. A line that starts in solid (a node
// in a shut door's doorway) runs on as if clear: r2m5's shot trigger was given such a node, and he
// went there eight times in 100 s without a hit.
inline bool way_shot_sees(const ge::shooter::HullTrace& tr, int e) {
  return !tr.startsolid && (tr.fraction >= 1 || tr.ent == e);
}

// (`complete`) Each Quake trigger the map gives health (it answers only a shot) as a shot button of
// the fighter's: its edict found by its box, its doors those its target fires through relays,
// shot from the nearest node within kWayShotTriggerFrom that sees it.
void way_shot_triggers(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                       const ge::shooter::MapSpec& spec,
                       const std::vector<ge::shooterbots::EntityBlock>& blocks);

// (`complete`) Each breakable (`func_explosive` with health and no name) whose target, through
// relays and their killtargets, removes a named push faster than he moves (`kCurrentFast`:
// hangar1's duct, a 500 units/s current into a turning fan, ends when its power box is shot) as a
// shot button of the fighter's, with the push's box (`ButtonSpot::calm_lo`, `calm_hi`): shot from
// the nearest node within kWayShotTriggerFrom that sees it. So is each such breakable that lids a
// way (`ButtonSpot::lid`): no thicker than kLidThick, with a link climbing through it (xship's
// hatch over the pod he starts in, rocket-jumped into for the whole map).
constexpr float kLidThick = 16;      // a breakable this thin or less lids a way, units
constexpr float kCurrentFast = 400;  // a push this fast (units/s) is not swum or walked against
// The names fired by the named breakables that `target` blows up, one setting off the next: the
// first's own target is only the next one's name (command's two computers, each behind its glass:
// the glass shot, the computer goes up with it and is counted, and at two the force field across
// the way on goes out).
std::vector<std::string> way_blown_names(const std::vector<ge::shooterbots::EntityBlock>& blocks,
                                         const char* target);
// Whether that chain ends, through relays and counters, at a wall that stands from the start and
// goes when fired: such a breakable is a shot button too (`ButtonSpot::bursts`).
bool way_blows_a_wall(const std::vector<ge::shooterbots::EntityBlock>& blocks, const char* target);
// Whether a breakable that fires `target` takes away, itself or through relays, a wall across a
// way: one that stands from the start, at least this wide and tall, units (security's core, whose
// end puts out the field before the way out: never shot, he stood before the field for 750 s). Shot
// through a door that covers it, too: that one is opened first.
constexpr float kFieldWide = 64, kFieldTall = 56;
bool way_drops_field(const ge::shooter::MapSpec& spec,
                     const std::vector<ge::shooterbots::EntityBlock>& blocks, const char* target);
// The model ("*N") of the push faster than kCurrentFast that a breakable firing `target` removes
// (a relay's killtarget, through relays), or null.
const char* way_calmed_push(const std::vector<ge::shooterbots::EntityBlock>& blocks,
                            const char* target);
// Whether `killtarget`, what a button takes out of the world, is a push's name: the way through it
// opens with the button (hangar2's fan, over the only shaft down).
bool way_stops_push(const std::vector<ge::shooterbots::EntityBlock>& blocks,
                    const char* killtarget);
// The rides up the draught that button `button` stops, its killtarget `killtarget`, noted in
// `w.draft_rides`: with the fan off, the shaft leads nowhere but down (hangar2: he stood at its
// foot for the rest of the map, waiting to be carried back up to the way he came in by).
void way_draft_rides(WayThrough& w, const NavGraph& g, const ge::shooter::MapSpec& spec,
                     const std::vector<ge::shooterbots::EntityBlock>& blocks,
                     const char* killtarget, int button);
// Whether door `e` is a plain one a shot of the fighter's opens (`way_complete_init`'s shot door:
// its own one door, no current calmed, no trigger's model).
bool way_shot_door(const Fighter& f, int e);
void way_shot_currents(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                       const ge::shooter::MapSpec& spec,
                       const std::vector<ge::shooterbots::EntityBlock>& blocks);

// (`complete`) Quake's Chthon, killed only by the bolt the map's `event_lightning` throws between
// its two electrodes (the doors whose target is `lightning`) while both have moved: fills
// `w.bolt` (empty on a map without him) from the plan's button steps.
void way_bolt_init(WayThrough& w, const Fighter& f, const ge::shooterbots::BotView& s,
                   const std::vector<ge::shooterbots::EntityBlock>& blocks);

// (`complete`) The step the lightning boss asks for now, or -1: nothing until what wakes him is
// done or once his death's doors have moved; an electrode at rest or on its way back there, its
// nearest button; both moved, the bolt's button.
int way_bolt_pick(WayThrough& w, const ge::shooterbots::BotView& s);
// The lightning boss once awake (`Fighter::eyes_on`): the monster of its map no shot hurts, or -1.
int way_eyes_on(const WayThrough& w, const ge::shooterbots::BotView& s);

// (`complete`) Quake's last boss, killed only by an arrival inside him: `w.rift` and its two steps
// from the teleporter whose target is a `misc_teleporttrain` (empty on a map without them).
void way_rift_init(WayThrough& w, const MapNav& nav, const ge::shooter::MapSpec& spec,
                   const std::vector<EntityBlock>& blocks);
// Whether the ride has come into him or left him since last asked (the plan is due at once: it is
// in him for a second and a half).
bool way_rift_turned(WayThrough& w, const BotView& s);
// That boss while he lives, or -1; and the links through where he stands shut meanwhile: as big as
// a house, he is walked round (he stood with an axe at him for five minutes).
int way_rift_boss(const WayThrough& w, const BotView& s);
void way_rift_shut(WayThrough& w, const MapNav& nav, const BotView& s);
// The step that boss asks for now, or -1 (none, dead, or the place not reached yet): the wait
// beside the teleporter, and into it while the ride is in him.
int way_rift_pick(const WayThrough& w, const BotView& s);

// Whether what `target` names is traps and nothing else (e1m5's four plates under the spike
// shooters): a trigger that fires it is no way on, only a volley at him.
bool way_fires_traps(const std::vector<EntityBlock>& blocks, const char* target);
// Whether a trigger does nothing at all: its target names nobody on the map (e3m4's in a niche
// over a lift he can only fall down: gone for again and again, a minute's way back each time).
bool way_fires_nobody(const std::vector<EntityBlock>& blocks, const EntityBlock& trigger);
// A trigger with health answers only a shot (its button spot, `way_shot_triggers`): never walked
// into (e2m7's seven he stood in for minutes).
bool way_shot_only(const EntityBlock& b);

}  // namespace ge::shooterbots
