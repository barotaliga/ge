// Quake II's levels kept and games saved, the parts their files share: the chunk tags and
// versions, the records and the calls one file makes into another. Not part of the public API
// (q2_save.hpp).
//
// ge:summary Quake II's saves: the tags and cross-file calls of q2_save*.cpp
// ge:keywords q2_save save-helpers
// ge:skill shooter save
// ge:test tests/shooters_edge_q2_save_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_save.hpp"

#include <algorithm>
#include <utility>

#include "bsp/map.hpp"
#include "save/file.hpp"
#include "save/io.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {
namespace gc = ge::classic;

namespace detail::q2_save {
namespace save = ge::save;

constexpr uint32_t kGame = save::tag("SQGM");
constexpr uint32_t kLevel = save::tag("SQLV");
constexpr uint32_t kPlayers = save::tag("SQPL");
constexpr uint16_t kChunkVersion = 22;  // 2: a monster's duck; 3: a coop weapon taken; 4: a
                                        // dropped silencer's shots; 5: a corpse's box; 6: a
                                        // monster's liquid; 7: the trail, a monster's hunt and
                                        // calls; 8: a soldier's run-and-shoot and head shot; 9:
                                        // coop power cubes, the Makron's torso; 10: a weapon
                                        // dropped bare; 11: the gun's lag, a lost
                                        // combat point; 12: the item and ammo tables by length
                                        // (a pack's rows), dual fire, the trap's think; 13:
                                        // Ground Zero's mines, tesla and disruptor stages,
                                        // double damage, the IR goggles, the chainfist's swing; 14:
                                        // Ground Zero's disguise, a monster's anger target;
                                        // 15: the rest of a monster's mind (the packs' kinds,
                                        // Ground Zero's AI and bosses, hint paths, its pose's
                                        // footstep and shown frame), a player's time budget,
                                        // noise and shots' marks monsters read, his hand's throw;
                                        // 16: the weapon carried to the next level;
                                        // 17: a dead monster not lying yet;
                                        // 18: a spawner's item not set down yet;
                                        // 19: the monsters another game lends;
                                        // 20: one of Quake's knocked down;
                                        // 21: one as hard as another (`match_harm`);
                                        // 22: what a ghoul is still given back
constexpr const char* kSaveGameName = "shooters_edge_q2";  // the file's game (Meta::game)
constexpr uint32_t kSaveVersion = 1;
constexpr int kSettleFrames = 2;   // a map's frames before the kept state is read over it
constexpr int kAloneFrames = 100;  // a level entered again runs 10 s before the players come in
constexpr double kLoadMenuAfter = 1.0;  // s after dying a button asks for the load menu

inline bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }
inline bool coop(const Q2Server& s) { return !deathmatch(s) && s.cvars.find("coop")->on(); }

// A slot as the game knows it between levels: who is in it and what he carries.
struct SlotRecord {
  bool active = false, spectator = false, bot = false;
  int userid = 0;
  std::vector<std::pair<std::string, std::string>> userinfo;
  bool carried = false;
  SqBody carry;
  int help_seen = 0, help_unread = 0;
};

// SQGM: the game across its levels.
struct GameRecord {
  std::string map;
  bool autosave = false;
  std::vector<std::pair<std::string, std::string>> settings;  // every cvar off its default
  std::string help[2];
  int help_changed = 0;
  std::string spawn_name;
  uint32_t cross_bits = 0;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> kept;
  ge::core::Rng rng;
  int next_userid = 1;
  SlotRecord slots[sh::kMaxClients];
};

GameRecord record_of(const Q2Server& s, bool autosave);
std::vector<uint8_t> level_bytes(const Q2Server& s);
std::string title_of(const Q2Server& s);
bool write_save(const Q2Server& s, std::vector<uint8_t>& out, std::string& error,
                int64_t saved_unix, bool autosave);
bool read_level(Q2Server& s, const std::vector<uint8_t>& bytes, std::string& error);
void ask_load_menu(Q2Server& s, int slot);
bool open_save(save::FileReader& f, std::span<const uint8_t> bytes, std::string_view name,
               std::string& error);
bool reopen(const Q2Server& s, save::FileReader& f, GameRecord& g, std::string& error);

// The walks q2_save.cpp instantiates for the save's Writer and its Reader.
template <class Io>
void level(Io& io, Q2Server& s);
template <class Io>
void players(Io& io, Q2Server& s);
template <class Io>
void game(Io& io, GameRecord& g);

}  // namespace detail::q2_save

}  // namespace shooters_edge::server
