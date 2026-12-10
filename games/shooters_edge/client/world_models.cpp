// The window's models (world_models.hpp).
//
// ge:summary The window's models: items, weapons, flames, players, loaded from the packs and drawn
// ge:keywords world-models create_models place_models prepare_models encode_models
// ge:keywords bubbles r_bubbles_share
// ge:skill render shooter morph
#include "shooters_edge/client/world_models.hpp"
#include "shooters_edge/client/client_module.hpp"

#include "shooters_edge/client/burning.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "brush/light_probe.hpp"
#include "brush/read.hpp"
#include "core/output.hpp"
#include "morph/read.hpp"
#include "render/sprite_shapes.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/figure_frames.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/shells.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/model_shadow.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q2/defs/q2_look.hpp"
#include "shooters_edge/server/qc_server.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace mo = ge::morph;
namespace br = ge::brush;
namespace ba = ge::brush::app;

namespace {

// The made frames drawn for the pack's flare and bubble sprites (r_flares, r_bubbles): their
// texels, their size in the world, and how far a bubble wobbles off its path as it rises.
constexpr uint32_t kFlarePx = 64, kBubblePx = 32, kGlowDiscPx = 64;
constexpr double kFlareM = 1.3, kBubbleM = 0.07, kBubbleWobbleM = 0.015;

// Whether the bubble the server moves as `entity` is one of the `share` (0..1) drawn: a fixed pick
// by its number, so a bubble kept stays kept all the way up and a column thins evenly.
bool bubble_kept(int entity, double share) {
  if (share >= 1) return true;
  return double(uint32_t(entity) * 2654435761u % 1000u) < share * 1000;
}

constexpr uint32_t kSpin = 8;           // a model file's flag: the item turns
constexpr double kSpinDegPerS = 100;    // how fast
constexpr float kAmbientShare = 0.75f;  // of the floor's light, from every side
constexpr float kShadeShare = 0.6f;     // and from above and ahead
constexpr float kRelightUnits = 1;      // a move that takes the light again
// Quake II's blaster bolt in the modern look (InPlace::full_lit_once): its painted colour at
// this many times the eye's white, bright enough to bloom, low enough that the tone keeps its hue.
constexpr float kBoltLevel = 1.8f;
// The 38 family's rule for a model's light: the floor's light in full from every side,
// as much again toward a light fixed 45 degrees above the map's +x, and a face turned away from it
// losing 0.3 of that; a floor looked for up to 8192 units down.
constexpr float kQ2Back = 0.3f;
constexpr double kQ2Dir[3] = {0.70710678118654752, 0.70710678118654752, 0};
constexpr float kQ2Reach = 8192;
constexpr float kHologramShellUnits = 0.5f;  // an item hologram's shell out from its faces

uint32_t colour_row(const sv::ClientInfo& c, const char* key, uint32_t fallback) {
  const std::string v = sv::info_value(c.userinfo, key);
  if (v.empty()) return fallback;
  int n = 0;
  for (char ch : v) {
    if (ch < '0' || ch > '9') break;
    n = n * 10 + (ch - '0');
    if (n > 99) break;
  }
  return uint32_t(std::clamp(n, 0, int(models::kColourRows) - 1));
}

// The two frames of `k` a placed `p` is drawn between at `at` and the share of the way: its
// animation between its last two frames when one is under way, else its group flowing between its
// own frames (`Placed::lerp`), else the frame alone.
void frames_of(const ModelKind& k, const Placed& p, double at, uint32_t& a, uint32_t& b, float& f) {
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

// A Quake II entity's frame cycled by its animation bits (`q2_texture_frame`) on the picture's
// clock `t`, shared so every such entity steps together; its own flow between frames set aside.
Placed q2_cycled(const Placed& p, double t) {
  Placed c = p;
  c.frame = ge::classic::q2_texture_frame(uint32_t(p.q2_anim), p.frame, t);
  c.frame_from = -1;
  c.lerp = false;
  return c;
}

void to_world(const sh::Vec3f& p, double out[3]) {
  const float f[3] = {p.x, p.y, p.z};
  br::to_engine(f, out);
}

// How many times the pack's skin `skin` the enhanced copy `big` is across and down; 0 when it is
// not a whole multiple of 2 or more.
uint32_t scale_of(const gr::MorphSkin& skin, const ge::assets::Image& big) {
  if (skin.width == 0 || skin.height == 0 || big.width <= 0 || big.height <= 0) return 0;
  const uint32_t w = uint32_t(big.width), h = uint32_t(big.height);
  const uint32_t k = w / skin.width;
  if (k < 2 || w != skin.width * k || h != skin.height * k || big.rgba.size() != size_t(w) * h * 4)
    return 0;
  return k;
}

// `skin` (the pack's own) redrawn from its enhanced copy `big` (`from` times its size) at `k`
// times its size, each texel the mean of the copy's under it: the colours the copy's, each
// texel's mark its source texel's.
void enhance_skin(gr::MorphSkin& skin, const ge::assets::Image& big, uint32_t from, uint32_t k) {
  const uint32_t w = skin.width * k, h = skin.height * k, step = from / k;
  if (step == 0) return;
  std::vector<uint8_t> rgba(size_t(w) * h * 4);
  for (uint32_t y = 0; y < h; y++) {
    for (uint32_t x = 0; x < w; x++) {
      uint32_t sum[4] = {0, 0, 0, 0};
      for (uint32_t j = 0; j < step; j++)
        for (uint32_t i = 0; i < step; i++) {
          const size_t at = ((size_t(y) * step + j) * size_t(big.width) + size_t(x) * step + i) * 4;
          for (int c = 0; c < 4; c++) sum[c] += big.rgba[at + size_t(c)];
        }
      for (int c = 0; c < 4; c++)
        rgba[(size_t(y) * w + x) * 4 + size_t(c)] = uint8_t(sum[c] / (step * step));
    }
  }
  std::vector<uint8_t> marks;
  if (!skin.marks.empty()) {
    marks.resize(size_t(w) * h);
    for (uint32_t y = 0; y < h; y++)
      for (uint32_t x = 0; x < w; x++)
        marks[size_t(y) * w + x] = skin.marks[size_t(y / k) * skin.width + x / k];
  }
  skin.width = w;
  skin.height = h;
  skin.rgba = std::move(rgba);
  skin.marks = std::move(marks);
}

// A skin drawn from the game's full-colour picture: its colours, a texel under half opaque a hole
// (nothing drawn), the rest plain (a picture carries no tint rows or glow).
void stand_in_skin(gr::MorphSkin& skin, const ge::assets::Image& img) {
  skin.width = uint32_t(img.width);
  skin.height = uint32_t(img.height);
  skin.rgba = img.rgba;
  skin.marks.assign(size_t(skin.width) * skin.height, gr::kMarkPlain);
  for (size_t i = 0; i < skin.marks.size(); i++)
    if (img.rgba[i * 4 + 3] < 128) skin.marks[i] = gr::kMarkHole;
}

// Says once why a file on the model list is not drawn.
void not_drawn(std::string_view kind, const std::string& name, const std::string& error) {
  std::string line = "shooters_edge: ";
  line += kind;
  line += ' ';
  line += name;
  line += " not drawn: ";
  line += error;
  ge::core::output::status(line);
}

// How much of entity `e` shows: the mod's `alpha` field above 0, else the map's `alpha` key.
float entity_alpha(const Listen& l, int e) {
  const float a = field_named(l, e, "alpha");
  if (a > 0) return a > 1 ? 1.0f : a;
  const std::vector<ge::progs::EntityExtras>& x = l.server->extras;
  return size_t(e) < x.size() && x[size_t(e)].has_alpha ? x[size_t(e)].alpha : 1.0f;
}

// Its size and tint: the mod's `scale` (0: whole) and `colormod` ('0 0 0': none), else the map's
// `colormod` key.
void entity_look(const Listen& l, int e, Placed& p) {
  const float s = field_named(l, e, "scale");
  if (s > 0) p.scale = s;
  float c[3];
  if (vector_field_named(l, e, "colormod", c) && (c[0] != 0 || c[1] != 0 || c[2] != 0)) {
    for (int k = 0; k < 3; k++) p.colormod[k] = c[k] > 0 ? c[k] : 0;
    return;
  }
  const std::vector<ge::progs::EntityExtras>& x = l.server->extras;
  if (size_t(e) < x.size() && x[size_t(e)].has_colormod)
    for (int k = 0; k < 3; k++) p.colormod[k] = x[size_t(e)].colormod[k];
}

// A 24-bit skin as the morph pass draws it: its colours as painted (no shirt or pants tinted),
// alpha under half a hole, halved while a side is over the slot's, which holds it.
gr::MorphSkin true_colour_skin(ge::assets::Image img) {
  while (img.width > int(gr::kMorphSlotSize) || img.height > int(gr::kMorphSlotSize)) {
    ge::assets::Image half;
    half.width = std::max(1, img.width / 2);
    half.height = std::max(1, img.height / 2);
    half.rgba.resize(size_t(half.width) * size_t(half.height) * 4);
    for (int y = 0; y < half.height; y++)
      for (int x = 0; x < half.width; x++)
        for (int c = 0; c < 4; c++) {
          int sum = 0;
          for (int k = 0; k < 4; k++) {
            const int sx = std::min(img.width - 1, 2 * x + (k & 1));
            const int sy = std::min(img.height - 1, 2 * y + (k >> 1));
            sum += img.rgba[(size_t(sy) * size_t(img.width) + size_t(sx)) * 4 + size_t(c)];
          }
          half.rgba[(size_t(y) * size_t(half.width) + size_t(x)) * 4 + size_t(c)] =
              uint8_t((sum + 2) / 4);
        }
    img = std::move(half);
  }
  gr::MorphSkin skin;
  stand_in_skin(skin, img);
  return skin;
}

// Lists a skin picture under `key` (its path's forms gathered: .tga, then .png, then .pcx).
void list_skin(ModelsRead& m, const std::string& key, std::string_view path, bool whole) {
  auto [at, fresh] = m.player_skins.try_emplace(key, uint32_t(m.skin_files.size()));
  if (fresh) m.skin_files.push_back({key, whole, {}});
  std::vector<std::string>& paths = m.skin_files[at->second].paths;
  paths.emplace_back(path);
  const auto rank = [](const std::string& q) {
    return q.ends_with(".tga") ? 0 : q.ends_with(".png") ? 1 : 2;
  };
  std::stable_sort(paths.begin(), paths.end(), [&rank](const std::string& x, const std::string& y) {
    return rank(x) < rank(y);
  });
}

// THE PLAYERS' SKINS: every name under `skins/` with a .tga, .png or .pcx, listed; each is read
// the first time a player wears it (`worn_slot`).
void read_player_skins(const SearchPath& files, ModelsRead& m) {
  for (const ge::vfs::Listed& l : ge::vfs::list(files.vfs)) {
    const std::string_view n = l.name;
    if (!n.starts_with("skins/") ||
        !(n.ends_with(".pcx") || n.ends_with(".png") || n.ends_with(".tga")))
      continue;
    const std::string key = models::skin_key(n.substr(6));
    if (!key.empty() && key.find('/') == std::string::npos) list_skin(m, key, n, false);
  }
}

// One figure's morph model read into `k`, its skins left a texel each: what it wears is another
// model's or a slot's (`MorphDraw::skin`, `slot`), so no picture is held twice; the first skin as
// it was goes to `own` when asked. `keep`: its own skins kept (a Quake figure's, worn in the
// player's colours when no picture of the folder's is).
void add_figure_kind(const mo::Model& model, std::span<const uint8_t> palette, ModelKind& k,
                     std::vector<gr::MorphModel>& morphs, gr::MorphSkin* own = nullptr,
                     bool keep = false) {
  k.is = ModelKind::Is::alias;
  k.first = uint32_t(morphs.size());
  k.frames = models::frame_groups(model);
  k.skins = models::skin_groups(model);
  k.flags = model.flags;
  k.synced = model.synced;
  for (size_t s = 0; s < std::max<size_t>(1, model.skins.size()); s++) {
    morphs.push_back(models::morph_from_alias(model, palette, int(s)));
    if (s == 0 && own != nullptr) *own = morphs.back().skin;
    if (!keep) morphs.back().skin = gr::MorphSkin{1, 1, {128, 128, 128, 255}, {}};
  }
}

// The full-colour pictures an adapter read for a model (`OpenedModel::skins`) standing in for its
// skins from `first` on: another game's model in its own colours.
void own_pictures(std::vector<gr::MorphModel>& morphs, uint32_t first,
                  const std::vector<ge::assets::Image>& pictures) {
  for (size_t s = 0; s < pictures.size() && first + s < morphs.size(); s++)
    if (pictures[s].width > 0) stand_in_skin(morphs[first + s].skin, pictures[s]);
}

// THE FIGURES: every folder under `players/` with a figure (`tris.md2`, else `tris.mdl`; at most
// kMaxFigures; Quake II's own, or one a player of Quake names in `model`, its
// frames mapped from the game's figure's by name: app/figure_frames.hpp), the weapons the server
// lists as carried (`#<file>`) in each that has them (their shared picture once, the first one's),
// each folder kept while the atlas holds it; and the pictures in each (`<skin>.tga`, `.png` or
// `.pcx`, not an icon `_i` nor `weapon`) listed, read whole the first time a player wears one, the
// first of each folder kept for a skin it lacks.
void read_figures(const SearchPath& files, std::span<const uint8_t> palette,
                  const GameAdapter& game, ModelsRead& m) {
  std::vector<std::pair<std::string, std::string>> folders;   // folder, its figure's file
  std::vector<std::pair<std::string, std::string>> pictures;  // key, path
  for (const ge::vfs::Listed& l : ge::vfs::list(files.vfs)) {
    const std::string_view n = l.name;
    if (!n.starts_with("players/")) continue;
    const std::string_view rest = n.substr(8);
    const size_t slash = rest.find('/');
    if (slash == std::string_view::npos || slash == 0) continue;
    const std::string folder(rest.substr(0, slash));
    const std::string_view file = rest.substr(slash + 1);
    if (file.find('/') != std::string_view::npos) continue;
    if (file == "tris.md2" || file == "tris.mdl") {
      const auto same = std::find_if(folders.begin(), folders.end(),
                                     [&folder](const auto& f) { return f.first == folder; });
      if (same != folders.end()) {
        if (file == "tris.md2") same->second = file;  // Quake II's figure first
      } else if (folders.size() < kMaxFigures) {
        folders.emplace_back(folder, std::string(file));
      }
      continue;
    }
    if (!(file.ends_with(".pcx") || file.ends_with(".png") || file.ends_with(".tga"))) continue;
    const std::string skin = models::skin_key(file);
    if (skin.empty() || skin.ends_with("_i") || skin == "weapon") continue;
    std::string key = folder;
    key.append("/").append(skin);
    pictures.emplace_back(std::move(key), std::string(n));
  }
  std::vector<std::string> carried;
  for (const ModelKind& k : m.kinds)
    if (!k.carried.empty()) carried.push_back(k.carried);
  // Each folder's plain weapon too: what its figure carries under cl_vwep 0.
  if (!carried.empty()) carried.emplace_back(kPlainWeapon);
  std::vector<gr::AtlasRect> rects;
  std::vector<std::string> own_frames;  // Quake II's figure's frames, the first one read
  for (const auto& [folder, figure_file] : folders) {
    OpenedModel opened;
    std::string error;
    std::string path = "players/";
    path.append(folder).append("/").append(figure_file);
    const bool painted = figure_file == "tris.md2";
    if (!game.open_model(game, files, path, opened, error) || opened.form != ModelForm::morph) {
      if (!error.empty()) not_drawn("model", path, error);
      continue;
    }
    if (painted && own_frames.empty())
      for (const mo::Frame& fr : opened.morph.frames) own_frames.push_back(fr.name);
    const size_t morphs_before = m.morphs.size(), kinds_before = m.figure_kinds.size();
    ModelKind k;
    k.figure = painted;  // a Quake figure wears its own skins in the player's colours
    add_figure_kind(opened.morph, palette, k, m.morphs, nullptr, !painted);
    if (!m.player_frames.empty()) {
      std::vector<std::string> names;
      names.reserve(opened.morph.frames.size());
      for (const mo::Frame& fr : opened.morph.frames) names.push_back(fr.name);
      k.frame_map = models::figure_frames(m.player_frames, names);
    }
    std::vector<std::pair<std::string, uint32_t>> carried_here;
    gr::MorphSkin weapon_skin;
    const uint32_t body = uint32_t(m.figure_kinds.size());
    m.figure_kinds.push_back(std::move(k));
    for (const std::string& c : carried) {
      OpenedModel w;
      std::string at = "players/";
      at.append(folder).append("/").append(c);
      std::vector<uint8_t> store;
      if (find_file(files, at, store).empty()) continue;  // the default figure's is drawn
      if (!game.open_model(game, files, at, w, error) || w.form != ModelForm::morph) continue;
      ModelKind wk;
      wk.carried = c;
      add_figure_kind(w.morph, palette, wk, m.morphs,
                      weapon_skin.width == 0 ? &weapon_skin : nullptr);
      std::string key = folder;
      key.append("/").append(c);
      carried_here.emplace_back(std::move(key), uint32_t(m.figure_kinds.size()));
      m.figure_kinds.push_back(std::move(wk));
    }
    // A figure of Quake II worn by a Quake player: the folder's weapon in its hand,
    // since Quake's figure has its weapon in its own mesh and the server names none.
    if (painted && !m.player_frames.empty()) {
      std::string at = "players/";
      at.append(folder).append("/weapon.md2");
      OpenedModel w;
      std::vector<uint8_t> store;
      if (!find_file(files, at, store).empty() && game.open_model(game, files, at, w, error) &&
          w.form == ModelForm::morph) {
        ModelKind hk;
        hk.figure = true;  // its own picture's colours
        add_figure_kind(w.morph, palette, hk, m.morphs, nullptr, true);
        own_pictures(m.morphs, hk.first, w.skins);
        std::vector<std::string> names;
        names.reserve(w.morph.frames.size());
        for (const mo::Frame& fr : w.morph.frames) names.push_back(fr.name);
        hk.frame_map = models::figure_frames(m.player_frames, names);
        m.figure_kinds[body].held = uint32_t(m.figure_kinds.size());
        m.figure_kinds.push_back(std::move(hk));
      }
    }
    uint32_t worn = gr::kOwnSkin;
    if (weapon_skin.width > 0) {
      worn = uint32_t(m.morphs.size());
      m.morphs.push_back({});
      m.morphs.back().skin = std::move(weapon_skin);
    }
    if (!gr::pack_morph_atlas(m.morphs, rects)) {  // the atlas is full: the default figure's
      m.morphs.resize(morphs_before);
      m.figure_kinds.resize(kinds_before);
      ge::core::output::status("shooters_edge: players/" + folder +
                               " is drawn as the default figure: the atlas is full");
      continue;
    }
    for (size_t i = body + 1; i < m.figure_kinds.size(); i++)
      if (!m.figure_kinds[i].carried.empty()) m.figure_kinds[i].worn = worn;
    m.figures.emplace(folder, body);
    for (auto& [key, at] : carried_here) m.figure_carried.emplace(key, at);
  }
  // Quake's figure, which stands alone (classic remix's `cr_models`,
  // profiles/remix_arsenal.hpp's `kRemixFigures`): read as its row's folder in Quake II's
  // window when the files hold it, in its own pictures, its frames mapped from Quake II's.
  for (const profiles::RemixFigure& f : profiles::kRemixFigures) {
    const std::string folder(f.folder), path(f.file);
    if (path.empty() || own_frames.empty() || !m.player_frames.empty() ||
        m.figures.contains(folder))
      continue;
    OpenedModel opened;
    std::string error;
    std::vector<uint8_t> store;
    if (find_file(files, path, store).empty()) continue;
    if (!game.open_model(game, files, path, opened, error) || opened.form != ModelForm::morph) {
      if (!error.empty()) not_drawn("model", path, error);
      continue;
    }
    const size_t morphs_before = m.morphs.size(), kinds_before = m.figure_kinds.size();
    ModelKind k;
    add_figure_kind(opened.morph, palette, k, m.morphs, nullptr, true);
    own_pictures(m.morphs, k.first, opened.skins);
    std::vector<std::string> names;
    names.reserve(opened.morph.frames.size());
    for (const mo::Frame& fr : opened.morph.frames) names.push_back(fr.name);
    k.frame_map = models::figure_frames(own_frames, names);
    m.figure_kinds.push_back(std::move(k));
    if (!gr::pack_morph_atlas(m.morphs, rects)) {
      m.morphs.resize(morphs_before);
      m.figure_kinds.resize(kinds_before);
      ge::core::output::status("shooters_edge: " + path + " is not drawn: the atlas is full");
      continue;
    }
    m.figures.emplace(folder, uint32_t(kinds_before));
  }
  std::sort(pictures.begin(), pictures.end());
  for (const auto& [key, path] : pictures) {
    const std::string folder = key.substr(0, key.find('/'));
    if (!m.figures.contains(folder)) continue;
    list_skin(m, key, path, true);
    m.figure_first_skins.try_emplace(folder, m.player_skins.at(key));
  }
}

// A skin listed, read through its forms in order: false when none reads (said once).
bool read_skin(const SearchPath& files, std::span<const uint8_t> palette, const SkinFile& f,
               gr::MorphSkin* out) {
  std::vector<uint8_t> store;
  std::string error;
  for (const std::string& path : f.paths) {
    const std::span<const uint8_t> bytes = find_file(files, path, store);
    if (bytes.empty()) continue;
    error.clear();
    if (path.ends_with(".pcx")) {
      ge::assets::IndexedImage picture;
      if (!ge::assets::decode_pcx(bytes, path, &picture, &error)) continue;
      if (f.whole) {  // a figure's picture in its own colours (another game's in this one)
        const std::span<const uint8_t> own =
            picture.palette.size() == 768 ? std::span<const uint8_t>(picture.palette) : palette;
        *out = models::skin_of_indices(picture.indices, uint32_t(picture.width),
                                       uint32_t(picture.height), own);
        return true;
      }
      if (models::player_skin(picture, palette, out)) return true;
      error = "larger than " + std::to_string(models::kPlayerPictureWidth) + "x" +
              std::to_string(models::kPlayerPictureHeight);
      continue;
    }
    std::optional<ge::assets::Image> img = path.ends_with(".tga")
                                               ? ge::assets::decode_tga(bytes, &error)
                                               : ge::assets::decode_png(bytes);
    if (img && img->width > 0 && img->height > 0) {
      *out = true_colour_skin(std::move(*img));
      return true;
    }
    if (error.empty()) error = "not a picture this game reads";
  }
  not_drawn("skin", f.paths.empty() ? f.key : f.paths.back(), error);
  return false;
}

}  // namespace

void list_worn_pictures(WorldModels& m, std::span<const Placed> placed) {
  for (const Placed& p : placed) {
    if (p.skin_picture.empty()) continue;
    const std::string key = "picture:" + p.skin_picture;
    const auto [at, fresh] = m.player_skins.try_emplace(key, uint32_t(m.skin_files.size()));
    if (fresh) m.skin_files.push_back({key, true, {p.skin_picture}});
  }
}

const ModelKind& drawn_kind(const WorldModels& m, const Placed& p, Worn* worn) {
  const ModelKind& k = m.kinds[size_t(p.modelindex)];
  *worn = {};
  if (!p.skin_picture.empty()) {  // a picture in place of its own skin, once it is listed
    const auto at = m.player_skins.find("picture:" + p.skin_picture);
    if (at != m.player_skins.end()) worn->file = at->second;
    return k;
  }
  // One figure every player is drawn as (classic remix's `cr_models`), when it was read.
  const std::string& all = m.skin_choice.figure;
  const bool forced = !all.empty() && m.figures.contains(all);
  if (k.player && p.entity > 0 && p.entity <= sh::kMaxClients) {
    const std::string_view skin = models::forced_skin(m.skin_choice, p.side, p.skin_name);
    const models::Look figure =
        models::choose_figure(m.skin_choice, forced ? std::string_view(all) : p.model_name, skin,
                              m.figures, m.player_skins, m.figure_first_skins);
    if (!figure.folder.empty()) {  // the figure they named, in its folder's picture
      if (figure.skin != gr::kOwnSkin) worn->file = figure.skin;
      return m.figure_kinds[m.figures.at(figure.folder)];
    }
    worn->file = models::choose_skin(m.skin_choice, skin, m.player_skins);
    return k;
  }
  if ((!k.figure && k.carried.empty()) || m.figures.empty()) return k;
  if (forced && !m.figure_kinds[m.figures.at(all)].figure) {
    // Quake's figure on Quake II's players, in its own skin: its weapon is in
    // its own mesh, so the one carried is not drawn.
    static const ModelKind kNothing;
    return k.figure ? m.figure_kinds[m.figures.at(all)] : kNothing;
  }
  const models::Look look =
      models::choose_look(m.skin_choice, p.skin_name, m.figures, m.player_skins);
  if (look.folder.empty()) return k;
  if (k.figure) {
    if (look.skin == gr::kOwnSkin) return k;  // no skin of theirs listed: the server's figure
    worn->file = look.skin;
    return m.figure_kinds[m.figures.at(look.folder)];
  }
  // cl_vwep 0 (r_drawvweps): the folder's plain weapon in place of the one carried.
  auto found = m.figure_carried.end();
  if (!m.vweps.draw) found = m.figure_carried.find(look.folder + "/" + std::string(kPlainWeapon));
  if (found == m.figure_carried.end()) found = m.figure_carried.find(look.folder + "/" + k.carried);
  if (found == m.figure_carried.end()) return k;
  worn->model = m.figure_kinds[found->second].worn;
  return m.figure_kinds[found->second];
}

uint32_t worn_slot(ge::gpu::Device& d, WorldModels& m, uint32_t file) {
  if (file >= m.skin_files.size() || m.files == nullptr || m.morph.slot_count == 0)
    return gr::kNoSlot;
  WorldModels::Slots& s = m.slots;
  s.of_file.resize(m.skin_files.size(), gr::kNoSlot);
  s.failed.resize(m.skin_files.size(), false);
  s.file_in.resize(m.morph.slot_count, ~0u);
  s.used.resize(m.morph.slot_count, 0);
  if (s.of_file[file] != gr::kNoSlot) {
    s.used[s.of_file[file]] = s.frame;
    return s.of_file[file];
  }
  if (s.failed[file]) return gr::kNoSlot;
  gr::MorphSkin skin;
  if (!read_skin(*m.files, m.palette, m.skin_files[file], &skin)) {
    s.failed[file] = true;
    return gr::kNoSlot;
  }
  if (!m.skin_fullbrights) models::plain_fullbrights(skin);
  // The slot worn longest ago (one never used first); never one worn this frame.
  uint32_t slot = 0;
  for (uint32_t i = 1; i < s.used.size(); i++)
    if (s.used[i] < s.used[slot]) slot = i;
  if (s.used[slot] == s.frame && s.frame != 0) return gr::kNoSlot;
  if (s.file_in[slot] != ~0u) s.of_file[s.file_in[slot]] = gr::kNoSlot;
  gr::set_morph_slot(d, m.morph, slot, skin);
  s.file_in[slot] = file;
  s.of_file[file] = slot;
  s.used[slot] = s.frame;
  return slot;
}

void place_models(const Listen& l, std::vector<Placed>& out) {
  out.clear();
  if (!l.server) return;
  const sv::RulesCommon& s = *l.server;
  const int me = player_state(l).entity;
  const ge::console::Cvar* tp = s.cvars.find("teamplay");
  const bool teamplay = tp != nullptr && tp->on();
  const std::string mine = me > 0 && me <= sh::kMaxClients
                               ? sv::info_value(s.clients[size_t(me - 1)].userinfo, "team")
                               : std::string{};
  const int models = int(s.models.size());
  const bool qc = l.rules != nullptr && sv::qc_of(*l.rules) != nullptr;
  const ClientModule* rules_module = listen_module(l);  // its rows carry Quake II's look bits
  const bool q2 = rules_module != nullptr && rules_module->q2_look_bits;
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& ed = s.sv.edicts[size_t(e)];
    if (ed.free || ed.modelindex <= 0 || ed.modelindex >= models || e == me) continue;
    if (!model_shown(l, e)) continue;  // a taken item: its model text emptied
    Placed p;
    p.entity = e;
    p.modelindex = ed.modelindex;
    if (qc) {
      p.turns_as_q2 = true;
      p.frame = int(field_named(l, e, "frame"));
      p.skin = int(field_named(l, e, "skin"));
      p.effects = int(field_named(l, e, "effects"));
      // The weapon a player carries: the mod's `vw_index` into its visible weapons' list.
      if (e <= sh::kMaxClients && !s.vwep.empty()) p.vwep = int(field_named(l, e, "vw_index"));
    } else if (size_t(e) < s.world.entities.size()) {
      // Rules of our own (no program): their world rows carry the frame, the skin and the turn.
      // Their effects are their own game's bits, not these, so none are read.
      const sv::WorldEntity& row = s.world.entities[size_t(e)];
      p.frame = row.frame;
      p.skin = row.skin;
      p.turns = row.turns;
      if (row.carried_model > 0 && row.carried_model < models) p.carried = row.carried_model;
      if (q2) {  // Quake II's look bits: an item's glow, a power's shell
        const ge::classic::Q2Look look = ge::classic::q2_look(static_cast<uint32_t>(row.effects),
                                                              static_cast<uint32_t>(row.render_fx));
        p.pulse = look.pulse;
        p.spinning = look.spinning;
        p.bobs = look.bobs;
        p.full_bright = look.full_bright;
        p.bolt = look.missile == ge::classic::Q2Look::Missile::bolt;
        p.min_light = look.min_light;
        p.no_shadow = look.no_shadow;
        p.shell = look.shell;
        p.bleeds = look.bleeds;
        p.green_blood = look.green_blood;
        p.flies = look.flies;
        p.q2_anim = row.effects & 0x3c00;
        for (int c = 0; c < 3; c++) p.shell_rgb[c] = look.shell_rgb[c];
      }
    }
    p.alpha = entity_alpha(l, e);
    entity_look(l, e, p);
    p.origin = ed.origin;
    p.angles = ed.angles;
    if (e <= sh::kMaxClients) {
      const sv::ClientInfo& c = s.clients[size_t(e - 1)];
      p.top = colour_row(c, "topcolor", 0);
      p.bottom = colour_row(c, "bottomcolor", 0);
      p.skin_name = sv::info_value(c.userinfo, "skin");
      if (q2 && size_t(e) < s.world.entities.size() &&
          (uint32_t(s.world.entities[size_t(e)].render_fx) & ge::classic::kRfUseDisguise) != 0)
        p.skin_name = ge::classic::q2_disguised(p.skin_name);
      p.model_name = sv::info_value(c.userinfo, "model");
      p.side = models::side_of(teamplay, mine, sv::info_value(c.userinfo, "team"));
    }
    out.push_back(p);
    if (q2 && size_t(e) < s.world.entities.size() &&
        (s.world.entities[size_t(e)].effects & int(ge::classic::kSqPowerScreen)) != 0) {
      // A power screen that took a blow: its plate, frame 0, where its bearer stands, green.
      const auto plate =
          std::find(s.models.begin(), s.models.end(), ge::classic::kSqPowerScreenModel);
      if (plate != s.models.end()) {
        Placed w = p;
        w.entity = e + kPlateEntity;
        w.modelindex = int(plate - s.models.begin());
        w.frame = w.skin = w.carried = 0;
        w.frame_from = -1;
        w.shell = w.shell_only = true;
        w.shell_rgb[0] = w.shell_rgb[2] = 0;
        w.shell_rgb[1] = 1;
        w.pulse = false;
        out.push_back(w);
      }
    }
    if (p.carried > 0) {  // the weapon it carries: the same place and frame, its own model
      Placed w = p;
      w.entity = e + kCarriedEntity;
      w.modelindex = p.carried;
      w.skin = 0;
      w.carried = 0;
      out.push_back(w);
    }
  }
  for (size_t i = 0; i < s.statics.size(); i++) {
    const sv::StaticEntity& st = s.statics[i];
    if (st.modelindex <= 0 || st.modelindex >= models) continue;
    Placed p;
    p.entity = -1 - int(i);
    p.modelindex = st.modelindex;
    p.frame = int(st.frame);
    p.skin = int(st.skin);
    p.alpha = st.extras.has_alpha ? st.extras.alpha : 1.0f;
    if (st.extras.has_colormod)
      for (int c = 0; c < 3; c++) p.colormod[c] = st.extras.colormod[c];
    p.scale = st.scale;
    p.origin = st.origin;
    p.angles = st.angles;
    out.push_back(p);
  }
}

