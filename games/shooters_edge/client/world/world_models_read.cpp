// The window's models read from the packs (world_models.hpp): items, weapons, flames, the players'
// figures and skins, enhanced skins and stand-ins.
//
// ge:summary The window's models read from the packs: items, weapons, figures, skins
// ge:keywords world-models read_models player-skins figures enhance-skin stand-in-skin
// ge:skill render shooter morph
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models.hpp"

#include "shooters_edge/client/effects/burning.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/figures/own_skeleton.hpp"
#include "shooters_edge/client/remix/both_palettes.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/read.hpp"
#include "core/output.hpp"
#include "core/side_work.hpp"
#include "morph/read.hpp"
#include "render/sprite_shapes.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/figure_bones.hpp"
#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/classic/figure_parts.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/classic/shot_glow.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"
#include "shooters_edge/client/figures/model_shadow.hpp"
#include "shooters_edge/client/remix/lent_figures.hpp"
#include "shooters_edge/client/world/hung_lamps.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"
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

using namespace detail::world_models;

namespace {

// Kind `k`'s spare frame without the flash its file paints at the gun (ModelKind::quiet_frame),
// after every skin's own frames: the firing frame, the flash's points where the frame before it
// folds them away.
void quiet_flash(const mo::Model& model, ModelKind& k, std::span<gr::MorphModel> skins) {
  const ge::classic::PaintedFlash flash = ge::classic::painted_flash(model);
  if (flash.frame < 0 || skins.empty() || skins[0].positions.size() <= size_t(flash.frame)) return;
  k.flash_frame = uint32_t(flash.frame);
  k.quiet_frame = uint32_t(skins[0].positions.size());
  for (gr::MorphModel& mm : skins) {
    std::vector<float> at = mm.positions[size_t(flash.frame)];
    const std::vector<float>& before = mm.positions[size_t(flash.ahead)];
    for (const uint32_t v : flash.vertices)
      std::copy_n(&before[size_t(v) * 3], 3, &at[size_t(v) * 3]);
    mm.normals.push_back(std::vector<float>(mm.normals[size_t(flash.frame)]));
    mm.positions.push_back(std::move(at));
  }
}

// v_body: where Quake's player has his arms (classic/enhance/models.hpp's ArmsCut): reaching to
// his gun more than 3 units ahead of his origin and 2 over it on his standing frame, and swinging
// more than 7 to a side over 2 as he stands and runs (his torso is 12 across).
constexpr ge::classic::ArmsCut kArms{3, 2, 7, 2};
// The same for a Quake II figure (players/<folder>/tris.md2), whose arms hold the carried weapon
// out before the chest (ahead of its front, over the belt) and hang at its sides past 8 units
// (its torso is 15 across), down to the belt's height as he crouches.
constexpr ge::classic::ArmsCut kFigureArms{7, 4, 8, 0};
constexpr uint32_t kSpin = 8;  // a model file's flag: the item turns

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

// The listed `path` opened: a file of the game's, a lent monster's figure or a film's guest.
bool open_listed(const GameAdapter& game, const SearchPath& files, const std::string& path,
                 OpenedModel& out, std::string& error) {
  if (names_lent(path)) return open_lent(files, path, out, error);
  if (names_guest(path)) return open_guest_model(files, path, out, error);
  return game.open_model(game, files, path, out, error);
}

// The file `path` opened, or the copy `memo` kept from an earlier read (null memo: opened here
// into `scratch`); null when the files do not hold it or it does not read.
const OpenedModel* open_kept(const GameAdapter& game, const SearchPath& files,
                             const std::string& path, ModelMemo* memo, OpenedModel& scratch,
                             std::string& error) {
  if (memo != nullptr)
    if (const auto it = memo->opened.find(path); it != memo->opened.end()) return it->second.get();
  if (!open_listed(game, files, path, scratch, error)) return nullptr;
  if (memo == nullptr) return &scratch;
  auto shared = std::make_shared<const OpenedModel>(std::move(scratch));
  const OpenedModel* kept = shared.get();
  memo->opened.emplace(path, std::move(shared));
  return kept;
}

std::string morph_key(const std::string& name, size_t skin) {
  return name + "#" + std::to_string(skin);
}

// Skin `skin` of the file `name` made a morph model, or the one `memo` kept from an earlier read.
gr::MorphModel made_morph(ModelMemo* memo, const std::string& name, const mo::Model& model,
                          std::span<const uint8_t> palette, size_t skin) {
  if (memo == nullptr) return models::morph_from_alias(model, palette, int(skin));
  const std::string key = morph_key(name, skin);
  auto it = memo->morphs.find(key);
  if (it == memo->morphs.end())
    it = memo->morphs.emplace(key, models::morph_from_alias(model, palette, int(skin))).first;
  return it->second;
}

// The listed files opened and made morph models into `memo` before the list is walked, which then
// takes each from there: the opening in turn (what it says of a damaged file is said here), the
// making, most of the time, side by side. A file that does not open is left for the walk to name.
void make_morphs_ahead(const SearchPath& files, std::span<const uint8_t> palette, ModelMemo& memo,
                       const GameAdapter& game, std::span<const std::string> names) {
  struct Ahead {
    std::string key;
    const mo::Model* model;
    size_t skin;
    gr::MorphModel made;
  };
  std::vector<Ahead> list;
  std::unordered_set<std::string> seen;
  for (size_t i = 0; i < names.size(); i++) {
    const std::string& name = names[i];
    // The map, its own brush models, a carried weapon's name and a shot's glow are no file here.
    if (i == 1 || name.empty() || name[0] == '*' || name[0] == '#' ||
        ge::classic::names_material(name) || memo.missing.contains(name) ||
        !seen.insert(name).second)
      continue;
    OpenedModel scratch;
    std::string error;
    const OpenedModel* opened = open_kept(game, files, name, &memo, scratch, error);
    if (opened == nullptr || opened->form != ModelForm::morph) continue;
    for (size_t s = 0; s < std::max<size_t>(1, opened->morph.skins.size()); s++)
      if (std::string key = morph_key(name, s); !memo.morphs.contains(key))
        list.push_back({std::move(key), &opened->morph, s, {}});
  }
  ge::core::run_pieces(list.size(), {}, {}, [&](size_t n) {
    list[n].made = models::morph_from_alias(*list[n].model, palette, int(list[n].skin));
  });
  for (Ahead& a : list) memo.morphs.emplace(std::move(a.key), std::move(a.made));
}

// THE FIGURES: every folder under `players/` with a figure (`tris.md2`, else `tris.mdl`; at most
// kMaxFigures; Quake II's own, or one a player of Quake names in `model`, its
// frames mapped from the game's figure's by name: classic/figure_frames.hpp), the weapons the
// server lists as carried (`#<file>`) in each that has them (their shared picture once, the first
// one's), each folder kept while the atlas holds it; and the pictures in each (`<skin>.tga`, `.png`
// or
// `.pcx`, not an icon `_i` nor `weapon`) listed, read whole the first time a player wears one, the
// first of each folder kept for a skin it lacks.
void read_figures(const SearchPath& files, std::span<const uint8_t> palette, ModelMemo* memo,
                  const GameAdapter& game, std::span<const OwnCarried> own_carried, ModelsRead& m) {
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
  std::vector<std::string> own_frames;  // Quake II's figure's frames, the first one read
  for (const auto& [folder, figure_file] : folders) {
    OpenedModel scratch;
    std::string error;
    std::string path = "players/";
    path.append(folder).append("/").append(figure_file);
    const bool painted = figure_file == "tris.md2";
    const OpenedModel* got = open_kept(game, files, path, memo, scratch, error);
    if (got == nullptr || got->form != ModelForm::morph) {
      if (!error.empty()) not_drawn("model", path, error);
      continue;
    }
    const OpenedModel& opened = *got;
    if (painted && own_frames.empty())
      for (const mo::Frame& fr : opened.morph.frames) own_frames.push_back(fr.name);
    const size_t morphs_before = m.morphs.size(), kinds_before = m.figure_kinds.size();
    ModelKind k;
    k.figure = painted;  // a Quake figure wears its own skins in the player's colours
    add_figure_kind(opened.morph, palette, k, m.morphs, nullptr, !painted);
    make_up_kind(k, m.morphs[k.first], opened.morph, path, path, memo);
    give_face(k, m.morphs[k.first], opened.morph, path);
    if (painted) {  // your own body in your eyes (v_body): no arms held out to the gun
      const mo::Model unarmed = ge::classic::without_arms(opened.morph, kFigureArms);
      if (unarmed.indices.size() < opened.morph.indices.size()) {
        ModelKind u;
        add_figure_kind(unarmed, palette, u, m.morphs);
        k.unarmed = u.first;
      }
    }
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
      if (const OwnCarried* o = ours_carried(m.kinds, own_carried, c)) {
        wk = m.kinds[o->kind];  // one of ours: the same model, held as this folder's gun is
        hold_ours(wk, *o->model, w.morph);
      } else {
        wk.carried = c;
        add_figure_kind(w.morph, palette, wk, m.morphs,
                        weapon_skin.width == 0 ? &weapon_skin : nullptr);
      }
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
    if (!fit_atlas(m.morphs, m.own_sheets)) {  // the atlas is full: the default figure's
      m.morphs.resize(morphs_before);
      m.figure_kinds.resize(kinds_before);
      ge::core::output::status("shooters_edge: players/" + folder +
                               " is drawn as the default figure: the atlas is full");
      continue;
    }
    for (size_t i = body + 1; i < m.figure_kinds.size(); i++)
      if (!m.figure_kinds[i].carried.empty() && m.figure_kinds[i].held_at.empty())
        m.figure_kinds[i].worn = worn;
    m.figures.emplace(folder, body);
    for (auto& [key, at] : carried_here) m.figure_carried.emplace(key, at);
  }
  // A figure that stands apart from players/ (classic remix's `cr_player`,
  // profiles/remix_arsenal.hpp's `kRemixFigures`), read as its row's folder when the files hold
  // it, in its own pictures, its frames mapped from the game's figure's: Quake's in Quake II's
  // window, and Quake III Arena's three parts or Return to Castle Wolfenstein's soldier on bones
  // in either, joined into one (classic/figure_parts.hpp, classic/figure_bones.hpp).
  const std::vector<std::string>& game_frames =
      !m.player_frames.empty() ? m.player_frames : own_frames;
  for (const profiles::RemixFigure& f : profiles::kRemixFigures) {
    const std::string folder(f.folder), path(f.file);
    const bool parts = path.ends_with('/');  // a figure's folder: made into one model
    if (path.empty() || game_frames.empty() || m.figures.contains(folder)) continue;
    if (!parts && !m.player_frames.empty()) continue;  // Quake's figure is Quake's own
    OpenedModel opened;
    std::string error;
    if (parts) {
      std::vector<uint8_t> legs;
      const bool bones = ge::classic::figure_bones_at(files, path);
      if (!bones && find_file(files, path + "lower.md3", legs).empty()) continue;  // not theirs
      if (!(bones ? ge::classic::figure_bones(files, path, f.skin, opened, error)
                  : ge::classic::figure_parts(files, f.folder, opened, error))) {
        if (!error.empty()) not_drawn("model", path, error);
        continue;
      }
    } else {
      std::vector<uint8_t> store;
      if (find_file(files, path, store).empty()) continue;
      if (!game.open_model(game, files, path, opened, error) || opened.form != ModelForm::morph) {
        if (!error.empty()) not_drawn("model", path, error);
        continue;
      }
    }
    const size_t morphs_before = m.morphs.size(), kinds_before = m.figure_kinds.size();
    ModelKind k;
    add_figure_kind(opened.morph, palette, k, m.morphs, nullptr, true);
    if (!parts) make_up_kind(k, m.morphs[k.first], opened.morph, path, path, memo);
    give_face(k, m.morphs[k.first], opened.morph, path);
    own_pictures(m.morphs, k.first, opened.skins);
    std::vector<std::string> names;
    names.reserve(opened.morph.frames.size());
    for (const mo::Frame& fr : opened.morph.frames) names.push_back(fr.name);
    k.frame_map = models::figure_frames(game_frames, names);
    m.figure_kinds.push_back(std::move(k));
    if (!fit_atlas(m.morphs, m.own_sheets)) {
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

}  // namespace

ModelsRead read_models(const SearchPath& files, std::span<const uint8_t> palette,
                       const br::Map& map, const ModelLoad& load, const GameAdapter& game) {
  ModelsRead m = start_models(files, palette, load, game);
  finish_models(m, map);
  return m;
}

ModelsRead start_models(const SearchPath& files, std::span<const uint8_t> palette,
                        const ModelLoad& load, const GameAdapter& game) {
  ModelsRead m;
  m.alias_pitch_up = !game.pitch_down;
  m.skin_fullbrights = game.game == nullptr || game.game->skin_fullbrights;
  if (game.game != nullptr) m.map_flares = game.game->map_flares;
  const ClientModule* rules = game.game != nullptr ? client_module(game.game->id) : nullptr;
  const std::string_view own_player = game.game != nullptr ? game.game->player_model : kPlayerModel;
  std::vector<gr::MorphModel>& morphs = m.morphs;
  std::vector<CacheSkins> cache_skins;  // asked of the cache together, after the list
  // The skins drawn from the game's pictures: the morph model and its pack's own skin.
  std::vector<std::pair<size_t, gr::MorphSkin>> stood_in;
  std::vector<uint32_t> only_picture;  // those whose model has no skin of its own to go back to
  std::vector<gr::SpriteFrame>& frames = m.frames;
  const BothPalettes both = read_both_palettes(files);  // under a remix, each sprite in its own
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
  // The game's own torch for the lights of a map of its family (hung_lamps.hpp), on every map.
  const bool own_torch = load.lamps != nullptr && load.game_torch;
  if (own_torch) names.emplace_back(kGameTorch);
  const size_t map_torch_at = names.size();
  if (load.map_torches) names.insert(names.end(), {kGameTorch, kGameBowl});
  // A listed file the pack lacks is made from the game's own figure
  // (shooters_edge/classic/vweps.hpp), read once.
  std::optional<mo::Model> figure;
  ge::classic::FigureParts parts;
  std::vector<std::string> skin_of(names.size());  // a stand-in's: the model its skin is
  const auto read_figure = [&] {
    if (!figure) {
      figure.emplace();
      OpenedModel f;
      std::string error;
      if (!game.open_model(game, files, std::string(kPlayerModel), f, error) ||
          f.form != ModelForm::morph || !ge::classic::figure_parts(f.morph, parts))
        return false;
      *figure = std::move(f.morph);
    }
    return !figure->frames.empty();
  };
  const auto stand_in = [&](const std::string& path, OpenedModel& out, std::string& skin) {
    if (!read_figure()) return false;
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
  // A figure of our own (r_player_model) stands in for the game's, and for every visible weapon
  // made from it, even where the files hold one (theirs is placed in the game's figure's hands).
  // Its one picture is a skin-only model, listed the first time a kind wears it, its smaller
  // copies after it.
  uint32_t own_picture = ModelKind::kNone;
  const auto own_stand_in = [&](const std::string& path, OpenedModel& out, bool& wears) {
    if (load.own_figure == nullptr || own_player != kPlayerModel) return false;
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
    return ge::classic::own_figure_model(*load.own_figure, path, open, out.morph, &wears);
  };
  // Our own weapons and boxes (cr_items se) the same way, before the figure's: what a player
  // carries goes into the hands of the figure drawn for him, ours or the game's.
  std::vector<uint32_t> weapon_pictures(
      load.own_weapons != nullptr ? load.own_weapons->sheets.size() : 0, ModelKind::kNone);
  const auto own_weapon = [&](const std::string& path, OpenedModel& out, size_t& sheet) {
    if (load.own_weapons == nullptr) return false;
    out = {};
    out.form = ModelForm::morph;
    return ge::classic::own_weapon_model(
        *load.own_weapons, path,
        [&]() -> ge::classic::Carrier {
          if (load.own_figure != nullptr) return {&load.own_figure->body, &load.own_figure->parts};
          if (!read_figure()) return {};
          return {&*figure, &parts};
        },
        out.morph, sheet);
  };
  std::vector<OwnCarried> own_carried;
  std::deque<mo::Model> own_built;      // theirs, kept while the figures are read
  std::vector<uint32_t> item_pictures;  // our own items' pictures, each listed when first worn
  // The game's materials, read the first time a name is one (a glow shot's).
  std::optional<ge::classic::content::MaterialSet> book;
  const auto shot_glow = [&](const std::string& name) {
    if (!book) book = ge::classic::content::open_materials(files);
    return ge::classic::shot_glow(files, book->book, name);
  };
  if (load.memo != nullptr && load.own_figure == nullptr)
    make_morphs_ahead(files, palette, *load.memo, game, std::span(names).first(load.names.size()));
  m.kinds.assign(names.size(), {});
  m.brush_of.assign(names.size(), 0);
  for (size_t i = 0; i < names.size(); i++) {
    const std::string& name = names[i];
    const bool own = i >= load.names.size();  // an effect's: no word when the pack lacks it
    const bool vwep = i >= vwep_at;
    ModelKind& k = m.kinds[i];
    // [1] is the map itself and "*N" its own brush models: the map's to draw, not these
    // (finish_models drops an N the map has not).
    if (name.size() > 1 && name[0] == '*') {
      const int n = std::atoi(name.c_str() + 1);
      if (n > 0) m.brush_of[i] = uint32_t(n);
      continue;
    }
    if (i == 1 || name.empty()) continue;
    k.path = name;
    const ge::classic::Replacement* rep = ge::classic::replacement_of(name);
    if (rep != nullptr) k.effect = rep->effect;
    // A player's or a mod's own flare or bubble is drawn as it is, and his flames with their
    // painted fire (the engine's stand in for the packs' own).
    if ((k.effect == "flare" || k.effect == "bubbles") &&
        ge::classic::content::stands_for_game_file(files, name)) {
      rep = nullptr;
      k.effect = {};
    }
    if (own_item_kind(load.own_items, name, morphs, item_pictures, k)) continue;
    auto fresh = std::make_shared<OpenedModel>();  // kept by the memo once read
    OpenedModel& read_now = *fresh;
    const OpenedModel* kept = nullptr;
    std::string error;
    size_t sheet = 0;
    const bool item = own_weapon(name, read_now, sheet);  // one of our own weapons or boxes
    bool wears_own = item;                                // our own figure's picture, or the items'
    const bool from_own = item || own_stand_in(name, read_now, wears_own);
    // What the memo keeps it by: the game's own and each figure's stand-in apart; a weapon carried
    // by the figure that carries it.
    std::string kept_as = name;
    if (item) kept_as += "@forge";
    if (from_own && load.own_figure != nullptr) kept_as += "@" + load.own_figure->name;
    if (load.memo != nullptr && !from_own)
      if (const auto it = load.memo->opened.find(name); it != load.memo->opened.end())
        kept = it->second.get();
    if (kept != nullptr || from_own) {
      // Read at the level's start or an earlier growth of the list, or our own figure's.
    } else if (std::optional<ge::classic::ShotGlow> glow =
                   ge::classic::names_material(name) ? shot_glow(name) : std::nullopt) {
      // Another game's shot drawn as its glow, added facing the eye (Quake III Arena's plasma).
      k.is = ModelKind::Is::sprite;
      k.effect = "glow";
      k.glow_spin = glow->spin;
      // Quake III Arena's plasma ball: 16 units about its middle.
      k.glow_scale = float(32 * br::kUnitM / double(glow->picture.width));
      k.first = k.made = uint32_t(frames.size());
      gr::SpriteFrame f;
      f.width = uint32_t(glow->picture.width);
      f.height = uint32_t(glow->picture.height);
      f.rgba = std::move(glow->picture.rgba);
      f.origin[0] = float(f.width) * 0.5f;
      f.origin[1] = float(f.height) * 0.5f;
      frames.push_back(std::move(f));
      continue;
    } else if ((load.memo != nullptr && load.memo->missing.contains(name)) ||
               !open_listed(game, files, name, read_now, error)) {
      if (load.memo != nullptr) load.memo->missing.insert(name);
      if (own && rep != nullptr && rep->effect == "bubbles") {
        // The engine's bubble with no pack sprite under it (Quake II's): its made frame alone,
        // placed only while r_bubbles is on (world_fx.cpp's own bubbles).
        k.is = ModelKind::Is::sprite;
        k.first = k.made = uint32_t(frames.size());
        frames.push_back(gr::bubble_frame(kBubblePx));
        continue;
      }
      if (!(vwep && stand_in(name, read_now, skin_of[i]))) {
        // Not in the files (the map itself is not in the packs by this name either) or refused.
        if (!own && !error.empty() && refused.insert(name).second) not_drawn("model", name, error);
        continue;
      }
    }
    if (kept == nullptr && load.memo != nullptr && skin_of[i].empty() && !from_own) {
      kept = fresh.get();
      load.memo->opened.emplace(name, std::move(fresh));
    }
    const OpenedModel& opened = kept != nullptr ? *kept : read_now;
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
      {  // where a body lies still (cl_deadbodyfilter), a player's or a monster's
        std::vector<std::string> frame_names;
        frame_names.reserve(model.frames.size());
        for (const mo::Frame& fr : model.frames) frame_names.push_back(fr.name);
        k.resting = models::resting_frames(frame_names);
        if (std::ranges::find(k.resting, true) == k.resting.end()) k.resting.clear();
      }
      if (name.size() > 1 && name[0] == '#') k.carried = name.substr(1);
      if (wears_own) {
        uint32_t& picture = item ? weapon_pictures[sheet] : own_picture;
        const ge::classic::OwnSheet* made_of = item ? &load.own_weapons->sheets[sheet] : nullptr;
        if (picture == ModelKind::kNone) picture = list_own_sheet(made_of, load.own_figure, morphs);
        k.worn = picture;
        k.worn_material = morphs[picture].skin.has_material();
        k.worn_texels_m = item ? made_of->texels_a_metre : load.own_figure->texels_a_metre;
      }
      k.first = uint32_t(morphs.size());
      k.frames = models::frame_groups(model);
      k.skins = models::skin_groups(model);
      k.spin = (model.flags & kSpin) != 0;
      own_motion(k, name);
      k.flags = model.flags;
      for (const ClientModule* cm : client_modules())  // its own rules' rows say it with a look bit
        if (cm != rules && cm->bleeding_piece != nullptr && cm->bleeding_piece(name))
          k.flags |= effects::kTrailGib;
      k.synced = model.synced;
      if (item && !k.carried.empty()) {
        OpenedModel gun;  // the game's, in the figure every folder's stands in for
        if (game.open_model(game, files, name, gun, error) && gun.form == ModelForm::morph)
          hold_ours(k, model, gun.morph);
        own_carried.push_back({i, &own_built.emplace_back(model)});
      }
      bool any_stand_in = false;
      for (size_t s = 0; s < std::max<size_t>(1, model.skins.size()); s++) {
        morphs.push_back(made_morph(load.memo, kept_as, model, palette, s));
        if (!m.skin_fullbrights) models::plain_fullbrights(morphs.back().skin);
        if (s == 0) k.glow_share = models::glow_colour(morphs.back().skin, k.glow_rgb);
        if (s < opened.skins.size() && opened.skins[s].width > 0) {
          stood_in.emplace_back(morphs.size() - 1, morphs.back().skin);
          if (model.skins.empty()) only_picture.push_back(uint32_t(morphs.size() - 1));
          stand_in_skin(morphs.back().skin, opened.skins[s]);
          any_stand_in = true;
        }
        if (load.caches != nullptr && s < opened.maps.size() && opened.maps[s].any())
          m.own_maps.emplace_back(uint32_t(morphs.size() - 1), opened.maps[s]);
      }
      // The visible weapons' body is the figure without its gun: made up by the same marks.
      const std::string_view figure_file = vwep && i == vwep_at && !own_player.empty()
                                               ? std::string_view(own_player)
                                               : guest_file(name);
      make_up_kind(k, morphs[k.first], model, figure_file, kept_as, load.memo,
                   from_own && !item ? load.own_figure : nullptr);
      if (!from_own) give_face(k, morphs[k.first], model, figure_file);
      if (k.effect == "monster.gun") quiet_flash(model, k, std::span(morphs).subspan(k.first));
      if (load.caches != nullptr && !wears_own && (!any_stand_in || opened.own_colours)) {
        // Another game's model has its enhanced copies in that game's cache.
        CacheSkins c;
        c.first = k.first;
        const std::string& file = skin_of[i].empty() ? name : skin_of[i];
        if (!model.skins.empty()) {
          c.skins = model.skins.size();
          c.stem = ge::classic::model_name(file);
          c.width = uint32_t(model.skins[0].width), c.height = uint32_t(model.skins[0].height);
        } else if (!model.skin_paths.empty() && any_stand_in) {  // a picture of full colour
          c.skins = 1;
          c.picture = model.skin_paths[0];
          c.width = morphs[k.first].skin.width, c.height = morphs[k.first].skin.height;
        }
        if (c.skins > 0) c.cache = load.caches->of_file(c.picture.empty() ? file : c.picture);
        if (c.skins > 0 && !c.cache.empty()) cache_skins.push_back(std::move(c));
      }
      if (k.player || k.figure) {  // your own body in your eyes (v_body): without what it holds
        // no arms (held out, the held weapon's hands are there; at the sides, they flicker at the
        // view's edges as he runs). Quake's player also drops his gun and the hands his arms
        // leave behind, pieces of their own; Quake II's weapon is a model of its own.
        const mo::Model unarmed = wears_own  ? load.own_figure->unarmed
                                  : k.player ? ge::classic::largest_piece(ge::classic::without_arms(
                                                   ge::classic::largest_piece(model), kArms))
                                             : ge::classic::without_arms(model, kFigureArms);
        if (unarmed.indices.size() < model.indices.size()) {
          k.unarmed = uint32_t(morphs.size());
          for (size_t s = 0; s < std::max<size_t>(1, unarmed.skins.size()); s++)
            morphs.push_back(models::morph_from_alias(unarmed, palette, int(s)));
          if (opened.own_colours) own_pictures(morphs, k.unarmed, opened.skins);
        }
      }
      if (rep != nullptr && !rep->keep_glowing &&
          !ge::classic::flames_replaced(
              files)) {  // the engine's fire burns in its painted flame's place
        const mo::Model bare = ge::classic::drop_glowing(model);
        k.bare = uint32_t(morphs.size());
        for (size_t s = 0; s < std::max<size_t>(1, bare.skins.size()); s++)
          morphs.push_back(models::morph_from_alias(bare, palette, int(s)));
        if (opened.own_colours) own_pictures(morphs, k.bare, opened.skins);
      }
    } else if (opened.form == ModelForm::sprite) {
      const mo::Sprite& sprite = opened.sprite;
      k.is = ModelKind::Is::sprite;
      k.first = uint32_t(frames.size());
      k.frames = models::sprite_groups(sprite);
      k.facing = models::facing_of(sprite.facing);
      for (gr::SpriteFrame& f : models::sprite_frames_of(sprite, both.of_sprite(name, palette)))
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
      if (load.caches != nullptr) {  // its map's textures' enhanced copies
        CacheSkins c;
        c.first = k.first, c.skins = 1;
        c.cache = load.caches->of_file(name);
        c.box = models::brush_skin(opened.brush);
        c.stem = name;
        c.width = c.box.width, c.height = c.box.height;
        if (!c.cache.empty()) cache_skins.push_back(std::move(c));
      }
      // The classic look's: the same in the item map's own light.
      double top = 1;
      gr::MorphModel lit = models::morph_from_brush_lit(opened.brush, palette, &top);
      if (!lit.indices.empty()) {
        k.own_lit = uint32_t(morphs.size());
        k.own_level = k.least_light = float(top);
        morphs.push_back(std::move(lit));
      }
    }
  }
  std::vector<uint32_t> lamp_pictures;
  if (load.lamps != nullptr) {  // the room's lamps, after every name's kind
    m.lamp_kinds = lamp_kinds(*load.lamps, morphs, lamp_pictures, m.kinds);
    m.brush_of.resize(m.kinds.size(), 0);
    if (own_torch && m.kinds[map_torch_at - 1].is == ModelKind::Is::alias)
      m.game_torch = uint32_t(map_torch_at - 1);
  }
  for (size_t k = 0; load.map_torches && k < 2; k++)
    if (m.kinds[map_torch_at + k].is == ModelKind::Is::alias)
      m.map_torch[k] = uint32_t(map_torch_at + k);
  m.ahead = start_cache_skins(load.memo, std::move(cache_skins));
  const auto falls = [](const ModelKind& k) { return k.makeup.valid(); };
  if (std::ranges::any_of(m.kinds, falls)) list_fallen_flesh(morphs, m.fallen);
  m.own_sheets = std::move(item_pictures);
  m.own_sheets.insert(m.own_sheets.end(), weapon_pictures.begin(), weapon_pictures.end());
  m.own_sheets.insert(m.own_sheets.end(), lamp_pictures.begin(), lamp_pictures.end());
  m.own_sheets.push_back(own_picture);
  std::erase(m.own_sheets, ModelKind::kNone);
  if (!stood_in.empty()) {
    // The game's pictures are drawn only when the atlas holds them all; else the packs' own. A
    // model with no other picture has its own made smaller first.
    if (!fit_full_colour(morphs, m.own_sheets, only_picture)) {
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
  if (any_figure || any_player) read_figures(files, palette, load.memo, game, own_carried, m);
  // The fallen bodies' models (fallen_draw.hpp), with room for the largest figure that falls.
  uint32_t most_verts = 0, most_indices = 0;
  for (const std::vector<ModelKind>* kinds : {&m.kinds, &m.figure_kinds})
    for (const ModelKind& k : *kinds) {
      if (!falls(k)) continue;
      most_verts = std::max(most_verts, morphs[k.first].vertex_count());
      most_indices = std::max(most_indices, uint32_t(morphs[k.first].indices.size()));
    }
  if (most_verts > 0) list_fallen_pool(morphs, most_verts, most_indices, m.fallen);
  const std::vector<ModelKind>* const all[] = {&m.kinds, &m.figure_kinds};
  list_talk_pool(morphs, all, m.talking);
  // Ours halved once more is better than no model at all.
  if (!fit_atlas(morphs, m.own_sheets, 2) && !fit_full_colour(morphs, m.own_sheets, only_picture))
    ge::core::output::status("shooters_edge: the models' skins do not fit the atlas");
  for (std::vector<ModelKind>* kinds : {&m.kinds, &m.figure_kinds})
    for (ModelKind& k : *kinds)
      if (k.worn_texels_m > 0) k.worn_halved = sheet_halvings(morphs, k.worn);
  m.ramps = models::palette_ramps(palette);
  if (!m.skin_files.empty()) {
    m.files = &files;
    m.palette.assign(palette.begin(), palette.end());
  }
  return m;
}

void finish_models(ModelsRead& m, const br::Map& map) {
  std::vector<gr::MorphModel>& morphs = m.morphs;
  std::vector<gr::SpriteFrame>& frames = m.frames;
  m.brushes = uint32_t(map.models.size());
  for (uint32_t& n : m.brush_of)
    if (n >= m.brushes) n = 0;
  if (m.ahead) wear_cache_skins(*m.ahead, morphs);
  m.ahead.reset();
  for (const auto& [at, maps] : m.own_maps) wear_own_maps(morphs[at].skin, maps);
  m.own_maps.clear();
  // A box whose relief came with its enhanced skin is lit by it (r_relief).
  for (ModelKind& k : m.kinds)
    if (k.is == ModelKind::Is::brush) k.worn_material = morphs[k.first].skin.has_material();
  // Every skin read above (the figures', the enhanced ones') lit whole in a game without them.
  if (!m.skin_fullbrights) plain_game_skins(morphs);
  m.glow_disc = uint32_t(frames.size());  // gl_flashblend's disc, whatever the map holds
  frames.push_back(gr::glow_disc_frame(kGlowDiscPx));
  if (!map.flares.empty()) {  // the map's own flares (46's), drawn under r_flares
    m.map_flare = uint32_t(frames.size());
    frames.push_back(gr::flare_frame(kFlarePx));
    m.lamp_flares = ge::bsp::lamp_flares(map.flares);
  }
  m.signs = uint32_t(frames.size());  // the pictures over players' heads
  for (gr::SpriteFrame& f : sign_frames()) frames.push_back(std::move(f));
  if (!map.models.empty()) m.probe = models::make_probe(map);
}

}  // namespace shooters_edge::client
