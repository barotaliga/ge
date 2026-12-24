// A PARTY OF BOTS PLAYING ONE CAMPAIGN MAP TOGETHER: each bot runs its own way through the map
// (way_through.hpp, the 100% run with `complete`), and the party splits the work between them, as
// people playing co-op do ("you take the east wing, I'll take the cellar"):
// - WHO TAKES WHAT: every stop open (a step: a button, a key, a trigger, a secret; a monster
//   alive) belongs to the bot of the party nearest to it BY THE WALK (each bot's own search from
//   its last plan, `WayThrough::search`: a stop behind a wall goes to the bot who reaches it
//   first, not to the one on the other side; straight distance only where no bot's search has a
//   time for it), or to the one already on it
//   (`WayThrough::step`, `WayThrough::prey`), so the map splits by who is closest and nobody walks
//   across it for what a mate is about to do. What is a mate's is written into each bot's
//   `mates_steps` and `mates_prey`, which his plan skips while he has work of his own; once he has
//   none he helps (`WayThrough::mates_help`), and the exit waits until nothing is left for any of
//   them (the first through it ends the level for all).
// - WHAT ONE KNOWS, ALL KNOW: a place one has seen is seen by all (`WayThrough::seen`), and a
//   secret or a trigger one has walked through is done for all (`WayStep::ever`); a button, a key
//   door and a monster are read from the world by each already.
// - STAYING WITH THE PEOPLE (`PartyOptions::leash`, the humans' places): with people playing, a
//   stop further than the leash from every one of them is no bot's, so the bots work around the
//   people and never run the level out from under them; the exit is the people's
//   (`PartyOptions::exit_held`: no bot plans it, `exits_keep_off` turns a step into one back),
//   and a bot whose goal lies beyond the leash (nothing near the people left: the map's far
//   places) goes back to the nearest person instead (`party_stay`). The escort (companion.hpp)
//   is the other half of supporting a person: a companion keeps at his shoulder; a party member
//   (a "helper" in a hosted co-op game, `PartyWork`) works the level near him.
//
// The same for every game on the shooter kit (Quake's episodes, Quake II's units): it reads only
// the bots' own plans and the places the server sends. Deterministic: the bots in their order,
// ties to the first.
//
// Off the hot path: a few hundred distances per bot, at each plan.
//
// ge:summary A party of bots splitting a campaign map's work: nearest takes it, shared knowledge
// ge:keywords party co-op coop split share route mates mates_steps mates_prey mates_help leash
// ge:keywords humans support campaign 100-percent party_share divide-work walk route-cost
// ge:keywords helper hosted party_stay party_work exit_held share-health leave-items
// ge:keywords party_leave_items left_to_people hurt-person armour stranded kill respawn unstuck
// ge:keywords lift-turns party_lift_turns lift plat take-turns
// ge:keywords party_clear_door door-field held-open-door
// ge:skill shooterbots bots
// ge:test tests/shooterbots_party_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_body.hpp"
#include "bot/brain/way_through.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/usercmd.hpp"
#include "shooter/vec.hpp"