void place_returning(const Listen& l, double within_s, std::vector<Returning>& out) {
  out.clear();
  if (!l.server) return;
  const sv::RulesCommon& s = *l.server;
  const int models = int(s.models.size());
  const int n = std::min(s.world.entity_count, int(s.world.entities.size()));
  for (int e = sh::kMaxClients + 1; e < n; e++) {
    const sv::WorldEntity& row = s.world.entities[size_t(e)];
    if (row.back_in < 0 || row.back_in > within_s) continue;
    if (row.back_model <= 0 || row.back_model >= models) continue;
    Returning r;
    r.in_s = row.back_in;
    Placed& p = r.item;
    p.entity = e;
    p.modelindex = row.back_model;
    p.frame = row.frame;
    p.skin = row.skin;
    p.turns = row.turns;
    p.scale = row.scale;
    p.origin = row.origin;
    p.angles = row.angles;
    out.push_back(r);
  }
}

int made_case(std::string_view name) {
  for (int k = 0; k < ge::classic::kCasings; ++k)
    if (name == kEffectModels[size_t(EffectModel::case_hull) + size_t(k)]) return k;
  return -1;
}

Placed hologram_of(const Placed& item, const ge::classic::HologramLook& h) {
  Placed p = item;
  p.alpha = h.alpha;
  p.holo_blue = h.blue;
  p.holo_shell = h.shell_alpha;
  return p;
}

