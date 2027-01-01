// Quake II's adapter (game_adapter.hpp): the shared calls (adapter_parts.hpp) over its rows, so
// its mods, programs (native game libraries, named and passed over), maps, their wall textures
// (`textures/*.wal`), sounds, config files and demo listing read as any classic game's; and its
// own calls, each answering what this build reads of the game so far: the console's letters and
// background and its menu's pictures, its status bar drawn from its rules' own program
// (q2_bar.hpp), the shell's menu, its held weapons (the frame its rules' hand is on); its
// client recordings. Each grows here as Quake II's rows land (docs/goals/M18v.md).
//
// ge:summary Quake II's adapter: the shared calls over its rows, and its own calls as they land
// ge:keywords q2-adapter q2 adapter wal wall-texture native-library gamex86 md2 pcx
// ge:keywords second-game adapter_of
// ge:skill shooter
// ge:test tests/shooters_edge_game_adapter_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/pcx.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/own_art.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/palette.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_hub_board.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q2/menu/q2_plaque.hpp"
#include "shooters_edge/games/q2/menu/q2_plate_letters.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

extern const ClientModule q2_client_module;

namespace gc = ge::classic;

namespace {

namespace pf = shooters_edge::profiles;

// A picture of the game's files (`pics/<name>.pcx`) in its own palette, `clear` see-through; empty
// when the files hold none that reads. `print`, when given, folds in the picture's palette indices
// (FNV-1a, 64-bit).
ge::ui::Image pcx_picture(const SearchPath& files, std::string_view name, int clear,
                          uint64_t* print = nullptr) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes =
      find_file(files, "pics/" + std::string(name) + ".pcx", store);
  ge::assets::IndexedImage img;
  std::string why;
  if (bytes.empty() || !ge::assets::decode_pcx(bytes, name, &img, &why) || img.palette.empty())
    return {};
  if (print != nullptr)
    for (const uint8_t v : img.indices) *print = (*print ^ v) * 0x100000001b3ULL;
  ge::ui::Image out;
  out.width = img.width;
  out.height = img.height;
  out.rgba = ge::assets::pcx_rgba(img);
  for (size_t i = 0; i < img.indices.size(); i++)
    if (img.indices[i] == clear) out.rgba[i * 4 + 3] = 0;
  return out;
}

// The menu's pictures by name: the main menu's plates (each with its lit copy, `_sel`), the plaque
// and the logo down the left, the spinning cursor's fifteen frames, each page's banner and the
// quit question (`quit`, drawn on QUIT in place of a box).
constexpr std::string_view kMenuPictures[] = {"m_main_game",
                                              "m_main_multiplayer",
                                              "m_main_options",
                                              "m_main_quit",
                                              "m_main_video",
                                              "m_main_game_sel",
                                              "m_main_multiplayer_sel",
                                              "m_main_options_sel",
                                              "m_main_quit_sel",
                                              "m_main_video_sel",
                                              "m_main_plaque",
                                              "m_main_logo",
                                              "m_banner_game",
                                              "m_banner_multiplayer",
                                              "m_banner_options",
                                              "m_banner_video",
                                              "m_banner_start_server",
                                              "m_banner_join_server",
                                              "m_banner_plauer_setup",
                                              "m_banner_load_game",
                                              "m_banner_save_game",
                                              "m_banner_customize",
                                              "m_banner_addressbook",
                                              "quit",
                                              "pause"};
constexpr int kCursorFrames = 15;
// The plates the menu's missing words are cut from (classic_view.cpp), in the print's order.
constexpr int kPrinted = 5;

// How many pixels a texel the plaque is drawn at.
constexpr int kPlaqueFine = 10;

