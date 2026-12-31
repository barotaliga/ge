// What the team chat's files share (team_chat.cpp, team_chat_codes.cpp): the words, the
// readers of the console's settings and the status, more than one of them calls. Not part of the
// API: team_chat.hpp is.
//
// ge:summary The team chat's internal words and readers shared by its files
// ge:keywords team-chat internal
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#pragma once

#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/chat/team_macros.hpp"
#include "shooters_edge/client/module/game_values.hpp"

#include "console/cfg.hpp"
#include "console/clock_macros.hpp"
#include "shooters_edge/classic/protocol/wire.hpp"
#include "shooters_edge/client/demos/demo.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <tuple>
#include <utility>

namespace shooters_edge::client {

namespace con = ge::console;

namespace detail::team_chat {

// Glyphs of the classic 16x16 font sheet (team-messages facts, porting/).
constexpr char kGoldOpen = 0x10, kGoldClose = 0x11;

// The weapons by their numbers, best first: rockets, lightning, grenades, nails, shotguns, axe.
inline constexpr std::string_view kWeaponOrder = "78654321";

std::string word(const con::Console& c, std::string_view name);

double number(const con::Console& c, std::string_view name);

bool on(const con::Console& c, std::string_view name);

// The weapon's number in a config's lists: 1 the melee weapon .. 8 the beam gun.
int weapon_digit(hud::Weapon w);

// The word setting naming weapon `digit` ("tp_name_rl"), tp_name_none for none.
const char* weapon_name(int digit);

std::string weapon_word(const con::Console& c, int digit);

// A game whose weapons are on its own keys (Quake II's eleven, hud::KeyedWeapons): the word
// setting of the weapon on `key`, and its weapons best first by key.
const char* keyed_name(int key);

constexpr int kKeyedBest[] = {10, 9, 8, 7, 5, 6, 3, 4, 2, 11, 1};

std::string keyed_word(const con::Console& c, const hud::Status& s, int key, bool ammo);

int keyed_best(const hud::Status& s);

int ammo_of_digit(const hud::Status& s, int digit);

bool owns(const hud::Status& s, int digit);

// What the player needs by the `tp_need_*` thresholds (%u); `ammo` names the kind ("" none).
struct Needed {
  bool armour = false, health = false, weapon = false, rl = false;
  std::string ammo;
  bool any() const { return armour || health || weapon || rl || !ammo.empty(); }
};

Needed needed(const con::Console& c, const hud::Status& s);

std::string here(const con::Console& c, const TeamChat& chat);

// A pickup remembered (for 15 seconds).
bool took_fresh(const con::Console& c, const TeamChat& chat);

// What the player points at this frame, worked out on the frame's first look and kept as the
// last thing pointed at.
const Pointed& pointing(const con::Console& c, const TeamChat& chat);

void run_alias(con::Console& c, std::string_view name);

constexpr const char* kTeam = "{&c0b0team&cfff} ";

std::string held_powers(const con::Console& c, const hud::Status& s);

bool any_power(const hud::Status& s);

std::string need(const con::Console& c, const hud::Status& s);

}  // namespace detail::team_chat

}  // namespace shooters_edge::client
