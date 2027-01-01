// The web viewer's play mode (play.hpp): the listen server in the page, the canvas's keys and
// mouse its commands, the window's frame drawn on the canvas.
//
// ge:summary The web viewer's play mode defined: the match, the bots, the controls, the frame
// ge:keywords web play play-in-browser listen_advance take_play_input hud scores
// ge:skill net shooter
#include "shooters_edge/web/play.hpp"

#include <emscripten.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bot/squad/page_bots.hpp"
#include "bot/squad/squad_games.hpp"
#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "input/state.hpp"
#include "platform/window.hpp"
#include "render/moon.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/hud/page_letters.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/listen/lobby_console.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/page_look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/client/window/touch_play.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/hud/lobby_page.hpp"
#include "shooters_edge/menu/lobby_screen.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/web/finer_look.hpp"
#include "shooters_edge/web/page_panel.hpp"
#include "shooters_edge/web/page_size.hpp"
#include "ui/draw.hpp"
#include "web/browser.hpp"
#include "web/page_audio.hpp"

namespace shooters_edge::web {

namespace {

namespace cl = client;
namespace se = hud;

// The keys the default moves leave out (USB HID usages, as the page reports them).
constexpr uint16_t kEnter = 40, kTab = 43, kF1 = 58, kF2 = 59, kF4 = 61, kF5 = 62, kF6 = 63,
                   kRight = 79, kLeft = 80, kDown = 81, kUp = 82;

int fail(const std::string& line, const std::string& detail = "") {
  if (!detail.empty()) std::fprintf(stderr, "shooters_edge_viewer: %s\n", detail.c_str());
  ge::web::say(line);
  return 1;
}

// A match with no warmup has nothing to be ready for: the page's button (engine/hub's play_buttons)
// is taken away.
void hide_ready() {
  emscripten_run_script("var r=document.getElementById('ready');if(r)r.hidden=true;");
}

}  // namespace

int play_in_page(const ge::web::ViewerArgs& args, const cl::SearchPath& files,
                 ge::web::FileStore& kept, const char* canvas_id) {
  std::string error;
  // The hub's game (--game), else the build's own.
  const net::NetModule* module =
      args.game.empty() ? net::home_net_module() : net::net_module(args.game);
  if (module == nullptr || module->listen.options == nullptr)
    return fail("This game is not played in a page yet. Play it in the game below.",
                "no listen server for --game=" + args.game);
  ge::web::say("Starting the game...");
  ge::quakec::Progs progs;
  if (!cl::baseline_progs(progs, error))
    return fail("The game did not start here. Play it in the game below.", error);
  ge::web::say("Loading " + args.play + "...");
  std::unique_ptr<cl::LoadedMap> first = cl::load_named_map(files, args.play, error);
  if (!first)
    return fail("This hub does not have the map " + args.play + ", so it cannot be played here.",
                error);

  // In the page, which cannot start a program beside itself. Before the match: a closing match
  // still sends on the bots' network.
  net::PageBots bots;
  cl::Listen l;
  cl::ListenOptions opt = net::game_listen_options(module->id);
  opt.files = &files;
  opt.lobby = module->listen.seats_host;  // else he plays at once, bots coming at any time
  opt.lobby_settings.min_players = 1;
  opt.lobby_settings.countdown_s = 3;
  opt.lobby_settings.warm_on_join = true;
  net::page_bots_open(bots, net::squad_game(module->id), files, opt);
  if (!cl::listen_start(l, progs, std::move(first), opt, error))
    return fail("The game did not start on " + args.play + ". Play it in the game below.", error);
  // The game heard on the page (web/page_audio.hpp), as the window hears its own game.
  ge::audio::Synth synth;
  cl::ListenHearing heard(synth);
  ge::web::audio_open();
  // The warmup, where there is one, runs until the player is ready (the page's button, or F1): bots
  // come in it.
  if (opt.lobby)
    cl::listen_lobby(l, "warmup");
  else
    hide_ready();
  const auto add_bot = [&](const std::string& skill) {
    std::string why;
    if (!net::page_bots_add(bots, l, skill, why)) l.prints.push_back(why + "\n");
  };
  for (int i = 0; i < args.bots; i++) add_bot("");

  ge::web::say("Starting the picture...");
  std::unique_ptr<ge::gpu::Device> device = ge::gpu::create_device();
  if (!device) return fail("This browser cannot draw the game. Play it in the game below.");
  ge::platform::NativeWindow canvas;
  canvas.kind = ge::platform::NativeWindow::Kind::canvas;
  canvas.canvas = canvas_id;
  ge::gpu::Surface surface;
  if (!surface.create(*device, canvas))
    return fail("This browser cannot draw the game. Play it in the game below.");
  uint32_t w = 0, h = 0;
  ge::web::canvas_size(canvas_id, w, h);
  if (w == 0 || h == 0) return fail("The picture has no room on this page.");
  surface.configure(*device, w, h);

  const cl::GameAdapter& game = cl::adapter_of(module->id);
  std::vector<ge::viewmodel::HeldModel> weapons;
  // The packs' own held weapons (a classic game is played with its own things alone).
  bool at_eye = game.held_weapons(game, files, weapons, error);
  if (!at_eye)
    std::fprintf(stderr, "shooters_edge_viewer: no weapon is drawn: %s\n", error.c_str());
  se::Hud hud = se::make_hud();
  view::ViewSettings view_settings;
  cl::PageSettings set(hud);
  set.words({"ready", "break", "toggleready", "team", "start"},
            [&](const std::string& line) { cl::listen_lobby(l, line); });
  set.words({"addbot"}, [&](const std::string& line) {
    add_bot(line.size() > 7 ? line.substr(7) : std::string());
  });
  set.run(ge::web::page_config());
  cl::PageLook look(page_look());  // the page's picture, or classic graphics
  look.step(set, hud, view_settings);
  FinerLook finer(args, kept);  // what the hub upscaled of these packs
  finer.plain(look.classic());
  finer.first();
  const auto read_pictures = [&] {
    cl::ClassicPictures p = cl::load_classic_pictures(
        files, !look.classic() && cl::page_letters(files, game), {}, &game);
    p.hud.finish();
    return p;
  };
  cl::ClassicPictures pictures = read_pictures();
  se::HudArt free_art = se::free_art();
  free_art.finish();
  const se::HudArt& art = pictures.hud.bar.empty() ? free_art : pictures.hud;
  menu::BoardView board;
  // A game that draws its own bar and screens (Quake II's).
  const cl::GameScreens screens = cl::make_game_screens({.files = &files});
  for (const auto& screen : screens) screen->pictures(pictures);
  const cl::RemixFiles unmixed;  // the game's own things alone

  cl::FxState fx_state;
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> pal = cl::find_file(files, "gfx/palette.lmp", store);
    fx_state.palette.assign(pal.begin(), pal.end());
  }
  ge::particles::Book book;
  {
    std::vector<std::string> faults;
    cl::load_effects(files, book, faults);
  }
  set.faders(synth);
  const cl::ControlSettings& controls = set.controls;
  ge::input::InputState in;
  // A phone's or a tablet's screen (touch_play.hpp), laid out for the canvas.
  cl::TouchPlay touch = cl::touch_play(static_cast<float>(w) / static_cast<float>(std::max(h, 1u)));
  cl::ViewState shown;
  cl::HeldState held;
  held.hand.at_eye = at_eye;
  cl::FxFrame fx;
  cl::WorldDrawPtr world, night;  // the map's, and the main menu's night behind the lobby
  const cl::LoadedMap* drawn = nullptr;
  size_t world_models = 0;
  bool ready = false;  // what the page's button was last told
  ge::web::show_ready(ready);
  int told = -1;  // the status line's last word on the pointer: 1 locked, 0 not

