// THE MAP'S BUTTONS: which doors each opens and which items those doors keep, read off the map's
// own entities (a `func_button`'s `target` names the `func_door`s it opens, itself or through the
// relays it fires: a `trigger_relay`, or a `trigger_once` or `trigger_multiple` another fires; one
// with `health` over 0 is opened by a shot, the rest by a touch), and how each kind of player uses
// them:
// - an AVERAGE or EXPERT player knows them: an item behind a shut door is gone for through its
//   button (`ItemSpot::button_*`), from the nearest place that reaches it (a touch) or sees it (a
//   shot);
// - a NOVICE knows none of it: now and then he shoots at a button he sees, or walks into it, to
//   see what it does (`button_poke`).
//
// THE MAP'S EXITS too (`exits_init`): each `trigger_changelevel`'s box (or a `trigger_multiple`'s
// or `trigger_once`'s that fires a `target_changelevel`), the nodes a standing
// player there would touch it from (`kExitMargin` round it), and the nearest node clear of it by
// `kExitClear`, where a companion stands to show the leader the way (companion.hpp).
//
// An item is a door's when it stands inside the door's box grown by `kDoorKeeps`; read once a map,
// off the hot path.
//
// ge:summary The map's buttons: the doors each opens, the items they keep, a novice's random pokes
// ge:keywords button func_button shootable-button door func_door secret armour-door buttons_init
// ge:keywords button_poke button_node poke novice exit trigger_changelevel exits_init stand-by
// ge:keywords target_changelevel
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_footwork_test.cpp
#pragma once

#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/fighter.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

constexpr float kDoorKeeps = 160;       // an item this near a door's box is behind it
constexpr int kRelayDepth = 4;          // relays followed from a button to the doors it opens
constexpr float kExitMargin = 16;       // a node whose player box comes this near an exit is in it
constexpr float kExitClear = 48;        // the stand-by node: at least this clear of the exit's box
constexpr float kExitStandFar = 320;    // and no further than this from it
constexpr float kButtonPress_s = 0.3f;  // (`fields`) a touched button's press on a way, s
constexpr float kButtonShot_s = 0.8f;   // and a shot one's: the turn, the aim and the shot
constexpr float kShotUnder = 6;    // a shot leaves this far under the eye, along its line, units
constexpr float kShotFrom = 900;   // (`fields`) a shot button is shot from this near
constexpr float kDoorPushDmg = 2;  // a door's push on a blocker; one that hurts more is a crusher
constexpr double kDoorErrand_s = 12;  // a shut door's button gone for this long at most (`locked`)
constexpr double kDoorAvoid_s = 20;   // and a door whose button only it leads to, left this long

// The buttons off the map's entity text, linked to the server's entities, and the items behind
// their doors (a novice's items get no link: he knows no button).
// The targetnames a button's `target` fires (`target` first), through the relays between: a
// `trigger_relay`, `trigger_once` or `trigger_multiple` with a `targetname` fires its own `target`
// on, `kRelayDepth` deep. e1m2's floor plate fires a delayed trigger_once that opens the doors to
// the mega's teleporters.
std::vector<std::string> button_fires(const std::vector<ge::shooterbots::EntityBlock>& blocks,
                                      const char* target);

// Whether door block `d` is one a button opens, given what its target fires (`button_fires`): a
// sliding door or a secret door with one of those names. A secret door counts (hip1m1's exit: a
// shot at the button over the slipgate's hall slides its two walls aside through a relay;
// uncounted, the button stayed done once shot and its walls were never opened again).
bool button_opens(const std::vector<std::string>& fired, const ge::shooterbots::EntityBlock& d);

// Whether door block `d`, `size` its box, is no way on: too small for a player to go through, and
// shut again within a second (the covers of city3's gun trap, open a quarter of a second at each
// shot; waited for to stand open, they kept him in the trap for the whole visit).
bool door_snaps(const ge::shooterbots::EntityBlock& d, ge::shooter::Vec3f size);

constexpr float kDoomDmg = 1000;  // a blast that hurts this much kills anyone in its reach

// Whether a button's target, or what that fires in turn, sets a `func_rotating` spinning (boss2's
// id Gallery: a blade across a doorway, started by a button that opens nothing, shut him in the
// room behind it for the rest of the map). Such a button that opens no door is no step of the
// way through (`way_init`).
bool button_spins(const std::vector<ge::shooterbots::EntityBlock>& blocks, const char* target);

// Whether door block `b` is a lever, pressed like a button (mine4's, beside the carts' track: a
// turning door with no name, opened by a touch, whose target starts the carts the way on rides):
// a turning door with no name and no health whose `target` names something other than an area
// portal (a sliding door's target is most often its portal, or a trap it springs).
bool door_is_lever(const std::vector<ge::shooterbots::EntityBlock>& blocks,
                   const ge::shooterbots::EntityBlock& b);