// The console's letters (`conchars`, its last colour see-through) and background (`conback`), and
// the menu's pictures (above, the same colour see-through), the first five printed so words cut
// from their letters are cut only from the plates they were measured on. The status bar is the
// Quake II's own, drawn from the program its rules send (q2_bar.hpp).
//
// ENHANCED (`scr_upscale`): each picture is classic-enhance's upscaled copy from the packs' cache
// (`pics/<name>`, its pictures stage), all at one density; one the cache lacks is the
// pack's scaled up nearest to the same density, as Quake's are (games/q1/menu/q1_menu_art.cpp).
// A player's own picture beside the pack's (`pics/<name>.png`, content/own_art.hpp) is drawn in
// place of either. `least`: the density at the least; `most`: the finest picture met.
ClassicPictures pictures_at(const SearchPath& files, bool enhance,
                            const std::filesystem::path& cache_root, uint32_t least,
                            uint32_t* most) {
  ClassicPictures out;
  out.enhanced = enhance;
  if (enhance) out.cache = content_cache(files, cache_root);
  out.hud_why = "Quake II draws its own bar, from the program its rules send";
  uint32_t density = least;
  bool own = false;  // the copy last found is the player's
  // `name`'s copy, the player's own else the enhanced one, and its scale over the pack's `img`; 0
  // without one. The letters are drawn at their own scale, the rest at the set's.
  const auto enhanced = [&](std::string_view name, const ge::ui::Image& img, ge::ui::Image* up) {
    ge::assets::Image big;
    const bool letters = name == "conchars";
    const std::string places[] = {"pics/" + std::string(name), "textures/charsets/conchars"};
    const uint32_t mine = own_art(files, std::span(places, letters ? 2 : 1), img.width, img.height,
                                  "the pack's own " + std::string(name), letters ? 8 : 4, &big);
    own = mine > 0;
    if (own) {
      *up = {big.width, big.height, std::move(big.rgba)};
      return mine;
    }
    const std::string file = "pics/" + std::string(name) + ".pcx";
    const uint32_t k = out.cache.empty() || ge::classic::content::stands_for_game_file(files, file)
                           ? 0
                           : ge::classic::cached_picture(out.cache, "pics/" + std::string(name),
                                                         static_cast<uint32_t>(img.width),
                                                         static_cast<uint32_t>(img.height), &big);
    if (k > 0) *up = {big.width, big.height, std::move(big.rgba)};
    return k;
  };
  const auto picture = [&](std::string_view name, ge::ui::Image img) {
    if (img.empty()) return img;
    ge::ui::Image up;
    const uint32_t k = enhanced(name, img, &up);
    if (density == 0) density = k == 0 ? 1 : k;
    *most = std::max(*most, k);
    if (k > 0 && density % k == 0)  // a copy at the set's density, or a whole step under it
      return ge::ui::scaled_nearest(up, static_cast<int>(density / k));
    return ge::ui::scaled_nearest(img, static_cast<int>(density));
  };
  ge::ui::Image glyphs = pcx_picture(files, "conchars", 255);
  if (glyphs.width == 128 && glyphs.height == 128) {  // at its own scale, which tells itself
    ge::ui::Image up;
    const uint32_t k = enhanced("conchars", glyphs, &up);
    density = std::max(least, shooters_edge::menu::ClassicArt::density_beside(k));
    out.menu.glyphs = k > 0 ? std::move(up) : std::move(glyphs);
  }
  {  // the game's palette, which its colour map picture carries: the menu's fills
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, "pics/colormap.pcx", store);
    ge::assets::IndexedImage map;
    std::string error;
    if (!bytes.empty() && ge::assets::decode_pcx(bytes, "pics/colormap.pcx", &map, &error) &&
        map.palette.size() >= out.menu.palette.size())
      std::copy_n(map.palette.begin(), out.menu.palette.size(), out.menu.palette.begin());
  }
  if (ge::ui::Image back = pcx_picture(files, "conback", -1); !back.empty())
    out.menu.pictures.emplace("conback", picture("conback", std::move(back)));
  uint64_t print = 0xcbf29ce484222325ULL;
  int printed = 0;
  shooters_edge::menu::ClassicArt plates;  // the printed ones as the pack has them
  for (size_t i = 0; i < std::size(kMenuPictures); i++) {
    const bool printing = i < kPrinted;
    ge::ui::Image pic = pcx_picture(files, kMenuPictures[i], 255, printing ? &print : nullptr);
    if (pic.empty()) continue;
    if (printing) {
      printed++;
      plates.pictures.emplace(std::string(kMenuPictures[i]), pic);
    }
    // The plaque is drawn large from what it shows, unless the player has a picture of their own.
    const bool plaque = kMenuPictures[i] == "m_main_plaque";
    ge::ui::Image large;
    if (density > 1 && plaque) large = shooters_edge::menu::large_steel_plaque(pic, kPlaqueFine);
    ge::ui::Image drawn = picture(kMenuPictures[i], std::move(pic));
    if (!large.empty() && !own) drawn = std::move(large);
    out.menu.pictures.emplace(std::string(kMenuPictures[i]), std::move(drawn));
  }
  for (int f = 0; f < kCursorFrames; f++) {
    const std::string name = "m_cursor" + std::to_string(f);
    if (ge::ui::Image pic = pcx_picture(files, name, 255); !pic.empty())
      out.menu.pictures.emplace(name, picture(name, std::move(pic)));
  }
  out.menu.density = static_cast<float>(std::max(1u, density));
  if (printed == kPrinted) out.menu.strip_print = print;
  // The plates are made for a 320 x 240 screen; the lobby and the scoreboard stay modern.
  if (!out.menu.glyphs.empty() && out.menu.find("m_main_game") != nullptr) {
    out.menu.game = "q2";
    out.menu.screen = 240;
  }
  shooters_edge::menu::cut_plate_letters(&out.menu, plates);
  return out;
}

