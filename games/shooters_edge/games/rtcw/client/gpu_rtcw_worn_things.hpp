// ANOTHER GAME'S WEAPONS AMONG A LEVEL'S THINGS (`sv_wear`, rtcw_worn_looks.hpp): their models,
// read off that game's packs when the level's files hold them (classic remix opens them under this
// game's), each as this game's own drawing takes them.
//
//   RtcwWornThings worn;
//   worn.read(read);                              // with the level's other things; most find none
//   ThingsRead with = read;  with.pictures = &worn.pictures();   // for what is read beside them
//   for (const RtcwWornThing& t : worn.all()) ...  t.held        // what a figure may hold
//   worn.done();                                  // the pictures are the scene's now
//   if (const RtcwWornThing* t = worn.find(scene.worn, weapon)) ...   // null: the weapon is itself
//   if (const RtcwWornModel* m = worn.item(scene.worn, row)) ...      // null: so is the item
//   if (const RtcwWornFigure* man = worn.figure(picture.all_figures)) ...  // null: his own
//
// - **One surface**: a model of the older families comes as one surface over the whole, its picture
//   in its own palette (or its enhanced copy, or the player's own picture: docs/own-textures.md)
//   and its light smooth over each frame.
// - **In another's hand** a weapon of those families lies with its middle at the hand; every one
//   gets a `tag_flash` at its far end if it has none, where its shots and light leave it.
// - **What a game keeps no model of** (Quake's axe and shotgun in another's hands) has no levels:
//   the weapon that is worn over shows there.
// - **A box of ammunition or health** that is kept as a small level is read as one too.
// - **A picture that flies** (the plasma gun's, Quake II's ball) is a square, `glow_at` turning it
//   to the eye.
// - **Its men** (`cr_player`, rtcw_worn_figure.hpp) are read too, each in his own dress, in red
//   and in blue: Quake's by its shirt's and trousers' colours, the others by the skins their
//   packs hold for a side (Quake II's demo holds none: his own dress stands in).
// - **Its monsters** (`cr_monsters`) are read when the level names their models, and what they send
//   with them.
// - **Its materials** are its own scripts' (`rtcw_worn_materials`), over this game's by name;
//   the scene keeps each under its name, so what another thing is drawn with after finds it there.
//
// ge:summary Other games' weapon models read for this window: in the hand, in hands, in the air
// ge:keywords rtcw classic-remix worn-things rtcwwornthings view-model held-model missile-model
// ge:keywords beam-piece one-surface tag_flash worn-items box-model rtcw_worn_materials
// ge:keywords cr_player worn-figure player-model team-colours
// ge:skill render classic
// ge:test tests/rtcw_worn_things_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "bsp/app/material_scene.hpp"
#include "bsp/material.hpp"
#include "gen3/app/model_meshes.hpp"
#include "gen3/lod_model.hpp"
#include "shooters_edge/client/world/item_motion.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"

namespace shooters_edge::client {

struct RtcwWornModel {
  ge::gen3::LodModel lod;  // no levels: its game has none, or the packs lack it
  ge::gen3::ModelLook look;
  ItemMotion moves;      // as an item: whether it goes round, and its light swells and sinks
  ge::morph::Feet feet;  // a guest's, for his steps
  bool has() const { return !lod.levels.empty(); }
};

struct RtcwWornThing {
  const RtcwWornLook* look = nullptr;
  RtcwWornModel view, missile, piece;
  RtcwWornModel bare;   // `view` without the flash its file parks behind the eye; none: it has none
  RtcwWornModel flash;  // at the muzzle of `view` as it fires, where its game keeps one apart
  ge::classic::RtcwHeldWeapon held;
  RtcwWornModel lies;   // as an item
  RtcwSceneHeld fires;  // what shows as it does, in this game's words
};

struct RtcwWornMan;  // where a figure's files are

class RtcwWornThings {
 public:
  void read(const ThingsRead& r);
  // The read's pictures with those of the worn models among them; good until `done`.
  const ge::bsp::app::PictureSource& pictures() const { return source_; }
  void done();
  bool empty() const { return things_.empty(); }
  const std::deque<RtcwWornThing>& all() const { return things_; }
  // What lies in the place of this game's item `row`; null: that item itself.
  const RtcwWornModel* item(const ge::classic::RtcwWorn* worn, int32_t row) const;
  // What `weapon` of the release's own numbers is drawn as; null when nothing is worn over it or
  // the packs open hold nothing of the game worn.
  const RtcwWornThing* find(const ge::classic::RtcwWorn* worn, int32_t weapon) const;
  const std::deque<RtcwWornFigure>& figures() const { return figures_; }
  // An older game's monster and what it sends (defs/rtcw_worn_casts.hpp), for those whose model is
  // among the level's `models`; null: not read, or the packs lack it.
  const RtcwWornModel* guest(int32_t guest) const;
  const RtcwWornModel* guest_shot(int32_t damage_flags) const;
  const RtcwWornModel* guest_strand(int32_t guest) const;  // what its lightning is laid of
  // One of the pieces it is blown into, by its place among the row's.
  const RtcwWornModel* guest_piece(int32_t guest, int32_t piece) const;
  const std::map<std::pair<std::string, int>, RtcwWornModel>& guests() const { return guests_; }
  // Quake II's hook or tech (rtcw_flag_things.hpp) the level numbers `model`; null: another thing.
  const RtcwWornModel* flag_thing(int32_t model) const;
  const std::map<int32_t, RtcwWornModel>& flag_things() const { return flag_things_; }
  // The figure of that folder's name (`q1`, `male`, `sarge`); null when it was not read.
  const RtcwWornFigure* figure(std::string_view folder) const;

