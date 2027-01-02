// What the window's model files share (world_models.cpp, world_models_read.cpp,
// world_models_place.cpp): the sizes, the lighting shares and the small helpers each uses. Not part
// of the API: world_models.hpp is.
//
// ge:summary The window's models' internal helpers shared by their files
// ge:keywords world-models internal helpers frames_of entity_look
// ge:skill render shooter morph
#pragma once

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models.hpp"

#include "shooters_edge/client/effects/burning.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/read.hpp"
#include "core/output.hpp"
#include "morph/read.hpp"
#include "render/sprite_shapes.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/shells.hpp"
#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/figures/model_shadow.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_look.hpp"
#endif
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace mo = ge::morph;
namespace br = ge::bsp;
namespace ba = ge::bsp::app;

// A model's enhanced copies: a picture a skin, and a brush item's relief (MorphSkin's `normal` and
// `surface`; empty: none).
struct CachedSkins {
  std::vector<ge::assets::Image> skins;
  ge::assets::Image normal, surface;
};

// A model whose skins an enhanced cache may hold: its first morph model, how many skins it has, the
// cache of its game, what it is there by (a paletted model's name, a full-colour picture's path or
// a brush item's `box`) and its first skin's size; `big` the cache's copies, none when it has none.
struct CacheSkins {
  size_t first = 0, skins = 0;
  std::filesystem::path cache;
  std::string stem, picture;
  models::BrushSkin box;
  uint32_t width = 0, height = 0;
  std::shared_ptr<const CachedSkins> big;  // held by the memo too
};

// The skins being unpacked from the caches while the rest of the world is read.
struct SkinsAhead {
  ModelMemo* memo = nullptr;
  std::vector<CacheSkins> list;
  std::vector<size_t> ask;             // the first of each key the memo has not
  std::map<std::string, size_t> held;  // key -> its first
  std::future<void> unpacked;          // last: waited for before what it writes to goes
};

