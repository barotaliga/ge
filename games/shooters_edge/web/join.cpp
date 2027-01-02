// The web player's join mode (join.hpp): the page's WebTransport session (or, without one, its
// WebSocket) as the client's transport, the canvas's keys and mouse its hands, each frame the
// server sent drawn as a joined game's.
//
// ge:summary The web player's join mode defined: the session, the client over it, the frame
// ge:keywords web join webtransport wt_open wt_pipe open_pipe_transport remote_start remote_step
// ge:keywords websocket-fallback ws_pipe way-in
// ge:skill net shooter
#include "shooters_edge/web/join.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "camera/first_person.hpp"
#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "input/state.hpp"
#include "net/transport.hpp"
#include "platform/window.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/borrowed_textures.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/tv/watched_player.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/page_look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/client/window/touch_play.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/web/finer_look.hpp"
#include "shooters_edge/web/page_panel.hpp"
#include "shooters_edge/web/page_size.hpp"
#include "ui/draw.hpp"
#include "vfs/pak.hpp"
#include "web/browser.hpp"
#include "web/file_list.hpp"
#include "web/page_audio.hpp"

namespace shooters_edge::web {

namespace {

namespace cl = client;
namespace gn = ge::net;

// Paints the session has to open in (about ten seconds).
constexpr int kOpenPaints = 600;
constexpr uint16_t kTab = 43, kRight = 79, kLeft = 80, kDown = 81, kUp = 82;

int fail(const std::string& line, const std::string& detail = "") {
  if (!detail.empty()) std::fprintf(stderr, "shooters_edge_viewer: %s\n", detail.c_str());
  ge::web::say(line);
  return 1;
}

// "dm4" of "maps/dm4.bsp".
std::string map_word(const std::string& map_file) {
  return map_file.size() > 9 ? map_file.substr(5, map_file.size() - 9) : std::string();
}

// The files of a map the page does not hold, asked of the hub by the map's name and mounted over
// the rest; only those the browser lacks are fetched.
bool fetch_map(const std::string& map, const std::string& game, cl::SearchPath& files,
               ge::web::FileStore& store, std::string& error) {
  const std::string said = "Loading " + map + "...";
  std::vector<uint8_t> pak;
  size_t n = 0;
  if (!ge::web::fetch_listed(ge::web::map_list_url(map, game), store, pak, n, error, said))
    return false;
  std::printf("shooters_edge_viewer: %s: %zu files fetched\n", map.c_str(), n);  // progress
  return pak.empty() || cl::add_archive(files, "map-" + map + ".pak", std::move(pak), error);
}

// A file the server sent mounted over the rest, as a pack of its own.
bool mount_file(const std::string& path, const std::vector<uint8_t>& bytes, cl::SearchPath& files) {
  std::vector<uint8_t> pak;
  std::string error;
  if (ge::vfs::write_pak({{path, bytes}}, &pak, &error) &&
      cl::add_archive(files, "server-" + path + ".pak", std::move(pak), error))
    return true;
  std::fprintf(stderr, "shooters_edge_viewer: %s: %s\n", path.c_str(), error.c_str());
  return false;
}

// A server's reason as the page shows it: its high letters as plain ones, one line, no full stop.
std::string plain_reason(const std::string& why) {
  std::string out;
  for (const char ch : why) {
    const char c = static_cast<char>(static_cast<unsigned char>(ch) & 0x7f);
    if (c >= ' ' && c < 0x7f)
      out += c;
    else if (!out.empty() && out.back() != ' ')
      out += ' ';
  }
  while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
  return out;
}

// The page's way to the forwarder: its WebTransport session, or, when the browser has none or the
// session does not open, its WebSocket (forward/websocket.hpp), each datagram one message.
struct WayIn {
  int id = -1;
  bool socket = false;
};

bool way_closed(const WayIn& w) {
  return w.socket ? ge::web::ws_state(w.id) == ge::web::WsState::closed
                  : ge::web::wt_state(w.id) == ge::web::WtState::closed;
}

std::string way_why(const WayIn& w) {
  return w.socket ? ge::web::ws_why(w.id) : ge::web::wt_why(w.id);
}

void way_close(const WayIn& w) {
  if (w.socket)
    ge::web::ws_close(w.id);
  else
    ge::web::wt_close(w.id);
}

// Waits up to kOpenPaints for the way in to open: true when it did, else `why` says what happened.
bool way_open(const WayIn& w, std::string& why) {
  for (int i = 0; i < kOpenPaints; i++) {
    const bool connecting = w.socket ? ge::web::ws_state(w.id) == ge::web::WsState::connecting
                                     : ge::web::wt_state(w.id) == ge::web::WtState::connecting;
    if (!connecting) break;
    ge::web::next_frame();
  }
  const bool open = w.socket ? ge::web::ws_state(w.id) == ge::web::WsState::open
                             : ge::web::wt_state(w.id) == ge::web::WtState::open;
  if (!open) {
    why = way_why(w);
    way_close(w);
  }
  return open;
}

// WebTransport first, then the WebSocket; false with what each said.
bool open_way_in(const ge::web::ViewerArgs& args, WayIn& way, std::string& why) {
  if (!args.join.empty()) {
    way = {ge::web::wt_open(args.join, args.cert), false};
    if (way.id < 0)
      why = "no WebTransport in this browser";
    else if (way_open(way, why))
      return true;
    else
      why = "the session to " + args.join + " did not open: " + why;
  }
  if (!args.join_ws.empty()) {
    if (!why.empty())
      std::fprintf(stderr, "shooters_edge_viewer: %s; trying the WebSocket\n", why.c_str());
    way = {ge::web::ws_open(args.join_ws), true};
    std::string ws_why;
    if (way.id >= 0 && way_open(way, ws_why)) return true;
    why += (why.empty() ? "" : "; ") + std::string("the WebSocket to ") + args.join_ws +
           (way.id < 0 ? " was refused by the browser" : " did not open: " + ws_why);
  }
  return false;
}

}  // namespace

int join_in_page(const ge::web::ViewerArgs& args, cl::SearchPath& files, ge::web::FileStore& kept,
                 const char* canvas_id) {
  std::string error;
  ge::web::say("Joining the server...");
  WayIn way;
  {
    std::string why;
    if (!open_way_in(args, way, why)) {
      if (args.join_ws.empty() && why == "no WebTransport in this browser")
        return fail("This browser cannot join a server from the page. Play it in the game below.",
                    why);
      return fail("The server did not answer. Try again in a moment, or join it in the game below.",
                  why);
    }
  }

  // The server's address is only the pipe's label: every datagram goes into the session (or the
  // socket), and the forwarder behind it knows where the server is.
  gn::Address server;
  if (!gn::parse_address(args.join_to, server)) server = gn::ipv4(0, 0, 0, 1, 27500);
  gn::Transport transport;
  if (!gn::open_pipe_transport(transport, way.socket ? ge::web::ws_pipe(way.id, server)
                                                     : ge::web::wt_pipe(way.id, server)))
    return fail("The game did not start here. Play it in the game below.", "no pipe transport");
  net::Remote remote;
  // The page's game: a viewer holds every game, and a server answers its own game's client alone.
  remote.game = [&args] { return net::net_module(args.game); };
  remote.read_file = [&files](const std::string&, const std::string& path) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> got = ge::classic::content::find_sound(files, path, store);
    return std::vector<uint8_t>(got.begin(), got.end());
  };
  net::JoinConfig cfg;
  cfg.name = "web player";
  cfg.voice = false;
  // THE FILES A SERVER ASKS ABOUT: before it lets a player in, it wants the checksum of his copy of
  // the map. So the map is here before the client answers: from the hub when the page lacks it,
  // else from the server itself, whose own version of a map also stands in for one it refuses.
  cfg.map_begins = [&args, &files, &kept](const std::string& map_file) {
    std::vector<uint8_t> held;
    std::string why;
    if (!map_file.starts_with("maps/") || !map_file.ends_with(".bsp") ||
        !cl::find_file(files, map_file, held).empty())
      return;
    const std::string map = map_word(map_file);
    if (!fetch_map(map, args.game, files, kept, why))
      std::fprintf(stderr, "shooters_edge_viewer: the hub lacks %s: %s\n", map.c_str(),
                   why.c_str());
  };
  cfg.keep_file = [&files](const std::string&, const std::string& path,
                           const std::vector<uint8_t>& bytes,
                           const ge::vfs::ArchiveOrigin*) { mount_file(path, bytes, files); };
  // A map the server plays in another version than the hub's: from the server, else from the hub,
  // which looks on the map sites for it. Kept as it came for its checksum, and drawn in the
  // textures of the hub's own copy when it is a free build, which carries none.
  std::map<std::string, std::vector<std::pair<std::string, std::vector<uint8_t>>>> versions;
  std::map<std::string, uint32_t> took;  // the version this server took of each map
  cfg.map_versions = [&versions](const std::string& map) { return versions[map]; };
  cfg.remembered = [&took](const std::string& map) {
    const auto it = took.find(map);
    return it == took.end() ? std::optional<uint32_t>() : std::optional<uint32_t>(it->second);
  };
  cfg.keep_choice = [&took](const std::string&, const std::string& map, uint32_t sum) {
    took[map] = sum;
  };
  cfg.keep_version = [&files, &versions](const std::string& map, uint32_t sum,
                                         const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> drawn = bytes;
    ge::classic::content::borrow_textures(files.vfs, map_word(map), drawn);
    mount_file(map, drawn, files);
    const std::string path = "maps/versions/" + std::to_string(sum) + ".bsp";
    versions[map].emplace_back(path, bytes);
    return path;
  };
  cfg.version_from = [&args, &files, &kept](const std::string& map, uint32_t sum) {
    const std::string named = ge::classic::content::map_version_name(map, sum);
    std::vector<uint8_t> store;
    std::string why;
    if (!fetch_map(named, args.game, files, kept, why)) {
      // No fault of the page's: the join asks the next place for it.
      std::printf("shooters_edge_viewer: the hub has no other version of %s (%s)\n", map.c_str(),
                  why.c_str());
      return store;
    }
    const std::span<const uint8_t> got = cl::find_file(files, "maps/" + named + ".bsp", store);
    return std::vector<uint8_t>(got.begin(), got.end());
  };
  cfg.fetch_looks = false;  // the players in the figure the page has
  // Quake II asks for a file at a time, ten a second at most, and its servers' levels name hundreds
  // the page has no use for: a page that asked would sit at "Joining" for most of a minute.
  cfg.fetch_content = args.game != "q2";
  cfg.fetch_map_repo = false;
  cfg.web.downloads = false;  // a page opens no connection but its hub's and the forward's
  // Every page comes from the forward's one address, so each has a number of its own.
  cfg.qport = net::start_qport(0, std::chrono::system_clock::now().time_since_epoch().count());
  net::remote_start(remote, transport, server, cfg);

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