ClassicPictures pictures(const GameAdapter&, const SearchPath& files, bool enhance,
                         const std::filesystem::path& cache_root) {
  uint32_t most = 0;
  ClassicPictures out = pictures_at(files, enhance, cache_root, 0, &most);
  // A picture finer than the set was read at (a player's own beside the pack's): all of it again
  // at that one's.
  if (static_cast<float>(most) > out.menu.density)
    out = pictures_at(files, enhance, cache_root, most, &most);
  return out;
}

const shooters_edge::menu::MenuTable& menu(const GameAdapter&) {
  return shooters_edge::menu::q2_menu();
}

// A palette of the files: Quake's (`gfx/palette.lmp`) or Quake II's (the one its
// colour map picture carries); false when the files hold none.
bool classic_palette(const SearchPath& files, ge::classic::Palette& out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> lmp = find_file(files, "gfx/palette.lmp", store);
  if (lmp.size() < out.rgb.size()) return false;
  std::copy_n(lmp.begin(), out.rgb.size(), out.rgb.begin());
  return true;
}

bool own_palette(const SearchPath& files, ge::classic::Palette& out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, "pics/colormap.pcx", store);
  ge::assets::IndexedImage img;
  std::string error;
  if (bytes.empty() || !ge::assets::decode_pcx(bytes, "pics/colormap.pcx", &img, &error) ||
      img.palette.size() < out.rgb.size())
    return false;
  std::copy_n(img.palette.begin(), out.rgb.size(), out.rgb.begin());
  return true;
}

// Another game's model (classic remix's `sv_wear`: Quake's things on Quake II's
// rules) in its own colours. A model of the first family keeps its skins as pictures through the
// classic palette, which stand in for them; a brush model's textures are put into Quake II's
// palette, each index the nearest colour, since a brush model has no stand-in: a glowing index
// (from `kFullbrightFirst`) the nearest glowing one, any other the nearest that does not glow.
void own_colours(const SearchPath& files, const std::string& name, OpenedModel& out) {
  parts::own_colours_of_mdl(files, name, out);
  ge::classic::Palette classic;
  if (!classic_palette(files, classic)) return;
  ge::classic::Palette own;
  if (out.form != ModelForm::brush || !own_palette(files, own)) return;
  std::array<uint8_t, 256> nearest{};
  constexpr int kGlow = ge::classic::kFullbrightFirst;
  for (int c = 0; c < 256; c++) {
    int best = 0, best_d = 1 << 30;
    for (int o = c < kGlow ? 0 : kGlow; o < (c < kGlow ? kGlow : 256); o++) {
      int d = 0;
      for (int k = 0; k < 3; k++) {
        const int e =
            int(classic.rgb[size_t(c) * 3 + size_t(k)]) - int(own.rgb[size_t(o) * 3 + size_t(k)]);
        d += e * e;
      }
      if (d < best_d) {
        best_d = d;
        best = o;
      }
    }
    nearest[size_t(c)] = uint8_t(best);
  }
  for (ge::bsp::Texture& t : out.brush.textures)
    for (uint8_t& v : t.indexed) v = nearest[v];
}

// A player's model names no skin (the player chooses it): until a player's own choice reaches the
// window, his model wears its folder's `grunt` skin, else the male model's (the game's own
// fallbacks for a missing skin).
bool open_model(const GameAdapter& self, const SearchPath& files, const std::string& name,
                OpenedModel& out, std::string& error) {
  // A carried weapon's name ("#w_shotgun.md2"): a file in the player's model folder.
  if (!name.empty() && name[0] == '#')
    return open_model(self, files, "players/male/" + name.substr(1), out, error);
  if (!parts::open_model(self, files, name, out, error)) return false;
  if (name.ends_with(".mdl") || name.ends_with(".bsp")) own_colours(files, name, out);
  if (out.form != ModelForm::morph || !out.morph.skins.empty() || name.rfind("players/", 0) != 0)
    return true;
  const std::string folder = std::filesystem::path(name).parent_path().generic_string();
  for (const std::string& path : {folder + "/grunt.pcx", std::string("players/male/grunt.pcx")}) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, path, store);
    ge::assets::IndexedImage img;
    std::string why;
    if (bytes.empty() || !ge::assets::decode_pcx(bytes, path, &img, &why)) continue;
    out.morph.skins.push_back({img.width, img.height, std::move(img.indices), 0.0f, 0});
    break;
  }
  return true;
}