namespace ge::shooterbots {

constexpr float kPartyKeep = 64;  // a stop a bot is nearer by less than this stays its holder's
constexpr double kPartyKeep_s = 0.25;  // the same by the walk, s
constexpr float kPartyRun = 320;       // units a second: a straight distance as a walk's time
constexpr float kPartyLeash = 768;     // a hosted co-op game's leash round the people, units
constexpr float kPartyNear = 160;      // a bot sent back to the people stops this near one
constexpr float kPartyOffLift = 256;   // a place to wait is looked for this far off a lift, units
constexpr float kPartyClear = 72;      // nearer a person than this a bot steps away from him
constexpr float kPartyStep = 32;       // and looks this far for a way that is open, units
constexpr float kPartyFloor = 72;      // with a floor this far under a step up from his height
constexpr float kPartyOverhead =
    256;  // a ridden mover's bottom this far over his feet stands over him
constexpr double kPartyStranded_s = 20;  // no way to his goal this long, far from all: stranded
constexpr double kPartyLeft_s =
    45;  // stood as near as he gets, the people past the leash: left behind
constexpr double kPartyKillEvery_s = 60;  // and asks for a new start at most this often
constexpr float kPartyOwnNeed = 40;  // at or under this health a bot heals beside a hurt person

struct PartyMember {
  WayThrough* way = nullptr;
  int ent = 0;        // its entity (a client's: 1 for the first)
  bool alive = true;  // a dead one holds nothing until he is back
};

struct PartyOptions {
  float leash = 0;                // (people playing) a stop further than this from all is none's
  std::vector<sh::Vec3f> humans;  // the people's places
  std::vector<float> facing;      // (with `humans`) where each looks, degrees of yaw
  bool exit_held = false;         // (people playing) the exit is theirs: no bot's, ever
  // (with `humans`) each person's health and armour (its points times its kind's share: what it
  // stops), 0 for one lying dead; none given: nothing is left to them (`party_leave_items`)
  std::vector<float> health, armour;
};

struct PartyStats {
  int64_t shares = 0;     // times the work was split
  int64_t seen_told = 0;  // places one saw told to the others
  int64_t ever_told = 0;  // secrets and triggers one did told to the others
  int64_t leashed = 0;    // stops left to no one for being too far from the people (last share)
  int64_t walked = 0;     // stops given by the walk's time rather than straight distance (last)
};

// What the party remembers between shares: each stop's holder (a member's index, -1 none).
struct Party {
  std::vector<int8_t> step_holder, prey_holder;
  PartyStats stats;
};

// The work split among `party` (each `way` already made by way_init on the same map, so their
// steps match index for index), and what one knows told to all. Called before each bot plans.
void party_share(Party& p, std::span<PartyMember> party, const MapNav& nav, const BotView& s,
                 const PartyOptions& opt);

// After `way_plan`, with people playing: a goal further than the leash from every person (or
// none) traded for a node kPartyNear behind where the nearest person looks (`facing`; without it,
// short of him on this side): never onto him or at his elbow, where in a corridor or a doorway (a
// door a player stands in turns back) the person's way is blocked.
// True when it sent him back.
bool party_stay(Fighter& f, const MapNav& nav, const BotView& s, int me, const PartyOptions& opt);

// WHAT HEALS IS SHARED (people playing): health, the mega health and armour lying within the
// leash of a living person who has no more of it than the bot (his health no higher, or his
// armour stopping no more) are left to that person, as people playing co-op leave the health to
// the one who is hurt: `f.left_to_people` marks them and the fighter's item choice passes them by
// (`best_item`, `on_the_way`). A bot down to kPartyOwnNeed heals anyway: a helper dead is no help.
// Weapons and ammunition are not held back (in co-op a weapon stays for every player). Returns how
// many items it left.
int party_leave_items(Fighter& f, const BotView& s, int me, const PartyOptions& opt);

// What one player holds that heals: his health (0 lying dead) and what his armour stops (its
// points times its kind's share).
struct PartyHeld {
  float health = 0, armour = 0;
};
PartyHeld party_held(const BotView& s, int ent);
// THE SHARING COUNTED (a lab's): from one frame's holdings to the next (`before`, `after`, a
// player each, index 0 the person), the health the person took and the health and armour members
// 1.. took while the person, alive, had no more than the taker and could use it.
struct PartyHealTally {
  double person_healed = 0, health_in_need = 0, armour_in_need = 0;
};
void party_heal_tally(PartyHealTally& t, std::span<const PartyHeld> before,
                      std::span<const PartyHeld> after);

// STRANDED: a member who has stood with no route to his goal (his pilot idle, the goal elsewhere)
// for kPartyStranded_s and is further than kPartyNear from every person is stuck where nothing
// leads out (e1m2: a helper on a ledge at 866,282,320 stood there the last 357 s of the map). As a
// person in co-op does, he asks for a new start (`kill`: back at a start, the game's own rules for
// a player's death, Quake's level-start gear or Quake II's), at most once each kPartyKillEvery_s.
// LEFT BEHIND is the same: at his goal, the nearest place to the people he can reach, with every
// one of them past kPartyLeash for kPartyLeft_s (bunk1: two helpers stood 420 s in the pit under a
// lift the leader had long ridden up). With no route and against a ride's side he asks however near
// they and his goal are: he may be what holds it (mine4: a helper down on the cart track, the
// leader on the cart he stopped, 200 s). True on the frame he asks; the host sends the command.
struct PartyStrand {
  double since = -1;    // standing with no route since (-1: moving)
  double asked = -1e9;  // when he last asked
  int64_t kills = 0;    // times he asked
  sh::Vec3f at{};       // (party_leader_stranded) the place he has been round since then
};
bool party_stranded(PartyStrand& st, const Fighter& f, const MapNav& nav, const BotView& s, int me,
                    double t, const PartyOptions& opt);

// THE LEADER STRANDED: he has kept within kLeaderRound of one place for kLeaderStranded_s, and in
// that time his way through the map ran out of things to reach (`boxed_at`, WayThrough::boxed_at:
// when a longer way out was last looked for). A drop into a room whose way out is long shut again
// (fact1's railgun room, where he stood the last 520 s of the map) or a pit no jump leaves
// (city1's, 300 s): a new start, asked for as party_stranded's member asks. So is standing there
// for kLeaderRooted_s whatever his way says: it can plan by a train that never comes back (mine4's
// shaft, 200 s), and nothing a map makes a player wait for takes that long.
constexpr float kLeaderRound = 96;        // units round a place that count as staying there
constexpr double kLeaderStranded_s = 45;  // stood there this long
constexpr double kLeaderRooted_s = 90;    // or this long, with things left to reach
bool party_leader_stranded(PartyStrand& st, double boxed_at, const BotView& s, int me, double t);

// LIFT TURNS: members of a party whose routes go onto the same ridden mover (a lift) within
// their next few nodes take it one at a time. The one aboard it, else the one nearest it, has
// the turn; the others within kPartyLiftBack of its box hold back where they stand until it has
// carried him (base3's east lift: two members waiting for it at once kept stepping into its
// field, so it rose and fell empty and neither boarded it for 70 s). A member inside its box is
// never held (the pilot's own wait steps him clear). `ents[i]` is member i's entity, `members[i]`
// its fighter (null: not in the party now); `hold` is filled, one per member.
constexpr float kPartyLiftBack = 192;  // a member this near a lift not his turn holds back, units
void party_lift_turns(std::span<const Fighter* const> members, std::span<const int> ents,
                      const MapNav& nav, const BotView& s, std::vector<uint8_t>& hold);
// The command of a member held back: still, no jump.
void party_hold_back(sh::MoveCmd& cmd);

// OUT OF A DOOR'S FIELD: a member waiting (the pilot's wait) on a link an open door stands across,
// still and away from its rest, inside its field (kPartyDoorField round its boxes at rest and
// now), holds it open himself while he waits for it to clear: e1m1's first doors slide into
// pockets, a helper who came through as the others went on found his way on running through the
// pocket the open door filled, and stood in its field from 7 s to the end of the map. After
// kPartyDoorHeld_s of it he walks to the nearest floor node clear of the field (`cmd`'s forward and
// side set toward it on its view's yaw, still within 12 units of it, the jump let go) until the
// door is back at rest, or kPartyDoorOut_s at most. False (`cmd` as it was) otherwise. A door is a
// mover of the nav with no ride (no model, no stops, no calls). Only the field: stepping clear of
// a door's path while it moved too cost e1m5 its finish on two seeds of three, and freed no one.
struct PartyDoorOut {
  int door = -1;          // the door he keeps out of the field of (its entity), or -1
  int32_t to = -1;        // the node he walks to
  double until = 0;       // let go then at the latest, s
  int held = -1;          // the open door he has waited on in its field, or -1
  double held_since = 0;  // since, s
  int64_t steps = 0;      // times he stepped out of one's field
};
constexpr float kPartyDoorField = 60;   // a door's field reaches this far round its box
constexpr double kPartyDoorHeld_s = 3;  // waited this long in an open door's field, he steps out
constexpr double kPartyDoorOut_s = 8;   // the longest he keeps out of one's field, s
bool party_clear_door(PartyDoorOut& out, const Fighter& f, int ent, const MapNav& nav,
                      const BotView& s, sh::MoveCmd& cmd);

// A PARTY MEMBER BESIDE PEOPLE (a "helper" in a hosted co-op game): a fighter playing the map's
// way through (`complete`) as one of a party leashed to the people, with what the way bot's
// command needs after its own.
struct PartyWork {
  WayThrough way;
  Wedge wedge;
  int64_t stays = 0;         // plans he went back to the people
  int64_t exits_turned = 0;  // commands turned back from an exit
  int64_t gave_way = 0;      // commands he stepped away from a person
  int64_t left_items = 0;    // plans that left an item to a person who needed it more
  PartyStrand strand;        // stuck with no way out (party_stranded)
  PartyDoorOut door;         // out of the field of a door he holds open (party_clear_door)
};
// The fighter `f` (set up by `fighter_init` on `nav`) made a party member for `spec`'s map.
void party_work_init(PartyWork& w, Fighter& f, const MapNav& nav, const BotView& s,
                     const sh::MapSpec& spec);
// His plan (entity `me`, at time `t`): what heals left to the people, the way's, then kept to
// the people.
void party_work_plan(PartyWork& w, Fighter& f, const MapNav& nav, const BotView& s, int me,
                     double t, const PartyOptions& opt);
// His command after the fighter's own: the water's way, a trigger walked into, a wedge shoved
// free, out of a person's way, and never into an exit.
void party_work_command(PartyWork& w, Fighter& f, const MapNav& nav, const BotView& s, int me,
                        double t, const PartyOptions& opt, sh::MoveCmd& cmd);
// A bot (entity `me`) nearer one of `humans` than kPartyClear (and on his floor) steps straight
// away from him: in a corridor or a doorway a bot standing by a person is in his way, and a bot
// that waits there blocks him for good. With a wall or a drop behind him he takes the nearest way
// to it that is open: pressed into the wall he stood in the person's way for good (e3m6's corner at
// (1008,-912), six minutes). True when it turned the keys. Not while a ridden mover
// stands over him (in a raised lift's shaft): his pilot's own wait steps him clear of it, and
// shoved away from the person instead he stood pressed into the shaft's corner, so the lift
// turned back up off him on every way down and the person waited at its foot for good (base3's
// east lift, from 300 s to the end).
bool party_give_way(const MapNav& nav, const BotView& s, int me,
                    const std::vector<sh::Vec3f>& humans, sh::MoveCmd& cmd);

// A HOSTED GAME'S HELPERS, ONE FRAME'S ROUND: the people (every active client whose slot `bot`
// does not mark: where each stands and looks), the helpers as the party (`helpers[i]`: slot i's
// way, null for a person or an escort), then their split (party_share; none without a `nav`).
// Called once a frame before the helpers plan; any game's hosted co-op shares it.
struct PartyRound {
  Party share;
  std::vector<PartyMember> members;
  PartyOptions people;
};
void party_round(PartyRound& r, const MapNav* nav, const BotView& s, std::span<const bool> bot,
                 std::span<WayThrough* const> helpers);

}  // namespace ge::shooterbots