ModelsRead read_models(const SearchPath& files, std::span<const uint8_t> palette,
                       const br::Map& map, const ModelLoad& load, const GameAdapter& game) {
  ModelsRead m;
  m.alias_pitch_up = !game.pitch_down;
  m.skin_fullbrights = game.game == nullptr || game.game->skin_fullbrights;
  const std::string_view own_player = game.game != nullptr ? game.game->player_model : kPlayerModel;
  std::vector<gr::MorphModel>& morphs = m.morphs;
  // The skins with enhanced copies: the morph model, its pack's own skin, the copy and its scale.
  struct Enhanced {
    size_t at;
    gr::MorphSkin own;
    ge::assets::Image big;
    uint32_t from;
  };
  std::vector<Enhanced> enhanced;
  // The skins drawn from the game's pictures: the morph model and its pack's own skin.
  std::vector<std::pair<size_t, gr::MorphSkin>> stood_in;
  uint32_t most = 0;
  std::vector<gr::SpriteFrame>& frames = m.frames;
  std::set<std::string> refused;
  // The server's list, then the effects' own models (kEffectModels), then the visible weapons'.
  std::vector<std::string> names(load.names.begin(), load.names.end());
  for (const char* e : kEffectModels) names.emplace_back(e);
  const size_t vwep_at = names.size();
  m.vweps.first = uint32_t(vwep_at);
  m.vweps.count = uint32_t(std::min(load.vweps.size(), ge::classic::kMaxVweps));
  for (size_t i = 0; i < m.vweps.count; i++) {
    bool climbs = false;
    names.push_back(ge::classic::vwep_path(load.vweps[i], &climbs));
    if (load.vweps[i] == "-") m.vweps.dashes |= 1u << i;
    if (climbs) not_drawn("model", load.vweps[i], "a visible weapon's name leaves the game folder");
  }
  // A listed file the pack lacks is made from the game's own figure
  // (shooters_edge/classic/vweps.hpp), read once.
  std::optional<mo::Model> figure;
  ge::classic::FigureParts parts;
  std::vector<std::string> skin_of(names.size());  // a stand-in's: the model its skin is
  const auto stand_in = [&](const std::string& path, OpenedModel& out, std::string& skin) {
    if (!figure) {
      figure.emplace();
      OpenedModel f;
      std::string error;
      if (!game.open_model(game, files, std::string(kPlayerModel), f, error) ||
          f.form != ModelForm::morph || !ge::classic::figure_parts(f.morph, parts))
        return false;
      *figure = std::move(f.morph);
    }
    if (figure->frames.empty()) return false;
    const ge::classic::OpenModel open = [&](std::string_view at, mo::Model& model) {
      OpenedModel o;
      std::string error;
      if (!game.open_model(game, files, std::string(at), o, error) || o.form != ModelForm::morph)
        return false;
      model = std::move(o.morph);
      return true;
    };
    out = {};
    out.form = ModelForm::morph;
    return ge::classic::vwep_stand_in(path, *figure, parts, open, out.morph, &skin);
  };
  m.kinds.assign(names.size(), {});
  m.brush_of.assign(names.size(), 0);
  m.brushes = uint32_t(map.models.size());
  for (size_t i = 0; i < names.size(); i++) {
    const std::string& name = names[i];
    const bool own = i >= load.names.size();  // an effect's: no word when the pack lacks it
    const bool vwep = i >= vwep_at;
    ModelKind& k = m.kinds[i];
    // [1] is the map itself and "*N" its own brush models: the map's to draw, not these.
    if (name.size() > 1 && name[0] == '*') {
      const int n = std::atoi(name.c_str() + 1);
      if (n > 0 && uint32_t(n) < m.brushes) m.brush_of[i] = uint32_t(n);
      continue;
    }
    if (i == 1 || name.empty()) continue;
    k.path = name;
    const ge::classic::Replacement* rep = ge::classic::replacement_of(name);
    if (rep != nullptr) k.effect = rep->effect;
    OpenedModel opened;
    std::string error;
    if (const int made = own ? made_case(name) : -1; made >= 0) {  // the spent cases: made here
      opened.form = ModelForm::morph;
      opened.morph = ge::classic::casing_model(static_cast<ge::classic::Casing>(made), palette);
    } else if (!game.open_model(game, files, name, opened, error)) {
      if (own && rep != nullptr && rep->effect == "bubbles") {
        // The engine's bubble with no pack sprite under it (Quake II's): its made frame alone,
        // placed only while r_bubbles is on (world_fx.cpp's own bubbles).
        k.is = ModelKind::Is::sprite;
        k.first = k.made = uint32_t(frames.size());
        frames.push_back(gr::bubble_frame(kBubblePx));
        continue;
      }
      if (!(vwep && stand_in(name, opened, skin_of[i]))) {
        // Not in the files (the map itself is not in the packs by this name either) or refused.
        if (!own && !error.empty() && refused.insert(name).second) not_drawn("model", name, error);
        continue;
      }
    }
    if (opened.form == ModelForm::morph) {
      const mo::Model& model = opened.morph;
      k.is = ModelKind::Is::alias;
      // The visible weapons' body wears each player's skin and colours as the figure does.
      k.player = (name == own_player && !own_player.empty()) || (vwep && i == vwep_at);
      if (k.player)
        for (const mo::Frame& fr : model.frames) {
          m.player_frames.push_back(fr.name);
          k.frame_names.push_back(fr.name);
        }
      k.figure = name.starts_with("players/") && name.ends_with("/tris.md2");
      if (k.player || k.figure) {  // where a body lies still (cl_deadbodyfilter)
        std::vector<std::string> frame_names;
        frame_names.reserve(model.frames.size());
        for (const mo::Frame& fr : model.frames) frame_names.push_back(fr.name);
        k.resting = models::resting_frames(frame_names);
      }
      if (name.size() > 1 && name[0] == '#') k.carried = name.substr(1);
      k.first = uint32_t(morphs.size());
      k.frames = models::frame_groups(model);
      k.skins = models::skin_groups(model);
      k.spin = (model.flags & kSpin) != 0;
      for (const ClientModule* cm : client_modules())  // a game's items that turn where they lie
        k.q2_turns = k.q2_turns || (cm->item_turns != nullptr && cm->item_turns(name));
      k.flags = model.flags;
      k.synced = model.synced;
      bool any_stand_in = false;
      for (size_t s = 0; s < std::max<size_t>(1, model.skins.size()); s++) {
        morphs.push_back(models::morph_from_alias(model, palette, int(s)));
        if (!m.skin_fullbrights) models::plain_fullbrights(morphs.back().skin);
        if (s == 0) k.glow_share = models::glow_colour(morphs.back().skin, k.glow_rgb);
        if (s < opened.skins.size() && opened.skins[s].width > 0) {
          stood_in.emplace_back(morphs.size() - 1, morphs.back().skin);
          stand_in_skin(morphs.back().skin, opened.skins[s]);
          any_stand_in = true;
        }
      }
      // A figure that falls limp: its death frames, and spare frames after its own on every skin
      // for the bodies' poses (ragdolls.hpp).
      k.ragdoll = ragdoll_shape_of(name);
      if (k.ragdoll != nullptr && !model.frames.empty() &&
          morphs[k.first].positions.size() == model.frames.size()) {
        std::vector<std::string> frame_names;
        frame_names.reserve(model.frames.size());
        for (const mo::Frame& fr : model.frames) frame_names.push_back(fr.name);
        k.death_step = death_steps(frame_names);
        k.spare = uint32_t(model.frames.size());
        for (size_t s = k.first; s < morphs.size(); s++) {
          gr::MorphModel& mm = morphs[s];
          const std::vector<float> at = mm.positions[0], normal = mm.normals[0];
          mm.positions.insert(mm.positions.end(), kRagdollFrames, at);
          mm.normals.insert(mm.normals.end(), kRagdollFrames, normal);
        }
      } else {
        k.ragdoll = nullptr;
      }
      if (!load.cache.empty() && !model.skins.empty() && !any_stand_in) {
        std::vector<ge::assets::Image> big;
        const std::string stem = ge::classic::model_name(skin_of[i].empty() ? name : skin_of[i]);
        if (ge::classic::cached_skins(load.cache, stem, uint32_t(model.skins[0].width),
                                      uint32_t(model.skins[0].height), &big) &&
            big.size() == model.skins.size()) {
          for (size_t s = 0; s < big.size(); s++) {
            const uint32_t from = scale_of(morphs[k.first + s].skin, big[s]);
            if (from == 0) continue;
            most = std::max(most, from);
            enhanced.push_back({k.first + s, morphs[k.first + s].skin, std::move(big[s]), from});
          }
        }
      }
      if (rep != nullptr &&
          !rep->keep_glowing) {  // the engine's fire burns in its painted flame's place
        const mo::Model bare = ge::classic::drop_glowing(model);
        k.bare = uint32_t(morphs.size());
        for (size_t s = 0; s < std::max<size_t>(1, bare.skins.size()); s++)
          morphs.push_back(models::morph_from_alias(bare, palette, int(s)));
      }
    } else if (opened.form == ModelForm::sprite) {
      const mo::Sprite& sprite = opened.sprite;
      k.is = ModelKind::Is::sprite;
      k.first = uint32_t(frames.size());
      k.frames = models::sprite_groups(sprite);
      k.facing = models::facing_of(sprite.facing);
      for (gr::SpriteFrame& f : models::sprite_frames_of(sprite, palette))
        frames.push_back(std::move(f));
      // A flare's or a bubble's made frame, drawn in its place when its switch is on.
      if (k.effect == "flare" || k.effect == "bubbles") {
        k.made = uint32_t(frames.size());
        frames.push_back(k.effect == "flare" ? gr::flare_frame(kFlarePx)
                                             : gr::bubble_frame(kBubblePx));
      }
    } else if (opened.form == ModelForm::brush) {
      gr::MorphModel mm = models::morph_from_brush(opened.brush, palette);
      if (mm.indices.empty()) continue;
      k.is = ModelKind::Is::brush;
      k.first = uint32_t(morphs.size());
      morphs.push_back(std::move(mm));
    }
  }
  if (!stood_in.empty()) {
    // The game's pictures are drawn only when the atlas holds them all; else the packs' own.
    std::vector<gr::AtlasRect> rects;
    if (!gr::pack_morph_atlas(morphs, rects)) {
      for (auto& [at, own] : stood_in) morphs[at].skin = std::move(own);
      ge::core::output::status("shooters_edge: the models' skin pictures do not fit the " +
                               std::to_string(gr::kMorphAtlasSize) +
                               "-texel atlas together; the packs' own skins are drawn (next: "
                               "smaller pictures)");
    }
  }
  // The visible weapons draw when their body loaded, or the list draws the weapon alone (`-`).
  if (m.vweps.count > 0) {
    m.vweps.bodiless = load.vweps[0] == "-";
    m.vweps.on = m.vweps.bodiless || m.kinds[vwep_at].is == ModelKind::Is::alias;
  }
  bool any_player = false;
  for (const ModelKind& k : m.kinds) any_player = any_player || k.player;
  if (any_player) read_player_skins(files, m);
  bool any_figure = false;
  for (const ModelKind& k : m.kinds) any_figure = any_figure || k.figure;
  if (any_figure || any_player) read_figures(files, palette, game, m);
  if (!enhanced.empty()) {
    // After the figures, so the enhanced skins take only the room they leave (taken first, they
    // filled the atlas and every figure fell back to the default one). The atlas is one square:
    // every skin raised to twice the pack's first, then each again toward the cache's scale, a
    // step kept only while the atlas still holds them all; the rest stay where they were (the
    // pack's own at worst).
    std::vector<gr::AtlasRect> rects;
    std::vector<uint32_t> at_scale(enhanced.size(), 1);
    for (uint32_t k = 2; k <= most; k *= 2) {
      for (size_t i = 0; i < enhanced.size(); i++) {
        const Enhanced& e = enhanced[i];
        if (at_scale[i] != k / 2 || e.from % k != 0) continue;
        const gr::MorphSkin was = morphs[e.at].skin;
        morphs[e.at].skin = e.own;
        enhance_skin(morphs[e.at].skin, e.big, e.from, k);
        if (gr::pack_morph_atlas(morphs, rects))
          at_scale[i] = k;
        else
          morphs[e.at].skin = was;
      }
    }
    size_t kept = 0;
    for (const uint32_t k : at_scale) kept += k > 1;
    ge::core::output::status("shooters_edge: " + std::to_string(kept) + " of " +
                             std::to_string(enhanced.size()) + " skins enhanced from " +
                             load.cache.string());
  }
  // Every skin read above (the figures', the enhanced ones') lit whole in a game without them.
  if (!m.skin_fullbrights)
    for (gr::MorphModel& mm : morphs) models::plain_fullbrights(mm.skin);
  m.glow_disc = uint32_t(frames.size());  // gl_flashblend's disc, whatever the map holds
  frames.push_back(gr::glow_disc_frame(kGlowDiscPx));
  m.ramps = models::palette_ramps(palette);
  if (!map.models.empty()) m.probe = models::make_probe(map);
  if (!m.skin_files.empty()) {
    m.files = &files;
    m.palette.assign(palette.begin(), palette.end());
  }
  return m;
}