  PagePanel panel;  // the log and the scores beside the picture
  double t = 0;
  double last_ms = ge::web::next_frame();
  for (uint64_t frame = 0;; frame++) {
    const double now_ms = ge::web::next_frame();
    ge::render::fetch_moon_face();  // the moon's face, the first night it is up
    const double dt = std::min((now_ms - last_ms) / 1000.0, cl::kMostPlayStep);
    last_ms = now_ms;
    t += dt;
    if (follow_page_size(canvas_id, *device, surface, w, h, {world.get(), night.get()})) {
      const bool seen = touch.seen;
      touch = cl::touch_play(static_cast<float>(w) / static_cast<float>(std::max(h, 1u)));
      touch.seen = seen;
    }
    const int iw = static_cast<int>(w), ih = static_cast<int>(h);

    // A map the server asks for: the page has one map's files, so another plays this one again.
    if (!l.pending_map.empty()) {
      std::string name = l.pending_map;
      l.pending_map.clear();
      std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(files, name, error);
      if (!next) next = cl::load_named_map(files, args.play, error);
      if (!next || !cl::listen_change(l, std::move(next), error))
        return fail("The next map did not start. Reload the page to play again.", error);
      shown = {};
      fx_state.models = nullptr;
      held = {};
      held.hand.at_eye = at_eye;
    }

    for (const std::string& line : ge::web::page_commands()) set.run(line);
    const bool learning = net::page_bots_learning(bots);
    if (learning && told != 2) {  // seconds with nothing else running: said first
      told = 2;
      ge::web::say("The bots are learning the map...");
      ge::web::next_frame();
    }
    if (net::BotTeam* b = bots.team.get())  // the bots' own words, for the browser's console
      for (; b->log_read < b->log.size(); b->log_read++)
        std::printf("%s\n", b->log[b->log_read].c_str());
    set.faders(synth);
    if (const ge::server::Lobby* seats = cl::listen_seats(l);
        ready != (seats != nullptr && seats->seats[0].ready))
      ge::web::show_ready(ready = !ready);
    const bool locked = ge::web::take_play_input(canvas_id, in);
    if (!locked) in.mouse.dx = in.mouse.dy = 0;
    in.mouse.dx *= cl::kPageCounts;
    in.mouse.dy *= cl::kPageCounts;
    if (!learning &&
        told != (locked || touch.seen ? 1 : 0)) {  // a thumb on the screen needs no click
      told = locked || touch.seen ? 1 : 0;
      ge::web::say(told != 0 ? "" : "Click the picture to play. Escape lets the mouse go.");
    }
    // The lobby's keys: F1 ready or break, F2 the other team, F4 the warmup or the lobby's screen;
    // on the screen F5 and F6 a bot more or less, ENTER the start. TAB puts the scores up and away
    // where the rules draw them (Quake II's own `score`); the others' are held (draw_scores).
    const auto tap = [&](uint16_t k) { return ge::input::key_pressed(in, k); };
    if (cl::listen_own_screens(l) && tap(kTab)) cl::listen_command(l, "score");
    cl::lobby_keys(l, {.f1 = tap(kF1),
                       .f2 = tap(kF2),
                       .f4 = tap(kF4),
                       .f5 = tap(kF5),
                       .f6 = tap(kF6),
                       .enter = tap(kEnter)});
    // The lobby's own screen over the main menu's night while the player is off the map.
    if (cl::on_lobby_screen(l)) {
      net::page_bots_advance(bots, l, dt, {});
      if (!night) {
        night = cl::make_title_world(*device, w, h, surface.format(), look.picture, error);
        if (!night)
          return fail("This browser cannot draw the game. Play it in the game below.", error);
      }
      ge::ui::DrawList page;
      page.begin(iw, ih);
      se::draw_lobby_page(page, cl::listen_lobby_view(l), iw, ih);
      const wgpu::TextureView target = surface.acquire(*device);
      if (!target) continue;
      cl::draw_world(*device, *night, cl::title_view(t), {}, nullptr, dt, page, target);
      surface.present();
      continue;
    }
    cl::Moves moves = cl::key_moves(in);
    moves.left = ge::input::key_held(in, kLeft);
    moves.right = ge::input::key_held(in, kRight);
    moves.forward = moves.forward || ge::input::key_held(in, kUp);
    moves.back = moves.back || ge::input::key_held(in, kDown);
    {  // a thumb's walk and look, and the buttons (touch_play.hpp)
      float yaw = 0, pitch = 0;
      cl::touch_moves(touch, in, t, moves, yaw, pitch);
      in.mouse.dx += yaw / ge::shooter::yaw_per_count(controls);
      in.mouse.dy += pitch / ge::shooter::pitch_per_count(controls);
    }
    cl::turn_view(in, moves, controls, dt, l.view);
    const ge::shooter::MoveCmd cmd = cl::read_controls(moves, in, controls);
    if (cmd.impulse != 0) l.impulse = cmd.impulse;
    const int frames = net::page_bots_advance(bots, l, dt, cmd);
    heard.frame(l, files, static_cast<float>(dt));  // the game heard (web/page_audio.hpp)
    ge::web::audio_pump(synth, dt);
    panel.played(l);
    if (std::exchange(l.restarted, false)) {  // the match began: the warmup's leftovers go
      shown = {};
      fx_state.models = nullptr;
      held = {};
      held.hand.at_eye = at_eye;
    }

    const bool restyled = look.step(set, hud, view_settings);
    board.as_made = look.classic();
    finer.plain(look.classic());
    if (finer.step(now_ms / 1000.0) || restyled) {
      pictures = {};  // before the next are read
      pictures = read_pictures();
      for (const auto& screen : screens) screen->pictures(pictures);
      drawn = nullptr;
      fx_state.models = nullptr;
    }
    if (l.map.get() != drawn || l.server->models.size() != world_models) {
      ge::web::say("Loading " + l.map->name + "...");
      // Before the next is made: a page has no room for two.
      fx_state.models = nullptr;
      world.reset();
      world = cl::create_world_draw(*device, files, *l.map, w, h, surface.format(), look.picture,
                                    weapons, error, {l.server->models, {}, {}}, game);
      if (!world)
        return fail(
            "This browser's graphics cannot draw this game's world yet. Play it in the game "
            "below.",
            error);
      drawn = l.map.get();
      world_models = l.server->models.size();
      ge::web::say("");  // the picture is up: the page takes its loading screen away
      told = -1;
    }

    set.apply(shown);
    ge::render::FrameView view = cl::frame_view(l, shown, frames, t, dt);
    view.frame = frame;
    fx_state.models = &cl::world_models(*world);
    fx_state.book = &book;
    fx_state.on = cl::fx_switches(look.picture);
    cl::step_fx(l, shown, fx_state, t, dt, fx);
    view::HandFrame hand = cl::step_held(l, shown, held, view_settings, weapons, t, dt);
    if (hand.flashing) fx.lights.push_back(effects::muzzle_light(hand.flash.position));

    ge::ui::DrawList overlay;
    overlay.begin(iw, ih);
    const se::Status status = cl::status_of(l, t);
    const se::HudArt* worn = nullptr;
    const cl::GameScreen* own_bar =
        cl::draw_listen_bar(screens, overlay, l.rules, files, unmixed, status, true,
                            cl::shown_crosshair(hud), {}, t, iw, ih, worn);
    if (own_bar == nullptr) {
      se::fill_hud(hud, status, art);
      hud.layout.draw(overlay, hud.layout.frame(iw, ih, se::hud_style(art)), se::hud_style(art));
      view.shift_y = se::view_over_bars(hud, ih);
    }
    // The warmup's banner, away while the rules' own scores are up.
    if (cl::listen_seats(l) != nullptr && (own_bar == nullptr || !own_bar->layout_up()))
      menu::draw_lobby_in(overlay, !pictures.menu.glyphs.empty(), pictures.menu,
                          cl::listen_lobby_view(l), iw, ih, false);
    cl::draw_touch(touch, overlay, iw, ih);
    cl::draw_scores(overlay, l, pictures.menu, iw, ih, ge::input::key_held(in, kTab), false, board);

    const wgpu::TextureView target = surface.acquire(*device);
    if (!target) continue;
    cl::draw_world(*device, *world, view, fx, &hand, dt, overlay, target);
    surface.present();
  }
}

}  // namespace shooters_edge::web
