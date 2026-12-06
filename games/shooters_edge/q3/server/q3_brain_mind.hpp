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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"
#include "shooters_edge/q3/server/q3_bot_chat.hpp"
#include "shooters_edge/q3/server/q3_brain.hpp"
#include "shooters_edge/q3/server/q3_mod_bots.hpp"

namespace shooters_edge::server {

struct Q3Game;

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

struct Q3Mind {
  int32_t client = 0;
  int32_t character = 0;
  float skill = 0;
  Q3BotGoalState goals;
  Q3BotMoveState move;
  Q3BotWeaponState weapons;
  std::vector<int32_t> inventory;
  gc::Q3PlayerState ps{};
  Q3Mood mood = Q3Mood::none;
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
  bool view_known = false;
  int32_t weapon = 0;  // the weapon it wants in hand
  int32_t bits = 0;
  int32_t allowed = 0;       // the ways it may travel this thought
  bool held_attack = false;  // its last command attacked (a respawn press is not repeated on it)
  float entered_at = 0;
  // The clocks of its goals and moods.
  float long_until = 0, near_until = 0, check_at = 0, chase_from = 0, stand_until = 0,
        respawn_at = 0;
  bool respawn_pressed = false;
  // Its enemy.
  int32_t enemy = -1;
  float enemy_seen_at = 0, enemy_dead_at = 0, enemy_visible_at = 0, enemy_sampled_at = 0;
  bool enemy_suicide = false;
  ge::shooter::Vec3f enemy_last, enemy_velocity, enemy_sampled, aim_at;
  int32_t enemy_last_area = 0;
  // Its fighting.
  float strafe_for = 0, crouch_until = 0, jump_until = 0, chase_attack_until = 0;
  float throttle_wait_until = 0, throttle_shoot_until = 0, weapon_changed_at = 0;
  float teleported_at = 0, unblocked_at = 0, air_at = 0, killed_enemy_at = 0;
  int32_t last_flags = 0;
  int32_t killed = -1;  // the last player it killed
  int32_t health_seen = 0, health_last_thought = 0, hits_last_thought = 0;
  std::vector<int32_t> events_seen;  // per entity: the event time last read
  // The ways it is opening, the last on top, and those it went for lately (entity, given up).
  std::vector<Q3Opener> openers;
  std::vector<std::pair<int32_t, float>> opened;
  int32_t foreseen_goal_area = 0;  // the goal its route was last looked along for doors
  float foreseen_at = -100;
  // Its chat: its own lines and what it hears; when it last spoke, joined, began typing a line
  // while dead, and next looks for an enemy while it stands; where its line goes; what it knows
  // of its last death and kill.
  Q3BotChatState chat;
  float chatted_at = 0, joined_at = 0, dead_typing_at = 0, stand_look_at = 0;
  int32_t say_to = kQ3SayAll;
  bool greeted = false;  // its joining was spoken for, or the moment let pass
  int32_t killed_by = -1, death_means = 0, kill_means = 0;
  bool own_death = false;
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

struct Q3Brains {
  Q3ModBots lib;
  Q3Game* game = nullptr;  // the match, as of the last call
  bool lent = false, broken = false;
  uint32_t map_start = 0;  // the server's map start the bot map was read for (0: none yet)
  bool map_ok = false;
  int32_t frame_ms = -1;    // the level time the last frame began at
  int32_t lib_left_ms = 0;  // until the library's next frame
  float items_at = 0;       // the level items next looked at
  float teleport_at = -10;  // someone came out of a teleporter then, there
  ge::shooter::Vec3f teleport_spot;
  bool rocket_jumps = true;                 // bot_rocketjump
  bool no_chat = false, fast_chat = false;  // bot_nochat, bot_fastchat
  Q3BrainArms arms = q3_brain_arms();
  std::vector<Q3ArmKnown> known;  // by weapon number
  // Inventory slots the item list does not name, from the bot folder's inventory header.
  int32_t health_slot = -1, armor_slot = -1, enemy_far_slot = -1, enemy_up_slot = -1,
          suit_slot = -1, keen_power_slot = -1;
  std::vector<int32_t> held_slots;  // by `arms.held`
  std::vector<int32_t> busy_slots;  // by `arms.busy_powers`
  // The chat's numbers from the bot folder's headers: the synonyms' context for a line, the reply
  // context, the match templates' context of a chat line and their team subtype, the variables
  // holding the speaker's name and the message.
  uint32_t chat_context = 0, reply_context = 0, reply_match = 0;
  int32_t team_subtype = 0, speaker_variable = 0, message_variable = 0;
  bool chat_known = false;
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
// Takes the top opener off the stack (it was opened or given up), its door's areas opened again.
void q3_brain_drop_opener(Q3Brains& br, Q3Mind& m);
void q3_brain_drop_openers(Q3Brains& br, Q3Mind& m);
// Whether the bot map's area `area` has ways out (a bot there is on the routes).
bool q3_brain_area_has_ways(const Q3Brains& br, int32_t area);
// The weapon to shoot a button with (0: none loaded).
int32_t q3_brain_opening_weapon(const Q3Brains& br, const Q3Mind& m);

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

}  // namespace shooters_edge::server
