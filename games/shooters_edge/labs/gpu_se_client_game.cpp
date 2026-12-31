// LAB `se-client`'S `--game=<folder>` RUN: a game folder's map from its start, four ways, in the
// classic look beside the modern look with every classic-enhance switch on (private pictures), or
// `--game=fixture`'s halls lit by two wall torches with textures enhanced into the lab's own cache
// (pictures for anywhere). Its options (settle, fire, before, say, teamsay, point, episodes,
// server, remix) are described in gpu_se_client_lab.cpp, which calls it.
//
// ge:summary Lab se-client's map run: a game folder's map four ways, classic beside enhanced
// ge:keywords lab se-client run_game before-after relief parallax enhanced-textures fixture-cache
// ge:keywords fire explobox say vote notify-feed episodes bars point-at coop-server-lines addbot
// ge:keywords remix classic-remix other-game-map
// ge:skill shooter render labs
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "console/console.hpp"
#include "console/ruleset.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/png.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/held/lent_hand.hpp"
#include "shooters_edge/client/held/own_held.hpp"
#include "shooters_edge/client/held/pickup_watch.hpp"
#include "shooters_edge/client/hud/corners.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_names.hpp"
#include "shooters_edge/client/remix/remix_pictures.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/world/map_line.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/texture.hpp"
#include "shooters_edge/games/q1/client/q1_campaign.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/gpu_se_client.hpp"
#include "shooters_edge/labs/lent_monsters_sample.hpp"
#include "shooters_edge/labs/staged.hpp"
#include "shooters_edge/labs/view_spans.hpp"
#include "shooters_edge/labs/warp_film.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "vfs/pak.hpp"

namespace shooters_edge::labs::client_lab {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace sh = ge::shooter;
namespace ls = ge::lab::liquid_scene;
namespace es = ge::lab::explosion_scene;

namespace {

// `--game=fixture`'s pack: a warm palette, and the halls with a deathmatch spot and two wall
// torches, one at each end wall, so their light rakes along the walls.
bool fixture_game(std::vector<uint8_t>& out, std::string& error) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "24 120 136"}, {"light", "200"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "488 264 136"}, {"light", "200"}}));
  std::vector<uint8_t> bsp, palette(768);
  if (!ge::bsp::write_bsp(f, ge::bsp::Family::v29, &bsp, &error)) return false;
  for (size_t i = 0; i < 256; ++i) {
    palette[i * 3] = static_cast<uint8_t>(std::min<size_t>(255, i + 30));
    palette[i * 3 + 1] = static_cast<uint8_t>(i * 7 / 8 + 20);
    palette[i * 3 + 2] = static_cast<uint8_t>(i * 3 / 4 + 10);
  }
  return ge::vfs::write_pak({{"gfx/palette.lmp", palette}, {"maps/halls.bsp", bsp}}, &out, &error);
}

// The pack's textures enhanced into `root` as the textures' stage leaves them (the kernel at 4x).
bool enhance_fixture(std::span<const uint8_t> pack, const std::filesystem::path& root,
                     std::string& error) {
  namespace ce = ge::enhance;
  ge::classic::Palette palette;
  std::vector<ce::PackTexture> textures;
  if (!ce::pack_textures(pack, &palette, &textures, &error)) return false;
  const std::filesystem::path dir = ge::classic::pack_dir(root, ge::assets::sha256_hex(pack));
  for (const ce::PackTexture& t : textures) {
    const ce::Enhanced e = ce::enhance_texture(t.name, t.indexed, t.width, t.height, palette);
    const std::filesystem::path at = dir / "textures" / ge::classic::safe_name(t.name);
    std::filesystem::create_directories(at);
    const std::pair<const char*, const ge::assets::Image*> maps[] = {{"albedo", &e.albedo},
                                                                     {"height", &e.height},
                                                                     {"normal", &e.normal},
                                                                     {"roughness", &e.roughness}};
    for (const auto& [name, img] : maps) {
      if (img->rgba.empty()) continue;
      if (!gl::write_png((at / (std::string(name) + ".png")).string(),
                         {img->width, img->height, img->rgba})) {
        error = "cannot write " + (at / name).string();
        return false;
      }
    }
  }
  if (!ge::classic::write_record(dir, "textures", "se-client fixture")) return false;
  // Each map's light rebaked (the lightmap stage's file), quickly: the halls are small.
  ge::vfs::Pak pak_dir;
  if (!ge::vfs::read_pak(pack, &pak_dir, &error)) return false;
  for (const ge::vfs::PakEntry& e : pak_dir.entries) {
    if (e.path.rfind("maps/", 0) != 0 || !e.path.ends_with(".bsp")) continue;
    ge::bsp::Map map;
    if (!ge::bsp::read_bsp(ge::vfs::pak_file(pack, e), &map, &error)) return false;
    const std::string stem = e.path.substr(5, e.path.size() - 9);
    ce::LightmapOptions o;
    o.samples = 16;
    if (!ce::light_map(map, stem, dir / "lightmaps", ce::texture_means(map, dir, palette.rgb),
                       &error, o)) {
      return false;
    }
  }
  return true;
}

// The enhanced cache the modern side reads (the window's own lookup, classic/enhance/cached.hpp)
// and the folder its packs' key names, found or not, with the switches that read it: where a
// machine's cache is not taken, the line says which folder the packs asked for.
void note_enhance_cache(gl::Lab& lab, const cl::SearchPath& files,
                        const shooters_edge::look::Picture& picture) {
  const std::vector<std::span<const uint8_t>> packs = ge::classic::content::content_packs(files);
  std::vector<std::string> digests;
  digests.reserve(packs.size());
  for (const std::span<const uint8_t> p : packs) digests.push_back(ge::assets::sha256_hex(p));
  const std::filesystem::path asked =
      packs.empty()
          ? std::filesystem::path{}
          : ge::classic::pack_dir(ge::classic::default_cache_root(), ge::classic::set_key(digests));
  const std::filesystem::path found = ge::classic::content_cache(files);
  lab.note("enhance cache: " + (found.empty() ? "none at " + asked.string() : found.string()) +
           " (" + std::to_string(packs.size()) + " packs; r_enhance " +
           (picture.enhance ? "1" : "0") + ", r_textures_upscale " +
           (picture.ce.textures ? "1" : "0") + ", r_relief " + (picture.ce.relief ? "1" : "0") +
           ")");
}

}  // namespace

// THE LIGHT MATCH (M104h, `--light-match`): the modern look is lit like the classic (its own
// lightmaps or their rebake, under the extras), so a view's mean brightness in each agrees. The
// world's part of the frame alone: the top two thirds, above any status bar and held weapon.
static double world_brightness(const ge::gpu::Image& img) {
  const uint32_t rows = img.height * 2 / 3;
  double sum = 0;
  for (uint32_t y = 0; y < rows; ++y)
    for (uint32_t x = 0; x < img.width; ++x) {
      const uint8_t* p = &img.rgba[(size_t(y) * img.width + x) * 4];
      sum += 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
    }
  return rows * img.width > 0 ? sum / (double(rows) * img.width * 255.0) : 0;
}