void create_models(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines, WorldModels& m,
                   const wgpu::BindGroupLayout& frame, ModelsRead read) {
  m.kinds = std::move(read.kinds);
  m.alias_pitch_up = read.alias_pitch_up;
  m.brush_of = std::move(read.brush_of);
  m.brushes = read.brushes;
  m.probe = std::move(read.probe);
  m.player_skins = std::move(read.player_skins);
  m.figures = std::move(read.figures);
  m.figure_carried = std::move(read.figure_carried);
  m.figure_first_skins = std::move(read.figure_first_skins);
  m.figure_kinds = std::move(read.figure_kinds);
  m.vweps = read.vweps;
  m.glow_disc = read.glow_disc;
  m.skin_files = std::move(read.skin_files);
  m.files = read.files;
  m.palette = std::move(read.palette);
  m.skin_fullbrights = read.skin_fullbrights;
  m.slots = {};
  const std::vector<gr::MorphModel>& morphs = read.morphs;
  const std::vector<gr::SpriteFrame>& frames = read.frames;
  if (!morphs.empty()) {
    m.has_morph = gr::create_morph(d, pipelines, m.morph, frame, morphs, read.ramps,
                                   m.skin_files.empty() ? 0 : uint32_t(kSkinSlots));
    if (!m.has_morph)
      ge::core::output::status(
          "shooters_edge: the models' skins do not fit the atlas; models not drawn");
  }
  // The frames and triangles kept for the ash; the skins and coordinates are the GPU's alone.
  m.shapes.clear();
  m.shapes.reserve(morphs.size());
  m.morph_base.clear();
  m.morph_base.reserve(morphs.size());
  uint64_t base = 0;
  for (const gr::MorphModel& mm : morphs) {
    gr::MorphModel shape;
    shape.positions = mm.positions;
    shape.indices = mm.indices;
    m.shapes.push_back(std::move(shape));
    m.morph_base.push_back(base);  // render/morph's layout: every frame of each model in turn
    base += uint64_t(mm.vertex_count()) * mm.positions.size();
  }
  clear_ragdolls(m.ragdolls);
  if (!frames.empty()) {
    m.has_sprites = gr::create_sprites(d, pipelines, m.sprites, frame, frames);
    if (!m.has_sprites)
      ge::core::output::status("shooters_edge: the sprites do not fit the atlas; not drawn");
  }
}