// The item bit of the key door block `b` is a LOCK for, 0 for none: Quake's sliding door with no
// name that opens to a key's touch (spawnflag 16 silver, 8 gold; WayThrough's `key_doors`) and
// whose `target` opens another door. It is pressed like a button by whoever holds the key (e4m5's
// silver plate in the wall by the exit lets the floor down over the lava).
int door_is_lock(const std::vector<ge::shooterbots::EntityBlock>& blocks,
                 const ge::shooterbots::EntityBlock& b);

// Whether what a button's `target` fires (`button_fires`) reaches a killbox or a blast no one lives
// through: biggun's evacuate button, two relays and 22 s on, sets off both over the whole base.
bool button_dooms(const std::vector<ge::shooterbots::EntityBlock>& blocks, const char* target);
// Whether button `b` shows itself pressed by its look: its world row in `s`'s frame or effects
// changed from those it first had (`ButtonSpot::rest_frame`, noted on the first call). A button
// whose travel is all lip never moves: boss1's floor plates by the boss, pressed, show it only by
// the texture they switch to, and were walked round for minutes as never pressed until he ran off
// into the lava beside them.
bool button_looks_pressed(ButtonSpot& b, const ge::shooterbots::BotView& s);

// (`fields`) The map's buttons as the fields' errands (shooterbots/nav_field.hpp), one for each of
// `f.button_spots` in order (an errand's index is its button's): the node it is pressed or shot
// from, the doors that are a way once fired (`ButtonSpot::way_doors`), the press and the doors'
// time open.
std::vector<ge::shooterbots::NavErrand> field_errands(const Fighter& f,
                                                      const ge::shooterbots::NavGraph& g,
                                                      const ge::shooterbots::BotView& s);

void buttons_init(Fighter& f, const ge::shooterbots::NavGraph& g, const ge::shooterbots::BotView& s,
                  const char* entities);

// The exits off the map's entity text: the boxes of their brush models, the nodes in them, the
// stand-by node beside each. The boxes come from the server's brush models, else (a runner that
// keeps none, as Quake II's) from `spec`'s.
void exits_init(Fighter& f, const ge::shooterbots::NavGraph& g, const ge::shooterbots::BotView& s,
                const char* entities, const sh::MapSpec* spec = nullptr);

// Whether a player at `o` stands on level floor (a buttress's steep face over e3m3's lava holds
// nodes too, and he slid off it as he aimed) with room for a shuffle to every side (a ledge's very
// lip over that lava was the place next chosen), and not on one of the `doors` a button moves
// (train's ramp: it threw him off).
bool level_footing(const ge::shooterbots::BotView& s, ge::shooter::Vec3f o,
                   const std::vector<int>& doors);

// A novice's whim, at a think: a button in sight now and then becomes where he goes and what he
// shoots at. True while he is on one.
bool button_poke(Fighter& f, const ge::shooterbots::BotView& s, int me, double t);

// (`pokelook`) The poke's view as the bot's look, set before its step: the step's hand turns onto
// the button as the one writer of the view (no second stroke after the step fighting the calm
// view's), held while the button was in sight within kPokeLookHold_s.
void button_poke_look(Fighter& f, const ge::shooterbots::BotView& s, int me, double t);

// (`pressface`) The keys into touch button `b` from `self`: to the place before its face, then in.
void into_face(ge::shooter::MoveCmd& cmd, ge::shooter::Vec3f self, const ButtonSpot& b);

// The poke itself, once there: the view on the button and the trigger (or the walk into it).
void button_poke_cmd(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                     ge::shooter::MoveCmd& cmd);

// How far door `d` (its map text), at rest from `lo` to `hi`, moves when fired: along its angle (-1
// up, -2 down, else a heading) by its size less its lip (8 unless it says), the other way when it
// starts open (spawnflag 1: it rests at its open place).
ge::shooter::Vec3f door_fired_move(const ge::shooterbots::EntityBlock& d, ge::shooter::Vec3f lo,
                                   ge::shooter::Vec3f hi);

// How long `door` (its map text; `at` the door as it stands shut) can be gone through once fired,
// s: its wait (3 unless it says) and its travel, from soon after it starts to soon after it starts
// back (its speed, 100 unless it says, over its size along the way it moves less its lip, 8 unless
// it says). 0: it stays open.
float door_open_s(const ge::shooterbots::EntityBlock& door, const ge::shooter::WorldEntity& at);

}  // namespace ge::shooterbots
