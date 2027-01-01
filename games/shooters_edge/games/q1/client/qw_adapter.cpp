// Quake's adapter (game_adapter.hpp): the shared calls (adapter_parts.hpp: its mods,
// QC programs, maps and their pictures, models, sounds under `sound/`, config files and place
// names) and its own: its pictures from the picture wad and `gfx/*.lmp`, its classic menu pages,
// its held weapons (`progs/v_*.mdl` with their firing frames), and its demos, the recordings
// client/demos/demo.hpp reads.
//
// ge:summary The first classic game's adapter: mod folders, QC programs, maps, pictures, demos
// ge:keywords classic-adapter list_mods find_program list_maps map_info map_textures list_demos
// ge:keywords find_demo open_demo mod-folder qwprogs replacement-texture png tga open_model
// ge:keywords open_sound replacement-skin mdl iqm skeletal-model spr wav pictures
// ge:keywords replacement-picture gfx-wad lmp
// ge:keywords find_config cfg open_locations loc-file held_weapons v-mdl classic_menu modes
// ge:skill shooter
// ge:test tests/shooters_edge_game_adapter_test.cpp
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <system_error>
#include <utility>

#include "assets/image.hpp"
#include "assets/iqm.hpp"
#include "assets/pcx.hpp"
#include "assets/tga.hpp"
#include "bsp/read.hpp"
#include "core/output.hpp"
#include "morph/read.hpp"
#include "morph/skeletal.hpp"
#include "quakec/layout.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/own_art.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/q1/client/q1_hub_board.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/hud/q1_hud_art.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

extern const ClientModule q1_client_module;

namespace {

namespace fs = std::filesystem;
namespace pf = shooters_edge::profiles;
using parts::stand_in;

// A model as Quake opens it. Another game's model of the second family (classic
// remix's `cr_items`: a weapon or an armour of Quake II's) keeps its skins' own colours: each
// picture through its own palette stands in for the skin, so the classic palette never paints it.
bool open_model_(const GameAdapter& self, const SearchPath& files, const std::string& name,
                 OpenedModel& out, std::string& error) {
  if (!parts::open_model(self, files, name, out, error)) return false;
  if (out.form != ModelForm::morph || !name.ends_with(".md2")) return true;
  out.skins.resize(out.morph.skins.size());
  out.own_colours = std::none_of(out.skins.begin(), out.skins.end(),  // no picture of the player's
                                 [](const ge::assets::Image& i) { return i.width > 0; });
  for (size_t s = 0; s < out.morph.skin_paths.size() && s < out.skins.size(); s++) {
    if (out.skins[s].width > 0) continue;
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, out.morph.skin_paths[s], store);
    ge::assets::IndexedImage img;
    std::string why;
    if (bytes.empty() || !ge::assets::decode_pcx(bytes, out.morph.skin_paths[s], &img, &why))
      continue;
    out.skins[s] = {img.width, img.height, ge::assets::pcx_rgba(img)};
  }
  return true;
}