void place_brushes(const WorldModels& m, std::span<const Placed> placed, double t,
                   std::vector<ba::Mover>& out) {
  out.clear();
  if (m.kinds.empty() || m.brushes < 2) return;
  out.resize(m.brushes - 1);
  for (uint32_t k = 1; k < m.brushes; k++) {
    out[k - 1].model = k;
    out[k - 1].hidden = true;
  }
  for (const Placed& p : placed) {
    if (size_t(p.modelindex) >= m.brush_of.size()) continue;
    const uint32_t n = m.brush_of[size_t(p.modelindex)];
    if (n == 0) continue;
    ba::Mover& mv = out[n - 1];
    mv.hidden = false;
    to_world(p.origin, mv.offset);
    // Turned by its angles about the map's origin, where a rotating model is built round its
    // centre (pitch not reversed: that is the vertex-animated models' own quirk).
    const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
    if (ang[0] != 0 || ang[1] != 0 || ang[2] != 0) models::rotation_of(ang, false, mv.rotation);
    mv.frame = p.q2_anim < 0 ? -1 : ge::classic::q2_texture_frame(uint32_t(p.q2_anim), p.frame, t);
  }
}

void place_brush_models(const WorldModels& m, std::span<const Placed> placed,
                        std::span<const ba::PlacedModel> rest, std::vector<ba::PlacedModel>& out) {
  out.clear();
  for (const Placed& p : placed) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= m.brush_of.size()) continue;
    const uint32_t n = m.brush_of[size_t(p.modelindex)];
    if (n == 0) continue;
    ba::PlacedModel at;
    at.model = n;
    at.origin[0] = p.origin.x, at.origin[1] = p.origin.y, at.origin[2] = p.origin.z;
    at.pitch = p.angles.x, at.yaw = p.angles.y, at.roll = p.angles.z;
    out.push_back(at);
  }
  for (const ba::PlacedModel& still : rest)
    if (std::find(m.brush_of.begin(), m.brush_of.end(), still.model) == m.brush_of.end())
      out.push_back(still);
}

bool body_triangles(const WorldModels& m, const Placed& placed, double time_s,
                    std::vector<float>& out) {
  out.clear();
  const Placed p = placed.q2_anim > 0 ? q2_cycled(placed, time_s) : placed;
  if (p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size()) return false;
  Worn worn_skin;
  const ModelKind& k = drawn_kind(m, p, &worn_skin);
  if (k.is != ModelKind::Is::alias) return false;
  // The model and frame as prepare_models picks them.
  const double at =
      k.synced ? time_s : time_s + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
  const uint32_t model = k.first + models::frame_in(k.skins, p.skin, at);
  if (model >= m.shapes.size()) return false;
  const gr::MorphModel& shape = m.shapes[model];
  if (shape.positions.empty()) return false;
  out.reserve(shape.indices.size() * 3);
  // A limp body (v_ragdoll) is where its last draw laid it, not where its animation stands: the
  // spare frame about the place it died (world m), turned back into the model's own frame so it
  // is placed as any other (shadows, wounds).
  if (const auto limp = m.last_pose.find(p.entity); limp != m.last_pose.end() &&
                                                    ragdoll_falling(m.ragdolls, p.entity) &&
                                                    limp->second.frame_a < shape.positions.size()) {
    const std::vector<float>& lie = shape.positions[limp->second.frame_a];
    double w[3];
    to_world(p.origin, w);
    const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
    float q[4];
    models::rotation_of(ang, k.is == ModelKind::Is::alias && m.alias_pitch_up, q);
    const double x = -q[0], y = -q[1], z = -q[2], s = q[3];  // the turn undone
    for (const uint32_t i : shape.indices) {
      double v[3];
      for (size_t c = 0; c < 3; c++)
        v[c] = limp->second.position[c] + lie[size_t(i) * 3 + c] - w[c];
      const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                           2 * (x * v[1] - y * v[0])};
      out.push_back(float(v[0] + s * t[0] + (y * t[2] - z * t[1])));
      out.push_back(float(v[1] + s * t[1] + (z * t[0] - x * t[2])));
      out.push_back(float(v[2] + s * t[2] + (x * t[1] - y * t[0])));
    }
    return !out.empty();
  }
  uint32_t a = 0, b = 0;
  float f = 0;
  frames_of(k, p, at, a, b, f);
  const auto last = uint32_t(shape.positions.size() - 1);
  const std::vector<float>& pa = shape.positions[std::min(a, last)];
  const std::vector<float>& pb = shape.positions[std::min(b, last)];
  for (const uint32_t i : shape.indices)
    for (size_t c = 0; c < 3; c++) {
      const float va = pa[size_t(i) * 3 + c];
      out.push_back(f > 0 ? va + (pb[size_t(i) * 3 + c] - va) * f : va);
    }
  return !out.empty();
}

bool body_rest(const WorldModels& m, const Placed& p, double time_s, uint32_t tri, float a, float b,
               float out[3]) {
  if (p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size()) return false;
  Worn worn_skin;
  const ModelKind& k = drawn_kind(m, p, &worn_skin);
  if (k.is != ModelKind::Is::alias) return false;
  const double at =
      k.synced ? time_s : time_s + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
  const uint32_t model = k.first + models::frame_in(k.skins, p.skin, at);
  if (model >= m.shapes.size()) return false;
  const gr::MorphModel& shape = m.shapes[model];
  if (shape.positions.empty() || size_t(tri) * 3 + 2 >= shape.indices.size()) return false;
  const std::vector<float>& rest = shape.positions[0];
  float c[3][3];
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) c[i][j] = rest[size_t(shape.indices[size_t(tri) * 3 + i]) * 3 + j];
  for (int j = 0; j < 3; ++j)
    out[j] = (c[0][j] + a * (c[1][j] - c[0][j]) + b * (c[2][j] - c[0][j])) * p.scale;
  return true;
}

bool held_tip(const WorldModels& m, const Placed& p, double time_s, const double forward[3],
              double tip[3]) {
  thread_local std::vector<float> body;
  if (!body_triangles(m, p, time_s, body)) return false;
  double w[3];
  to_world(p.origin, w);
  const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
  float q[4];
  models::rotation_of(ang, m.alias_pitch_up, q);
  const double x = q[0], y = q[1], z = q[2], s = q[3];
  double best = -1e30;
  for (size_t i = 0; i + 2 < body.size(); i += 3) {
    const double v[3] = {body[i], body[i + 1], body[i + 2]};
    const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                         2 * (x * v[1] - y * v[0])};
    const double r[3] = {v[0] + s * t[0] + (y * t[2] - z * t[1]),
                         v[1] + s * t[1] + (z * t[0] - x * t[2]),
                         v[2] + s * t[2] + (x * t[1] - y * t[0])};
    const double d = r[0] * forward[0] + r[1] * forward[1] + r[2] * forward[2];
    if (d <= best) continue;
    best = d;
    for (int c = 0; c < 3; ++c) tip[c] = w[c] + r[c];
  }
  return best > -1e30;
}