 private:
  void read_whole(const ThingsRead& r, const RtcwWornMan& man);
  void read_parts(const ThingsRead& r, const RtcwWornMan& man);
  void read_model(const ThingsRead& r, const std::string& name, RtcwWornModel& out, int skin = 0);
  void read_guests(const ThingsRead& r);
  void read_flag_things(const ThingsRead& r);
  void read_items(const ThingsRead& r, std::string_view id);
  void read_joined(const ThingsRead& r, const std::string& name, RtcwWornModel& out);
  void read_glow(const ThingsRead& r, const std::string& name, RtcwWornModel& out);
  void take(const ThingsRead& r, ge::morph::Model&& m, const std::string& name,
            ge::assets::Image&& picture, RtcwWornModel& out);

  std::deque<RtcwWornFigure> figures_;
  std::deque<RtcwWornThing> things_;  // stands still: what is drawn keeps their addresses
  std::map<std::pair<std::string, int>, RtcwWornModel> items_;     // by file and skin
  std::map<std::pair<std::string, int>, RtcwWornModel> guests_;    // so too
  std::map<int32_t, RtcwWornModel> flag_things_;                   // by the level's number
  std::map<std::string, ge::assets::Image, std::less<>> painted_;  // by material's key
  ge::bsp::app::PictureSource source_;
  ge::bsp::app::PictureSource theirs_;  // where a name is both games', the worn one's
};

// `m` without its own flash: glowing triangles behind the eye while it rests and ahead of it as it
// fires. False: it has none.
bool rtcw_worn_bare(ge::morph::Model& m);

// The materials worn things are drawn with: those of the scripts of the game under this one, then
// `book`'s. The two games name some scripts and some materials alike, and this one's of those are
// often left over: their pictures are in none of its packs.
ge::bsp::MaterialBook rtcw_worn_materials(const SearchPath& files,
                                          const ge::bsp::MaterialBook& book);

// This game's things under another game's rules: its campaign's scripts, then `book`'s. Its packs
// for matches lie over the campaign's there and name some materials again, by pictures no pack has.
ge::bsp::MaterialBook rtcw_campaign_materials(const SearchPath& files,
                                              const ge::bsp::MaterialBook& book);

// `m` made ready for a hand: its middle at the hand when `centred`, a `tag_flash` at its far end
// when it has none.
void rtcw_worn_grip(ge::morph::Model& m, bool centred);
// The picture `which` of the model `name`: the player's own where he has one (`own` says so: it is
// then no picture the enhanced copies were made of), else the one inside it through its game's
// palette, or the file it names.
bool rtcw_worn_picture(const SearchPath& files, std::string_view name, const ge::morph::Model& m,
                       ge::assets::Image& out, size_t which = 0, bool* own = nullptr);
// A sprite's picture, open where it holds its palette's last colour.
std::optional<ge::assets::Image> rtcw_worn_clear_picture(const SearchPath& files,
                                                         const std::string& name);
// Quake keeps a picture whose sides are no power of two at the next one up, each texel the nearest
// (Quake II at the one below, as the scene does on its own).
void rtcw_worn_powers(ge::assets::Image& picture);
// The model material `name` over the picture of that name, kept in its own detail: these pictures
// are a tenth of this game's, and its texture setting would halve them.
ge::bsp::MaterialBook rtcw_worn_painted(const std::string& name);
// Its normals worked out again from its faces: the older files keep them too roughly for a light.
void rtcw_worn_smooth(ge::morph::Model& m);

}  // namespace shooters_edge::client
