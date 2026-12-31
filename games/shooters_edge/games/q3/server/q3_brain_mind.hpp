// Inside Quake III Arena's own bot brain (q3_brain.hpp says what it does): the match's shared
// library and every bot's mind, and the calls its three files make of each other (q3_brain.cpp:
// the library, the clock, the senses' plumbing and the hands; q3_brain_moods.cpp: the moods;
// q3_brain_fight.cpp: the eyes, the aim, the trigger and the fighting move; q3_brain_doors.cpp:
// doors and buttons; q3_brain_chat.cpp: what it says and hears).
//
// ge:summary Inside Quake III Arena's bot brain: the shared library, a bot's mind, their calls
// ge:keywords q3 bot-brain q3-mind mind-state brain-internals
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_bot_chat.hpp"
#include "shooters_edge/games/q3/server/q3_brain.hpp"
#include "shooters_edge/games/q3/server/q3_brain_tricks.hpp"
#include "shooters_edge/games/q3/server/q3_mod_bots.hpp"

namespace shooters_edge::server {

struct Q3Ent;
struct Q3Game;
struct Q3Server;
struct Q3Wear;

namespace gc = ge::classic;

// The moods a mind is in.
enum class Q3Mood : uint8_t {
  none,
  intermission,
  watching,
  standing,
  respawning,
  seeking,       // a long goal
  seeking_near,  // a near goal on the way
  fighting,
  chasing,
  retreating,
  grabbing,  // a near goal in the middle of a fight
  opening,   // to a button, a trigger or a spot to shoot from, so a door opens
};

// What the brain knows of a weapon in the bot folder's list, by its number there.
struct Q3ArmKnown {
  const Q3BrainArm* row = nullptr;         // null: a weapon no row names
  int32_t held_slot = -1, ammo_slot = -1;  // in the inventory (-1: none)
  // The folder weapon whose weights and row it is fought with: itself, or for another game's
  // weapon in the slot, the one whose shot is nearest (q3_brain_worn.cpp).
  int32_t like = -1;
};

// A shot as the brain compares them: how fast it flies (0: at once), its blast's radius (0: none),
// its whole hit, and whether it scatters pellets, is lobbed or only cuts up close.
struct Q3ShotLook {
  float speed = 0, radius = 0;
  int32_t damage = 0;
  bool scatters = false, lobbed = false, close = false;
};

// The traits of a character file, in its numbering.
enum Q3Trait : int32_t {  // NOLINT(performance-enum-size): the character files' numbers
  kTraitName,
  kTraitGender,
  kTraitAttackSkill,
  kTraitWeaponWeights,
  kTraitViewFactor,
  kTraitViewMost,
  kTraitReaction,
  kTraitAccuracy,
  kTraitAccuracyMachinegun,
  kTraitAccuracyShotgun,
  kTraitAccuracyRocket,
  kTraitAccuracyGrenade,
  kTraitAccuracyLightning,
  kTraitAccuracyPlasma,
  kTraitAccuracyRail,
  kTraitAccuracyBfg,
  kTraitAimSkill,
  kTraitSkillRocket,
  kTraitSkillGrenade,
  kTraitSkillPlasma,
  kTraitSkillBfg,
  kTraitChatFile,
  kTraitChatName,
  kTraitChatPace,
  kTraitChatInsult,
  kTraitChatMisc,
  kTraitChatLevel,
  kTraitChatGame,
  kTraitChatKill,
  kTraitChatDeath,
  kTraitChatEnemySuicide,
  kTraitChatHitTalking,
  kTraitChatHitNoDeath,
  kTraitChatHitNoKill,
  kTraitChatRandom,
  kTraitChatReply,
  kTraitCroucher,
  kTraitJumper,
  kTraitWeaponJumper,
  kTraitGrappler,
  kTraitItemWeights,
  kTraitAggression,
  kTraitSelfPreservation,
  kTraitVengefulness,
  kTraitCamper,
  kTraitEasyFragger,
  kTraitAlertness,
  kTraitFireThrottle,
  kTraitWalker,
};

// Bits of `Q3Mind::bits`.
namespace q3mind {
inline constexpr int32_t kStrafeRight = 1, kAttacked = 2, kAvoidRight = 16, kViewSet = 32,
                         kSuicidal = 64;
}

// A way opened by a button, a trigger or a shot: where to go, what to shoot, and the routing
// areas of the door shut while it goes (the door is in the way until it opens).
struct Q3Opener {
  Q3BotGoal goal;  // the button, the trigger or the spot to shoot from; `entity` the thing itself
  bool shoot = false;
  ge::shooter::Vec3f target;    // where to shoot
  ge::shooter::Vec3f thing_at;  // where the thing stood when the bot set off (moved: done)
  int32_t weapon = 0;
  std::vector<int32_t> shut;
  bool is_shut = false;
  float give_up_at = 0, set_off_at = 0;
};

// A team task: what a bot does for its team in place of roaming for items (q3_brain_tasks.cpp).
enum class Q3Task : uint8_t {
  none,
  help,         // runs to a team mate until it has seen it for a while
  accompany,    // keeps near a team mate
  defend,       // keeps near a place or an item, wandering off it now and then
  get_flag,     // takes the enemy's flag
  rush_base,    // carries the enemy's flag home
  return_flag,  // goes to the enemy's base for its own flag
  camp,         // waits at a camp spot of its own choosing
  camp_order,   // waits where it was told to
  get_item,     // fetches one item
  kill,         // roams, until it has killed one enemy
  attack_base,  // goes for the enemy's base (its obelisk, or its flag's place in one-flag)
  harvest,      // gathers cubes at the middle obelisk
  patrol,       // walks round named places, back and forth or in a loop
};

// A named place a team mate gave: a check point, or one stop of a patrol.
struct Q3Waypoint {
  std::string name;
  Q3BotGoal goal;
};

struct Q3TaskState {
  Q3Task task = Q3Task::none;
  Q3BotGoal goal;          // the place, the item or the team mate's last spot
  Q3BotGoal detour;        // a spot on the way to the enemy's base first (area 0: none)
  int32_t mate = -1;       // the team mate helped, kept near, or who asked for the camping
  int32_t asker = -1;      // who decided on it (the bot itself, for its own choices)
  bool ordered = false;    // a team mate's order, not its own choice
  float until = 0;         // when it gives the task up
  float say_at = 0;        // when it says it is on it (0: it says nothing)
  float order_at = 0;      // when it was ordered
  float mate_seen_at = 0;  // helping: the last time the mate was out of sight; else in sight
  float arrived_at = 0;    // 0: not there yet (1: there, without a word)
  float away_until = 0, away_range = 0;  // defending: off the spot until then, or this far
  float rush_away_until = 0;             // home without its flag there: walking about till then
  float base_away_until = 0;             // attacking a base, harvesting: off the spot till then
  float keep_from = 0;                   // the distance kept to an accompanied mate
  float detour_reached_at = 0;           // when it came to its detour's spot (0: not yet)
  // Patrolling: the stops in order, the one walked to, round in a loop or back and forth (and
  // which way it walks now).
  std::vector<Q3Waypoint> patrol;
  size_t patrol_at = 0;
  bool patrol_loop = false, patrol_back = false;
};

// Leading a team mate the way, beside whatever task it has: whom, until when, when it last saw
// him, until when it goes back for him, when it last said to follow (the first line waits for
// `first_say_at`), and his last spot as a goal.
struct Q3Lead {
  Q3BotGoal goal;
  int32_t mate = -1;
  float until = 0, seen_at = 0, back_until = 0, said_at = 0, first_say_at = 0;
};

struct Q3Mind {
  // Its library states and lists first, then its numbers, then its flags (no padding between).
  Q3BotGoalState goals;
  Q3BotMoveState move;
  Q3BotWeaponState weapons;
  // Its chat: its own lines and what it hears.
  Q3BotChatState chat;
  std::vector<int32_t> inventory;
  std::vector<int32_t> events_seen;  // per entity: the event time last read
  // The ways it is opening, the last on top, and those it went for lately (entity, given up).
  std::vector<Q3Opener> openers;
  std::vector<std::pair<int32_t, float>> opened;
  std::vector<int32_t> mines;           // the enemy mines it saw this thought, by entity
  std::vector<Q3Waypoint> checkpoints;  // places team mates named for it, the newest first
  // The squad a team mate put it in, and its team's leader by name.
  std::string squad, leader;
  int32_t client = 0;
  int32_t character = 0;
  float skill = 0;
  int32_t setup_count = 4;  // thoughts before it settles in
  int32_t think_left_ms = 0;
  int32_t last_ms = 0;  // the level time it last turned
  float clock = 0;      // seconds: the library's time at its last thought
  float think = 0;      // seconds since the thought before
  float walker = 0;
  ge::shooter::Vec3f origin, eye;
  int32_t area = 0;
  // The view: where it looks (the whole view, the rules' turn in it), where it wants to look, and
  // how fast it turns each way.
  ge::shooter::Vec3f view, ideal, turn_speed;
  int32_t weapon = 0;  // the weapon it wants in hand
  int32_t bits = 0;
  int32_t allowed = 0;  // the ways it may travel this thought
  float entered_at = 0;
  // The clocks of its goals and moods.
  float long_until = 0, near_until = 0, check_at = 0, chase_from = 0, stand_until = 0,
        respawn_at = 0;
  // Its enemy.
  int32_t enemy = -1;
  float enemy_seen_at = 0, enemy_dead_at = 0, enemy_visible_at = 0, enemy_sampled_at = 0;
  ge::shooter::Vec3f enemy_last, enemy_velocity, enemy_sampled, aim_at;
  int32_t enemy_last_area = 0;
  // Its fighting.
  float strafe_for = 0, crouch_until = 0, jump_until = 0, chase_attack_until = 0;
  float throttle_wait_until = 0, throttle_shoot_until = 0, weapon_changed_at = 0;
  float teleported_at = 0, unblocked_at = 0, air_at = 0, killed_enemy_at = 0;
  float set_off_looked_at = 0;  // when it next weighs setting off its blast or shield
  float mines_block_until = 0;  // until when mines in its way are shot clear
  int32_t blast_body = -1;      // a body still wearing the blast, seen this thought
  int32_t last_flags = 0;
  int32_t killed = -1;  // the last player it killed
  int32_t health_seen = 0, health_last_thought = 0, hits_last_thought = 0;
  int32_t foreseen_goal_area = 0;  // the goal its route was last looked along for doors
  float foreseen_at = -100;
  // Its chat's clocks: when it last spoke, joined, began typing a line while dead, and next looks
  // for an enemy while it stands; where its line goes; what it knows of its last death and kill.
  float chatted_at = 0, joined_at = 0, dead_typing_at = 0, stand_look_at = 0;
  int32_t say_to = kQ3SayAll;
  int32_t killed_by = -1, death_means = 0, kill_means = 0;
  // Its team task and the last one it was ordered (taken up again once its own is done); when it
  // next decides on its own, roams in a flag game, last camped. Its team as it knows it: when it
  // asks who leads, takes the lead, gives orders next; how many team mates there were, its own
  // team's carrier, when a flag was last taken.
  Q3TaskState task, last_order;
  Q3Lead lead;
  float decide_at = 0, roam_until = 0, camped_at = 0;
  float ask_leader_at = 0, lead_at = 0, orders_at = 0, flag_taken_at = 0;
  int32_t mates = 0, carrier = -1;
  // The one-flag game's flag as it knows it: 0 at home, 1 its team holds it, 2 the enemy does, 3
  // the enemy dropped it.
  int32_t neutral_flag = 0;
  // The holdable and the persistent power it had at its last thought (item numbers, 0: none).
  int32_t held_item = 0, worn_item = 0;
  Q3MindTricks tricks;  // bot_walls, bot_grenades, bot_unstick
  gc::Q3PlayerState ps{};
  Q3Mood mood = Q3Mood::none;
  bool view_known = false;
  bool held_attack = false;  // its last command attacked (a respawn press is not repeated on it)
  bool respawn_pressed = false;
  bool enemy_suicide = false;
  bool greeted = false;  // its joining was spoken for, or the moment let pass
  bool own_death = false;
  // Whether orders are owed, a flag moved, each flag is away from its base (red, blue) and it
  // leads its team boldly.
  bool orders_owed = false, flags_changed = false, bold = false;
  std::array<bool, 2> flag_away{};
};

// What is said when (q3_brain_chat.cpp).
enum class Q3ChatCause : uint8_t {
  joined,
  leaving,
  map_start,
  map_end,
  died,
  killed,
  enemy_suicide,
  hurt_standing,
  hurt_fighting,
  hit_someone,
  idle,
};

// A map's crusher, found by its entities (q3_brain_place.cpp): the box of the movers its button
// sends down, as they rest (below its floor and inside it across is under it), and the button's
// middle, where it is shot.
struct Q3Crusher {
  ge::shooter::Vec3f lo, hi, button;
  bool found = false;
};

// A trap floor (q3_brain_place.cpp): a door lying flat over lava or slime, which the bot map
// walks on while it is shut; the areas standing on it, shut to routing while it is away or while
// someone is a short walk from a button that opens it.
struct Q3TrapFloor {
  int32_t entity = 0;
  std::vector<int32_t> areas;
  std::vector<int32_t> buttons;  // the areas a body presses the buttons that open it from
  uint64_t near = 0;             // who (by client bit) is a short walk from one of them
  bool away = false, shut = false;
};

struct Q3Brains {
  Q3ModBots lib;
  Q3Game* game = nullptr;      // the match, as of the last call
  Q3Server* server = nullptr;  // the rules the match is played under, as of the last call
  // Another game's weapons in the slots (sv_wear) the weapon list was last made for (null: none),
  // and the bot folder's own list it is made from.
  const Q3Wear* worn = nullptr;
  Q3BotWeaponList folder_weapons;
  bool lent = false, broken = false;
  uint32_t map_start = 0;  // the server's map start the bot map was read for (0: none yet)
  bool map_ok = false;
  int32_t frame_ms = -1;    // the level time the last frame began at
  int32_t lib_left_ms = 0;  // until the library's next frame
  float items_at = 0;       // the level items next looked at
  float teleport_at = -10;  // someone came out of a teleporter then, there
  ge::shooter::Vec3f teleport_spot;
  bool rocket_jumps = true;                 // bot_rocketjump
  bool grapples = false;                    // bot_grapple
  bool no_chat = false, fast_chat = false;  // bot_nochat, bot_fastchat
  bool challenge = false;                   // bot_challenge: smooth turns, an accurate snap
  bool foresee_doors = true;                // bot_predictobstacles
  Q3BrainArms arms = q3_brain_arms();
  std::vector<Q3ArmKnown> known;  // by weapon number
  // Inventory slots the item list does not name, from the bot folder's inventory header.
  int32_t health_slot = -1, armor_slot = -1, enemy_far_slot = -1, enemy_up_slot = -1,
          suit_slot = -1, keen_power_slot = -1, blast_slot = -1, shield_slot = -1,
          fall_saver_slot = -1;
  std::vector<int32_t> held_slots;  // by `arms.held`
  std::vector<int32_t> busy_slots;  // by `arms.busy_powers`
  // The chat's numbers from the bot folder's headers: the synonyms' context for a line, the reply
  // context, the match templates' context of a chat line and their team subtype, the variables
  // holding the speaker's name and the message.
  uint32_t chat_context = 0, reply_context = 0, reply_match = 0;
  int32_t team_subtype = 0, speaker_variable = 0, message_variable = 0;
  bool chat_known = false;
  uint32_t detours_map = 0;  // the map start the detour spots were found at (0: not yet)
  int32_t sp_skill = 2;      // g_spSkill: who says it would rather attack or defend
  // The team chat's numbers from the same headers (q3_brain_team.cpp; empty: no team chat), the
  // players who said they will not lead, and what each player told its leader it likes doing
  // (by client, kept with its name: 1 defending, 2 attacking).
  std::vector<int32_t> team_words;
  uint32_t not_leading = 0;
  uint32_t air_goals = 0, crusher_shots = 0;  // goals of air and shots at a crusher's button
  uint32_t crusher_map = 0;  // the map start the crusher was looked for at (0: not yet)
  Q3Crusher crusher;
  uint32_t traps_map = 0;  // the map start the trap floors were looked for at (0: not yet)
  std::vector<Q3TrapFloor> traps;
  std::array<std::vector<Q3Detour>, 2> detours;  // by side: spots on the way to its base
  Q3SharedTricks tricks;                         // bot_walls, bot_grenades, bot_unstick
  uint32_t trap_shuts = 0;                       // times a trap floor's areas were shut
  std::array<std::pair<std::string, int32_t>, gc::kQ3MaxClients> likes{};
  std::array<std::unique_ptr<Q3Mind>, gc::kQ3MaxClients> minds;
  ge::core::Rng rng = ge::core::make_rng(0x0b7a1);
};

// SHARED CALLS.

// Seconds by the library's clock.
inline float q3_brain_now(const Q3Brains& br) { return br.lib.lib ? br.lib.lib->time : 0; }
// A random number in [0, 1) and in (-1, 1).
float q3_brain_random(Q3Brains& br);
float q3_brain_spread(Q3Brains& br);
// A trait of the mind's character between `least` and `most`.
float q3_brain_trait(Q3Brains& br, const Q3Mind& m, int32_t trait, float least = 0, float most = 1);
// The area a point is in, or one just above it.
int32_t q3_brain_area(Q3Brains& br, ge::shooter::Vec3f p);
int32_t q3_brain_contents(Q3Brains& br, ge::shooter::Vec3f p);
gc::Q3Trace q3_brain_trace(Q3Brains& br, ge::shooter::Vec3f from, ge::shooter::Vec3f mins,
                           ge::shooter::Vec3f maxs, ge::shooter::Vec3f to, int32_t pass,
                           int32_t mask);
// What the library knows of entity `n` (null: nothing).
const Q3BotEntity* q3_brain_entity(const Q3Brains& br, int32_t n);
// Whether client `n` is dead or not playing.
bool q3_brain_is_dead(const Q3Brains& br, int32_t n);
bool q3_brain_same_team(const Q3Brains& br, const Q3Mind& m, int32_t n);
// The moving set up for this thought.
void q3_brain_ready_move(Q3Brains& br, Q3Mind& m);
// The best weapon for the fight, taken in hand.
void q3_brain_choose_weapon(Q3Brains& br, Q3Mind& m);
// The weapon list's entry for the weapon in hand (null: none).
const Q3BotWeapon* q3_brain_weapon(const Q3Brains& br, int32_t number);
const Q3BrainArm* q3_brain_arm(const Q3Brains& br, int32_t number);
// The enemy's distance across and height, in the inventory.
void q3_brain_measure_enemy(Q3Brains& br, Q3Mind& m, int32_t enemy);
int32_t q3_brain_held(const Q3Brains& br, const Q3Mind& m, int32_t slot);
// The inventory slot of the item of `class_name` (-1: the item list has none).
int32_t q3_brain_item_slot(const Q3Brains& br, std::string_view class_name);

// Another game's weapons in the slots (q3_brain_worn.cpp): the folder weapon a shot is nearest
// (-1: none fits), what each weapon is fought as (`Q3Brains::known`), the worn shots laid over the
// folder's list as a map starts, and the weapon to fight with by the weights.
int32_t q3_brain_fights_like(const Q3ShotLook& shot, std::span<const Q3ShotLook> folder);
void q3_brain_know_arms(Q3Brains& br);
void q3_brain_wear(Q3Brains& br);
void q3_brain_wear_physics(Q3Brains& br);  // after the map's library is made
int32_t q3_brain_best_weapon(const Q3Brains& br, const Q3Mind& m);
// The number a bot folder's header defines `name` as (-1: it defines none).
int32_t q3_brain_header_number(std::string_view header, std::string_view name);

// The moods (q3_brain_moods.cpp): one thought runs moods until one settles.
void q3_brain_moods(Q3Brains& br, Q3Mind& m);
void q3_brain_reset(Q3Mind& m);

// The fight (q3_brain_fight.cpp).
bool q3_brain_find_enemy(Q3Brains& br, Q3Mind& m, int32_t current);
float q3_brain_sees(Q3Brains& br, const Q3Mind& m, ge::shooter::Vec3f eye, ge::shooter::Vec3f view,
                    float fov, int32_t n);
bool q3_brain_in_view(ge::shooter::Vec3f view, float fov, ge::shooter::Vec3f angles);
float q3_brain_keenness(Q3Brains& br, const Q3Mind& m);
bool q3_brain_wants_retreat(Q3Brains& br, const Q3Mind& m);
bool q3_brain_wants_chase(Q3Brains& br, const Q3Mind& m);
bool q3_brain_wants_rocket_jump(Q3Brains& br, const Q3Mind& m);
void q3_brain_aim(Q3Brains& br, Q3Mind& m);
void q3_brain_trigger(Q3Brains& br, Q3Mind& m);
Q3BotMoveResult q3_brain_attack_move(Q3Brains& br, Q3Mind& m);
// Walking round what is in the way; with `may_open`, a door or a gate is opened first.
void q3_brain_blocked(Q3Brains& br, Q3Mind& m, Q3BotMoveResult& r, bool may_open);
ge::shooter::Vec3f q3_brain_roam(Q3Brains& br, const Q3Mind& m);
// A held item used when hurt in a fight.
void q3_brain_use_held(Q3Brains& br, Q3Mind& m);

// Doors and buttons (q3_brain_doors.cpp).
// Sets off to open what entity `blocker` (a door, a gate) needs; true when it has an opener on its
// stack for it, now or already.
bool q3_brain_open_for(Q3Brains& br, Q3Mind& m, int32_t blocker);
// Looks along the route to `goal` (when the goal changed, else every six seconds) for a door
// that has to be opened first; true when it set off to open one.
bool q3_brain_foresee_doors(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal);
// Where what opens the door `blocker` is gone to; false when nothing the bot can get to opens it.
bool q3_brain_find_opening(Q3Brains& br, Q3Mind& m, int32_t blocker, Q3BotGoal& at);
// Takes the top opener off the stack (it was opened or given up), its door's areas opened again.
void q3_brain_drop_opener(Q3Brains& br, Q3Mind& m);
void q3_brain_drop_openers(Q3Brains& br, Q3Mind& m);
// Whether the bot map's area `area` has ways out (a bot there is on the routes).
bool q3_brain_area_has_ways(const Q3Brains& br, int32_t area);
// The weapon to shoot a button with (0: none loaded).
int32_t q3_brain_opening_weapon(const Q3Brains& br, const Q3Mind& m);

// What lies in the way (q3_brain_mines.cpp).
// Notes entity `e` seen this thought: an enemy mine is walked round, a body wearing the blast kept.
void q3_brain_see_hazard(Q3Brains& br, Q3Mind& m, const Q3Ent& e);
// After a walking move: shoots a body wearing the blast, or a mine that blocks the way, clear.
// The weapon that sets a mine off, first by the arms' turns (0: none loaded).
int32_t q3_brain_clearing_weapon(const Q3Brains& br, const Q3Mind& m);
void q3_brain_clear_path(Q3Brains& br, Q3Mind& m, Q3BotMoveResult& r);

// Chat (q3_brain_chat.cpp).
// The chat's numbers read from the bot folder's headers; false when they are missing.
bool q3_brain_learn_chat(Q3Brains& br);
// The mind's chat file read by its character; false, with why, when it can't be.
bool q3_brain_chat_seat(Q3Brains& br, Q3Mind& m, std::string& why);
// Makes the mind's line for `cause` when it is the moment and the character wants to; true when
// it has one to say (or, in a team game, chose to keep quiet where it would have spoken).
bool q3_brain_chat(Q3Brains& br, Q3Mind& m, Q3ChatCause cause);
// The line made goes out.
void q3_brain_say(Q3Brains& br, Q3Mind& m);
// Seconds a mind stands typing a line.
float q3_brain_chat_seconds();
// What the mind heard read; true when it stands to answer.
bool q3_brain_read_heard(Q3Brains& br, Q3Mind& m);
// A player's name as bots speak it: lower case letters, digits and underscores, without a clan
// tag in brackets or a leading "Mr".
std::string q3_brain_easy_name(std::string_view name);
// Player `n`'s name as shown (colours taken out), and as bots speak it.
std::string q3_brain_shown_name(const Q3Brains& br, int32_t n);
std::string q3_brain_spoken_name(const Q3Brains& br, int32_t n);
// The player whose shown name is `name`, case ignored (-1: nobody).
int32_t q3_brain_client_named(const Q3Brains& br, std::string_view name);
// Whether player `n` is in the game and not watching.
bool q3_brain_in_game(const Q3Brains& br, int32_t n);
// The synonyms' context the mind reads and speaks in (a flag game adds its team's words).
uint32_t q3_brain_synonyms(const Q3Brains& br, const Q3Mind& m);
// A line of `kind` from the character's chat said at once, to `to` (kQ3SayTell) or the team or
// everyone, with `words` for its variables; to itself, it only hears it. False when the chat
// file has no such line.
bool q3_brain_say_now(Q3Brains& br, Q3Mind& m, std::string_view kind,
                      const std::vector<std::string>& words, int32_t say_to, int32_t to = -1);

// Team play (q3_brain_team.cpp): the leader, its orders, the orders heard.
// The team chat's numbers read from the bot folder's headers; false when they are missing.
bool q3_brain_learn_team(Q3Brains& br);
// A tidied line heard (synonyms put back) taken as an order or news of the team; true when it
// was one.
bool q3_brain_obey(Q3Brains& br, Q3Mind& m, const std::string& line);
// The team's leader found or taken up, and the leader's orders given when they are owed.
void q3_brain_team(Q3Brains& br, Q3Mind& m);
// A call to everyone of a flag taken, returned or captured (`Q3TeamCall`).
void q3_brain_flag_call(Q3Brains& br, Q3Mind& m, int32_t call);
// Whether the game is a team game, a capture-the-flag game.
bool q3_brain_team_game(const Q3Brains& br);
bool q3_brain_flag_game(const Q3Brains& br);
// The mind's team (red or blue: 0 or 1; -1 in no team).
int32_t q3_brain_side(const Q3Brains& br, const Q3Mind& m);
// The flag of side `side` at its base, as a goal; false when the map has none.
bool q3_brain_flag_goal(const Q3Brains& br, int32_t side, Q3BotGoal& goal);
// Who does what in a flag game, an order each (q3_brain_plans.cpp): by whether each flag is away
// from its base, how many the team is and how bold its leader is; `mates` come nearest their base
// first, the carrier among them (-1: none known). A mate given two orders keeps the later.
// Team Arena's add attacking the enemy's base, gathering cubes and getting the one flag back.
enum class Q3FlagRole : uint8_t { defend, take, escort, attack, harvest, give_back };
std::vector<std::pair<int32_t, Q3FlagRole>> q3_brain_flag_plan(const std::vector<int32_t>& mates,
                                                               int32_t carrier, bool own_away,
                                                               bool enemy_away, bool bold);
// The same for Team Arena's games (`game_type`), by the one flag as the leader knows it
// (`neutral_flag`, as Q3Mind keeps it).
std::vector<std::pair<int32_t, Q3FlagRole>> q3_brain_arena_plan(const std::vector<int32_t>& mates,
                                                                int32_t carrier, int32_t game_type,
                                                                int32_t neutral_flag, bool bold);
// The routing time from where the mind stands to `area` (0: no route).
int32_t q3_brain_travel_time(Q3Brains& br, const Q3Mind& m, int32_t area);

// Team tasks (q3_brain_tasks.cpp).
// What the long goal is under the team task.
enum class Q3TaskGoal : uint8_t { go, stay, items };
// The goal of the mind's team task (`retreat`: while running off a fight): to `goal`, staying
// where it is, or the items' goal as usual.
Q3TaskGoal q3_brain_task_goal(Q3Brains& br, Q3Mind& m, bool retreat, Q3BotGoal& goal);
// Patrolling (q3_brain_patrol.cpp): the stop walked to, the next once there; done when the time
// is up.
Q3TaskGoal q3_brain_patrol_goal(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal);
// Leading a mate the way, beside the task: true when it goes back for him (`out` go, `goal` his
// spot) or waits for him (`out` stay); false lets the task choose.
bool q3_brain_lead(Q3Brains& br, Q3Mind& m, Q3TaskGoal& out, Q3BotGoal& goal);
// A flag game's own choices: the flag carried home, a carrier followed, the flag taken or the
// base defended; while running off a fight only the first.
void q3_brain_team_goals(Q3Brains& br, Q3Mind& m, bool retreat);
// Team Arena's team games (q3_brain_arena.cpp): one flag, the obelisks, the cubes.
// Whether the game is one of them (each needs its own goals).
bool q3_brain_arena_game(const Q3Brains& br);
// Their own choices, as q3_brain_team_goals makes the flag game's.
void q3_brain_arena_goals(Q3Brains& br, Q3Mind& m, bool retreat);
// The goal of a task in them (`items` when the task is not one of theirs).
Q3TaskGoal q3_brain_arena_task_goal(Q3Brains& br, Q3Mind& m, Q3BotGoal& goal);
// Whether the mind carries the one flag, cubes; whether entity `e`'s player carries cubes.
bool q3_brain_carrying_one_flag(const Q3Brains& br, const Q3Mind& m);
bool q3_brain_carrying_cubes(const Q3Brains& br, const Q3Mind& m);
bool q3_brain_carries_cubes(const Q3Brains& br, const Q3BotEntity& e);
// The obelisk game's enemy obelisk, when it is in sight: its entity (-1: none).
int32_t q3_brain_obelisk_in_sight(Q3Brains& br, const Q3Mind& m);
// The obelisk entity `n` is down, waiting to stand again (false for anything else).
bool q3_brain_obelisk_down(const Q3Brains& br, int32_t n);
// The base a side's team holds: its flag, or its obelisk in the obelisk games.
bool q3_brain_base_goal(const Q3Brains& br, int32_t side, Q3BotGoal& goal);
// The team mate (or the mind itself) carrying the one flag (-1: none known).
int32_t q3_brain_one_flag_carrier(const Q3Brains& br, const Q3Mind& m);

// Team Arena's voice (q3_brain_voice.cpp): whether the bots speak and hear voice lines (Team
// Arena's bots in a team game); a voice line by its id to one player or the team (`to` -1), as
// sound only or with its words; the voice that goes with a chat line it says; a voice line heard
// ("<sound only> <speaker> <colour> <id>"); the wish to attack or defend when it takes up a held
// item or a persistent power.
bool q3_brain_voices(const Q3Brains& br);
// Team Arena's detours (q3_brain_detours.cpp): a spot picked before the enemy's base as a task
// toward it starts; dropped when a capture-the-flag carrier took the flag away from the enemy's
// base; the task's goal turned to the spot while it is not reached yet.
void q3_brain_pick_detour(Q3Brains& br, Q3Mind& m);
void q3_brain_skip_detour_unless_at_base(Q3Brains& br, Q3Mind& m);
Q3TaskGoal q3_brain_detour(Q3Brains& br, Q3Mind& m, Q3TaskGoal toward, Q3BotGoal& goal);
void q3_brain_voice(Q3Brains& br, const Q3Mind& m, int32_t to, std::string_view id, bool only);
void q3_brain_voice_line(Q3Brains& br, const Q3Mind& m, std::string_view kind, int32_t say_to,
                         int32_t to);
void q3_brain_hear_voice(Q3Brains& br, Q3Mind& m, std::string_view heard);
void q3_brain_power_wish(Q3Brains& br, Q3Mind& m);
// Whether the game has what an order of `task` needs (its flags, its obelisks); a bot told to do
// what the game cannot hold takes no notice.
bool q3_brain_order_fits(const Q3Brains& br, Q3Task task);
// A team game's blast or shield set off in a fight when what it sees calls for it: the blast by an
// enemy carrier near and no own carrier near, or the enemy's obelisk near in sight; the shield
// near the enemy's flag or obelisk in sight. True when the bot pressed use.
bool q3_brain_set_off_held(Q3Brains& br, Q3Mind& m);
// Whether entity `n` is an obelisk the obelisk game has the mind attack.
bool q3_brain_is_obelisk(const Q3Brains& br, int32_t n);
// A call to everyone of the one flag taken, returned or captured; and a player who died holding
// it (`target`).
void q3_brain_one_flag_call(Q3Brains& br, Q3Mind& m, int32_t call);
void q3_brain_one_flag_died(Q3Brains& br, Q3Mind& m, int32_t target);
// It may go and camp at a near camp spot; true when it set off.
bool q3_brain_wants_camp(Q3Brains& br, Q3Mind& m);
// Whether the mind carries a flag, whether entity `e`'s player does.
bool q3_brain_carrying_flag(const Q3Mind& m);
bool q3_brain_carries_flag(const Q3BotEntity& e);
// A task of its own choosing (an order moments ago refused with a shake of the head); a team
// mate in sight kept near.
void q3_brain_own_task(Q3Brains& br, Q3Mind& m, Q3Task task, float seconds);
void q3_brain_keep_near(Q3Brains& br, Q3Mind& m, int32_t mate);
// The line for what it is doing now ("roaming", "defending" and the rest) and its word.
void q3_brain_task_line(Q3Brains& br, Q3Mind& m, std::string& kind, std::string& word);
// Its line for `bot_report` (q3_brain_report.cpp): `l\<L when it leads>\c\<carried>\a\<task>`.
std::string q3_brain_report_line(Q3Brains& br, const Q3Mind& m);

// The view turned toward its ideal for `seconds`: over-reacting, or gliding with `bot_challenge`.
void q3_brain_turn_view(Q3Brains& br, Q3Mind& m, float seconds);
// One event the mind saw (its number, the entity state that carried it): a death, a flag's call, a
// sound heard everywhere or on its own body, a teleport's arrival.
void q3_brain_read_event(Q3Brains& br, Q3Mind& m, int32_t event, const gc::Q3EntityState& s);
// A task begun by an order of `asker` (remembered when `remember`), or of its own choosing.
void q3_brain_set_task(Q3Brains& br, Q3Mind& m, Q3Task task, int32_t asker, bool ordered,
                       float seconds);
// The last ordered task taken up again; false when there is none.
bool q3_brain_last_order(Q3Brains& br, Q3Mind& m);
// Whether the mind has reached `goal` (an item seen gone counts).
bool q3_brain_reached(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal);
// The view turned along `dir`.
void q3_brain_look_along(Q3Mind& m, ge::shooter::Vec3f dir);
// Off after the near goal on top of its stack for `seconds`, from seeking.
void q3_brain_seek_near(Q3Brains& br, Q3Mind& m, float seconds);

// The place (q3_brain_place.cpp).
// A map's own rules for its bots: whether they never ride its bobbing platforms, and whether
// they set off its crusher while an enemy stands under it.
struct Q3MapScript {
  std::string_view map;
  bool no_bobbing = false, crusher = false;
};
// A player near a crusher: where it stands, and whether it is a team mate.
struct Q3Body {
  ge::shooter::Vec3f origin;
  bool mate = false;
};
// The rules of `map` (any case; null: none).
const Q3MapScript* q3_map_script(std::string_view map);
// Whether a bot at `self` shoots the crusher's button: an enemy under it and no team mate.
bool q3_map_crusher_wanted(const Q3Crusher& c, ge::shooter::Vec3f self,
                           std::span<const Q3Body> others);
// The map's rules for this thought: the ways it may travel, the crusher's button shot.
void q3_brain_map_script(Q3Brains& br, Q3Mind& m);
// Six seconds without air: the water's surface (or a near item out of the water) pushed as its
// goal, over `keep`, at most `range` hundredths of a second away; true when it did.
bool q3_brain_go_for_air(Q3Brains& br, Q3Mind& m, const Q3BotGoal* keep, float range);
// Whether it breathed within the last second.
bool q3_brain_got_air(const Q3Brains& br, const Q3Mind& m);
// Whether a door resting in `lo`..`hi` is shaped as a trap floor (thin, broad) and `sprung` by
// something else (named by a button or a trigger, or shot); one that opens on its own when
// someone comes near is no floor at all. The pit under it is the caller's to look for.
bool q3_trap_shape(ge::shooter::Vec3f lo, ge::shooter::Vec3f hi, bool sprung);
// Once a library frame: the areas on each trap floor shut while its door is away from where it
// rests or anyone alive is within a short walk of a button that opens it (inside its cage or on
// the stairs up to it), open again once neither holds.
void q3_brain_watch_traps(Q3Brains& br);
// Around a bot's thought (`own` true before, false after): a trap floor shut only because this
// bot itself is near its button is open to it, so a bot in the cage is not shut in.
void q3_brain_traps_for(Q3Brains& br, int32_t client, bool own);
// Every trap floor's areas opened again and the traps forgotten (before a map starts afresh).
void q3_brain_drop_traps(Q3Brains& br);

}  // namespace shooters_edge::server