namespace {

// What player `p` (drawn as kind `k`) carries under the visible weapons: false when he is drawn
// as he stands; else his body's kind (`body`: false for none) and his weapon's (0 none).
bool vwep_of(const WorldModels& m, const Placed& p, const ModelKind& k, bool& body,
             uint32_t& weapon) {
  const Vweps& v = m.vweps;
  if (!v.on || !v.draw || !k.player || uint32_t(p.modelindex) == v.first) return false;
  if (p.vwep <= 0 && !p.vwep_bare) return false;
  Worn worn;
  if (&drawn_kind(m, p, &worn) != &k) return false;  // a figure of a folder: its own weapon
  weapon = 0;
  body = !v.bodiless;
  const uint32_t i = p.vwep > 0 ? uint32_t(p.vwep) : 0;
  if (i == 0 || i >= v.count) return p.vwep_bare;  // past the list: as he stands
  if ((v.dashes >> i & 1u) != 0) return true;      // a weapon of none: the body alone
  if (m.kinds[v.first + i].is != ModelKind::Is::alias) return p.vwep_bare;  // not loaded
  weapon = v.first + i;
  return true;
}

}  // namespace

std::span<const Placed> filtered_models(const WorldModels& m, const ModelFilters& f,
                                        std::span<const Placed> placed, std::vector<Placed>& kept) {
  static_assert(effects::kTrailGib == 4, "model_filters.cpp names the bleeding flag by its value");
  bool carry = false;
  if (m.vweps.on && m.vweps.draw)
    for (const Placed& p : placed) carry = carry || p.vwep > 0 || p.vwep_bare;
  if (!f.any() && !carry) return placed;
  kept.clear();
  for (const Placed& p : placed) {
    const bool known = p.modelindex >= 0 && size_t(p.modelindex) < m.kinds.size();
    if (!known) {
      kept.push_back(p);
      continue;
    }
    const ModelKind& k = m.kinds[size_t(p.modelindex)];
    const bool flame = k.bare != ModelKind::kNone || k.effect.starts_with("fire");
    const uint32_t flags = k.flags | (p.bleeds ? effects::kTrailGib : 0u);  // Quake II's pieces
    if (hidden_by(f, flags, k.resting, p.frame, flame)) continue;
    bool body = true;
    uint32_t weapon = 0;
    if (!carry || !vwep_of(m, p, k, body, weapon)) {
      kept.push_back(p);
      continue;
    }
    if (body) {  // the list's body, without the gun the figure holds
      kept.push_back(p);
      kept.back().modelindex = int(m.vweps.first);
    }
    if (weapon != 0) {  // the weapon on the body's frame, in its own skin and colours
      Placed w = p;
      w.entity = p.entity + kCarriedEntity;
      w.modelindex = int(weapon);
      w.skin = 0;
      w.top = models::kShirtRow;
      w.bottom = models::kPantsRow;
      w.skin_name.clear();
      w.model_name.clear();
      w.side = models::Side::none;
      w.vwep = 0;
      w.vwep_bare = false;
      kept.push_back(std::move(w));
    }
  }
  return kept;
}

namespace {

// A brush model of its own file (a health or an ammo box, an exploding crate) as triangles: its
// one frame, nine floats a triangle, its own frame (m). False when it has none.
bool brush_triangles(const WorldModels& m, const ModelKind& k, std::vector<float>& out) {
  out.clear();
  if (k.first >= m.shapes.size() || m.shapes[k.first].positions.empty()) return false;
  const gr::MorphModel& box = m.shapes[k.first];
  out.reserve(box.indices.size() * 3);
  for (const uint32_t i : box.indices)
    for (size_t c = 0; c < 3; c++) out.push_back(box.positions[0][size_t(i) * 3 + c]);
  return !out.empty();
}

}  // namespace

void placed_in_world(const WorldModels& m, const Placed& p, bool alias, std::span<const float> body,
                     std::vector<float>& out) {
  double w[3];
  to_world(p.origin, w);
  const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
  float q[4];
  models::rotation_of(ang, alias && m.alias_pitch_up, q);
  const double x = q[0], y = q[1], z = q[2], s = q[3];
  for (size_t i = 0; i + 2 < body.size(); i += 3) {
    const double v[3] = {body[i], body[i + 1], body[i + 2]};
    const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                         2 * (x * v[1] - y * v[0])};
    out.push_back(float(w[0] + v[0] + s * t[0] + (y * t[2] - z * t[1])));
    out.push_back(float(w[1] + v[1] + s * t[1] + (z * t[0] - x * t[2])));
    out.push_back(float(w[2] + v[2] + s * t[2] + (x * t[1] - y * t[0])));
  }
}

void player_bodies(const WorldModels& m, std::span<const Placed> placed, double time_s,
                   std::vector<float>& out, std::vector<ge::render::XrayBody>& bodies) {
  std::vector<float> body;
  for (const Placed& p : placed) {
    if (p.entity <= 0 || p.entity > sh::kMaxClients || size_t(p.modelindex) >= m.kinds.size())
      continue;
    Worn worn_skin;
    const ModelKind& k = drawn_kind(m, p, &worn_skin);
    if (k.is != ModelKind::Is::alias || !(k.player || k.figure)) continue;
    if (p.warp.shown <= 0 || p.alpha <= 0) continue;  // not in the world this frame
    if (!body_triangles(m, p, time_s, body)) continue;
    const size_t first = out.size();
    placed_in_world(m, p, true, body, out);
    bodies.push_back({uint32_t(first / 9), uint32_t((out.size() - first) / 9)});
  }
}

