// QUAKE III ARENA'S OWN BOTS ON THE GAME'S OWN RULES: the bot brain players know (its moods,
// goals and aim, the way it walks to an item, fights, chases and runs off), seated by `addbot`,
// `bot_minplayers` and the single-player arenas through the shared seats (bots/bot_module.hpp's
// `brain`), on the same bot library a mod's own bots use (q3_mod_bots.hpp).
//
// - **One library a match**: set up from the bot folder (`botfiles/`) on the first bot, the map's
//   bot map read when a map starts; every bot's mind shares it. Without a bot folder, or without
//   a bot map for the map being played, no mind is made and the shared bots play instead.
// - **A mind a bot**: its character (the roster's file at the skill asked for), its item and
//   weapon weights, its goal, move and weapon states. It thinks every `bot_thinktime` ms (100,
//   at most 200), the bots' thinking spread over that time; between thoughts it only turns.
// - **Its moods** (the nodes it is in): seeking a long goal (an item the weights pick, kept 20
//   seconds), a near one on the way (checked every half second within 150 units), fighting an
//   enemy it sees, chasing one it lost (10 seconds at most), running off to items while it feels
//   too weak to fight, standing to type, waiting to respawn, the intermission and watching.
// - **Its eyes**: an enemy within 900 units plus 4000 by its alertness, in a field of view of 90
//   to 180 degrees by distance (all around when it was hurt or the other is shooting), seen when
//   a line reaches the middle, the feet or the head of its box; fog and water dim it.
// - **Its aim**: the character's accuracy and skill for the weapon in hand; a projectile led by
//   the enemy's speed (skilled bots foresee its move), a splash weapon aimed at the floor by its
//   feet, the view turned at most so fast and overshooting by the character's view factor.
// - **Its trigger**: after its reaction time and a weapon change, in bursts by its fire
//   throttle, only when the enemy is in a narrow cone, the line is clear, no team mate is in the
//   way and a splash would not hurt itself.
// - **What it holds** is read from the rules by the items' class names through the bot folder's
//   item list (a weapon owned counts 1, ammunition its rounds, a power or a held item 1): no
//   game's table is written into the brain, so another game's weapons and items can stand in.
//   How keen each weapon makes it to fight, and which aim traits it reads, are rows by the
//   weapon's name in the bot folder's weapon list (`Q3BrainArms`); so are the held items it uses
//   when hurt and the weapons it shoots a button with.
// - **Doors and buttons**: a door or a gate in its way (met, or foreseen on the route) is opened
//   by the button, the trigger or the shot that opens it, found through the map's targets (by
//   relays and delays too); a door that must be shot is shot. The doors' areas are shut to its
//   routing while it goes, and it gives up after the walk's time plus five seconds.
// - **Chat** (`bot_nochat`, `bot_fastchat`): the character's chat file has lines for joining and
//   leaving, a map's start and end, a kill, a death, being hit, hitting, and now and then nothing
//   in particular; each is said by the character's chance for it, at most every 25 seconds, never
//   with an enemy in sight, in a tournament or a team game, nor alone in the game. It stands for
//   two seconds typing (the talk balloon up), then says it. What other players say it hears, and
//   by its chance to reply it may answer through the reply book.
//
// ge:summary Quake III Arena's own bot brain on the game's own rules, seated by the shared seats
// ge:keywords q3 bot-brain q3-bots own-bots ai-nodes seek-goal battle-fight battle-chase
// ge:keywords battle-retreat bot-aim bot-attack bot-thinktime brain-arms remix-seam
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "shooter/pmove.hpp"