// Its own held weapons, in its rules' weapon order (games/q2/server/q2_combat.hpp's table): each
// weapon's view model, authored at the eye, every frame kept. The hand shows the frame its rules'
// hand is on (held.cpp), so no `fire` clip. Each skin is the picture beside the model in its own
// palette; Quake II's skins have no glowing texels. While the rules wear Quake's
// things (classic remix), `held_weapons` names them in the same order: Quake's view
// models in the classic palette, which the hand steps by the rules' frames (held.cpp).
bool held_weapons(const GameAdapter& self, const SearchPath& files,
                  std::vector<ge::viewmodel::HeldModel>& out, std::string& why) {
  out.clear();
  why.clear();
  ge::classic::Palette palette, classic;
  if (!own_palette(files, palette)) {
    why = "no pics/colormap.pcx in the game's files to colour the held weapons' skins";
    return false;
  }
  const bool worn = !self.game->held_weapons.empty();
  // The classic palette only for Quake's models (`.mdl`), read when one is met: Quake II's own list
  // names its own `.md2`s, coloured by its own palette, and a list that wears a third game's things
  // still names Quake's rows, whose files need not be there.
  std::optional<bool> classic_read;
  const auto coloured = [&](std::string_view name, std::string& error) {
    if (!name.ends_with(".mdl")) return true;
    if (!classic_read) classic_read = classic_palette(files, classic);
    if (!*classic_read) error = "no gfx/palette.lmp in the files to colour it";
    return *classic_read;
  };
  // The game's materials, read once a third-family weapon asks for its surfaces' pictures.
  std::optional<ge::classic::content::MaterialSet> book;
  const auto materials = [&](std::string_view name) -> const ge::bsp::MaterialBook* {
    if (!book)
      book =
          ge::classic::content::open_materials(files, ge::classic::joined_material_options(name));
    return &book->book;
  };
  // An opened model as weapon `w` is held.
  const auto held_model = [&](const std::string& name, OpenedModel& m, size_t w) {
    const bool first_family = name.ends_with(".mdl");
    ge::viewmodel::HeldModel h =
        ge::classic::held_from_morph(m.morph, first_family ? classic : palette, 0);
    const bool pictured = !m.skins.empty() && m.skins[0].width > 0;
    if (pictured) h.skin.image = std::move(m.skins[0]);
    // Quake's own skin keeps its texels that glow, and its lightning gun the arc across its prongs.
    if (pictured || !first_family) h.skin.glow.clear();
    if (const ge::classic::ClassicFire* fire = ge::classic::classic_fire_of(name);
        first_family && fire != nullptr && fire->arc)
      ge::classic::find_arc(h);
    // Quake II's own model opens on its raise, the gun turned down out of the picture, so the
    // front of that frame is not its barrel: the tip is found on the first frame of its idle run,
    // the gun level in the hand.
    if (const auto idle = static_cast<size_t>(server::kSqWeapons[w].last_fire) + 1;
        !first_family && idle < h.frames.size()) {
      std::swap(h.frames[0], h.frames[idle]);
      ge::viewmodel::find_muzzle(h);  // reads the first frame
      std::swap(h.frames[0], h.frames[idle]);
      // Its idle run (the weapon's fidgets at rest), held on its first frame under
      // r_viewmodel_idle 0 (view/hand.hpp's hold_idle).
      const int last = server::kSqWeapons[w].last_idle;
      if (last > static_cast<int>(idle) && static_cast<size_t>(last) < h.frames.size())
        h.clips.push_back({.name = "idle",
                           .first = static_cast<int>(idle),
                           .count = last - static_cast<int>(idle) + 1,
                           .fps = 10});  // the rules step ten frames a second
    }
    return h;
  };
  int found = 0;
  std::string missing;
  // Another game's rows by their own names: how many the files have, and what they lack. A game
  // whose rows are all lacking is not worn (its files are not open); one that has some must have
  // the rest.
  std::array<int, 3> theirs{};
  std::array<std::string, 3> lacking;
  for (size_t w = 0; w < size_t(server::kSqWeaponCount); w++) {
    const std::string name = worn && w < self.game->held_weapons.size()
                                 ? std::string(self.game->held_weapons[w])
                                 : std::string(server::kSqWeapons[w].view_model);
    OpenedModel m;
    std::string error;
    // A weapon of the third family (Quake III Arena's, `sv_wear q3`): its weapon, hands and
    // barrel files joined at the eye (classic/held_parts.hpp).
    const bool opened =
        coloured(name, error) &&
        (ge::classic::joins_parts(name)
             ? ge::classic::held_parts(files, name, m, error, materials(name))
             : open_model(self, files, name, m, error) && m.form == ModelForm::morph);
    if (!opened) {
      // A mission pack's weapon is held only under that pack, whose files have it, and Quake's
      // weapons only while the rules wear them, whose files have those: elsewhere its place in
      // the order is kept by the blaster's model, never drawn. A remix's list names every row,
      // the packs' by their own names: one the files lack is kept the same way.
      const server::SqWeaponRow& row = server::kSqWeapons[w];
      const bool pack_own = row.pack != gc::Q2Pack::base && name == row.view_model;
      if (worn && row.arsenal != server::SqArsenal::own && name == row.view_model) {
        lacking[static_cast<size_t>(row.arsenal)] += " " + name;
        out.emplace_back();
        continue;
      }
      if (((row.pack != gc::Q2Pack::base || row.arsenal != server::SqArsenal::own) &&
           (!worn || w >= self.game->held_weapons.size())) ||
          pack_own) {
        out.emplace_back();
        continue;
      }
      missing += missing.empty() ? "" : ", ";
      missing += name;
      if (!error.empty()) missing += " (" + error + ")";
      continue;
    }
    found++;
    theirs[static_cast<size_t>(server::kSqWeapons[w].arsenal)]++;
    out.push_back(held_model(name, m, w));
  }
  for (size_t a = 1; a < theirs.size(); a++)
    if (theirs[a] > 0) missing += lacking[a];
  if (missing.empty()) {
    for (ge::viewmodel::HeldModel& h : out)
      if (h.frames.empty()) {
        h = out[0];
        // Never drawn: a texel of a skin, or two dozen copies of a big one fill the skins' atlas.
        h.skin = {};
        h.skin.image.width = h.skin.image.height = 1;
        h.skin.image.rgba.assign(4, 255);
      }
    // Past the weapons, the plasma beam's lit model (HandFrame::lit), where the files have it.
    const auto beam = static_cast<size_t>(server::SqWeapon::plasma_beam);
    OpenedModel lit;
    std::string none;
    if (!worn && open_model(self, files, server::kSqBeamLit, lit, none) &&
        lit.form == ModelForm::morph)
      out.push_back(held_model(server::kSqBeamLit, lit, beam));
    return true;
  }
  if (found > 0) why = "the game's files lack held weapons: " + missing;
  out.clear();
  return false;
}