void shadow_casters(const WorldModels& m, std::span<const Placed> placed, const Placed* self,
                    const gr::FrameView& view, std::vector<float>& out,
                    std::vector<ge::brush::app::CasterBox>& boxes) {
  out.clear();
  boxes.clear();
  std::vector<float> body;
  const auto cast = [&](const Placed& p) {
    if (size_t(p.modelindex) >= m.kinds.size()) return;
    Worn worn_skin;
    const ModelKind& k = drawn_kind(m, p, &worn_skin);
    const bool brush = k.is == ModelKind::Is::brush;
    if ((k.is != ModelKind::Is::alias && !brush) || k.effect.starts_with("fire")) return;
    if (p.warp.shown < 1) return;  // half ash: its shadow would be whole
    if (p.alpha < 0.5f) return;    // mostly see-through: a whole shadow would give it away
    double w[3];
    to_world(p.origin, w);
    const double dx = w[0] - view.eye[0], dy = w[1] - view.eye[1], dz = w[2] - view.eye[2];
    if (dx * dx + dy * dy + dz * dz > kCasterReachM * kCasterReachM) return;
    if (brush ? !brush_triangles(m, k, body) : !body_triangles(m, p, view.time_s, body)) return;
    const size_t first = out.size();
    placed_in_world(m, p, !brush, body, out);
    ge::brush::app::CasterBox box{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    for (size_t i = first; i < out.size(); i += 3)
      for (int a = 0; a < 3; ++a) {
        box.lo[a] = std::min(box.lo[a], out[i + size_t(a)]);
        box.hi[a] = std::max(box.hi[a], out[i + size_t(a)]);
      }
    box.first = uint32_t(first / 3);
    box.count = uint32_t((out.size() - first) / 3);
    if (out.size() > first) boxes.push_back(box);
  };
  for (const Placed& p : placed) cast(p);
  if (self != nullptr) cast(*self);
}

namespace {

// Quake II's shell over the plain draw `plain` (q2_look.hpp): the same model, pose and
// motion, pushed out along its normals, one flat colour, see-through; its colour pulses with the
// glow.
void add_shell(WorldModels& m, const Placed& p, const ge::classic::PowerLook& look,
               const gr::MorphDraw& plain, double t) {
  if (m.morph_draws.size() >= gr::kMaxMorphDraws) return;
  gr::MorphDraw shell = plain;
  shell.shell_push = float(ge::classic::kSqShellPushUnits * br::kUnitM) * p.scale;
  for (int c = 0; c < 3; c++) shell.shell[c] = look.shell_rgb[c];
  if (look.pulse) ge::classic::q2_pulse(shell.shell, t);
  shell.alpha = ge::classic::kSqShellAlpha;
  shell.burn = {};
  shell.blood = {};
  m.morph_draws.push_back(shell);
}

// An item coming back (r_respawns): its light turned toward the hologram's blue by `blue`, lit
// evenly (a projection carries its own light, no shading side).
void hologram_light(gr::MorphDraw& g, float blue) {
  for (int c = 0; c < 3; c++) {
    const float own = g.ambient[c] + g.shade[c];
    const float b = ge::classic::kHologramBlue[c] * std::max(0.6f, own);
    g.ambient[c] += blue * (b - g.ambient[c]);
    g.shade[c] *= 1 - blue;
  }
  g.glow *= 1 - 0.5f * blue;
}

// Its blue shell over the plain draw, a little out from it, see-through by `holo_shell`.
void add_hologram_shell(WorldModels& m, const Placed& p, const gr::MorphDraw& plain) {
  if (m.morph_draws.size() >= gr::kMaxMorphDraws) return;
  gr::MorphDraw shell = plain;
  shell.shell_push = float(kHologramShellUnits * br::kUnitM) * p.scale;
  for (int c = 0; c < 3; c++) shell.shell[c] = ge::classic::kHologramBlue[c];
  shell.alpha = p.holo_shell;
  shell.burn = {};
  shell.blood = {};
  m.morph_draws.push_back(shell);
}

// Its ground shadow (model_shadow.hpp) under the plain draw `plain`: the same model, pose and
// motion squashed onto the floor `lit` found under it, black, see-through; `quake_light` Quake's
// fixed lean (the 29 family's maps), else Quake II's along the way it faces.
void add_shadow(WorldModels& m, const Placed& p, const ModelKind& k, const WorldModels::Lit& lit,
                int mode, bool quake_light, const gr::MorphDraw& plain) {
  if (m.morph_draws.size() >= gr::kMaxMorphDraws) return;
  float radius = 0;
  if (mode >= 2 && plain.model < m.shapes.size()) {
    auto [found, fresh] = m.radius.try_emplace(plain.model, 0.0f);
    if (fresh && !m.shapes[plain.model].positions.empty()) {
      const std::vector<float>& f = m.shapes[plain.model].positions[0];
      float most = 0;
      for (size_t i = 0; i + 2 < f.size(); i += 3)
        most = std::max(most, f[i] * f[i] + f[i + 1] * f[i + 1] + f[i + 2] * f[i + 2]);
      found->second = std::sqrt(most);
    }
    radius = found->second * p.scale / float(br::kUnitM);
  }
  const Shadow s = shadow_of({.mode = mode,
                              .animated = k.is == ModelKind::Is::alias,
                              .see_through = p.alpha < 1,
                              .no_shadow = p.no_shadow,
                              .floor_found = lit.floor_found,
                              .floor_up = lit.floor.up,
                              .height_units = p.origin.z - lit.floor.z,
                              .radius_units = radius,
                              .yaw_deg = p.angles.y,
                              .fixed_light = quake_light});
  if (s.alpha <= 0) return;
  gr::MorphDraw shadow = plain;
  shadow.flat = true;
  shadow.flat_y = float(double(lit.floor.z + kShadowLiftUnits) * br::kUnitM);
  shadow.flat_lean[0] = s.lean_x;  // the map's x is the engine's x, its y the engine's z
  shadow.flat_lean[1] = s.lean_y;
  shadow.shell[0] = shadow.shell[1] = shadow.shell[2] = 0;
  shadow.alpha = s.alpha;
  shadow.burn = {};
  shadow.blood = {};
  m.morph_draws.push_back(shadow);
}

// gl_flashblend: each of the moment's `lights` a glow disc turned to the eye, added to the picture
// (shooters_edge/classic/flash_blend.hpp, QuakeWorld's colours), none for the player's own
// (`self`); an eye inside one tints the screen instead (`flash_tint`).
void add_glow_discs(WorldModels& m, const gr::FrameView& view,
                    std::span<const ba::DynamicLight> lights, int self) {
  for (const ba::DynamicLight& l : lights) {
    ge::classic::FlashIn in{.radius_units = l.radius / br::kUnitM,
                            .game = ge::classic::FlashGame::quakeworld,
                            .own = self != 0 && l.entity == self};
    for (int a = 0; a < 3; a++) {  // map units, axes as the engine's: the rule turns no axis
      in.light[a] = l.pos[a] / br::kUnitM;
      in.colour[a] = l.colour[a];
      in.eye[a] = view.eye[a] / br::kUnitM;
    }
    const ge::classic::Glow g = ge::classic::flash_glow(in);
    m.flash_tint = std::max(m.flash_tint, g.tint);
    if (!g.disc || !m.has_sprites || m.glow_disc == ModelKind::kNone ||
        m.sprite_draws.size() >= gr::kMaxSprites)
      continue;
    gr::SpriteDraw s;
    s.frame = m.glow_disc;
    s.facing = gr::SpriteFacing::parallel;
    s.blend = gr::SpriteBlend::add;
    s.outdoor = 0;
    s.smooth = true;
    s.glow = 1;
    s.scale = float(2 * g.radius_units * br::kUnitM / kGlowDiscPx);
    for (int c = 0; c < 3; c++) s.colour[c] = float(std::pow(g.colour[c], 2.2));  // added as shown
    for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = g.centre[a] * br::kUnitM;
    m.sprite_draws.push_back(s);
  }
}

}  // namespace

void prepare_models(ge::gpu::Device& d, WorldModels& m, const br::Map& map,
                    std::span<const Placed> placed, const gr::FrameView& view, double brightness,
                    double minlight, bool smooth, const InPlace& in_place,
                    std::span<const ge::brush::app::DynamicLight> dynamic, double dynamic_strength,
                    const Burning* burning,
                    std::span<const std::pair<int, gr::MorphBlood>> bloodied,
                    const RagdollWorld* ragdolls) {
  list_worn_pictures(m, placed);
  const bool bare_flames = in_place.flames;
  const bool q2 = map.family == br::Family::v38;
  m.morph_draws.clear();
  m.sprite_draws.clear();
  m.near.clear();
  m.slots.frame++;
  for (size_t i = 0; i < placed.size(); i++) {
    const Placed& p = placed[i];
    if (size_t(p.modelindex) >= m.kinds.size()) continue;
    if (m.kinds[size_t(p.modelindex)].is == ModelKind::Is::none) continue;
    double w[3];
    to_world(p.origin, w);
    const double dx = w[0] - view.eye[0], dy = w[1] - view.eye[1], dz = w[2] - view.eye[2];
    m.near.push_back({dx * dx + dy * dy + dz * dz, i});
  }
  // The nearest first, so a crowded map drops the far ones.
  std::sort(m.near.begin(), m.near.end());
  const double t = view.time_s;
  // The bodies' world with this frame's moving brushes (lifts, doors) in it: their boxes as they
  // stand, the map's own boxes moved by each entity's origin.
  RagdollWorld limp_world;
  if (ragdolls != nullptr) {
    limp_world = *ragdolls;
    m.movers.clear();
    for (const Placed& p : placed) {
      if (p.modelindex <= 0 || size_t(p.modelindex) >= m.brush_of.size()) continue;
      const uint32_t n = m.brush_of[size_t(p.modelindex)];
      if (n == 0 || n >= map.models.size()) continue;
      const br::Model& bm = map.models[n];
      const float lo[3] = {bm.mins[0] + p.origin.x, bm.mins[1] + p.origin.y,
                           bm.mins[2] + p.origin.z};
      const float hi[3] = {bm.maxs[0] + p.origin.x, bm.maxs[1] + p.origin.y,
                           bm.maxs[2] + p.origin.z};
      double a[3], b[3];
      br::to_engine(lo, a);
      br::to_engine(hi, b);
      LimpMover mv;
      for (int k = 0; k < 3; k++) mv.lo[k] = std::min(a[k], b[k]), mv.hi[k] = std::max(a[k], b[k]);
      m.movers.push_back(mv);
    }
    limp_world.movers = m.movers;
  }
  if (ragdolls != nullptr)
    begin_ragdolls(m.ragdolls, t);
  else if (!m.ragdolls.bodies.empty())
    clear_ragdolls(m.ragdolls);
  Placed cycled;
  for (const auto& [dist, i] : m.near) {
    const Placed& p = placed[i].q2_anim > 0 ? (cycled = q2_cycled(placed[i], t)) : placed[i];
    // What a limp body carried is not drawn while it lies.
    if (ragdolls != nullptr && p.entity >= kCarriedEntity && p.entity < kPlateEntity &&
        ragdoll_falling(m.ragdolls, p.entity - kCarriedEntity))
      continue;
    Worn worn;
    const ModelKind& k = drawn_kind(m, p, &worn);
    double w[3];
    to_world(p.origin, w);
    // Unsynced copies each start their loop at their own moment.
    const double at = k.synced ? t : t + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
    if (k.is == ModelKind::Is::sprite) {
      if (!m.has_sprites || m.sprite_draws.size() >= gr::kMaxSprites) continue;
      // Only a share of the bubbles the game blows is drawn, in either look (r_bubbles_share).
      if (k.effect == "bubbles" && !bubble_kept(p.entity, in_place.bubbles_share)) continue;
      if (k.effect == "explosion" && in_place.explosions) continue;
      const bool flare = k.made != ModelKind::kNone && k.effect == "flare" && in_place.flares;
      const bool bubble = k.made != ModelKind::kNone && k.effect == "bubbles" && in_place.bubbles;
      if (flare || bubble) {
        gr::SpriteDraw s;
        s.frame = k.made;
        s.facing = gr::SpriteFacing::parallel;
        s.outdoor = 0;
        s.smooth = true;
        if (flare) {
          s.blend = gr::SpriteBlend::add;
          s.scale = float(kFlareM / kFlarePx);
          s.glow = 2.5f;  // a lamp outshines the wall it hangs on
          s.colour[0] = 1.0f, s.colour[1] = 0.74f, s.colour[2] = 0.42f;  // the globe's warm flame
          for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = w[a];
          m.sprite_draws.push_back(s);
          continue;
        }
        s.blend = gr::SpriteBlend::over;
        s.glow = 0.7f;  // its rim catches the room's light
        // Each its own phase, so a column of bubbles never wobbles as one.
        const double ph = double(uint32_t(p.entity) * 2654435761u % 6283) * 1e-3;
        double c[3] = {w[0], w[1], w[2]};
        c[0] += kBubbleWobbleM * std::sin(t * 2 * 3.14159265358979 * 2.7 + ph);
        c[2] += kBubbleWobbleM * std::cos(t * 2 * 3.14159265358979 * 2.3 + ph * 1.3);
        s.scale = float(kBubbleM / kBubblePx);
        for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = c[a];
        m.sprite_draws.push_back(s);
        continue;
      }
      gr::SpriteDraw s;
      s.frame = k.first + models::frame_in(k.frames, p.frame, at);
      for (int c = 0; c < 3; c++) s.position[c] = s.last[c] = w[c];
      s.facing = k.facing;
      const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
      models::rotation_of(ang, false, s.rotation);
      s.roll = float(p.angles.z * 3.14159265358979323846 / 180);
      s.scale = float(br::kUnitM);
      s.glow = 1;  // a sprite lights itself
      s.outdoor = 0;
      s.smooth = smooth;
      if (q2 && p.alpha < 1) {  // Quake II's see-through sprites (the BFG's ball) blend
        s.blend = gr::SpriteBlend::over;
        s.colour[3] = p.alpha;
      }
      // Under filtered pictures its frames are drawn between (r_lerpmodels, as a model's are):
      // the frame it is leaving, and the new one faded in over it as the game's step goes by.
      // Added light shares itself out between the two; a crisp look steps as it always did.
      if (smooth && p.lerp && p.frame_from >= 0 && p.frame_from != p.frame && p.frame_f < 1 &&
          m.sprite_draws.size() + 1 < gr::kMaxSprites) {
        const float f = std::clamp(p.frame_f, 0.0f, 1.0f);
        gr::SpriteDraw leaving = s;
        leaving.frame = k.first + models::frame_in(k.frames, p.frame_from, at);
        if (s.blend == gr::SpriteBlend::add) {
          for (int c = 0; c < 3; c++) leaving.colour[c] *= 1 - f, s.colour[c] *= f;
        } else {
          s.blend = gr::SpriteBlend::over;
          s.colour[3] *= f;
        }
        m.sprite_draws.push_back(leaving);
      }
      m.sprite_draws.push_back(s);
      continue;
    }
    if (!m.has_morph || m.morph_draws.size() >= gr::kMaxMorphDraws) continue;
    gr::MorphDraw g;
    g.model = bare_flames && k.bare != ModelKind::kNone ? k.bare : k.first;
    uint32_t frame_a = 0, frame_b = 0;
    float blend = 0;
    if (k.is == ModelKind::Is::alias) {
      g.model += models::frame_in(k.skins, p.skin, at);
      frames_of(k, p, at, frame_a, frame_b, blend);
    }
    for (int c = 0; c < 3; c++) g.now.position[c] = w[c];
    if (p.bobs && !in_place.items_still)
      g.now.position[1] += float(ge::classic::q2_bob_units(t) * br::kUnitM);
    float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
    const bool turns = p.turns || (p.turns_as_q2 && k.q2_turns);
    if (k.spin || turns) ang[1] = float(std::fmod(t * kSpinDegPerS, 360.0));
    if (turns) ang[0] = ang[2] = 0;  // yaw only
    if (in_place.roll_hack && p.entity > 0 && p.entity <= sh::kMaxClients &&
        p.entity != in_place.self)
      ang[2] = -ang[2];          // cl_rollhack: another player's lean the other way
    if (p.spinning && !turns) {  // upside down, its own yaw turned on 500 degrees a second
      ang[0] = 0;
      ang[2] = 180;
      ang[1] = float(std::fmod(t * ge::classic::kSqSpinDegPerS + p.angles.y, 360.0));
    }
    models::rotation_of(ang, k.is == ModelKind::Is::alias && m.alias_pitch_up, g.now.rotation);
    g.now.frame_a = frame_a;
    g.now.frame_b = frame_b;
    g.now.blend = blend;
    g.now.scale = p.scale;
    const auto last = m.last_pose.find(p.entity);
    if (ragdolls != nullptr && k.ragdoll != nullptr && k.spare != ModelKind::kNone &&
        p.entity > 0 && p.entity < kCarriedEntity && g.model < m.shapes.size() &&
        g.model < m.morph_base.size()) {
      RagdollIn in;
      in.entity = p.entity;
      in.modelindex = p.modelindex;
      in.model = g.model;
      in.spare = k.spare;
      in.step = frame_b < k.death_step.size() ? k.death_step[frame_b] : 0;
      in.shape = k.ragdoll;
      in.mesh = &m.shapes[g.model];
      in.base = m.morph_base[g.model];
      in.pose = &g.now;
      gr::MorphPose limp;
      if (ragdoll_pose(&d, &m.morph, m.ragdolls, limp_world, in, t, limp)) g.now = limp;
    }
    g.last = last == m.last_pose.end() || p.warp.shown < 1 ? g.now : last->second;
    g.warp = p.warp;
    g.alpha = p.alpha;
    if (burning != nullptr) g.burn = burn_skin_of(*burning, p.entity);
    for (const auto& [entity, blood] : bloodied)
      if (entity == p.entity) g.blood = blood;
    m.last_pose[p.entity] = g.now;
    g.tint[0] = p.top;
    g.tint[1] = p.bottom;
    models::forced_colours(m.skin_choice, p.side, &g.tint[0], &g.tint[1]);
    g.skin = worn.model;
    if (worn.file != Worn::kNoFile) g.slot = worn_slot(d, m, worn.file);
    if (k.figure || !k.carried.empty()) {  // Quake II's skins wear their own colours
      g.tint[0] = models::kShirtRow;
      g.tint[1] = models::kPantsRow;
    }
    // The light on the floor under it, taken again when it has moved.
    auto [found, fresh] = m.lit.try_emplace(p.entity);
    WorldModels::Lit& lit = found->second;
    const float dm = std::abs(lit.at.x - p.origin.x) + std::abs(lit.at.y - p.origin.y) +
                     std::abs(lit.at.z - p.origin.z);
    if (fresh || dm > kRelightUnits) {
      const float above[3] = {p.origin.x, p.origin.y, p.origin.z + 8};
      lit.floor_found =
          models::light_under(m.probe, map, above, lit.rgb, q2 ? kQ2Reach : 512, &lit.floor);
      if (!lit.floor_found) lit.rgb[0] = lit.rgb[1] = lit.rgb[2] = 1;
      lit.at = p.origin;
    }
    // The frame's dynamic lights at its middle (a figure's chest, an item's top), added as they
    // are to the floor under it.
    double dyn[3], toward[3];
    const double mid[3] = {w[0], w[1] + 16 * br::kUnitM, w[2]};
    effects::dynamic_light_at(dynamic, mid, dynamic_strength, dyn, toward, p.entity);
    // A player's figure under r_fullbrightskins.
    const bool a_player = (k.player || k.figure) && p.entity > 0 && p.entity <= sh::kMaxClients;
    const double fullbright = a_player ? std::clamp(m.fullbright, 0.0, 1.0) : 0;
    double floor_lum = 0, dyn_lum = 0;
    // Quake II's render bits: full light, its dynamic lights left out; or a tenth at least.
    double raw_rgb[3] = {lit.rgb[0], lit.rgb[1], lit.rgb[2]};
    if (p.infra_red) {
      raw_rgb[0] = 1;
      raw_rgb[1] = raw_rgb[2] = 0;
      dyn[0] = dyn[1] = dyn[2] = 0;
    } else if (p.full_bright) {
      raw_rgb[0] = raw_rgb[1] = raw_rgb[2] = 1;
      dyn[0] = dyn[1] = dyn[2] = 0;
    } else if (p.min_light) {
      const double r = raw_rgb[0] + dyn[0], g2 = raw_rgb[1] + dyn[1], b = raw_rgb[2] + dyn[2];
      const double len = std::sqrt(r * r + g2 * g2 + b * b);
      if (len < 0.1)
        for (int c = 0; c < 3; c++)
          raw_rgb[c] = len <= 0 ? 0.1 : (raw_rgb[c] + dyn[c]) * 0.1 / len - dyn[c];
    }
    for (int c = 0; c < 3; c++) {
      // The world's own soft floor (bsp_draw's r_minlight), so a thing in a dark corner reads
      // as the walls round it do.
      const double raw = raw_rgb[c];
      const double floor = p.infra_red ? raw : std::sqrt(raw * raw + minlight * minlight);
      const float l = float((floor + dyn[c]) * brightness * in_place.light);
      // The tint on its light, not its glow.
      g.ambient[c] = (q2 ? 1 : kAmbientShare) * l * p.colormod[c];
      g.shade[c] = in_place.flat ? 0.0f : (q2 ? 1 : kShadeShare) * l * p.colormod[c];
      if (fullbright > 0) {
        // r_fullbrightskins: lifted toward full light (a lightmap's 1, a wall as painted, at this
        // brightness, or its own light where that is more) with its shading gone; never darker.
        const float full = std::max(float(brightness) * p.colormod[c], g.ambient[c] + g.shade[c]);
        g.ambient[c] += float(fullbright) * (full - g.ambient[c]);
        g.shade[c] *= float(1 - fullbright);
      }
      floor_lum += floor;
      dyn_lum += dyn[c];
    }
    // From above and a little toward the eye, so a face turned to the player is never black;
    // turned toward the dynamic lights by their share of the light.
    const double len = std::sqrt(dist) + 1e-9;
    // On a 38 map, from the fixed light above the map's +x.
    double sd[3] = {-0.3 * (w[0] - view.eye[0]) / len, 0.9, -0.3 * (w[2] - view.eye[2]) / len};
    if (q2)
      for (int c = 0; c < 3; c++) sd[c] = kQ2Dir[c];
    g.shade_back = q2 ? kQ2Back : 0;
    const double sd_len = std::sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
    const double share = dyn_lum / (dyn_lum + floor_lum + 1e-9);
    for (int c = 0; c < 3; c++) sd[c] = (1 - share) * sd[c] / sd_len + share * toward[c];
    const double sl = std::sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]) + 1e-9;
    for (int c = 0; c < 3; c++) g.shade_dir[c] = float(sd[c] / sl);
    if (in_place.soft_light && !p.infra_red && fullbright == 0) {
      // The software renderers' model light, in their light levels (128 shows a texel as painted):
      // the floor's grey level as ambient and as shade, a dynamic light added to the ambient
      // (Quake) or to both (Quake II), the ambient held to 128 and the sum to 192, never below 5.
      // A texel shows at `level / 128` of its painted value; that is linear light at the power
      // 2.2, which the shader's straight line from the dark side to the lit one runs between.
      // Quake's light is grey, off the floor under it. Quake II's renderer reads it down the tree
      // from the model's own origin (`light_point`: a face on the crossed plane answers even
      // where it is not under the model) and keeps a luxel's brightest channel, a tie between the
      // top two taking the third (its loader's test is strict); a luxel's byte is its level.
      double floor_level = (raw_rgb[0] + raw_rgb[1] + raw_rgb[2]) / 3 * 128;
      if (q2) {
        float lux[3];
        const float origin[3] = {p.origin.x, p.origin.y, p.origin.z};
        br::light_point(map, origin, lux);
        const float lr = lux[0], lg = lux[1], lb = lux[2];
        double top = (lr > lg && lr > lb) ? lr : (lg > lr && lg > lb) ? lg : lb;
        if (p.full_bright) top = 1;
        if (p.min_light) top = std::max(top, 0.1);
        floor_level = top * 255;
      }
      const double add = (dyn[0] + dyn[1] + dyn[2]) / 3 * 128;
      double amb = std::min(floor_level + add, 128.0);
      double shade = q2 ? floor_level + add : floor_level;
      if (amb + shade > 192) shade = 192 - amb;
      amb = std::max(amb, 5.0);
      shade = std::max(shade, 0.0);
      const double dark = std::pow(amb / 128, 2.2), lit_side = std::pow((amb + shade) / 128, 2.2);
      for (int c = 0; c < 3; c++) {
        const double gain = brightness * in_place.light * p.colormod[c];
        g.ambient[c] = float(dark * gain);
        g.shade[c] = float((lit_side - dark) * gain);
      }
      g.shade_dir[0] = 1;  // the map's +x, the same for every model and every eye
      g.shade_dir[1] = g.shade_dir[2] = 0;
      g.shade_back = 0;
    }
    g.outdoor = 0;
    // Quake II's software renderer has no glowing texels on a model (its colour map keeps no
    // fullbright colours), so its skins' marks stay as lit as the rest of the skin.
    g.glow = q2 && in_place.soft_light && !p.infra_red && fullbright == 0 ? 0.0f : 1.0f;
    if (in_place.full_lit_once && p.bolt) {  // its painted colour, hot but not washed out
      g.glow = 0;
      for (int c = 0; c < 3; c++) g.ambient[c] = kBoltLevel * p.colormod[c], g.shade[c] = 0;
    }
    g.smooth = smooth;
    g.light_in_white = true;
    ge::classic::PowerIn power_in{.q2 = q2,
                                  .player = p.entity > 0 && p.entity <= sh::kMaxClients,
                                  .effects = static_cast<uint32_t>(p.effects),
                                  .model_flags = k.flags,
                                  .shell = p.shell,
                                  .pulse = p.pulse};
    for (int c = 0; c < 3; c++) power_in.shell_rgb[c] = p.shell_rgb[c];
    const ge::classic::PowerLook power =
        ge::classic::power_look(power_in, in_place.power_shells, in_place.item_pulse);
    if (power.pulse && !power.shell) ge::classic::q2_pulse(g.ambient, t);  // an item's glow
    if (p.holo_blue > 0) hologram_light(g, p.holo_blue);
    if (!p.shell_only) m.morph_draws.push_back(g);
    if (in_place.shadows > 0 && !p.shell_only) add_shadow(m, p, k, lit, in_place.shadows, !q2, g);
    if (power.shell) add_shell(m, p, power, g, t);
    if (p.holo_shell > 0) add_hologram_shell(m, p, g);
    // The weapon in a copied-in figure's hand: the same place, light and frame, its own picture.
    if (k.held != ModelKind::kNone && k.held < m.figure_kinds.size() &&
        m.morph_draws.size() < gr::kMaxMorphDraws) {
      const ModelKind& h = m.figure_kinds[k.held];
      gr::MorphDraw hw = g;
      hw.model = h.first;
      frames_of(h, p, at, hw.now.frame_a, hw.now.frame_b, hw.now.blend);
      hw.skin = gr::kOwnSkin;
      hw.slot = gr::kNoSlot;
      const int held_entity = p.entity + kCarriedEntity;
      const auto held_last = m.last_pose.find(held_entity);
      hw.last = held_last == m.last_pose.end() || p.warp.shown < 1 ? hw.now : held_last->second;
      m.last_pose[held_entity] = hw.now;
      m.morph_draws.push_back(hw);
      if (power.shell) add_shell(m, p, power, hw, t);
    }
  }
  m.flash_tint = 0;
  if (in_place.flash_blend) add_glow_discs(m, view, dynamic, in_place.self);
  if (m.has_morph) gr::prepare_morph(d, m.morph, m.morph_draws, view);
  if (m.has_sprites) gr::prepare_sprites(d, m.sprites, m.sprite_draws, view);
}

void encode_models(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                   gr::FrameRecorder& rec, wgpu::CommandEncoder& e, const gr::FrameTargets& targets,
                   const wgpu::BindGroup& frame) {
  if (m.has_morph) gr::encode_morph(m.morph, pipelines, rec, e, targets, frame);
}

void encode_model_sprites(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          gr::FrameRecorder& rec, wgpu::CommandEncoder& e,
                          const gr::FrameTargets& targets, const wgpu::BindGroup& frame) {
  if (m.has_sprites) gr::encode_sprites(m.sprites, pipelines, rec, e, targets, frame);
}

}  // namespace shooters_edge::client