bool held_weapons(const GameAdapter& self, const SearchPath& files,
                  std::vector<ge::viewmodel::HeldModel>& out, std::string& why) {
  out.clear();
  why.clear();
  std::vector<uint8_t> store;
  const std::span<const uint8_t> lmp = find_file(files, "gfx/palette.lmp", store);
  ge::classic::Palette palette;
  if (lmp.size() < palette.rgb.size()) {
    why = "no gfx/palette.lmp in the game's files to colour the held weapons' skins";
    return false;
  }
  std::copy_n(lmp.begin(), palette.rgb.size(), palette.rgb.begin());
  // The game's materials, read once a third-family weapon asks for its surfaces' pictures.
  std::optional<ge::classic::content::MaterialSet> book;
  const auto materials = [&](std::string_view name) -> const ge::bsp::MaterialBook* {
    if (!book)
      book =
          ge::classic::content::open_materials(files, ge::classic::joined_material_options(name));
    return &book->book;
  };
  // One held weapon read from the files, its fire clips made; false with why when it does not read.
  const auto read = [&](std::string_view name, ge::viewmodel::HeldModel& h, std::string& error) {
    OpenedModel m;
    double fire_fps = 0;  // the shot's own pace, where its files say one
    // A weapon of the third family (classic remix's `cr_items q3`, `rtcw`): its weapon, hands and
    // barrel files joined at the eye (classic/held_parts.hpp).
    if (ge::classic::joins_parts(name)
            ? !ge::classic::held_parts(files, name, m, error, materials(name), &fire_fps)
            : !open_model_(self, files, std::string(name), m, error) || m.form != ModelForm::morph)
      return false;
    // A view model of Quake II's (classic remix's `cr_items q2`): Quake II's weapon whole, every
    // frame kept, drawn on the frame its hand is on (the rules' `weaponframe`,
    // client/held/held.cpp).
    const bool whole = pf::held_frames(name) != nullptr;
    h = ge::classic::held_from_morph(m.morph, palette, 0);
    if (!m.skins.empty() && m.skins[0].width > 0) {  // a picture beside it, alpha and all
      h.skin.image = std::move(m.skins[0]);
      h.skin.glow.clear();
    }
    // The firing frames after the rest frame, at the classic rate. A weapon that fires every
    // frame (the nailguns, the lightning gun) steps them one a shot, round and round, each shot
    // from the barrel its frame shows firing; the others play them through on each shot, or, for
    // firing frames that are several takes (the axe's two swings), one take a shot: each its own
    // `fire` clip, which the hand picks between.
    const ge::classic::ClassicFire* fire = ge::classic::classic_fire_of(name);
    // The lightning gun's flash is an arc across its prongs: its ends, for the enhanced arc.
    if (fire != nullptr && fire->arc) ge::classic::find_arc(h);
    const int firing = int(h.frames.size()) - 1;
    const int takes =
        fire != nullptr && fire->takes > 1 && firing % fire->takes == 0 ? fire->takes : 1;
    // A whole one stands on its rest and plays its own fire run on a shot when no frames are sent
    // for it (rules that keep the other game's frames: held.cpp draws those as these).
    if (const pf::HeldFrames* own = pf::held_frames(name);
        own != nullptr && own->fire_last < static_cast<int>(h.frames.size())) {
      h.rest = own->rest;
      h.clips.push_back({.name = "fire",
                         .first = own->fire_first,
                         .count = own->fire_last - own->fire_first + 1,
                         .fps = 1.0 / ge::classic::kFrameSeconds});
      // Its idle run, held on its first frame under r_viewmodel_idle 0 (view/hand.hpp).
      if (const int last = pf::held_idle_last(*own); last > own->rest)
        h.clips.push_back({.name = "idle",
                           .first = own->rest,
                           .count = last - own->rest + 1,
                           .fps = 1.0 / ge::classic::kFrameSeconds});
    }
    for (int k = 0; k < takes && firing > 0 && !whole; ++k)
      h.clips.push_back(
          {.name = "fire",
           .first = 1 + k * (firing / takes),
           .count = firing / takes,
           .fps = fire_fps > 0 ? fire_fps : 1.0 / ge::classic::kFrameSeconds,
           .frame_a_shot = fire != nullptr && fire->refire_s <= ge::classic::kFrameSeconds});
    return true;
  };
  int found = 0;
  std::string missing;
  for (const std::string_view name : self.game->held_weapons) {
    ge::viewmodel::HeldModel h;
    if (std::string error; !read(name, h, error)) {
      missing += missing.empty() ? "" : ", ";
      missing.append(name);
      if (!error.empty()) missing += " (" + error + ")";
      continue;
    }
    found++;
    out.push_back(std::move(h));
  }
  if (!missing.empty()) {
    if (found > 0) why = "the game's files lack held weapons: " + missing;
    out.clear();
    return false;
  }
  // The mission packs' own after them, each where the profile lists it: the one its kind stands
  // for in its place when the files lack it (no pack loaded), so every index holds a weapon.
  const auto& packs = self.game->pack_held_weapons;
  for (size_t k = 0; k < packs.size() && k < std::size(view::kPackKinds); ++k) {
    ge::viewmodel::HeldModel h;
    if (std::string error; !read(packs[k], h, error))
      h = out[static_cast<size_t>(view::kPackKinds[k])];
    out.push_back(std::move(h));
  }
  return true;
}

const shooters_edge::menu::MenuTable& menu(const GameAdapter&) {
  return shooters_edge::menu::q1_menu();
}

