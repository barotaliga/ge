// THE BOT LIBRARY AS A HOSTED GAME MODULE CALLS IT: the module's bot brain (its own code, in the
// module) asks the library for its map, its moves, its goals, its weapons and its words, call by
// call by the library's own call numbers (200 to 599 less the server's own few; a game whose
// modules number them otherwise points its numbers at these in its host), and the library answers
// from the pieces this folder rebuilds (the bot map, the moving, characters, weights, goals,
// weapons, chat), each record in the module's memory read and written in the module's layout.
//
// - **Setup and settings**: the library's named settings start from the shipped ones; the module
//   sets them as text and reads them back. Setup reads the item list, the weapon list and the
//   shared chat files from the bot folder (`botfiles/`); a file that cannot be read fails setup
//   with the library's error number and the reason printed.
// - **The map**: `maps/<name>.aas` read when the module loads its map, the map's own entity text
//   kept for its keys (entity 0, the world, is never handed out), the brush models' boxes and
//   kinds from the match's world, the level's items, places and camp spots. The map counts as
//   ready from the next frame the module starts. Without a bot map every area call answers none.
// - **Entities**: the module hands each entity over every frame (or takes it out); the library
//   links them into areas and answers what it knows of one (whether it was handed over this
//   frame, when, where it stood before).
// - **Slots**: characters, goal, move, weapon and chat states are numbered 1 to 64; a call on a
//   number that holds none does nothing (and answers 0).
// - **The hands**: a bot's actions, move and view for the frame, read back as the bot's input;
//   its words and item uses go to the game as its own console command, at once.
// - **Script sources**: a module may read a file with the library's script reader, a token at a
//   time (strings without their quotes; a number's kind and value; a mark's kind left 0).
// - Left out, answering nothing: breeding characters (the parents' pick answers none), saving
//   item weights to a file, the debug dumps of avoid goals and the goal stack (printed instead),
//   the library's test call.
//
// ge:summary The bot library for a hosted game module: every library call answered
// ge:keywords botlib bot-library hosted-module qagame trap-calls ai-calls aas-calls ea-calls
// ge:keywords mod_bots_call bot-slots goal-state move-state weapon-state chat-state pc-source
// ge:skill gen3 bots progs
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_detours.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"
#include "gen3/bot_character.hpp"
#include "gen3/bot_chat.hpp"
#include "gen3/bot_goals.hpp"
#include "gen3/bot_move.hpp"
#include "gen3/bot_weapons.hpp"
#include "gen3/bot_weights.hpp"
#include "gen3/botmap_movers.hpp"
#include "gen3/script_reader.hpp"
#include "progs/qvm.hpp"

namespace ge::gen3 {

// The numbers a state slot may take: 1 to this.
inline constexpr int32_t kBotSlots = 64;

struct ModBots {
  // WHAT THE HOST LENDS: the game's files by path, the world's lines and contents through the
  // match's entities, the brush models' boxes, a bot's console command, a printed line.
  std::function<bool(const std::string& path, std::string& bytes)> read;
  // The folder bot maps built from map files are kept in between matches (botmap.hpp; empty:
  // a map with no bot map that fits it is built again at every start).
  std::string keep_folder;
  // What a blast jump aims for in a bot map built here, and its reach (the game's own;
  // botmap_movers.hpp).
  BlastGear gear;
  AasWorld world;
  AasEntityClip clip = nullptr;  // one entity's model, for the bot map's lines
  void* clip_world = nullptr;
  std::function<bool(int32_t model, sh::Vec3f& mins, sh::Vec3f& maxs)> model_box;
  std::function<void(int32_t client, const std::string& line)> command;
  std::function<void(const std::string& line)> print;
  std::string entities;  // the map's own entity text

  // THE LIBRARY.
  BotSettings settings = bot_settings();
  bool set_up = false, loaded = false, ready = false;
  std::unique_ptr<Aas> aas = std::make_unique<Aas>();
  std::unique_ptr<BotLib> lib;
  std::vector<ge::brush::Entity> map_entities;
  std::vector<std::string> defines;  // global defines, every script read after them sees them
  BotCharacters characters;
  BotWeightBook weights;
  BotItems items;
  BotWeaponList weapons;
  BotChatBook chat;
  std::vector<std::optional<BotGoalState>> goals =
      std::vector<std::optional<BotGoalState>>(kBotSlots + 1);
  std::vector<std::optional<BotMoveState>> moves =
      std::vector<std::optional<BotMoveState>>(kBotSlots + 1);
  std::vector<std::optional<BotWeaponState>> weapon_states =
      std::vector<std::optional<BotWeaponState>>(kBotSlots + 1);
  std::vector<std::optional<BotChatState>> chats =
      std::vector<std::optional<BotChatState>>(kBotSlots + 1);
  std::vector<std::unique_ptr<ScriptReader>> sources =
      std::vector<std::unique_ptr<ScriptReader>>(kBotSlots + 1);
};

// Whether call `n` is the library's (the server's own bot calls are the host's).
bool mod_bots_takes(int32_t n);
// Whether call `n` traces the world, so the host brings its world up to date first.
bool mod_bots_traces(int32_t n);
// Answers the library's call `a[0]` with its arguments from `vm`'s memory.
int32_t mod_bots_call(ModBots& b, ge::progs::Qvm& vm, const int32_t* a);
// Whether the library is set up and has its map.
inline bool mod_bots_ready(const ModBots& b) { return b.set_up && b.ready; }

// THE SAME LIBRARY FOR A GAME'S OWN RULES (its own brain), step by step as a module's calls take
// it, each answering the library's error number (0: done): set up from the bot folder, a map's
// bot map read, a frame begun at `time` (seconds), entity `n` handed over (null: taken out).
int32_t mod_bots_set_up(ModBots& b);
int32_t mod_bots_load_map(ModBots& b, const std::string& name);
void mod_bots_start_frame(ModBots& b, float time);
int32_t mod_bots_hand_over(ModBots& b, int32_t n, const BotEntityState* s);

}  // namespace ge::gen3
