// RETURN TO CASTLE WOLFENSTEIN'S CHARACTER FILES: which skins and models make up a character
// (a model name such as `bj2` and its skin names), the order they are tried in, and the
// fallbacks when one is missing. Pure: the game hands in how to look a skin or a model up.
//
//   classic::RtcwFigureLookup look{skin_fn, model_fn};
//   classic::RtcwFigureFiles files;
//   classic::open_rtcw_figure(look, "bj2", "default", "default",
//                             classic::RtcwFigureFallback::kSinglePlayer, release, &files, &why);
//
// Every path lives under `models/players/<model>/` and is cut to 63 bytes, as the game's paths
// are. A model path names the file asked for; the reader that opens it may take the compressed
// form beside it (kits/morph's opener does).
//
// - **The head first**: the skin `head_<head skin>.skin`, its `md3_part` naming the head model
//   (`<model>/<part>`), else `head.md3`. Its `md3_hat` is the hat, `md3_hat2` and `md3_hat3` the
//   two mouth pieces. A head that fails (no skin, or no model) is tried again with the head skin
//   `default`; when that fails too the body is not tried and the fallback below starts.
// - **The body**: the skin `body_<skin>.skin` (a skeletal body: the legs' and torso's skin both),
//   else `lower_<skin>.skin` and `upper_<skin>.skin` (both must register). The legs' model is
//   the legs skin's `md3_part`, else `body.mds`: found, the figure is skeletal and the torso is
//   the same model; else `lower.md3`. A figure that is not skeletal takes its torso from the torso
//   skin's `md3_part`, else `upper.md3`; either missing fails the body.
// - **The scale** is the legs skin's `playerscale`, one number for all three axes, rounded to two
//   decimals (it passes through text that way); a skin without the line gives 0.
// - **Accessories**: `md3_beltr` (left belt slot) and `md3_beltl` (right belt slot) from the legs
//   skin, `md3_belt`, `md3_back`, `md3_weapon`, `md3_weapon2` from the torso skin, and the last of
//   `md3_animscript0` to `md3_animscript7` that the torso skin has as the script's part. An
//   accessory's value without `.md3` names a skin `<model>/<value>.skin`: when it registers and
//   has an `md3_part`, the model is `<model>/acc/<part>`, else `<model>/<value>.md3`. A value
//   holding `.md3` is the model itself (`<model>/<value>`), with no skin.
// - **A skin registers** when the lookup finds it and it names at least one surface; a skin of
//   the loper's upper body (its path holds `loper` and `upper`) registers with none.
// - **When the body fails**: a team game keeps the skin and takes the release's default model
//   (`bj2` single player, `multi` multiplayer); the single player game, when the head held,
//   keeps the model and takes the skin `default`; anything else takes the default model and
//   skin, and the default model's `default` head. A fallback that fails too refuses the figure.
// - **Beside the models**: `wolfanim.cfg` and `wolfanim.script` (rtcw_anim_table.hpp,
//   rtcw_anim_script.hpp) and `gibs.cfg` under the figure's own model name, whatever model the
//   fallback took. `rtcw_gib_models` reads a gibs list: up to sixteen words, each a model path.
//
// ge:summary Return to Castle Wolfenstein's character files: skins, models, accessories, scale
// ge:keywords rtcw figure character skin head-skin body-skin md3-part skeletal body-mds
// ge:keywords accessory hat belt back weapon animscript playerscale gibs fallback default-model
// ge:skill classic morph
// ge:test tests/rtcw_figure_files_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::classic {

// What the game's skin reader found in one `.skin` file.
struct RtcwSkinView {
  int surfaces = 0;    // surface lines (not `tag_`, `md3_` or `playerscale` lines)
  float scale = 0.0f;  // the `playerscale` number; 0 without the line
  // `md3_*` lines in file order: the key as written, the value. Looked up without regard to
  // case; the first match wins.
  std::vector<std::pair<std::string, std::string>> models;
};

// How the figure's files are looked up. `skin` fills the view and answers true when the file
// exists and reads; `model` answers whether a model file opens.
struct RtcwFigureLookup {
  std::function<bool(std::string_view path, RtcwSkinView* out)> skin;
  std::function<bool(std::string_view path)> model;
};

// The accessory slots, in the order the game numbers them.
enum class RtcwAcc : uint8_t {
  kBeltLeft,
  kBeltRight,
  kBelt,
  kBack,
  kWeapon,
  kWeapon2,
  kHat,
  kMouth2,
  kMouth3,
};
inline constexpr int kRtcwAccSlots = 9;

// One attached piece: the skin it wears ("" for none) and its model ("" when it did not open).
struct RtcwPiece {
  std::string skin;
  std::string model;
};

// What the game does when a character's body will not open.
enum class RtcwFigureFallback : uint8_t {
  kTeam,          // keep the skin, take the default model
  kSinglePlayer,  // keep the model, take the skin `default` (when the head held)
  kOther,         // the default model, skin and head
};

struct RtcwFigureFiles {
  std::string model;       // the model name the body came from (after any fallback)
  std::string skin;        // its skin name
  std::string head_model;  // the model name the head came from
  std::string head_skin;   // its head skin name
  bool skeletal = false;
  std::string legs_skin, torso_skin, head_skin_path;
  std::string legs_model, torso_model, head_mesh;
  std::array<float, 3> scale{};
  std::array<RtcwPiece, kRtcwAccSlots> acc{};
  RtcwPiece script_part;  // the last `md3_animscript<n>` piece
  // Under the figure's own model name, whatever the fallback took.
  std::string anim_table, anim_script, gibs;
};

// The release's default model name: `bj2` single player, `multi` multiplayer.
std::string_view rtcw_default_model(RtcwRelease release);

// True when a skin found as `view` at `path` counts as registered.
bool rtcw_skin_registers(std::string_view path, const RtcwSkinView& view);

// The value of the first `md3_*` line named `key` (without regard to case), or nullptr.
const std::string* rtcw_skin_model(const RtcwSkinView& view, std::string_view key);

// Opens a character as the game does. False, with why, when even the fallback fails.
bool open_rtcw_figure(const RtcwFigureLookup& look, std::string_view model, std::string_view skin,
                      std::string_view head_skin, RtcwFigureFallback fallback, RtcwRelease release,
                      RtcwFigureFiles* out, std::string* why);

// A `gibs.cfg`'s model paths: up to sixteen words (comments skipped), in order.
std::vector<std::string> rtcw_gib_models(std::string_view text);

}  // namespace ge::classic