// Its own client recordings (demo.hpp § QUAKE II); another game's are refused.
bool open_demo_(const GameAdapter&, std::vector<uint8_t> bytes, Demo& out, std::string& error) {
  return open_own_demo(q2_client_module, std::move(bytes), out, error);
}

// Quake II's crosshairs: its pictures ch1 to ch3, drawn a pixel for a pixel.
bool crosshairs(const GameAdapter&, const SearchPath& files, CrosshairMarks& out) {
  constexpr int kClear = 255;  // the pictures' see-through colour
  for (int n = 1; n <= 3; n++) {
    ge::ui::Image mark = pcx_picture(files, "ch" + std::to_string(n), kClear);
    if (mark.empty()) break;
    out.marks.push_back(std::move(mark));
  }
  out.density = 1;
  return !out.marks.empty();
}

const GameAdapter kQ2{.game = &pf::kGameProfiles[1],
                      .pitch_down = true,
                      .list_mods = parts::list_mods,
                      .find_program = parts::find_program,
                      .list_maps = parts::list_maps,
                      .map_info = parts::map_info,
                      .map_textures = parts::map_textures,
                      .open_model = open_model,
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
                      .hub_board = &kQ2HubBoard,
                      .page_files = &kQ2PageFiles};

}  // namespace

const GameAdapter& q2_adapter() { return kQ2; }

}  // namespace shooters_edge::client
