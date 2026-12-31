// LAB `se-lobby-view`: THE LOBBY IN THE WINDOW'S FRAME. The fixture halls (kits/bsp) with four
// deathmatch spots, the baseline mod as a listen server with the lobby on
// (client/listen/lobby_room.hpp), the player and two sebot clients (bot/q1/listen_beside.hpp)
// seated; the frame drawn as the window draws it at four moments: the LOBBY'S SCREEN
// (hud/lobby_page.hpp over the main menu's night, client/window/title.hpp: the player not yet on
// the map, the bots warming up), the WARMUP after F4 (the world from the player's eyes, the weapon
// in hand, the HUD, the banner of hud/lobby_panel.hpp over it), the COUNTDOWN after his `ready`,
// and the MATCH's first frame after the map restarted (no banner). The first three are drawn again
// in the CLASSIC LOOK (menu/lobby_screen.hpp): in the fixture's menu pictures (`classic-*`) and,
// given `--pack`, in the player's own pack's (`pack-*`, never committed or published beyond a
// private page). The lobby's counts are deterministic metrics; the pictures are measured (each
// adapter rasterises its own way).
//
// ge:summary Lab: the lobby drawn in the window's frame: warmup, countdown, the match's start
// ge:keywords lab se-lobby-view lobby warmup countdown panel frame hud listen-server halls
// ge:skill shooter render labs
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "bot/q1/listen_beside.hpp"
#include "bsp/write.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/enhance/source.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/hud/lobby_page.hpp"
#include "shooters_edge/hud/lobby_panel.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/lobby_screen.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace ls = ge::lab::liquid_scene;
namespace sm = shooters_edge::menu;

ge::bsp::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  ge::bsp::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The halls with four deathmatch spots (the hall twice, the side room, the vault) and a rocket
// launcher under the first, in a pack.
bool halls_pack(std::vector<uint8_t>& out, std::vector<uint8_t>& bsp, std::string& error) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  for (const char* at : {"128 192 40", "400 96 40", "700 256 40", "544 700 40"})
    f.entities.push_back(
        entity({{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "128 192 0"}}));
  if (!ge::bsp::write_bsp(f, ge::bsp::Family::v29, &bsp, &error)) return false;
  return ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &out, &error);
}