// The modern side's brightness over the classic's for a view, a metric; past `--light-match`
// (a share, 0.05 = 5 %) the lab fails.
static void check_light_match(gl::Lab& lab, size_t v, const std::string& tag,
                              const double mean[2]) {
  const double tolerance = lab.arg_num("light-match");
  if (tolerance <= 0 || mean[0] <= 0) return;
  const double ratio = mean[1] / mean[0];
  const std::string name = "light-match." + std::to_string(v) + tag;
  lab.metric(name, ratio, "modern/classic");
  if (std::abs(ratio - 1) > tolerance)
    lab.fail("view " + std::to_string(v) + tag + ": the modern look's mean brightness is " +
                 ge::core::num::to_fixed(ratio * 100, 1) + " % of the classic's, past " +
                 ge::core::num::to_fixed(tolerance * 100, 1) + " %",
             "Compare the paths' base light in bsp.wgsl (compose_modern's callers) and the look's "
             "painted_gain (look.cpp). Skill: render.");
}

// The game `--game`'s folder plays: its base folder's own, or, for a mission pack's folder, the
// one whose base folder lies beside it.
std::string_view game_of_folder(const std::string& folder) {
  const std::filesystem::path path(folder);
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (path.filename() == p.base_dir) return p.id;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (std::filesystem::is_directory(path.parent_path() / p.base_dir)) return p.id;
  return "q1";
}