  const cl::GameAdapter& game = cl::adapter_of(args.game);
  cl::WatchedPlayer own;  // his weapon and his status bar
  cl::PageSettings set(own.hud());
  set.words({"ready", "break", "team"}, [&](const std::string& line) {
    net::remote_lobby(remote, line);
    // What he last said: a server's own word on it differs from mod to mod.
    if (line == "ready" || line == "break") ge::web::show_ready(line == "ready");
  });
  set.run(ge::web::page_config());
  cl::PageLook look(page_look());  // the page's picture, or classic graphics
  look.step(set, own.hud(), own.held());
  FinerLook finer(args, kept);  // what the hub upscaled of these packs
  finer.plain(look.classic());
  finer.first();
  cl::FxState fx_state;
  fx_state.on = cl::fx_switches(look.picture);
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
  fx_state.book = &book;
  ge::input::InputState in;
  // A phone's or a tablet's screen (touch_play.hpp), laid out for the canvas.
  cl::TouchPlay touch = cl::touch_play(static_cast<float>(w) / static_cast<float>(std::max(h, 1u)));
  std::unique_ptr<cl::LoadedMap> map;
  cl::WorldDrawPtr world;
  size_t world_models = 0;
  bool signing = false;  // the next level's lists are coming
  cl::DemoFx demo_fx;
  own.open(files, game);
  const cl::ControlSettings& controls = set.controls;
  // The game heard on the page (web/page_audio.hpp), as the window hears a joined game.
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  ge::web::audio_open();
  cl::FxFrame fx;
  cl::FxScene scene;
  PagePanel panel;     // the log and the scores beside the picture
  std::string status;  // the status line's last words
  const auto say = [&status](const std::string& line) {
    if (line != status) ge::web::say(status = line);
  };