void run(gl::Lab& lab) {
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  std::string error;
  cl::SearchPath files;
  std::vector<uint8_t> pak, bsp;
  ge::quakec::Progs progs;
  if (!halls_pack(pak, bsp, error) || !cl::add_archive(files, "pak0.pak", std::move(pak), error) ||
      !cl::baseline_progs(progs, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  // The classic looks: the fixture's menu pictures always, the player's pack's when named.
  struct Look {
    std::string name;
    sm::ClassicArt art;
  };
  std::vector<Look> looks;
  {
    const auto fixture = sm::q1_menu_fixture_files();
    Look f{"classic", {}};
    const sm::FindFile find = [&fixture](std::string_view p,
                                         std::vector<uint8_t>&) -> std::span<const uint8_t> {
      const auto it = fixture.find(p);
      return it == fixture.end() ? std::span<const uint8_t>{}
                                 : std::span<const uint8_t>(it->second);
    };
    if (!sm::load_q1_menu_art(find, &f.art, &error)) {
      lab.fail("the fixture's menu pictures did not load: " + error,
               "check q1_menu_fixture_files in games/shooters_edge/games/q1/menu/q1_menu_art.cpp. "
               "Skill: ui.");
      return;
    }
    looks.push_back(std::move(f));
  }
  ge::enhance::Source src;
  ge::vfs::Pak src_dir;
  if (!lab.arg("pack").empty()) {
    Look p{"pack", {}};
    const sm::FindFile find = [&](std::string_view path,
                                  std::vector<uint8_t>&) -> std::span<const uint8_t> {
      const ge::vfs::PakEntry* e = ge::vfs::pak_find(src_dir, path);
      return e ? ge::vfs::pak_file(src.pack, *e) : std::span<const uint8_t>{};
    };
    if (!ge::enhance::open_source(lab.arg("pack"), &src, &error) ||
        !ge::vfs::read_pak(src.pack, &src_dir, &error) ||
        !sm::load_q1_menu_art(find, &p.art, &error))
      lab.fail("the pack's menu pictures did not load: " + error,
               "give --pack the release zip, an installed folder or its pak0.pak. Skill: ui.");
    else
      looks.push_back(std::move(p));
  }

  namespace sn = shooters_edge::net;
  sn::ListenBeside b;  // two sebot clients join the window's match, reading these halls
  cl::Listen l;
  cl::ListenOptions opt = sn::listen_options();
  opt.lobby = true;
  opt.lobby_settings.countdown_s = 3;
  std::unique_ptr<cl::LoadedMap> map;
  if (sn::listen_beside_open(b, opt, error)) {
    b.bsp = bsp;
    map = cl::load_named_map(files, "halls", error);
  }
  if (!map || !cl::listen_start(l, progs, std::move(map), opt, error)) {
    lab.fail(error, "The fixture map should load under the baseline mod. Skill: shooter.");
    return;
  }
  if (!sn::listen_beside_bots(b, 2, true, error, {"average", "expert"}) ||
      !sn::listen_beside_wait(b, l)) {
    lab.fail("the sebot clients did not join: " + error,
             "next: run tests/shooters_edge_lobby_test.cpp. Skill: bots.");
    return;
  }

  auto device = ge::gpu::create_device({.label = "se-lobby-view", .validation = 1});
  if (!device && ls::gpu_required())
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  const shooters_edge::look::Picture look;
  std::vector<ge::viewmodel::HeldModel> weapons;
  if (!shooters_edge::view::load_weapon_models(lab.arg("models"), weapons, &error))
    lab.note("no weapon is drawn: " + error);
  cl::WorldDrawPtr world, night;  // the map's, and the main menu's night behind the lobby
  ge::gpu::Target out;
  if (device) {
    world = cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                                  look, weapons, error);
    if (!world) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
    night = cl::make_title_world(*device, w, h, wgpu::TextureFormat::RGBA8Unorm, look, error);
    if (!night) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
    out = ge::gpu::create_target(*device, "se-lobby-view.final", w, h);
  } else {
    lab.note("No GPU adapter on this machine: no pictures.");
  }

  se::Hud hud = se::make_hud();
  se::HudArt art = se::free_art();
  art.finish();
  cl::ViewState shown;
  cl::FxState fx_state;
  cl::FxFrame fx;
  cl::HeldState held;
  const shooters_edge::view::ViewSettings view_settings;
  shooters_edge::view::HandFrame hand;
  constexpr double kTic = 0.013;
  double t = 0;
  const auto play = [&](int frames, sh::MoveCmd cmd) {
    for (int i = 0; i < frames; i++) {
      sn::listen_beside_frame(b, l, cmd);
      if (l.restarted) {  // the match: what the window keeps of the old server goes
        l.restarted = false;
        shown = {};
        fx_state = {};
        held = {};
      }
      t += kTic;
      cl::frame_view(l, shown, 1, t, kTic);
      cl::step_fx(l, shown, fx_state, t, kTic, fx);
      hand = cl::step_held(l, shown, held, view_settings, weapons, t, kTic);
    }
  };
  // The frame at this moment: the modern panel as `id`, then each classic look as `<look>-<id>`
  // when `classic`.
  const auto picture = [&](const std::string& id, const std::string& title,
                           const std::string& caption, const std::string& look_for, bool classic) {
    const bool page = cl::on_lobby_screen(l);
    ge::render::FrameView view = page ? cl::title_view(t) : cl::frame_view(l, shown, 0, t, 0);
    if (!page) cl::step_fx(l, shown, fx_state, t, 0, fx);
    const se::LobbyView lv = cl::listen_lobby_view(l);
    std::vector<const Look*> sets = {nullptr};
    if (classic)
      for (const Look& k : looks) sets.push_back(&k);
    for (const Look* k : sets) {
      const std::string shot_id = k ? k->name + "-" + id : id;
      if (!device) {
        ls::placeholders(lab, {shot_id.c_str()});
        continue;
      }
      ge::ui::DrawList overlay;
      overlay.begin(static_cast<int>(w), static_cast<int>(h));
      const int iw = static_cast<int>(w), ih = static_cast<int>(h);
      if (page) {  // the lobby's own screen over the main menu's night, as the window draws it
        if (k)
          sm::draw_lobby_page_classic(overlay, k->art, lv, iw, ih);
        else
          se::draw_lobby_page(overlay, lv, iw, ih);
        cl::draw_world(*device, *night, view, {}, nullptr, 0, overlay, out.view);
      } else {
        se::fill_hud(hud, cl::status_of(l, t), art);
        hud.layout.draw(overlay, hud.layout.frame(iw, ih, se::hud_style()), se::hud_style());
        if (k)
          sm::draw_lobby_classic(overlay, k->art, lv, iw, ih);
        else
          se::draw_lobby(overlay, lv, iw, ih);
        cl::draw_world(*device, *world, view, fx, &hand, 0, overlay, out.view);
      }
      const ge::gpu::Image img = ge::gpu::read_now(*device, out);
      const std::string t2 = k ? title + " (" +
                                     (k->name == "pack" ? "the pack's" : "the fixture's") +
                                     " menu pictures)"
                               : title;
      const std::string c2 =
          k ? "The same moment in the classic look: the menu pictures' text boxes, the glyph "
              "sheet's two sets" +
                  std::string(page ? ". " : ", the count in the big figures. ") + caption
            : caption;
      lab.shot({shot_id, t2, c2, look_for, {{"map", "halls"}, {"size", lab.arg("size")}}},
               gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
               gl::Det::measured);
    }
  };

  play(120, {});  // the bots spawn and roam the warmup; the player is on the lobby's screen
  picture("lobby", "THE LOBBY'S SCREEN",
          "The match's map has opened and the player is on the lobby's own screen, over the main "
          "menu's night: the two bots are already in the warmup (IN WARMUP, ready), the player IN "
          "LOBBY and not ready; the keys run along the foot, F4 (join the warmup) lit.",
          "the night and the moon behind, both teams' rows readable, the keys inside the frame",
          true);
  cl::listen_lobby(l, "warmup");  // F4
  play(80, {});                   // the spawn, the fall onto the launcher
  l.impulse = 7;
  sh::MoveCmd walk;
  walk.forward = 300;
  play(60, walk);
  picture("warmup", "THE WARMUP IN THE HALL",
          "After F4 the player is in the warmup: free in the fixture hall with the launcher he "
          "picked up, the HUD along the bottom, and of the lobby only the banner: WARMUP, 2 of 3 "
          "ready (the bots), F1 and F4.",
          "the banner at the top centre and nothing else of the lobby, the world lit behind", true);
  cl::listen_lobby(l, "ready");
  play(80, {});
  picture("countdown", "THE COUNTDOWN",
          "After `ready` (F1): everyone is ready and the countdown's seconds stand large in the "
          "upper half under the banner.",
          "the count readable over the world, the banner saying COUNTDOWN", true);
  const int countdowns = l.room->lobby.countdowns;
  play(260, {});
  picture("match", "THE MATCH'S FIRST MOMENTS",
          "The countdown ran out and the map restarted a second ago: the player respawned on the "
          "launcher's spot with the frags at zero (the bots are already fighting him), and no "
          "lobby over the game.",
          "no banner or roster; the HUD alone", false);
  lab.metric("lobby.seated", sv::lobby_seated(l.room->lobby), "count");
  lab.metric("lobby.countdowns", countdowns, "count");
  lab.metric("lobby.matches", l.room->lobby.matches, "count");
  if (l.room->lobby.matches != 1)
    lab.fail("the match did not start (" + std::to_string(l.room->lobby.matches) + " matches)",
             "Run tests/shooters_edge_lobby_test.cpp. Skill: shooter.");
  if (device)
    ls::checked(lab, static_cast<int>(device->errors.load()),
                static_cast<int>(device->pipelines_after_load));
  else
    ls::checked(lab, 0, 0);
}

const gl::LabSpec kSpec{
    "se-lobby-view",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/hud/lobby_page and lobby_panel in the window's frame (the listen "
    "server's lobby)",
    "shooter",
    "Does the lobby read in the window's frame: its own screen over the main menu's night, the "
    "warmup's banner over the game, the countdown, and nothing once the match is on?",
    {{"size", "960,540", "the frame's width and height, px"},
     {"models", "games/shooters_edge/content/models/view", "the held weapons' folder"},
     {"pack", "",
      "the player's classic pack (release zip, folder or pak0.pak) for the pack-* shots"}},
    "off",  // no smoke run: tests/shooters_edge_lobby_test.cpp holds what it checks
    run,
};
GE_LAB(kSpec);

}  // namespace
