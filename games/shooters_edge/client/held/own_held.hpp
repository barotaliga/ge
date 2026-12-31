// OUR OWN WEAPONS IN THE PLAYER'S HANDS (`cr_items se`): Shooter's Edge's eight built
// weapons (view/weapons.hpp) held where Quake's or QuakeWorld's own eight would be, with their
// reload, their fires and their spent cases. The floor's and the other players' are
// classic/own_weapons.hpp's, by the same choice (`Picture::own_things`), so a world never mixes
// the two.
//
// - WHEN: a classic game's rules playing with our things (profiles/own_remix.hpp), a mission pack's
//   too. Which one of ours stands in which weapon's place: classic/own_arsenal.hpp's kOwnInQ2,
//   kOwnInQ3, kOwnInRtcw and the packs' beside them; Quake's eight are the first eight looks.
// - A MISSION PACK'S GUNS: Quake II's set has a place for each; one its files lack keeps the
//   game's (never held). Quake's packs reuse ours of the eight where they can (`own_pack_place`):
//   a model is then in the set once, whichever of the two guns is held. Quake III Arena's: one for
//   each of its nine, and Team Arena's three after them when it is played.
// - THE GRAPPLE (`OwnHeld::grapple`): in Quake II's set where its capture the flag has it, in
//   another game's after the rest while the match has one (`cr_grapple`), shown while the player's
//   hook is out (held_hook.hpp).
// - BOTH SETS ARE KEPT: a world is made with one of them (`held_for_world`) and drawn until the
//   next one is ready, so the hand follows the world drawn (`holds_own`), not the choice.
//
// ge:summary Our own held weapons in a classic game's places, and which set the world drawn holds
// ge:keywords own-held held_for_world holds_own cr_items forge view-models hand-set
// ge:skill classic held-weapons
// ge:test tests/shooters_edge_own_held_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client {

struct OwnHeld {
  std::vector<ge::viewmodel::HeldModel> models;  // empty until first asked for
  HeldFire fire;
  bool tried = false;  // read once, found or not
  std::string of;      // the game it was read for, by its rules' id
  // Its looks, a place each (view::Hand::looks); null where the place keeps the game's.
  std::vector<const view::WeaponLook*> looks;
  int grapple = -1;   // our grapple's place, where the match has one (-1: none)
  uint32_t ours = 0;  // some of `models` alone are ours, a bit each; the rest the game's (0: all)
};

// The one of ours in each of `game`'s weapons' places (its rules' id), in their order: a mission
// pack's too where `held`, the game's own set, has them, null for a place that has none. `packs`:
// Quake III Arena's, whose window has no set of the game's to ask, plays Team Arena. `grapple`: the
// match has one, whatever is held.
std::vector<const view::WeaponLook*> own_looks(std::string_view game,
                                               std::span<const ge::viewmodel::HeldModel> held = {},
                                               bool packs = false, bool grapple = false);

// True when ours take the place of `game`'s `held` set; `own`: its rules play with our things.
bool own_held_asked(bool own, const GameAdapter& game,
                    std::span<const ge::viewmodel::HeldModel> held);

// The set a world made now holds: ours (read from the first of `dirs` that has it, once), or
// `held`, the game's. `packs`: a mission pack is played (content/files.hpp).
std::span<const ge::viewmodel::HeldModel> held_for_world(
    OwnHeld& kept, bool own, const GameAdapter& game, std::span<const std::string> dirs,
    std::span<const ge::viewmodel::HeldModel> held, bool packs = false, bool grapple = false);

// `world` was made with ours.
bool holds_own(const OwnHeld& own, const WorldDraw& world);

// THE GUNS A GAME DRAWS ITSELF, AS GLASS (GameAdapter::glass_guns: Quake III Arena's): a world
// whose hand has no set holds them, so the one in an unseen player's hands can be drawn as the
// engine's glass (held_cloak.hpp) in its place. They are never the hand's: `holds_own` is false for
// them.
struct GlassGuns {
  std::vector<ge::viewmodel::HeldModel> models;  // by the game's weapon number
  uint32_t guns = 0;                             // a bit each the files hold
  bool tried = false;
  std::string of;  // the game they were read for, by its rules' id
};

// The set a world made now in the modern look holds, `held` empty: the game's guns, read once.
std::span<const ge::viewmodel::HeldModel> glass_for_world(GlassGuns& kept, const GameAdapter& game,
                                                          const SearchPath& files);

// The guns the frame draws as glass (FxFrame::glass_guns): those `world` was made with, while
// `hand` is any of the way to glass; 0 with no hand in the view.
uint32_t glass_guns_now(const GlassGuns& kept, const WorldDraw* world, const view::HandFrame* hand);

// The game's set was read again: a set mixed from it is made again for the next world.
inline void held_read_again(OwnHeld& own) {
  if (own.ours != 0) own.tried = false;
}

}  // namespace shooters_edge::client