  double t = 0;
  double last_ms = ge::web::next_frame();
  for (uint64_t frame = 0;; frame++) {
    const double now_ms = ge::web::next_frame();
    const double dt = std::min((now_ms - last_ms) / 1000.0, cl::kMostPlayStep);
    last_ms = now_ms;
    t += dt;
    if (follow_page_size(canvas_id, *device, surface, w, h, {world.get()})) {
      const bool seen = touch.seen;
      touch = cl::touch_play(static_cast<float>(w) / static_cast<float>(std::max(h, 1u)));
      touch.seen = seen;
    }
    if (way_closed(way)) {
      const std::string why = way_why(way);
      net::remote_disconnect(remote);
      return fail("The connection to the server was lost. Reload the page to join again.", why);
    }

    for (const std::string& line : ge::web::page_commands()) set.run(line);
    set.faders(synth);
    const bool locked = ge::web::take_play_input(canvas_id, in);
    if (!locked) in.mouse.dx = in.mouse.dy = 0;
    in.mouse.dx *= cl::kPageCounts;
    in.mouse.dy *= cl::kPageCounts;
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
    net::remote_hands(remote, moves, in, controls, dt);
    std::vector<std::string> lines;
    const net::RemoteStep step = net::remote_step(remote, dt, lines);
    for (const std::string& line : lines) std::printf("%s\n", line.c_str());
    if (!remote.active) {
      way_close(way);
      const std::string why = plain_reason(remote.why);
      return fail("The server let you go" + (why.empty() ? std::string() : ": " + why) +
                  ". Reload the page to join again.");
    }

    const cl::DemoState& s = remote.demo.state;
    // Signing on again (a refused map joined in the server's version, a map change): the level's
    // lists come over several packets, and nothing is drawn of a level half told.
    if (s.models.empty()) signing = true;
    ge::web::page_following(cl::followed_name(s));  // his row lit in the scores beside it
    panel.joined(s);
    if (step == net::RemoteStep::new_level) {
      ge::web::show_ready(false);
      signing = false;
      say("Loading " + s.map + "...");
      std::vector<uint8_t> held;
      if (cl::find_file(files, "maps/" + s.map + ".bsp", held).empty() &&
          !fetch_map(s.map, args.game, files, kept, error))
        return fail("This hub does not have the map " + s.map + ", so the game cannot be shown.",
                    error);
      map = cl::load_named_map(files, s.map, error);
      if (!map)
        return fail("This hub does not have the map " + s.map + ", so the game cannot be shown.",
                    error);
      finer.map(kept.pack);
      world.reset();
      own.level(false);
      demo_fx = {};
      std::vector<uint8_t> palette = std::move(fx_state.palette);
      fx_state = {};
      fx_state.on = cl::fx_switches(look.picture);
      fx_state.palette = std::move(palette);
      fx_state.book = &book;
      net::remote_world(remote, &map->spec.models);
      hearing.level(s, files, &map->bsp.map);
    }
    if (!map || signing) {
      say("Joining the server...");
      ge::web::audio_pump(synth, dt);
      continue;
    }
    {
      std::vector<std::string> printed;
      std::string centre;
      cl::DemoHeard heard{s.started, s.stopped, s.voice, s.prints, s.centre};
      hearing.frame(s, heard, static_cast<float>(dt), printed, centre);
      ge::web::audio_pump(synth, dt);
    }
    const bool restyled = look.step(set, own.hud(), own.held());
    finer.plain(look.classic());
    if (finer.step(now_ms / 1000.0) || restyled) {
      world.reset();
      own.forget();
      own.open(files, game);
    }
    if (!world || s.models.size() != world_models) {
      // Before the next is made: a page has no room for two.
      fx_state.models = nullptr;
      world.reset();
      world = cl::create_world_draw(*device, files, *map, w, h, surface.format(), look.picture,
                                    own.weapons(), error, {s.models, {}, cl::demo_vweps(s)}, game);
      if (!world)
        return fail(
            "This browser's graphics cannot draw this game's world yet. Play it in the game "
            "below.",
            error);
      world_models = s.models.size();
      ge::web::say(status = "");  // the picture is up: the page takes its loading screen away
    }
    say(locked || touch.seen ? "" : "Click the picture to play. Escape lets the mouse go.");
    if (step != net::RemoteStep::waiting) cl::demo_fx_frame(s, demo_fx);
    ge::render::FrameView view = cl::demo_view(s, set.fov_y(), t);
    view.frame = frame;
    fx_state.models = &cl::world_models(*world);
    fx_state.on = cl::fx_switches(look.picture);
    cl::demo_fx_scene(s, demo_fx, map.get(), view, scene);
    cl::step_fx(scene, fx_state, t, dt, fx);
    const view::HandFrame* hand = own.hand(s, view, t, dt);
    if (hand != nullptr && hand->flashing)
      fx.lights.push_back(effects::muzzle_light(hand->flash.position));
    const wgpu::TextureView target = surface.acquire(*device);
    if (!target) continue;
    ge::ui::DrawList overlay;
    overlay.begin(static_cast<int>(w), static_cast<int>(h));
    own.scores = ge::input::key_held(in, kTab);
    own.bar(overlay, s, s, t, static_cast<int>(w), static_cast<int>(h));
    view.shift_y = own.view_rise();
    cl::draw_touch(touch, overlay, static_cast<int>(w), static_cast<int>(h));
    cl::draw_world(*device, *world, view, fx, hand, dt, overlay, target);
    surface.present();
  }
}

}  // namespace shooters_edge::web