// A game folder's map from its start, four ways, classic beside enhanced (private pictures), or
// `--game=fixture`'s halls (pictures for anywhere).
void run_game(gl::Lab& lab, uint32_t w, uint32_t h) {
  const std::string folder = lab.arg("game");
  std::string error;
  cl::SearchPath files;
  ge::quakec::Progs progs;
  cl::Listen l;
  if (folder == "fixture") {
    std::vector<uint8_t> pak;
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "ge_se_client_fixture_cache";
    std::filesystem::remove_all(root);
    if (!fixture_game(pak, error) || !enhance_fixture(pak, root, error) ||
        !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail(error, "Read the reason above. Skill: enhance.");
      return;
    }
    // The window finds a pack's cache under this root (shooters_edge/classic/enhance/cache.hpp).
#if defined(_WIN32)
    _putenv_s("GE_CLASSIC_CACHE", root.string().c_str());
#else
    setenv("GE_CLASSIC_CACHE", root.string().c_str(), 1);  // NOLINT(concurrency-mt-unsafe)
#endif
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error,
                           *ge::classic::content::find_profile(game_of_folder(folder)))) {
      lab.fail(error, "Read the reason above. Skill: shooter.");
      return;
    }
  }
  if (!shooters_edge::labs::stage_asked(lab, files)) return;
  // A game's monsters lent by its module, or the sample's rows when it lends none: known before
  // the program is made, which takes them in.
  if (lab.arg("remix-game") == "rtcw" && shooters_edge::server::lent_monsters("rtcw") == nullptr)
    shooters_edge::server::lend_monsters("rtcw", &shooters_edge::labs::kSampleLentMonsters);
  // `--progs`: a program of our own by name (campaign), or
  // `pack` for the packs' own progs.dat; else the arena variant.
  if (lab.arg("progs") == "pack") {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
    if (!ge::quakec::load_progs(bytes.data(), bytes.size(), progs, error,
                                ge::quakec::every_form())) {
      lab.fail("se-client: the pack's progs.dat: " + error,
               "Pass a game folder whose packs hold a progs.dat. Skill: quakec.");
      return;
    }
  } else if (const std::string& own = lab.arg("progs"); !own.empty()) {
    if (!shooters_edge::server::own_mod(own, progs, error)) {
      lab.fail("se-client: " + error, "Pass --progs=campaign or pack. Skill: quakec.");
      return;
    }
  } else if (!cl::baseline_progs(progs, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.files = &files;  // as the window: the next map, and a brush model file's bounds
  // A mod folder's compiled module (its qwprogs.qvm) plays the match, as in the window.
  std::vector<uint8_t> module;
  if (lab.arg("progs").empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> qvm = cl::find_file(files, "qwprogs.qvm", store);
    module.assign(qvm.begin(), qvm.end());
    if (!module.empty()) lab.note("the mod's compiled module qwprogs.qvm plays the match");
  }
  lo.module = &module;
  // Or its game library of Quake II's interface, as in the window.
  std::string library;
  if (std::filesystem::path lib;
      lab.arg("progs").empty() && !files.folder.empty() &&
      shooters_edge::server::find_native_library(
          std::filesystem::path(files.folder).parent_path(),
          std::filesystem::path(files.folder).filename().string(), "", lib) &&
      lib.parent_path() == std::filesystem::path(files.folder)) {
    library = lib.string();
    lab.note("the mod's game library " + lib.filename().string() + " plays the match");
  }
  lo.native_library = &library;
  // `--lobby=1`: a deathmatch lobby, as `sv_lobby 1` starts one, so `--say=addbot` seats bots.
  lo.lobby = lab.arg("lobby") == "1";
  if (cl::single_player(progs)) lo.console.emplace_back("deathmatch 0");  // as NEW GAME starts it
  // `--episodes=<done>`: a campaign as the full game, the episodes done that many bits
  // (sv_episodes_done), the start map's bars shut in front of the ones not open yet.
  if (const std::string& done = lab.arg("episodes"); !done.empty()) {
    const shooters_edge::profiles::GameProfile& game = shooters_edge::profiles::q1_game();
    lo.registered = true;
    lo.episodes.start_map = std::string(shooters_edge::profiles::content_of(game).start_map);
    lo.episodes.first_maps.assign(game.episode_maps.begin(), game.episode_maps.end());
    lo.console.emplace_back("sv_episodes_done " + done);
  }
  // `--server`: the server's lines before the map starts (`coop 1`: the campaign as a coop game,
  // as MULTIPLAYER > NEW GAME's COOPERATIVE and `coopgame` start it).
  const std::string server_lines = lab.arg("server");
  for (size_t a = 0; a < server_lines.size();) {
    const size_t b = std::min(server_lines.find(';', a), server_lines.size());
    if (b > a) lo.console.push_back(server_lines.substr(a, b - a));
    a = b + 1;
  }
  // `--remix=<install>`: classic remix on, that install the other full game (`--remix-game`, the
  // Quake II by default), so `--map` may name one of its maps, played here with this game's items.
  cl::RemixFiles remix;
  std::unique_ptr<cl::LoadedMap> map;
  // `--remix-items=se` (`cr_items se`): our own weapons, ammunition, armour and health, with their
  // own numbers in the rules; needs no `--remix`.
  if (lab.arg("remix-items") == ge::classic::kOwnThings) {
    const std::string_view played = game_of_folder(folder);
    remix.ours = shooters_edge::profiles::own_remix(played);
    if (remix.ours == nullptr) {
      lab.fail("--remix-items=se: no place for ours in the rules of " + std::string(played),
               "Name a game of profiles/own_remix.hpp. Skill: classic.");
      return;
    }
    lo.arsenal = cl::worn_lines(remix, lo.arsenal);
  }
  if (const std::string& other = lab.arg("remix"); !other.empty() && folder != "fixture") {
    const size_t cut = folder.find_last_of('/');
    cl::RemixState state;
    state.on = true;
    state.other = lab.arg("remix-game");
    state.other_basedir = other;
    std::string said;
    const std::string_view played = game_of_folder(folder);
    if (cl::open_remix(remix, state, played, cut == std::string::npos ? "." : folder.substr(0, cut),
                       cut == std::string::npos ? folder : folder.substr(cut + 1), error)) {
      // `--remix-monsters=1` (`cr_monsters` naming the other game): its monsters in the map.
      for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
        if (lab.arg("remix-monsters") == "1" && p.id == state.other) remix.monsters = p.id;
      map = cl::load_remixed_map(files, lab.arg("map"), &remix, error, &said);
    }
    if (!map) {
      lab.fail(error, "Read the reason above. Skill: shooter.");
      return;
    }
    lab.note(said);
    // `--remix-items=1` (`cr_items` naming the other game): this game's rules wear its things.
    // Quake II's rules wear Quake's by name instead, and fire Quake III Arena's whole
    // (`sv_wear`).
    if (lab.arg("remix-items") == "1") {
      remix.worn = shooters_edge::profiles::remix_arsenal(played, state.other);
      if (remix.worn == nullptr) remix.worn = cl::lent_arsenal(played, state.other);
      remix.looks = shooters_edge::profiles::remix_looks(played, state.other);
      remix.arms = shooters_edge::profiles::remix_arms(played, state.other);  // weapons alone
      if (const cl::ClientModule* m = cl::client_module(played);
          remix.arms == nullptr && m != nullptr && m->lent_arms != nullptr)
        remix.arms = m->lent_arms(state.other);
      lo.arsenal = cl::worn_lines(remix, lo.arsenal);
    }
    // `--remix-player=1` (`cr_player` naming the other game): every player its figure.
    if (lab.arg("remix-player") == "1")
      remix.figure = shooters_edge::profiles::remix_figure(played, state.other);
    if (!map->from_game.empty() || remix.from_files()) {
      files = std::move(remix.files);
      lo.files = &files;
    }
  } else {
    map = cl::load_named_map(files, lab.arg("map"), error);
  }
  if (!map || !cl::listen_start(l, progs, std::move(map), lo, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  if (!lab.arg("remix").empty() && l.server != nullptr) {  // what the remixed map stands up
    int shown = 0;
    for (int i = sh::kMaxClients + 1; i < l.server->sv.num_edicts; i++)
      shown +=
          !l.server->sv.edicts[size_t(i)].free && l.server->sv.edicts[size_t(i)].modelindex > 0;
    lab.metric("remix.entities_shown", shown, "entities with a model after the start");
  }
  if (const shooters_edge::server::Campaign* c = cl::q1_campaign(l);
      !lab.arg("episodes").empty() && c != nullptr)
    lab.metric("episodes.bars_shut", static_cast<double>(c->bars.shut.size()),
               "the start map's bars kept shut in front of episodes not open");
  auto device = ge::gpu::create_device({.label = "se-client", .validation = 1});
  if (!device) {
    lab.fail("no GPU device", "Install Mesa's Vulkan drivers. Skill: gpu.");
    return;
  }
  shooters_edge::look::Picture looks[2];
  ge::console::Console con[2];
  for (int k = 0; k < 2; ++k) {
    shooters_edge::look::add_picture_cvars(con[k], looks[k]);
    shooters_edge::menu::add_quality(con[k]);  // `--cvars="r_quality 5"`: a level of the preset
    // `--cvars="r_showtris 1"`: the map's debugging views (r_novis, r_nocull, r_drawworld)
    shooters_edge::client::add_map_cheats(con[k].cvars(), looks[k].q3fx);
    con[k].cvars().set("sv_cheats", "1", ge::console::Source::code);  // the lab's own server
    if (remix.figure != nullptr) looks[k].all_figures = remix.figure->folder;
    looks[k].own_things = remix.ours != nullptr;
  }
  const std::string before = lab.arg("before");
  // `--light-match` holds the modern look to the game as it first looked (r_quality 0: the
  // pack's own textures): `vid_classic 1` alone keeps the cache's enhanced textures, which are
  // filtered, so the classic look leaves the software renderer's light for the 3D card's (dm2's
  // big room nearly twice as bright).
  const bool matching = lab.arg_num("light-match") > 0;
  con[0].execute(!before.empty() ? before : matching ? "r_quality 0" : "vid_classic 1");
  // `--ruleset=<name>`: the right side under that competition ruleset
  // (shooters_edge/classic/rulesets.hpp), chosen before the cvars, so a held one refuses them as
  // the console would.
  std::unique_ptr<ge::console::Rulesets> rules;
  if (const std::string rs = lab.arg("ruleset"); !rs.empty()) {
    rules = std::make_unique<ge::console::Rulesets>(con[1]);
    const bool q2 = game_of_folder(folder) == "q2";
    rules->set_book(q2 ? ge::classic::q2_rulesets() : ge::classic::qw_rulesets());
    con[1].execute("ruleset " + rs);
    rules->update();
  }
  con[1].execute(lab.arg("cvars"));
  con[1].execute(lab.cvars());  // the runner's --cvars on the modern side (`ge lab pair`)
  // r_enhance 0 (a ruleset holds it): every switch reads off, as in the window.
  for (int k = 0; k < 2; ++k) shooters_edge::look::apply_enhance(looks[k], con[k].cvars());
  if (!rules) {
    for (const std::string& line : con[1].output()) lab.note(line);  // a name unknown, a refusal
  }
  note_enhance_cache(lab, files, looks[1]);
  if (rules) {
    int held = 0;
    for (const std::string& line : con[1].output()) {
      lab.note(line);
      held += line.find(" is locked by the ") != std::string::npos;
    }
    lab.metric("ruleset.refused_sets", held, "sets the ruleset refused on the right side");
  }
  // `--warp`: another player stood there warping, and the local player's own arrival through his
  // eyes with the weapon in hand (the enhanced side alone draws them).
  float warp_at[4] = {0, 0, 0, 0};
  const bool warp = std::sscanf(lab.arg("warp").c_str(), "%f,%f,%f,%f", &warp_at[0], &warp_at[1],
                                &warp_at[2], &warp_at[3]) == 4;
  // `--swings`: the player takes the axe and swings it, the game's own held weapons in his hand.
  const int swings = std::max(0, static_cast<int>(lab.arg_num("swings")));
  // `--death`: the player jumps once and dies, the game's own held weapons in his hand.
  const bool death = lab.arg("death") == "1";
  // `--switch`: the player changes weapons, calmly and firing, the game's own in his hand.
  const bool change = lab.arg("switch") == "1";
  std::vector<ge::viewmodel::HeldModel> weapons;
  // `--hand`: the weapon in hand in every view, the game's own (client/held/held.hpp), raised over
  // the classic status bar as the window raises it.
  const bool in_hand = lab.arg("hand") == "1";
  cl::HeldState held;
  cl::OwnHeld own_held;
  std::vector<std::string> weapon_names;  // `weapons`' models, where the set is a game's own
  // The played game's adapter draws: Quake II's when `--game` is its folder or a pack's of it.
  const cl::GameAdapter& draw_game =
      game_of_folder(folder) == "q2" ? cl::q2_adapter() : cl::qw_adapter();
  if (swings > 0 || death || change || in_hand) {
    // The other game's weapons in the hand while the rules wear its things (remix.hpp), from the
    // files both games' packs are in.
    // A hosted game library reads Quake II's set from the mod's folder over Quake II's packs.
    if (library.empty()) std::swap(files, remix.files);
    held.hand.at_eye = cl::load_worn_held(draw_game, remix, library.empty() ? remix.files : files,
                                          {}, weapons, &weapon_names);
    if (library.empty()) std::swap(files, remix.files);
    if (!held.hand.at_eye) lab.note("no weapon is drawn: the game's held weapons did not load");
    // `--remix-items=se`: ours in the hand (own_held.hpp).
    const std::string ours[] = {lab.arg("models")};
    cl::held_for_world(own_held, looks[1].own_things, draw_game, ours, weapons,
                       ge::classic::content::plays_mission_pack(
                           files, *ge::classic::content::find_profile(draw_game.game->id)),
                       !remix.grapple.empty());
    if (!own_held.models.empty()) {
      weapons = own_held.models;
      weapon_names.clear();
      held.hand.at_eye = own_held.ours != 0;
      held.hand.ours = own_held.ours;
      held.hand.looks = own_held.looks;
      held.hook.place = own_held.grapple;
    }
  } else if (warp && !shooters_edge::view::load_weapon_models(lab.arg("models"), weapons, &error)) {
    lab.note("no weapon is drawn: " + error);
  }
  cl::WorldDrawPtr world[2];
  for (int k = 0; k < 2; ++k) {
    const std::span<const ge::viewmodel::HeldModel> held_models =
        k == 1 || in_hand ? std::span<const ge::viewmodel::HeldModel>(weapons)
                          : std::span<const ge::viewmodel::HeldModel>();
    world[k] =
        cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                              looks[k], held_models, error, {l.server->models, {}, {}}, draw_game);
    if (!world[k]) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
  }
  // `--loaded`: console commands the modern side runs once the map is loaded, as the server's
  // would (`fog 0.05 0.3 0.25 0.2`: a fog until the next map).
  con[1].execute(lab.arg("loaded"));
  ge::gpu::Target out = ge::gpu::create_target(*device, "se-client.final", w, h);
  // The HUD over every view, in the art `--hud` picks (auto, classic or free): the packs'
  // own status bar pictures (`auto`, `classic`) or the free set (`free`).
  se::Hud hud = se::make_hud();
  se::HudArt free_art = se::free_art();
  free_art.finish();
  se::HudArt classic_art;
  {
    // Quake's status bar pictures from its packs, through its adapter
    // (games/q1/hud/q1_hud_art.hpp).
    const cl::GameAdapter& quake = cl::qw_adapter();
    cl::ClassicPictures pics = quake.pictures(quake, files, false, {});
    if (pics.hud.bar.empty()) lab.note(pics.hud_why);
    // `--remix-crosshair=1` (`cr_crosshair` naming the other game): its first mark is Quake's own.
    if (lab.arg("remix-crosshair") == "1" &&
        !cl::take_crosshair(remix.files.folder.empty() ? files : remix.files, lab.arg("remix-game"),
                            pics))
      lab.note("--remix-crosshair: the other game's files hold no crosshair");
    // `--remix-items`: the other game's things in the bar, from the files both games' packs are in.
    if (library.empty()) std::swap(files, remix.files);
    cl::dress_bar(remix, pics.hud);
    if (library.empty()) std::swap(files, remix.files);
    classic_art = std::move(pics.hud);
    classic_art.finish();  // its pictures moved with it
  }
  ge::console::Console hud_con;  // `--hudcvars`: hud_style, viewsize and the hud_ cvars
  se::add_cvars(hud_con, hud);
  hud_con.execute(lab.arg("hudcvars"));
  const std::string hud_art = lab.arg("hud").empty() ? "auto" : lab.arg("hud");
  const se::HudArt& art = se::pick_art(hud_art, classic_art, free_art);
  lab.metric("hud.classic_art", &art == &classic_art ? 1 : 0, "");
  cl::ViewState shown;
  // `--body=1`: the player's own body under the eye (v_body), on the game's figure's build.
  if (lab.arg("body") == "1") {
    const bool q2 = game_of_folder(folder) == "q2";
    shown.body = true;
    shown.body_build = cl::own_body_build(q2 ? "q2" : "q1");
  }
  // `--locs`' places (team lines name them; `--locdraw=1` stands loc_draw's markers at them).
  ge::console::Console place_words{false};
  cl::PlaceNames places_named;
  cl::SearchPath no_files;
  cl::add_place_commands(place_words, places_named, cl::qw_adapter(), no_files,
                         [&l](sh::Vec3f& at) {
                           if (l.server == nullptr || l.server->sv.edicts.size() < 2) return false;
                           const auto& me = l.server->sv.edicts[1].origin;
                           at = {me[0], me[1], me[2]};
                           return true;
                         });
  if (l.map)
    places_named.clear_line = [&l](sh::Vec3f a, sh::Vec3f b) {
      const sh::Vec3f e = cl::line_end(l.map->bsp, a, b);
      return e.x == b.x && e.y == b.y && e.z == b.z;
    };
  const std::string locs = lab.arg("locs");
  for (size_t a = 0; a < locs.size();) {
    const size_t b = std::min(locs.find(';', a), locs.size());
    float x = 0, y = 0, z = 0;
    int used = 0;
    if (std::sscanf(locs.substr(a, b - a).c_str(), "%f,%f,%f,%n", &x, &y, &z, &used) >= 3)
      ge::classic::add_loc(places_named.locs, {x, y, z}, locs.substr(a + used, b - a - used));
    a = b + 1;
  }
  if (lab.arg("locdraw") == "1") place_words.execute("loc_draw 1");
  cl::FxState fx_state = cl::fx_state_for(&places_named);
  cl::FxFrame fx;
  // The weapon in hand moves as the right side's look moves it (view/hand.hpp's classic motion).
  shooters_edge::view::ViewSettings view_settings;
  view_settings.classic = ge::classic::look::look_of(looks[1]) == ge::classic::look::Look::classic;
  view_settings.classic_lift = shooters_edge::view::classic_gun_lift(100);
  // `--held`: the held weapon's cvars (r_viewmodel_x 8; r_viewmodel_sway 0), on both sides; the
  // player's own shots are drawn from the gun they move (client/held/own_shots.hpp).
  ge::console::Console held_con{false};
  shooters_edge::view::add_view_cvars(held_con.cvars(), view_settings);
  // The games' own motion and the view's lens, not the player's defaults: the pictures are held
  // against the originals.
  held_con.execute("r_viewmodel_fov 0; r_viewmodel_sway 1");
  held_con.execute(lab.arg("held"));
  fx_state.held = &view_settings;
  shooters_edge::view::HandFrame hand;
  double t = 0;
  // The HUD of the game whose things the rules wear, where that is Quake III Arena, and the thing
  // the player just took (pickup_watch.hpp).
  cl::PickupWatch pickups;
  std::unique_ptr<cl::GameScreen> lent_screen;
  if (const cl::ClientModule* q3 = cl::client_module("q3"); q3 != nullptr && q3->make_screen)
    lent_screen = q3->make_screen(cl::ScreenSetup{});
  // The hand handed to the things another game lends the rules, as the window does (lent_hand.hpp).
  cl::LentHandState lent_hand;
  const auto lend = [&](const ge::render::FrameView& eye) {
    if (!in_hand) return;
    const cl::PlayerState me = cl::player_state(l);
    const se::Status status = cl::status_of(l, t);
    cl::lend_hand(lent_hand, weapon_names, {me.velocity, me.on_ground, &status}, world[1].get(),
                  eye, eye.time_s, hand, fx);
  };
  fx_state.lent = cl::world_lent(world[1].get());
  if (remix.from_files()) fx_state.palettes = cl::read_both_palettes(files);
  for (int i = 0; i < 80; i++) {
    cl::listen_frame(l, {});
    t += 0.013;
    cl::frame_view(l, shown, 1, t, 0.013);
    cl::step_fx(l, shown, fx_state, t, 0.013, fx);
    cl::watch_hook(held.hook, fx_state, t);
    if (warp || in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
  }
  // `--say`: lines the player types at the console (`vote fraglimit 30;vote rules`), half a second
  // apart, and what the server prints back in the HUD's feed as the window shows it.
  const std::string say = lab.arg("say");
  size_t told = l.prints.size();
  for (size_t a = 0; a < say.size();) {
    const size_t b = std::min(say.find(';', a), say.size());
    cl::listen_lobby(l, say.substr(a, b - a));
    for (int i = 0; i < 38; i++) {
      cl::listen_frame(l, {});
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
      cl::step_fx(l, shown, fx_state, t, 0.013, fx);
      for (; told < l.prints.size(); told++)
        hud.notify.push(l.prints[told], se::hud_style().ink, t);
    }
    a = b + 1;
  }
  if (!say.empty()) {
    lab.metric("said.prints", static_cast<double>(l.prints.size()), "");
    for (const std::string& line : l.prints) lab.note("said: " + line);
    // The centre prints over the same time (a program's welcome, a pickup's words).
    lab.metric("said.centres", static_cast<double>(l.centres.size()), "");
    for (const std::string& line : l.centres)
      if (!line.empty()) lab.note("centre: " + line);
  }
  // `--botinfo="model cyborg;skin oni911"`: those user info keys on every player but you (the
  // bots `--say=addbot` seated in the lobby), as if each had set them.
  const std::string botinfo = lab.arg("botinfo");
  for (size_t a = 0; a < botinfo.size() && l.server != nullptr;) {
    const size_t b = std::min(botinfo.find(';', a), botinfo.size());
    const std::string pair = botinfo.substr(a, b - a);
    const size_t gap = pair.find(' ');
    if (gap != std::string::npos)
      for (int i = 1; i < sh::kMaxClients; i++) {
        auto& info = l.server->clients[size_t(i)].userinfo;
        if (!l.server->clients[size_t(i)].active) continue;
        const std::string key = pair.substr(0, gap), value = pair.substr(gap + 1);
        auto it =
            std::find_if(info.begin(), info.end(), [&](const auto& kv) { return kv.first == key; });
        if (it != info.end())
          it->second = value;
        else
          info.emplace_back(key, value);
      }
    a = b + 1;
  }
  // The views: `--views` (x,y,z,yaw,pitch in the map's units and degrees, ';' between), the
  // player stood there; else the start, four ways.
  struct Place {
    bool moved = false;
    float at[3] = {0, 0, 0};
    float yaw = 0, pitch = 0;
  };
  std::vector<Place> places;
  const std::string views = lab.arg("views");
  for (size_t a = 0; a < views.size();) {
    const size_t b = std::min(views.find(';', a), views.size());
    Place p;
    p.moved = std::sscanf(views.substr(a, b - a).c_str(), "%f,%f,%f,%f,%f", &p.at[0], &p.at[1],
                          &p.at[2], &p.yaw, &p.pitch) == 5;
    if (p.moved) places.push_back(p);
    a = b + 1;
  }
  if (places.empty()) {
    for (int turn = 0; turn < 4; ++turn) {
      Place p;
      p.yaw = l.view.y + static_cast<float>(90 * turn);
      p.pitch = l.view.x;
      places.push_back(p);
    }
  }
  // `--fields="items 8388735; weapon 8388608"`: the player's fields set by name before the views
  // (a mission pack's weapons and items, its `items2`), then a second and a half run so the
  // pickups' flash is over.
  if (const std::string fields = lab.arg("fields"); !fields.empty()) {
    for (size_t a = 0; a < fields.size();) {
      const size_t b = std::min(fields.find(';', a), fields.size());
      std::istringstream one(fields.substr(a, b - a));
      std::string name;
      double value = 0;
      if (one >> name >> value) cl::set_field_named(l, 1, name.c_str(), static_cast<float>(value));
      a = b + 1;
    }
    se::fill_hud(hud, cl::status_of(l, t), art);  // the HUD sees the pickups now
    for (int i = 0; i < 120; i++) {
      cl::listen_frame(l, {});
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
    }
  }
  // `--weapon=<impulse>`: every weapon and ammunition given, that one taken in hand and raised.
  if (const int impulse = static_cast<int>(lab.arg_num("weapon")); impulse > 0) {
    // Quake II's rules: the weapon its key `impulse` chooses (1 the blaster, 2 the shotgun ...)
    // given with its ammunition and used, as its `use` command does.
    if (auto* sq = l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
        sq != nullptr && impulse <= shooters_edge::server::kSqWeaponCount) {
      const auto& row = shooters_edge::server::kSqWeapons[static_cast<size_t>(impulse - 1)];
      auto& body = sq->players[0].body;
      if (row.item != nullptr) body.counts[shooters_edge::server::sq_item(row.item, row.pack)] = 1;
      if (row.ammo != shooters_edge::server::SqAmmo::none)
        body.ammo[static_cast<int>(row.ammo)] = 200;
      l.rules->client_command(0, std::string("use ") + row.name);
    } else {
      // The powers `--fields` gave him kept.
      const int worn = static_cast<int>(cl::field_named(l, 1, "items")) & (15 << 19);
      cl::set_field_named(l, 1, "items",
                          static_cast<float>(worn + 1 + 2 + 4 + 8 + 16 + 32 + 64 + 4096));
      for (const char* ammo : {"ammo_shells", "ammo_nails", "ammo_rockets", "ammo_cells"})
        cl::set_field_named(l, 1, ammo, 100);
    }
    sh::MoveCmd cmd;
    cmd.msec = 13;
    cmd.angles = {l.view.x, l.view.y, 0};
    cmd.impulse = static_cast<uint8_t>(impulse);
    // A second, or until Quake II's hand is ready (the blaster put away, the new weapon raised:
    // a shot held before that is never fired).
    const auto* sq = l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
    for (int i = 0;
         i < 60 || (sq != nullptr && i < 400 &&
                    sq->players[0].hand.state != shooters_edge::server::SqHandState::ready);
         i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
      cl::watch_hook(held.hook, fx_state, t);
      if (in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
    }
  }
  const char* kLooks[2] = {before.empty() ? "classic" : "before", "enhanced"};
  for (size_t v = 0; v < places.size(); ++v) {
    const Place& p = places[v];
    auto& player = l.server->sv.edicts[1];
    if (p.moved) {
      player.origin = {p.at[0], p.at[1], p.at[2]};
      player.velocity = {};
    }
    l.view.x = p.pitch;
    l.view.y = p.yaw;
    const int settle = std::max(4, static_cast<int>(lab.arg_num("settle")));
    // Under Quake II's rules the player is its own: stood there once, then left to the rules (a
    // teleporter he is stood in takes him).
    if (shooters_edge::server::Q2Server* q2 =
            l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
        q2 != nullptr && p.moved)
      for (int k = 0; k < 3; k++) {
        q2->players[0].move.origin[k] = ge::core::num::to_int32(double(p.at[k]) * 8);
        q2->players[0].move.velocity[k] = 0;
      }
    // The rules' own row of him too, before they run again: the areas shut off from where he was
    // are the ones left out of the picture (Quake II's doors).
    if (p.moved && l.server->world.entities.size() > 1)
      l.server->world.entities[1].origin = {p.at[0], p.at[1], p.at[2]};
    for (int i = 0; i < settle; i++) {  // the eyes and the effects settle (the screen's blend, say)
      if (p.moved) player.origin = {p.at[0], p.at[1], p.at[2]};
      player.velocity = {};
      if (i >= 4) cl::listen_frame(l, {});  // the world runs on: monsters notice, move and fire
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
      cl::step_fx(l, shown, fx_state, t, 0.013, fx);
      cl::watch_hook(held.hook, fx_state, t);
      if (warp || in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
      lend(cl::frame_view(l, shown, 0, t, 0));
      cl::watch_pickups(pickups, fx.models, l.server->models, cl::player_state(l).origin, t);
      cl::own_shots_muzzle(fx_state.own_shots, in_hand && hand.drawn, hand.muzzle_at);
      cl::own_shots_barrels(fx_state.own_shots, hand.pair ? hand.barrels_at : nullptr);
    }
    // The level's model list grown while it ran (a model the rules listed as the player entered):
    // the worlds read it again, as the window does (map_load.cpp), so a row names the same model
    // on both sides.
    for (int k = 0; k < 2; ++k)
      if (l.server->models.size() > cl::world_listed_models(*world[k]) &&
          !cl::remake_world_models(*device, *world[k], files, {l.server->models, {}, {}}, error,
                                   draw_game) &&
          !error.empty())
        lab.note("the grown model list did not read: " + error);
    // `--point=1`: what the player points at from here as team chat's `%t` says it, in the feed.
    // `--teamsay=<line>`: the line as say_team sends it from here, its `$` macros and percent
    // codes filled from the player's state and `--locs`' places.
    std::string pointed;
    const std::string teamsay = lab.arg("teamsay");
    if ((lab.arg("point") == "1" || !teamsay.empty()) && l.map) {
      ge::console::Console words{false};
      cl::TeamChat chat;
      cl::add_team_chat(words, chat);
      chat.scene = [&l] { return cl::point_scene(l); };
      chat.places = &places_named;
      chat.status = cl::status_of(l, t);
      chat.status.t = t;
      pointed = teamsay.empty()
                    ? cl::fill_team_codes(words, chat, "%t")
                    : cl::fun_characters(
                          cl::fill_team_codes(words, chat, words.expand_text(teamsay)), true);
      hud.notify.push("(Sailor): " + pointed, se::hud_style().ink, t - 0.05);  // shown from now
      lab.note("view " + std::to_string(v) + (teamsay.empty() ? " points at: " : " says: ") +
               pointed);
    }
    ge::render::FrameView view;
    cl::Q2Bar worn_bar, own_bar;
    worn_bar.files = &files;
    own_bar.files = &files;
    const auto shoot = [&](const std::string& tag) {
      fx.births.clear();
      view = cl::frame_view(l, shown, 0, t, 0);
      ge::ui::DrawList overlay;
      overlay.begin(static_cast<int>(w), static_cast<int>(h));
      // The window's choice (q2_worn_bar.hpp): Quake II's own bar, Quake II's over the classic
      // status, or the game's HUD (the classic bar over Quake II's player wearing its things).
      const shooters_edge::server::Q2Server* sq =
          l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
      const ge::hud::CrosshairSettings crosshair;  // the default mark
      se::Status listen_status = cl::status_of(l, t);
      listen_status.picked_model = pickups.model, listen_status.picked_at_s = pickups.at_s;
      // Read off the other game's own files, which the lab keeps in `files` while it draws.
      if (library.empty()) std::swap(files, remix.files);
      const bool lent_hud =
          lent_screen != nullptr &&
          lent_screen->draw_listen(overlay, l.rules, files, remix, listen_status, !l.campaign_host,
                                   &crosshair, {}, t, static_cast<int>(w), static_cast<int>(h));
      if (library.empty()) std::swap(files, remix.files);
      if (lent_hud ||
          cl::draw_q2_bars(overlay, own_bar, worn_bar, l.rules, files, remix,
                           sq != nullptr ? cl::worn_status(*sq, t) : cl::status_of(l, t),
                           !l.campaign_host, &crosshair, {}, t, static_cast<int>(w),
                           static_cast<int>(h))) {
        view.shift_y = 0;  // Quake III Arena's HUD or Quake II's bar
      } else {
        se::fill_hud(hud, sq != nullptr ? cl::worn_status(*sq, t) : cl::status_of(l, t), art);
        // Drawn twice: the first places the bars, the view's shift over them raises the crosshair.
        for (int pass = 0; pass < 2; ++pass) {
          overlay.begin(static_cast<int>(w), static_cast<int>(h));
          hud.layout.draw(
              overlay, hud.layout.frame(static_cast<int>(w), static_cast<int>(h), se::hud_style()),
              se::hud_style());
          view.shift_y = se::view_over_bars(hud, static_cast<int>(h));
        }
      }
      // The corner's readouts (scr_showspeed, scr_clock; the frame rate is the window's alone).
      const ge::platform::Pacing no_rate;
      cl::draw_corners(overlay, static_cast<int>(w), static_cast<int>(h), no_rate, hud.readouts,
                       cl::corner_readings(&l));
      const shooters_edge::view::HandFrame* shown_hand = in_hand && hand.drawn ? &hand : nullptr;
      double mean_light[2] = {0, 0};
      for (int k = 0; k < 2; ++k) {
        // The flames and the bonfires' sparks run a second in, ending on the view's
        // moment.
        for (int f = 0; f < 29; ++f) {
          ge::render::FrameView run_in = view;
          run_in.time_s = view.time_s - (29 - f) / 30.0;
          cl::draw_world(*device, *world[k], run_in, fx, nullptr, 1.0 / 30, {}, out.view);
        }
        cl::draw_world(*device, *world[k], view, fx, shown_hand, 1.0 / 30, overlay, out.view);
        const ge::gpu::Image img = ge::gpu::read_now(*device, out);
        mean_light[k] = world_brightness(img);
        const std::string id = std::string(kLooks[k]) + "-" + std::to_string(v) + tag;
        lab.shot({id,
                  id,
                  "View " + std::to_string(v) + " in the " + kLooks[k] + " look" +
                      (tag.empty() ? std::string(".") : ", after the player fired.") +
                      (pointed.empty()
                           ? std::string()
                           : (teamsay.empty() ? " %t says: " : " The team hears: ") + pointed),
                  "the map from the player's eyes",
                  {{"map", lab.arg("map")}, {"views", views}}},
                 gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
                 gl::Det::measured);
        if (const int spans = static_cast<int>(lab.arg_num("spans")); spans > 0)
          shooters_edge::labs::time_view(lab, *device, *world[k], out, view, fx, shown_hand, spans,
                                         id);
        // THE FILM (--film=<frames>): the enhanced look run on from the view's moment, a thirtieth
        // of a second a frame, kept as an animated GIF (the flames, the sparks, the water moving).
        // With `--hand`, the weapon in hand is stepped through the film at rest (its breath), from
        // `--exertion` (0..1: how hard the body has just worked, as after a run; else as it is).
        const int film = k == 1 ? static_cast<int>(lab.arg_num("film")) : 0;
        std::vector<gl::Picture> frames;
        const double step = lab.arg_num("film-step");
        if (film > 0 && in_hand && !lab.arg("exertion").empty())
          held.hand.place.exertion = ge::core::clamp(lab.arg_num("exertion"), 0.0, 1.0);
        double film_t = t;
        for (int f = 1; f <= film; ++f) {
          ge::render::FrameView on = view;
          on.time_s = view.time_s + f * step;
          const shooters_edge::view::HandFrame* film_hand = nullptr;
          if (in_hand) {
            film_t += step;
            cl::watch_hook(held.hook, fx_state, film_t);
            hand = cl::step_held(l, shown, held, view_settings, weapons, film_t, step);
            lend(on);
            film_hand = hand.drawn ? &hand : nullptr;
          }
          cl::draw_world(*device, *world[k], on, fx, film_hand, step,
                         in_hand ? overlay : ge::ui::DrawList{}, out.view);
          const ge::gpu::Image fi = ge::gpu::read_now(*device, out);
          frames.push_back(gl::shrink(
              gl::Picture{static_cast<int>(fi.width), static_cast<int>(fi.height), fi.rgba}, 640));
        }
        if (!frames.empty())
          lab.attach(
              "film-" + std::to_string(v) + tag + ".gif",
              gl::encode_gif_frames(frames, std::max(2, static_cast<int>(std::lround(step * 100)))),
              gl::Det::measured);
      }
      check_light_match(lab, v, tag, mean_light);
    };
    shoot("");
    // `--fire=<frames>`: then the player holds attack that long where he stands (the view's
    // aim), the world runs on, and the views are drawn again (`-fired`).
    if (const int fire = static_cast<int>(lab.arg_num("fire")); fire > 0) {
      const auto alive = [&] {
        int n = 0;
        for (int e = 1; e < l.server->sv.num_edicts; e++)
          n += l.server->sv.edicts[static_cast<size_t>(e)].free ? 0 : 1;
        return n;
      };
      const int alive_before = alive();
      const int fire_film = static_cast<int>(lab.arg_num("fire-film"));
      // The film's side: a weapon lent by another game draws its own hits in the classic look
      // alone.
      const size_t film_side = lab.arg("film-look") == "classic" ? 0 : 1;
      std::vector<gl::Picture> shot_film;
      std::vector<std::string> shot_names;
      size_t cases_most = 0;  // the most spent cases out at once during the film (anyone's)
      // The film's hand throws its spent cases as the window's does (r_shells, the enhanced look).
      cl::HeldFire held_fire;
      if (fire_film > 0 && in_hand && (held.hand.at_eye || !own_held.models.empty())) {
        std::string fire_error;
        if (!own_held.models.empty())
          held_fire = own_held.fire;
        else if (!cl::load_worn_fire(held_fire, &fire_error, weapon_names))
          lab.note("no muzzle fire in the shot's film: " + fire_error);
      }
      sh::MoveCmd cmd;
      cmd.msec = 13;
      cmd.angles = {p.pitch, p.yaw, 0};
      // `--swim=vx,vy,vz` (units/s): the player carried at that speed from the view's place through
      // the film (a swimmer's wake, a wader's ripples), the aim held.
      float swim[3] = {0, 0, 0};
      ge::render::FrameView watch_view;
      std::sscanf(lab.arg("swim").c_str(), "%f,%f,%f", &swim[0], &swim[1], &swim[2]);
      double film_ms = 0;
      int film_frames = 0;
      for (int i = 0; i < std::max(fire + 40, fire_film); i++) {
        if (p.moved) {
          const float s = float(i) * 0.013f;
          player.origin = {p.at[0] + swim[0] * s, p.at[1] + swim[1] * s, p.at[2] + swim[2] * s};
        }
        player.velocity = {swim[0], swim[1], swim[2]};              // he runs as he is carried
        cmd.buttons = i < fire && lab.arg("swim").empty() ? 1 : 0;  // a runner holds his fire
        cl::listen_frame(l, cmd);
        t += 0.013;
        cl::frame_view(l, shown, 1, t, 0.013);
        if (fire_film > 0) {
          // The film's look's switches, and its models: whose flash throws a case (a soldier's
          // gun, another player's shotgun) is read off the drawn model's kind.
          fx_state.on = cl::fx_switches(looks[film_side]);
          fx_state.models = &cl::world_models(*world[film_side]);
        }
        cl::step_fx(l, shown, fx_state, t, 0.013, fx);
        cl::watch_hook(held.hook, fx_state, t);
        if (warp || in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
        lend(cl::frame_view(l, shown, 0, t, 0));
        cl::watch_pickups(pickups, fx.models, l.server->models, cl::player_state(l).origin, t);
        cl::own_shots_muzzle(fx_state.own_shots, in_hand && hand.drawn, hand.muzzle_at);
        cl::own_shots_barrels(fx_state.own_shots, hand.pair ? hand.barrels_at : nullptr);
        if (fire_film > 0 && in_hand) {  // the hand's lit flash, fire and cases, as the game's
          cl::hand_fx(fx_state, held_fire, hand, looks[film_side].muzzle_flash == 1, t, t, fx);
        }
        if (fire_film > 0) cases_most = std::max(cases_most, fx_state.cases.about.size());
        // --fire-film: the shot in the enhanced look (or --film-look's), a frame every other host
        // frame (1/38 s): the flash, the kick, a spent case thrown out and landing. The odd ones
        // are kept: the muzzle's fire lives a frame or two and has no size yet on the shot's own.
        // Every host frame is drawn, kept or not: a hit is in its own frame alone, and the drawer
        // must be shown it to leave its mark.
        if (i < fire_film) {
          ge::render::FrameView on = cl::frame_view(l, shown, 0, t, 0);
          on.shift_y = 0;
          // `--watch=<units>`: the camera held where the film's first frame stood, raised this
          // far, so the player is seen moving off from it (the wake behind a swimmer).
          if (!lab.arg("watch").empty()) {
            if (shot_film.empty()) {
              watch_view = on;
              watch_view.eye[1] += lab.arg_num("watch") * 0.025;
            }
            const double time_s = on.time_s;
            on = watch_view;
            on.time_s = time_s;
            if (fx.has_self) {  // seen from outside: his body is drawn
              fx.models.push_back(fx.self);
              fx.has_self = false;
            }
          }
          const auto drawn_from = std::chrono::steady_clock::now();
          cl::draw_world(*device, *world[film_side], on, fx,
                         in_hand && hand.drawn ? &hand : nullptr, 0.013, {}, out.view);
          if (i % 2 == 1) {
            const ge::gpu::Image fi = ge::gpu::read_now(*device, out);
            // The frame's cost, drawn and read back, over the film's second half (its wakes grown).
            if (i >= fire_film / 2) {
              film_ms += std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - drawn_from)
                             .count();
              ++film_frames;
            }
            const gl::Picture whole{static_cast<int>(fi.width), static_cast<int>(fi.height),
                                    fi.rgba};
            if (lab.arg_num("fire-frames") != 0) {
              const std::string n = std::to_string(1000 + shot_film.size()).substr(1);
              lab.attach("shot-" + std::to_string(v) + "-" + n + ".png", gl::encode_png(whole),
                         gl::Det::measured);
            }
            shot_film.push_back(gl::shrink(whole, static_cast<int>(lab.arg_num("film-width"))));
            shot_names.push_back(ge::core::num::to_fixed(i * 0.013, 2) + " S");
          }
        }
        // --fire-after frames on (the default: the smoke settled, the gibs down).
        if (i == fire + static_cast<int>(lab.arg_num("fire-after"))) shoot("-fired");
      }
      if (fire_film > 0)
        lab.metric("fire.cases_most_" + std::to_string(v), static_cast<double>(cases_most), "count",
                   gl::Det::measured);
      if (film_frames > 0)
        lab.metric("fire.film_frame_ms_" + std::to_string(v), film_ms / film_frames, "ms",
                   gl::Det::measured);
      if (!shot_film.empty()) {
        std::vector<gl::Picture> picks;
        std::vector<std::string> pick_names;
        const size_t every = std::max<size_t>(1, (shot_film.size() + 7) / 8);
        for (size_t f = 0; f < shot_film.size() && picks.size() < 8; f += every) {
          picks.push_back(shot_film[f]);
          pick_names.push_back(shot_names[f]);
        }
        lab.shot(
            {"shot-film-" + std::to_string(v),
             "THE SHOT FROM VIEW " + std::to_string(v),
             "The player holds attack " + std::to_string(fire) +
                 (film_side == 0 ? " frames in the classic look" : " frames in the enhanced look") +
                 ", a frame every other host frame from the "
                 "first: the flash, the kick and, from a gun that throws them, its spent "
                 "cases out of the breech to the right, falling and lying on the floor.",
             "a case leaves the gun's right side as it fires, falls and comes to rest "
             "on the floor; none from a gun that throws none",
             {{"map", lab.arg("map")}, {"weapon", lab.arg("weapon")}}},
            es::sheet_of(picks, pick_names, 4), gl::Det::measured);
        lab.attach("shot-film-" + std::to_string(v) + ".gif", gl::encode_gif_frames(shot_film, 3),
                   gl::Det::measured);
      }
      lab.metric("fire.entities_delta_" + std::to_string(v), alive() - alive_before, "",
                 gl::Det::measured);
    }
    if (!warp) continue;
    // Another player at --warp arriving, then leaving, from this view.
    namespace sl = shooters_edge::labs;
    std::vector<uint8_t> palette_store;  // the original's specks in the pack's own colours
    sl::WarpTake take;
    take.palette = cl::find_file(files, "gfx/palette.lmp", palette_store);
    take.figure.entity = 2;  // a client's slot the local player is not
    take.figure.modelindex = player.modelindex;
    if (const shooters_edge::server::Q2Server* q2 =
            l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
        q2 != nullptr)  // the players' own model stands last in its list
      take.figure.modelindex = static_cast<int>(q2->models.size()) - 1;
    take.figure.origin = {warp_at[0], warp_at[1], warp_at[2]};
    take.figure.angles = {0, warp_at[3], 0};
    take.figure.top = 4;
    take.figure.bottom = 12;
    for (int k = 0; k < 2; ++k) {
      // The enhanced dust, and the original beside it (the classic side: r_warps off).
      sl::WarpFilm film;
      take.enhanced = k == 1;
      take.arriving = true;
      take.teleport = !lab.arg("warp-teleport").empty();
      take.moments = {0.1, 0.25, 0.4, 0.6};
      if (take.teleport) take.moments = {0.1, 0.3, 0.5, 0.7, 0.9};
      take.film_width = k == 1 ? 640 : 0;
      take.seed = 21;
      // Out of a teleporter: nothing in hand in front of him.
      const auto* before_him = k == 1 && !take.teleport ? &hand : nullptr;
      sl::film_warp(*device, *world[k], out, view, fx, before_him, take, film);
      take.arriving = false;
      take.moments = {0.15, 0.35, 0.55, 0.8};
      take.seed = 22;
      sl::film_warp(*device, *world[k], out, view, fx, before_him, take, film);
      if (k == 1)
        lab.attach("warp-" + std::to_string(v) + ".gif", gl::encode_gif_frames(film.frames, 3),
                   gl::Det::measured);
      lab.shot({std::string(k == 1 ? "warp-" : "warp-original-") + std::to_string(v),
                k == 1 ? "another player warping, enhanced" : "another player warping, original",
                k == 1 ? "Top, a player arriving at --warp (a spawn, a teleport's far end): ash "
                         "blown in, landing where his body appears, face and head first. Bottom, "
                         "leaving (a teleport's near end): crumbling from his back into ash the "
                         "wind takes."
                       : "The same with r_warps off, in the classic look: the teleport's fog at "
                         "his feet, the figure there at once, then gone at once.",
                k == 1 ? "the figure assembling out of grey flakes, then eaten away into ash"
                       : "the fog's column of light round a whole figure; then the fog alone",
                {{"map", lab.arg("map")}, {"warp", lab.arg("warp")}}},
               es::sheet_of(film.pics, film.names, take.teleport ? 5 : 4), gl::Det::measured);
    }
    // His own arrival through his eyes: the view's edges touched, the weapon whole.
    sl::WarpTake own;
    own.figure.entity = 1;
    own.figure.origin = player.origin;
    own.figure.angles = {0, p.yaw, 0};
    own.first_person = true;
    own.teleport = take.teleport;
    own.palette = take.palette;
    own.moments = {0.03, 0.1, 0.2, 0.3, 0.5};
    own.seed = 23;
    own.film_width = 640;
    sl::WarpFilm eyes;
    sl::film_warp(*device, *world[1], out, view, fx, &hand, own, eyes);
    // A beat of the view as it stands after, so the film reads as an arrival into a place.
    for (int i = 0; i < 9; ++i) eyes.frames.push_back(eyes.frames.back());
    lab.shot({"warp-eyes-" + std::to_string(v),
              "his own arrival through his eyes, enhanced",
              "The local player spawning or coming out of a teleporter here: the view's edges "
              "streaked toward the middle and tinted in the pack's teleport colour (r_arrival), a "
              "clear disc holding the middle from the first frame and growing past the corners; "
              "no flash, no pull, no ash, the weapon whole in his hands.",
              "the middle as it is throughout; the edges tinted at first; whole by 0.3 s",
              {{"map", lab.arg("map")}, {"cvars", lab.arg("cvars")}}},
             es::sheet_of(eyes.pics, eyes.names, 4), gl::Det::measured);
    lab.attach("warp-eyes-" + std::to_string(v) + ".gif", gl::encode_gif_frames(eyes.frames, 3),
               gl::Det::measured);
  }
  if (swings > 0)
    film_swings(lab, *device, *world[1], out, l, shown, fx_state, fx, held, view_settings, weapons,
                t, swings);
  if (death)
    film_death(lab, *device, *world[1], out, l, shown, fx_state, fx, held, view_settings, weapons,
               t);
  if (change)
    film_switch(lab, *device, *world[1], out, l, shown, fx_state, fx, held, view_settings, weapons,
                t);
}

}  // namespace shooters_edge::labs::client_lab