ClassicPictures pictures(const GameAdapter&, const SearchPath& files, bool enhance,
                         const fs::path& cache_root) {
  ClassicPictures out;
  out.enhanced = enhance;
  if (enhance) out.cache = content_cache(files, cache_root);
  // A picture (a `.png`) is the player's: loose, in a pack or in a texture pack.
  const auto find = [&files](std::string_view p, std::vector<uint8_t>& store) {
    return p.ends_with(".lmp") || p.ends_with(".wad") ? find_file(files, p, store)
                                                      : find_own(files, p, store);
  };
  const fs::path& dir = out.cache;
  // A picture's larger copy by its cache name ("sbar", "conchars", "gfx/qplaque"): the player's
  // own, under the names other clients' packs give it or beside the game's (gfx/), fitted to a
  // whole multiple of the pack's; else the cache's. The letters are drawn at their own scale, every
  // other picture at the set's, four at the most.
  const auto upgrade = [&files, &dir](std::string_view name, int w, int h, ge::ui::Image* img) {
    std::string base(name);
    if (base.rfind("gfx/", 0) == 0) base.erase(0, 4);
    const bool letters = base == "conchars";
    const std::string places[] = {(letters        ? "textures/charsets/"
                                   : base == name ? "textures/wad/"
                                                  : "textures/gfx/") +
                                      base,
                                  "gfx/" + base};
    ge::assets::Image own;
    if (const uint32_t k =
            own_art(files, places, w, h, "the pack's own " + base, letters ? 8 : 4, &own);
        k > 0) {
      *img = {own.width, own.height, std::move(own.rgba)};
      return k;
    }
    // A picture of the player's or a mod's in the game's own form is drawn as it is.
    if (dir.empty() || ge::classic::content::stands_for_game_file(
                           files, base == name ? "gfx.wad" : "gfx/" + base + ".lmp"))
      return uint32_t{0};
    ge::assets::Image big;
    const uint32_t k = ge::classic::cached_picture(dir, name, static_cast<uint32_t>(w),
                                                   static_cast<uint32_t>(h), &big);
    if (k == 0) return k;
    img->width = big.width;
    img->height = big.height;
    img->rgba = std::move(big.rgba);
    return k;
  };
  std::string error;
  if (!menu::load_q1_menu_art(find, &out.menu, &error, upgrade)) out.menu = {};
  if (!hud::classic_art_from_packs(find, &out.hud, &out.hud_why, upgrade)) out.hud = {};
  return out;
}

bool open_demo_(const GameAdapter&, std::vector<uint8_t> bytes, Demo& out, std::string& error) {
  return open_own_demo(q1_client_module, std::move(bytes), out, error);
}

// Quake's one crosshair: the '+' of its glyph sheet, as its status bar's art holds it.
bool crosshairs(const GameAdapter& self, const SearchPath& files, CrosshairMarks& out) {
  ClassicPictures pics = pictures(self, files, false, {});
  if (pics.hud.crosshair.empty()) return false;
  out.marks = {std::move(pics.hud.crosshair)};
  out.density = pics.hud.density;
  return true;
}

// Fire is thrown here only when another game's flamethrower is worn (classic remix), and it is
// heard where it burns.
constexpr DrawnSwitches kDrawn{.hums = true};

const GameAdapter kClassic{.game = &pf::kGameProfiles[0],
                           .list_mods = parts::list_mods,
                           .find_program = parts::find_program,
                           .list_maps = parts::list_maps,
                           .map_info = parts::map_info,
                           .map_textures = parts::map_textures,
                           .open_model = open_model_,
                           .open_sound = parts::open_sound,
                           .pictures = pictures,
                           .find_config = parts::find_config,
                           .open_locations = parts::open_locations,
                           .held_weapons = held_weapons,
                           .crosshairs = crosshairs,
                           .menu = menu,
                           .modes = parts::modes,
                           .list_demos = parts::list_demos,
                           .find_demo = parts::find_demo,
                           .open_demo = open_demo_,
                           .drawn = &kDrawn,
                           .hub_board = &kQ1HubBoard,
                           .page_files = &kQwPageFiles};

}  // namespace

const GameAdapter& qw_adapter() { return kClassic; }

}  // namespace shooters_edge::client