namespace detail::world_models {

// THE ENHANCED SKINS (world_models_enhanced.cpp). `start_cache_skins` fills each one's `big` from
// the memo or its cache, the pictures (large and packed) unpacked side by side on threads of their
// own. `wear_cache_skins` waits for them and redraws the skins of `morphs` from them, as large as
// the atlas holds.
std::shared_ptr<SkinsAhead> start_cache_skins(ModelMemo* memo, std::vector<CacheSkins> list);
void wear_cache_skins(SkinsAhead& a, std::vector<gr::MorphModel>& morphs);

// ITEMS OF OUR OWN (world_models_items.cpp, `cr_items se`). `item` as a morph model standing `at`
// (map units) from where the game places its own.
gr::MorphModel own_item_morph(const ge::classic::OwnItem& item, const float at[3]);
// The game's file `path` made a kind drawn by `set`'s items: a model a skin added to `morphs`, and
// the picture they share, listed once (`pictures`: a place each of the set's, filled as they are).
// False: no set, or a file no item of ours stands in for.
bool own_item_kind(const ge::classic::OwnItems* set, std::string_view path,
                   std::vector<gr::MorphModel>& morphs, std::vector<uint32_t>& pictures,
                   ModelKind& k);
// How the item the model `name` is moves where it lies, as the game it is from has it (its module's
// item_turns and item_glows), put in `k`.
void own_motion(ModelKind& k, std::string_view name);
// Our four lamps (hung_lamps.hpp) as kinds after `kinds`, ceiling warm and cold, then wall warm and
// cold: the first's place, or kNone where the set lacks one.
uint32_t lamp_kinds(const ge::classic::OwnItems& set, std::vector<gr::MorphModel>& morphs,
                    std::vector<uint32_t>& pictures, std::vector<ModelKind>& kinds);
// The picture a sheet of our own weapons (`made`) or, with none, our own figure is in, listed in
// `morphs` with its smaller copies after it: the first's place.
uint32_t list_own_sheet(const ge::classic::OwnSheet* made, const ge::classic::OwnFigure* figure,
                        std::vector<gr::MorphModel>& morphs);
// Whether one atlas holds every skin of `morphs`. While it does not, our own picture halved the
// fewest times, the largest first (`sheets`: each one's first place), takes its next smaller copy
// for its own, so that a game with all of ours keeps its players' own figures; each at most `most`
// times. A material's other pictures stay whole.
bool fit_atlas(std::vector<gr::MorphModel>& morphs, std::span<const uint32_t> sheets,
               uint32_t most = 1);
// The same for the skins at `only`, models with no other picture than the one read in full colour
// (another game's people): once ours are as small as they go, the largest of these is halved,
// down to `kLeastHalved` texels a side, and never drawn without its picture.
inline constexpr uint32_t kLeastHalved = 64;
bool fit_full_colour(std::vector<gr::MorphModel>& morphs, std::span<const uint32_t> sheets,
                     std::span<const uint32_t> only);

// MODELS PAST THE GPU'S ROOM. The frames of every model are one buffer on the GPU, and a film with
// many people can pass the largest one it binds (128 MB on some); then none would be drawn. So the
// fewest models are left out instead: their shapes are taken from `morphs` while the buffer is
// made and given back after it, and the log names each.
struct LeftOut {
  uint32_t model = 0;
  std::vector<std::vector<float>> positions;
  std::vector<uint32_t> indices;
};
// Which of `morphs` to leave out for the rest to fit in `bytes`, in order; `keep_from` on are kept
// (the spare models bodies and faces are drawn in).
std::vector<uint32_t> past_room(std::span<const gr::MorphModel> morphs, uint64_t bytes,
                                size_t keep_from);
std::vector<LeftOut> take_past_room(ModelsRead& read, const WorldModels& m, uint64_t bytes);
void give_back(std::vector<gr::MorphModel>& morphs, std::vector<LeftOut> left);
// How many of its smaller copies the sheet at `at` took: what those copies' places no longer hold.
uint32_t sheet_halvings(std::span<const gr::MorphModel> morphs, uint32_t at);
// One of our own weapons a player of Quake II carries: its kind in the list, its model as built.
struct OwnCarried {
  size_t kind = 0;
  const mo::Model* model = nullptr;
};
// The one that stands in for `file` (`w_shotgun.md2`), null when none does.
const OwnCarried* ours_carried(std::span<const ModelKind> kinds, std::span<const OwnCarried> all,
                               std::string_view file);
// `ours` held in each of the figure's frames as `gun`, the figure's own file for it, is.
void hold_ours(ModelKind& k, const mo::Model& ours, const mo::Model& gun);
// `now`, posed as its holder is, moved to where the weapon is in his frames.
void hold_in_place(std::span<const ge::classic::HeldPose> held_at, gr::MorphPose& now);
// The fullbright range of every game's skin in `morphs` lit as the rest of it. A picture of our own
// (listed apart from the shapes that wear it, so it has none) was painted to glow, and keeps it.
void plain_game_skins(std::vector<gr::MorphModel>& morphs);

// The made frames drawn for the pack's flare and bubble sprites (r_flares, r_bubbles): their
// texels, their size in the world, and how far a bubble wobbles off its path as it rises.
constexpr uint32_t kFlarePx = 64, kBubblePx = 32, kGlowDiscPx = 64;

// The two frames of `k` a placed `p` is drawn between at `at` and the share of the way: its
// animation between its last two frames when one is under way, else its group flowing between its
// own frames (`Placed::lerp`), else the frame alone.
inline void frames_of(const ModelKind& k, const Placed& p, double at, uint32_t& a, uint32_t& b,
                      float& f) {
  // Another figure's frame of the same name's kind (ModelKind::frame_map).
  const auto mapped = [&k](int n) {
    return n >= 0 && size_t(n) < k.frame_map.size() ? k.frame_map[size_t(n)] : n;
  };
  const int frame = mapped(p.frame);
  if (p.frame_from >= 0 && p.frame_f < 1) {
    a = models::frame_in(k.frames, mapped(p.frame_from), at);
    b = models::frame_in(k.frames, frame, at);
    f = std::clamp(p.frame_f, 0.0f, 1.0f);
    return;
  }
  if (p.lerp) {
    models::frames_between(k.frames, frame, at, a, b, f);
    return;
  }
  a = b = models::frame_in(k.frames, frame, at);
  f = 0;
}

// The frame that shows the figure's painted flash changed for the one without (ModelKind's).
inline void without_flash(const ModelKind& k, uint32_t& a, uint32_t& b) {
  if (k.quiet_frame == ModelKind::kNone) return;
  if (a == k.flash_frame) a = k.quiet_frame;
  if (b == k.flash_frame) b = k.quiet_frame;
}

// A Quake II entity's frame cycled by its animation bits (`q2_texture_frame`) on the picture's
// clock `t`, shared so every such entity steps together; its own flow between frames set aside.
inline Placed q2_cycled(const Placed& p, double t) {
  Placed c = p;
#if SE_BUILT_Q2
  c.frame = ge::classic::q2_texture_frame(uint32_t(p.q2_anim), p.frame, t);
#else
  (void)t;  // no Quake II in this build: no entity carries its animation bits
#endif
  c.frame_from = -1;
  c.lerp = false;
  return c;
}

inline void to_world(const sh::Vec3f& p, double out[3]) {
  const float f[3] = {p.x, p.y, p.z};
  br::to_engine(f, out);
}

// A skin drawn from the game's full-colour picture: its colours, a texel under half opaque a hole
// (nothing drawn), the rest plain (a picture carries no tint rows or glow).
inline void stand_in_skin(gr::MorphSkin& skin, const ge::assets::Image& img) {
  skin.width = uint32_t(img.width);
  skin.height = uint32_t(img.height);
  skin.rgba = img.rgba;
  skin.marks.assign(size_t(skin.width) * skin.height, gr::kMarkPlain);
  for (size_t i = 0; i < skin.marks.size(); i++)
    if (img.rgba[i * 4 + 3] < 128) skin.marks[i] = gr::kMarkHole;
}

// The maps a player gives with a skin as its material, by the lights alone (as an enhanced box's
// relief): what he left out is flat, fairly dull and dark.
void wear_own_maps(gr::MorphSkin& skin, const br::SurfaceMaps& maps);

// A BODY AS IT IS DRAWN: `placed`'s model (`shape`, of `k`, its drawn_kind) and the frames it
// stands between at `time_s`, or the body it fell as (`fallen`, its mesh in the pool: `a` its
// pose). False for a sprite, a brush or none.
struct BodyPose {
  const gr::MorphModel* shape = nullptr;
  const float* a = nullptr;  // the frame's points, three floats each; `b` the next's, `f` the way
  const float* b = nullptr;
  float f = 0;
  const FallenMesh* fallen = nullptr;
  bool held = false;  // one of our own weapons in its holder's hands: `in_hand` from his place
  gr::MorphPose in_hand;
};
bool body_pose(const WorldModels& m, const Placed& placed, const ModelKind& k, double time_s,
               BodyPose& pose);
// Every point of `pose` once (not a triangle's corners: `shape->indices` names those), its model's
// own frame (m), into `out`.
void pose_points(const WorldModels& m, const Placed& p, const BodyPose& pose,
                 std::vector<float>& out);

// Says once why a file on the model list is not drawn.
inline void not_drawn(std::string_view kind, const std::string& name, const std::string& error) {
  std::string line = "shooters_edge: ";
  line += kind;
  line += ' ';
  line += name;
  line += " not drawn: ";
  line += error;
  ge::core::output::status(line);
}

}  // namespace detail::world_models

}  // namespace shooters_edge::client