namespace shooters_edge::server {

struct Q3Server;
struct Q3Brains;

// One weapon as the brain weighs it: its name in the bot folder's weapon list, and the class
// names of its item and its ammunition in the item list (no ammunition: always loaded).
struct Q3BrainArm {
  std::string weapon, held, ammo;
  int32_t keen_above = -1;  // rounds over which it makes a bot keen to fight (-1: never)
  float keenness = 0;       // how keen, 0 to 100 (50 and more: it fights and chases)
  int32_t accuracy = -1;    // its own aim traits in the character (-1: the general ones)
  int32_t skill = -1;
  bool line = false;    // hits at once along a line: its aim tightens past 150 units
  bool lobbed = false;  // a skilled bot aims it where an enemy out of sight will show
  bool dodged = false;  // its shots on the floor are walked round
  bool close = false;   // fought from up close only (no keeping distance, fired within 60)
  bool poor = false;    // a bot holding it feels poorly armed
  bool jumps = false;   // a bot with 3 rounds or more may blast-jump with it
  int32_t opens = 0;    // its turn when a button or a door must be shot (0: never; 1 first)
  bool camps = false;   // a bot with 10 rounds or more for it may go and camp
  bool lies = false;    // its shots lie in wait where they land: an enemy's are walked round
  int32_t clears = 0;   // its turn when a shot that lies in the way must be set off (0: never)
  // In chat: the obituary numbers its kills carry, its name in a line (empty: `weapon`), and the
  // ending of the chat file's kinds its kills and deaths have of their own ("rail": `kill_rail`,
  // `death_rail`; empty: none).
  std::vector<int32_t> means;
  std::string said, boast;
};

// A death no weapon deals, in chat: its obituary number and the chat file's kind for the line
// the dead says (and the killer's, when the killer has one); `by_place`: said even when it was
// its own doing (the water, the lava, the fall), else such a death is a suicide's line.
struct Q3BrainFate {
  int32_t means = 0;
  std::string death, kill;
  bool by_place = false;
  bool names_killer = false;  // the line names the killer, not an opponent at random
  std::string said;           // its name where a line names the weapon (empty: none)
};

// An item held to use later, as the brain uses it: in a fight, once its health is below
// `below`; `not_with_flag`: never while it carries a flag.
struct Q3BrainHeld {
  std::string item;
  int32_t below = 0;
  bool not_with_flag = false;
};

struct Q3BrainArms {
  std::vector<Q3BrainArm> arms;
  // The class name of the power that makes a bot keen whatever it holds.
  std::string keen_power;
  std::vector<Q3BrainHeld> held;
  std::vector<Q3BrainFate> fates;
  // The class names of the powers a bot never starts to chat with.
  std::vector<std::string> busy_powers;
  // A capture-the-flag game's flags by their names in the item list, the red team's first.
  std::array<std::string, 2> flags;
  // The one-flag game's flag, and the obelisks of the obelisk games (red, blue, then the middle
  // one cubes rise from), by their names in the item list.
  std::string neutral_flag;
  std::array<std::string, 3> obelisks;
  // The held items a team game's bot sets off by what it sees (its class names): the blast that
  // takes the bot with it, and the shield that holds it still and unhurt.
  std::string blast, shield;
  // Sounds heard everywhere that bring items back: those items (by their names in the item list)
  // no longer passed over, and with `long_goal_again` the long goal chosen afresh.
  struct Comeback {
    std::string sound;
    std::vector<std::string> items;
    bool long_goal_again = false;
  };
  std::vector<Comeback> comebacks;
  // Its own scream falling into a pit, and the held item (class name) used at once to escape it.
  std::string fall_sound, fall_saver;
};

// Quake III Arena's own rows.
Q3BrainArms q3_brain_arms();

// A mind for the bot about to be seated in `slot`: false, with why, when none can be made (no bot
// folder, no bot map for the map, a character that cannot be read).
bool q3_brain_seat(Q3Server& s, int slot, const std::string& character, float skill,
                   std::string& why);
// The command of the bot in `slot` for the next `msec` ms (see bot_module.hpp's `BotBrain`).
ge::shooter::MoveCmd q3_brain_think(Q3Server& s, int slot, int msec,
                                    const ge::shooter::Vec3f* turned);
// The bot in `slot` gone (the match's brains may have gone before it).
void q3_brain_leave(const std::weak_ptr<Q3Brains>& brains, int slot);
// What the rules sent the players since the brains last looked (`Q3Game::out`), heard by the
// bots' minds: chat lines and printed lines go on their consoles.
void q3_brain_hear(Q3Server& s);
// The match's brains (null before the first mind).
std::weak_ptr<Q3Brains> q3_brains_of(const Q3Server& s);
// Whether the game's bot folder could not be read (a set that is not a full game: none at all),
// once a seat has tried.
bool q3_brain_folder_missing(const Q3Server& s);

}  // namespace shooters_edge::server
