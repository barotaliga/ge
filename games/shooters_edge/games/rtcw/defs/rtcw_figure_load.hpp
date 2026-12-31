// A RETURN TO CASTLE WOLFENSTEIN CHARACTER LOADED: the files the opener picks
// (rtcw_figure_files.hpp) read through the kit's readers, so a character is its models, its skins
// and its animation table in memory, ready to be posed (rtcw_figure_pose.hpp).
//
//   classic::RtcwFigure figure;
//   classic::load_rtcw_figure(find, "bj2", "default", "default",
//                             classic::RtcwFigureFallback::kSinglePlayer,
//                             classic::RtcwRelease::kSingle, &figure, &why);
//
// - **Files by name**: `find` hands back a file's bytes by its path (the kit's `LodFind`); the
//   game's search path, or a test's own files. Nothing here walks folders.
// - **A skin** is read with its models and its scale (morph/skin_file.hpp, `SkinRead::models`):
//   what the opener calls a skin's surfaces is its surface pairs, its `md3_*` lines are its
//   models, `playerscale` its scale.
// - **A model asked for as `.md3`** is there when its compressed form (`.mdc`) or the `.md3` is,
//   and is read at every level of detail the files hold, the compressed form first
//   (gen3/lod_model.hpp). A skeletal body (`.mds`) is read whole (morph/bone_model.hpp): its
//   levels of detail are in the one file.
// - **The animation table** (`wolfanim.cfg`) is read when the files hold it; a figure without one
//   loads (some shipped ones are posed by another's table) and `has_table` is false. A table that
//   does not read fails the load, with why.
// - **What fails**: the opener refusing the character, or a file it chose that does not read
//   (said with the file's name). An accessory whose model does not read is left off, as the game
//   leaves an unregistered model off, and named in `notes`.
// - **The weapon in the hand** (`load_rtcw_weapon`): the item's third-person model, or, for a
//   skeletal figure, the item's skeletal model when it names one that reads (the multiplayer
//   items' `ss_` models, hung by the skeletal body's tag). The flash is the third-person model's
//   name with `_flash`, the turning barrel (the Venom's) with `_barrel`, both off the third-person
//   name even when the skeletal gun is drawn. A flash or barrel that does not read is left off.
// - **The loper's spinner**: a figure from the `loper` or `sealoper` folder (any case) also reads
//   the folder's `spinner.md3`, the part that turns under its body (rtcw_figure_pose.hpp); one
//   that does not read is left off and named in `notes`. Only the loper's files hold one.
//
// A load-time call: a character's files are read whole, a few hundred kilobytes.
//
// ge:summary Loads a Return to Castle Wolfenstein character: skins, models and table via the kit
// ge:keywords rtcw figure character load_rtcw_figure skin-file mds mdc md3 lod bone-model
// ge:keywords wolfanim animation-table accessory head body lodfind held-weapon load_rtcw_weapon
// ge:keywords weapon-flash venom-barrel ss_-model loper spinner sealoper
// ge:skill classic morph gen3
// ge:test tests/rtcw_figure_pose_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/lod_model.hpp"
#include "morph/bone_model.hpp"
#include "morph/skin_file.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_files.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::classic {

// An attached model and the skin it wears (`has_skin` false: its own materials).
struct RtcwHung {
  gen3::LodModel model;
  morph::SkinFile skin;
  bool has_skin = false;
};

struct RtcwFigure {
  RtcwFigureFiles files;  // what the opener chose
  RtcwRelease release = RtcwRelease::kSingle;
  // The body: one skeletal model, or a legs and a torso model.
  morph::BoneModel body;
  gen3::LodModel legs, torso;
  morph::SkinFile legs_skin, torso_skin;
  RtcwHung head;
  std::array<RtcwHung, kRtcwAccSlots> acc;  // a slot with no model has no levels
  gen3::LodModel spinner;                   // the loper's; no levels for every other figure
  RtcwAnimTable table;
  bool has_table = false;
  RtcwAnimScript script;           // no items when there is none, or it does not read
  std::vector<std::string> notes;  // what was left off, and why
};

// The lookup the opener asks through, over `find`: skins read with their models and scale, a
// `.md3` there when its `.mdc` or itself is.
RtcwFigureLookup rtcw_figure_lookup(const gen3::LodFind& find);

// Opens and reads a character (above). False, with why, when the opener refuses it or a file it
// chose does not read.
bool load_rtcw_figure(const gen3::LodFind& find, std::string_view model, std::string_view skin,
                      std::string_view head_skin, RtcwFigureFallback fallback, RtcwRelease release,
                      RtcwFigure* out, std::string* why);

// The weapon a figure holds in the world (not the view's own model).
struct RtcwWeaponNames {
  std::string third_person;  // the item's third-person model (models/weapons2/mp40/mp40.md3)
  std::string skeletal;      // its skeletal figures' model; empty: none
  bool spun_barrel = false;  // a barrel that turns on the gun
};

struct RtcwHeldWeapon {
  gen3::LodModel gun, barrel, flash;  // a part with no levels is not drawn
  std::string gun_path;               // the gun model read
};

// The weapon `names` gives, for a skeletal figure or not (above); false, with why, when the gun
// does not read.
bool load_rtcw_weapon(const gen3::LodFind& find, const RtcwWeaponNames& names, bool skeletal_figure,
                      RtcwHeldWeapon* out, std::string* why);

}  // namespace ge::classic
