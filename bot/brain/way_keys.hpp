// The way through's keys (way_through.hpp): Quake's key items and the locks that want them
// beyond a key door, such as Scourge of Armagon's keycard hatch.
//
// ge:summary Quake's keys' item bits and the keycard hatches shut to him until he holds the key
// ge:keywords way_key_hatches key-door keycard trigger_usekey func_rotate_door func_movewall hatch
// ge:keywords silver-key gold-key hip1m2 way_lock_item way_key_bearers trigger_key target_spawner
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp tests/shooterbots_way_keys_test.cpp
#pragma once

#include <string>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

constexpr int kKeySilver = 131072, kKeyGold = 262144;  // Quake's keys' item bits

// Whether the map's keys are Quake's (items, `item_key*`), whose doors open to a touch.
bool way_quake_keys(const std::vector<EntityBlock>& blocks);

// Scourge of Armagon's lock: a `trigger_usekey` that, touched with its key, fires turning doors
// (`func_rotate_door`) that carry the walls (`func_movewall`) closing a hatch round with them.
// Each such wall is shut to him like a key door's (`WayThrough::key_doors`, `locked`, and
// `gates`, the doors barred by the links through them) until he holds the key: hip1m2's
// underwater hatchway was swum into for minutes without the silver keycard. The key is spawnflag
// 16 (silver) or 8 (gold), else the one the lock's message names. Only on maps whose keys are
// Quake's items.
void way_key_hatches(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks,
                     std::vector<int>& gates);

// The thing lying at a Quake key's place `at` (its edict, never a brush): -1 when none does.
int way_key_lying(const BotView& s, ge::shooter::Vec3f at);

// A Quake key carried off from where the map put it (e3m2's silver key goes down into a pit with
// the pillar it stands on, as he walks in) is gone for where it has come to rest: its step's box
// and node moved there. Stood over its old place, he waited ten seconds and more at a time for a
// key 250 units under him.
void way_keys_follow(WayThrough& w, const NavGraph& g, const BotView& s);

// The key Quake II's lock (`trigger_key`) of name `name` wants, by its class (`key_data_cd`):
// empty when no lock answers to it.
std::string way_lock_item(const std::vector<EntityBlock>& blocks, const char* name);

// Whether the key a lock wants is on this map and he has not taken it yet: a key of another door
// in his hand opens nothing here (jail4's card reader).
bool way_key_waits(const WayThrough& w, const std::string& lock);
// Whether he has taken a key of that name on this map.
bool way_key_in_hand(const WayThrough& w, const std::string& lock);

// Monsters and prisoners whose death brings a key into the world (a `target_spawner` of a `key_`):
// each alive goes on `key_monsters`, hunted though a prisoner is no foe, with a step for the key
// that comes (`WayStep::comes`), given its place by `way_keys_follow` once it lies there. jail4's
// pass drops from the prisoner hung up over it, and nothing else opens the way to the last map.
void way_key_bearers(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks);
// Whether `e` is one of `key_monsters`.
bool way_bears(const WayThrough& w, int e);
// The thing lying where one thrown out at `from` has come to rest: its edict, -1 when none does.
int way_key_come(const BotView& s, ge::shooter::Vec3f from);

}  // namespace ge::shooterbots
