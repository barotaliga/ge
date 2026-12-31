// QUAKE III ARENA'S BOTS AS GUESTS IN ANOTHER GAME'S MATCH (classic remix's `cr_bots q3`): the
// game's own bot brain (q3_brain.hpp) plays a seat of a Quake or Quake II match, on that game's
// rules. The brain reads a Quake III Arena match, so a guest keeps one beside the host's: Quake
// III Arena's rules on the host's map, dressed in Quake III Arena's items by role
// (q3_dressed.hpp), its weapons the host game's (`sv_wear`, q3_worn_arms.hpp), never stepped on
// its own; before the bots think each frame the host's match is mirrored into it:
//
// - **The players**: each player in the host's match is let into the guest match in the same
//   slot (and out again); their place, speed, view, footing, health and armour, and their weapons
//   and rounds as the host's arsenal reads them (each in the slot that wears it) are theirs there.
// - **The items**: each item of the guest match is paired, when the host's match is first seen,
//   with the host's entity standing where it stands; it shows while that entity shows.
// - **The movers**: each mover is paired with the host's entity of the same inline model and
//   stands where it stands.
//
// The brain's command is the host's: its move, view and buttons as they are, and the weapon it
// asks for by the host game's number key (the slot's worn weapon's).
//
// ge:summary Quake III Arena's bot brain as a guest in Quake's or Quake II's match: the mirror
// ge:keywords q3 cr-bots guest-bots bot-brain mirror remix other-game-rules q1 q2 shadow-match
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_guest_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

struct Q3Server;
struct Q3ServerOptions;
struct Q3Wear;

struct Q3Guest {
  RulesRunner shadow;  // Quake III Arena's rules on the host's map
  Q3Server* q = nullptr;
  const Q3Wear* wear = nullptr;  // the host game's weapons by slot
  std::string game;              // the host game's id
  bool paired = false;
  // Guest entity and host entity, for each item and mover paired; an item's own contents.
  struct Pair {
    int32_t guest = 0, host = 0;
    int32_t contents = 0;
  };
  std::vector<Pair> items, movers;
  std::array<bool, ge::shooter::kMaxClients> in{};  // host slots let into the guest match
};

// The host's map `name` read whole through `read` ("maps/<name>.bsp"), a map that keeps no brushes
// given its tree's cells as brushes; false with `error` when it does not read.
bool q3_guest_map(const std::function<bool(std::string_view, std::string&)>& read,
                  const std::string& name, ge::shooter::MapSpec& out, std::string& error);

// The guest match for game `game` ("q1", "q2") on `map` (its brushes read whole; its entity text
// the host's), with `opt`'s files (the bot folder, the bot maps' keep). False with `error` when
// the map cannot be played by Quake III Arena's rules.
bool q3_guest_open(Q3Guest& g, const ge::shooter::MapSpec& map, std::string_view game,
                   const Q3ServerOptions& opt, std::string& error);

// The host's match `host` mirrored into the guest's, its players read by `arsenal`.
void q3_guest_mirror(Q3Guest& g, const RulesRunner& host,
                     const ge::shooterbots::BotArsenal& arsenal);

// A brain for the host's player in `slot` (let into the guest match now if not yet), playing
// `character` at `skill`; false with `why` when none can be made (no bot folder, no bot map).
bool q3_guest_seat(Q3Guest& g, int slot, const std::string& character, float skill,
                   std::string& why);
// The brain's command for `slot` in the host's terms; `turned`: the view the host's rules turned
// it to this frame (null: none).
ge::shooter::MoveCmd q3_guest_think(Q3Guest& g, int slot, int msec,
                                    const ge::shooter::Vec3f* turned);
// The brain of `slot` let go.
void q3_guest_leave(Q3Guest& g, int slot);

// The number the host game's rules take for Quake III Arena weapon `weapon` under `wear`, as
// the host's arsenal numbers its weapons (Quake's number keys, Quake II's places in its list; 0:
// none).
int32_t q3_guest_weapon_key(const Q3Wear& wear, int32_t weapon);

}  // namespace shooters_edge::server
