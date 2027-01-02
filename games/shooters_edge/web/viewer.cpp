// SHOOTER'S EDGE'S WEB VIEWER (docs/hub.md § Watching in a browser): the game's own world drawing,
// compiled to WebAssembly, on the hub page's canvas through the browser's WebGPU. The page hands
// it its arguments (web/viewer_args.hpp): the content packs it fetches and mounts in order, and the
// demo it fetches by hash and plays at its own pace, drawn between frames, with the effects the
// window draws. A demo is watched like a video with the window's own controls (demo_playback.hpp):
// the play bar with its highlights over the picture, and on the canvas's keys Space or K pause,
// Left and Right skip, Up and Down change the speed, Page Up and Page Down jump between highlights.
// M flies between the followed player's eye and the whole live map over him (livemap/watch.hpp), as
// in the window, and Space then follows the next player.
// The match is heard as the window hears one played (demo_heard.hpp), from the followed player's
// place, a broadcast's and a playlist's as a demo's; the page keeps it silent until its first press
// (web/page_audio.hpp).
// The page's status line says what is loading, or why there is no picture. Either classic game's
// recording plays (demo.hpp: the format is read off the bytes); the hub's packs are that game's.
// With `--play=<map>` the page plays a match against bots instead (play.hpp): only the player
// build (`shooters_edge_play`, SE_WEB_PLAY) has the server for it. With `--join=<url>` it plays a
// real server through the page's WebTransport session instead (join.hpp), in the same build.
// With `--film=<url>` it plays a film (film.hpp).
//
// A LIVE BROADCAST (`--tv=ws://...`) is read off the TV node's WebSocket (tv/websocket.hpp): the
// viewer says hello as a viewer, the node's messages are turned back into the replay file as it
// grows (tv/node.hpp's `Watch`), and its whole blocks are unpacked into the recording as they come
// (`unpack_more`). Until then the canvas says when it starts, in the game's own letters
// (client/tv/tv_waiting_screen.hpp). Play starts two blocks in, so a block's second of travel is
// already in hand; when the recording runs out before the next block, the picture holds its last
// frame.
//
// A PLAYLIST ON THE AIR (docs/tv.md § A playlist on the air): a node that broadcasts a playlist
// answers the viewer's ask with its entries and where the broadcast stands; the entry on the air
// is fetched over the same WebSocket and played from that moment with the demo's own controls
// (client/tv/tv_program.hpp: Tab the playlist, `.` and `,` the next and the previous, S shuffle, B
// back to live). The page's address follows what plays (`#demo=<hash>&t=<seconds>`), so the link
// in the address bar opens that moment; a reload returns to the broadcast.
//
// ge:summary Shooter's Edge's web viewer: packs and a demo fetched, the world drawn on the canvas
// ge:keywords web viewer browser wasm webgpu canvas demo playdemo hub watch shooters_edge_viewer
// ge:keywords live broadcast tv websocket transport seek pause speed play-bar sound
// ge:skill net shooter
#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "audio/synth.hpp"
#include "camera/first_person.hpp"
#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "platform/window.hpp"
#include "render/moon.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/content/play_content.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_content.hpp"
#include "shooters_edge/client/demos/demo_follow.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/client/tv/tv_program.hpp"
#include "shooters_edge/client/tv/tv_waiting_screen.hpp"
#include "shooters_edge/client/tv/watched_player.hpp"
#include "shooters_edge/client/window/page_look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/livemap/watch.hpp"
#include "shooters_edge/web/film.hpp"
#include "shooters_edge/web/finer_look.hpp"
#include "shooters_edge/web/join.hpp"
#include "shooters_edge/web/page_panel.hpp"
#include "shooters_edge/web/page_size.hpp"
#include "shooters_edge/web/play.hpp"
#include "shooters_edge/web/preview.hpp"
#include "tv/node.hpp"
#include "ui/draw.hpp"
#include "vfs/unpack.hpp"
#include "web/browser.hpp"
#include "web/fetch_files.hpp"
#include "web/file_list.hpp"
#include "web/follow.hpp"
#include "web/own_files.hpp"
#include "web/page_audio.hpp"
#include "web/viewer_args.hpp"

namespace cl = shooters_edge::client;

namespace {

constexpr size_t kTab = 43;  // by scancode
constexpr const char* kCanvas = "#view";
// Paints a WebSocket has to open in (about ten seconds).
constexpr int kOpenPaints = 600;

// The page's line in a player's words; the detail goes to the browser's console only.
int fail(const std::string& line, const std::string& detail = "") {
  if (!detail.empty()) std::fprintf(stderr, "shooters_edge_viewer: %s\n", detail.c_str());
  ge::web::say(line);
  return 1;
}

// What a page draws from is walked here as the hub walks it, in the visitor's own copy of the game,
// when the hub sends only free content (web/own_files.hpp).
ge::web::OwnWalk own_walk(const std::string& id) {
  return {.file_needs = cl::content_needs,
          .map_files = [id](std::string_view map, const ge::vfs::SearchPath& own,
                            std::vector<std::string>& names, std::string& error) {
            cl::SearchPath files;
            files.vfs = own;
            return cl::watch_files(files, map, names, error, cl::adapter_of(id));
          }};
}

// The packs fetched and mounted in order, a later one searched first (as the game's folder). A
// hub's content pack is fetched file by file when the hub lists its files (web/fetch_files.hpp):
// only what the browser does not hold, the rest from the browser's own store.
bool mount_packs(const ge::web::ViewerArgs& a, cl::SearchPath& files, ge::web::FileStore& store,
                 std::string& error) {
  for (size_t i = 0; i < a.packs.size(); i++) {
    const std::string said = a.packs.size() == 1
                                 ? std::string("Loading the game's files...")
                                 : "Loading the game's files (" + std::to_string(i + 1) + " of " +
                                       std::to_string(a.packs.size()) + ")...";
    ge::web::say(said);
    const std::string& url = a.packs[i];
    const std::string name = url.substr(url.rfind('/') + 1);
    std::vector<uint8_t> bytes;
    if (const std::string list = ge::web::pack_list_url(url); !list.empty()) {
      size_t n = 0;
      std::string why;
      if (ge::web::fetch_listed(list, store, bytes, n, why, said)) {
        if (!bytes.empty() && !cl::add_archive(files, name, std::move(bytes), error)) return false;
        // A progress line, not a fault: stdout, the page's console's log level.
        std::printf("shooters_edge_viewer: %zu files, %llu bytes from the hub, %llu kept\n", n,
                    static_cast<unsigned long long>(store.from_hub),
                    static_cast<unsigned long long>(store.from_browser));
        continue;
      }
      std::fprintf(stderr, "shooters_edge_viewer: %s; the whole pack instead\n", why.c_str());
    }
    if (!ge::web::fetch_bytes(url, bytes, error, said)) return false;
    if (ge::vfs::wrapping_of(bytes) != ge::vfs::Wrapping::none) {  // a demo's zstd content pack
      ge::vfs::Unpacked u;
      if (!ge::vfs::unpack_one(std::move(bytes), u, error)) return false;
      bytes = std::move(u.bytes);
    }
    if (!cl::add_archive(files, name, std::move(bytes), error)) return false;
  }
  return true;
}

// The game of what is watched: the page's, or on a channel of several games the recording's own.
std::string_view game_of(const ge::web::ViewerArgs& a, const cl::DemoState& s) {
  return a.game.empty() && s.module != nullptr ? s.module->id : std::string_view(a.game);
}

// The files of `map` asked of the hub by the map's name and mounted over the rest: a broadcast
// went on to a map the page did not come with. The page's packs name the hub's game (--game).
bool fetch_map(std::string_view game, const std::string& map, cl::SearchPath& files,
               ge::web::FileStore& store, std::string& error) {
  std::vector<uint8_t> bytes;
  size_t n = 0;
  if (!ge::web::fetch_listed(ge::web::map_list_url(map, game), store, bytes, n, error,
                             "Loading " + map + "..."))
    return false;
  return bytes.empty() || cl::add_archive(files, map + ".pak", std::move(bytes), error);
}

// A live broadcast's end of the page: the node's socket, the stream as it grows, the recording.
struct Live {
  int socket = -1;
  ge::tv::Watch watch;
  cl::TvLive live;  // the stream onto the demo (client/tv/tv_live.hpp)
  bool open = false;
};

// Whom the picture follows, as asked on the page since the last frame, and what the page's Auto
// button and its names then show (demo_follow.hpp). `many`: there is somebody else to go to.
void follow_asked(cl::DemoPlayback& p, cl::Timedemo& t, bool many) {
  using Kind = ge::web::FollowAsk::Kind;
  const ge::web::FollowAsk ask = ge::web::page_follow();
  if (many && ask.kind == Kind::automatic) cl::auto_track(p, t, true);
  if (many && ask.kind == Kind::by_hand) cl::auto_track(p, t, false);
  if (many && ask.kind == Kind::player) cl::follow_name(p, t, ask.name);
  const cl::AutoTrack now = cl::auto_track_of(p, t, many);
  ge::web::page_auto_track(now == cl::AutoTrack::on    ? ge::web::AutoTrack::on
                           : now == cl::AutoTrack::off ? ge::web::AutoTrack::off
                                                       : ge::web::AutoTrack::none,
                           many);
}

// What the node sent since the last paint taken in, and the blocks it completed unpacked. False
// with the page's line in `line` and the detail in `error` when the broadcast cannot go on.
bool pump(Live& live, cl::DemoPlayback& playback, cl::Timedemo& t, std::string& line,
          std::string& error) {
  std::vector<uint8_t> msg;
  while (ge::web::ws_take(live.socket, msg)) ge::tv::watch_receive(live.watch, msg);
  if (cl::tv_live_take(live.live, live.watch, cl::watched_demo(playback, t), line, error) ==
      cl::TvLiveTake::failed) {
    if (line.rfind("This broadcast cannot", 0) == 0) line += " Open it in the game below.";
    return false;
  }
  live.open = live.live.open;
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  std::vector<std::string_view> words(argv + 1, argv + argc);
  ge::web::ViewerArgs args;
  std::string error;
  if (!ge::web::parse_viewer_args(words, args, error))
    return fail("The page gave the viewer words it does not know.", error);

  cl::SearchPath files;
  ge::web::FileStore kept;
  kept.own_walk = own_walk(args.game);
  if (!mount_packs(args, files, kept, error))
    return fail("The game's files did not load. Try again in a moment.", error);
  if (!args.join.empty()) {
#ifdef SE_WEB_PLAY
    return shooters_edge::web::join_in_page(args, files, kept, kCanvas);
#else
    return fail("This page's viewer only watches. Open the hub's Play page to play.",
                "--join needs shooters_edge_play.js, the viewer that plays");
#endif
  }
  if (!args.play.empty()) {
#ifdef SE_WEB_PLAY
    return shooters_edge::web::play_in_page(args, files, kept, kCanvas);
#else
    return fail("This page's viewer only watches. Open the hub's Play page to play.",
                "--play needs shooters_edge_play.js, the viewer that plays");
#endif
  }
  if (args.preview) return shooters_edge::web::preview_in_page(args, files, kept, kCanvas);
  if (!args.film.empty()) return shooters_edge::web::film_in_page(args, files, kCanvas);
  cl::Timedemo t;
  const bool live = !args.tv.empty();
  Live broadcast;
  if (live) {
    ge::web::say("Joining the broadcast...");
    t.name = t.found = args.tv;
    broadcast.socket = ge::web::ws_open(args.tv);
    for (int i = 0; broadcast.socket >= 0 &&
                    ge::web::ws_state(broadcast.socket) == ge::web::WsState::connecting;
         i++) {
      if (i == kOpenPaints) break;
      ge::web::next_frame();
    }
    if (broadcast.socket < 0 || ge::web::ws_state(broadcast.socket) != ge::web::WsState::open)
      return fail("The broadcast did not answer. Open it in the game below.",
                  "no WebSocket to " + args.tv);
    ge::web::ws_send(broadcast.socket, ge::tv::tv_hello("web viewer", false));
    cl::program_ask([&](std::span<const uint8_t> m) { ge::web::ws_send(broadcast.socket, m); });
  } else {
    ge::web::say("Loading the demo...");
    std::vector<uint8_t> demo_bytes;
    if (!ge::web::fetch_bytes(args.demo, demo_bytes, error, "Loading the demo..."))
      return fail("The demo did not load. Try again in a moment.", error);
    t.name = t.found = args.demo;
    if (!cl::open_demo(std::move(demo_bytes), t.demo, error))
      return fail("This demo cannot be played here. Download it and play it in the game.", error);
    t.start = t.demo;
  }
  t.active = t.paced = t.smooth = t.hear = true;
  cl::DemoPlayback playback;
  playback.speed = args.speed;
  playback.replays.watched = true;
  if (!live && !cl::playback_begin(playback, t, error))
    std::fprintf(stderr, "shooters_edge_viewer: no highlights: %s\n", error.c_str());

  ge::web::say("Starting the picture...");
  std::unique_ptr<ge::gpu::Device> device = ge::gpu::create_device();
  if (!device) return fail("This browser cannot draw the game. Play it in the game below.");
  ge::platform::NativeWindow canvas;
  canvas.kind = ge::platform::NativeWindow::Kind::canvas;
  canvas.canvas = kCanvas;
  ge::gpu::Surface surface;
  if (!surface.create(*device, canvas))
    return fail("This browser cannot draw the game. Play it in the game below.");
  uint32_t w = 0, h = 0;
  ge::web::canvas_size(kCanvas, w, h);
  if (w == 0 || h == 0) return fail("The picture has no room on this page.");
  surface.configure(*device, w, h);

  cl::WatchedPlayer watched;            // his weapon and his bar (client/tv/watched_player.hpp)
  cl::PageSettings set(watched.hud());  // his HUD and his lens, off the page's settings
  set.run(ge::web::page_config());
  cl::PageLook look(shooters_edge::web::page_look());  // or classic graphics
  look.step(set, watched.hud(), watched.held());
  // What the hub upscaled of these packs, taken over once it is here (finer_look.hpp).
  shooters_edge::web::FinerLook finer(args, kept);
  finer.plain(look.classic());
  finer.first();
  cl::FxState fx_state;
  fx_state.on = cl::fx_switches(look.picture);
  cl::read_fx_palette(files, fx_state.palette);
  ge::particles::Book book;
  {
    std::vector<std::string> faults;
    cl::load_effects(files, book, faults);
  }
  fx_state.book = &book;
  std::unique_ptr<cl::LoadedMap> map;
  cl::WorldDrawPtr world;
  size_t world_models = 0;
  cl::MapLoad
      made;  // the figures the world was made with (client/content/map_load.hpp's `demo_models`)
  cl::DemoFx demo_fx;
  cl::FxFrame fx;
  cl::FxScene scene;
  cl::OwnHandFire own_hand;
  // The match heard on the page (web/page_audio.hpp), as the window hears one played.
  ge::audio::Synth synth;
  cl::DemoHearing hearing(synth);
  ge::web::audio_open();
  shooters_edge::web::PagePanel panel;     // the log and the scores beside the picture
  shooters_edge::livemap::Watch live_map;  // M: the match from above (livemap/watch.hpp)

  std::string waiting = "Joining the broadcast...";  // the status line while a broadcast starts
  cl::TvWaitingScreen not_yet;                       // and the same line on the canvas
  // A playlist on the air (client/tv/tv_program.hpp), when the node broadcasts one. A link's moment
  // is opened in place of the broadcast; a reload returns to the broadcast.
  cl::TvProgram program;
  program.seed = static_cast<uint32_t>(ge::web::next_frame() * 1000) | 1u;
  if (live && !ge::web::page_reloaded()) cl::program_open_share(program, ge::web::page_fragment());
  std::string shared;  // the page's address as last written
  const cl::ProgramSend to_node = [&](std::span<const uint8_t> m) {
    ge::web::ws_send(broadcast.socket, m);
  };
  double last_ms = ge::web::next_frame();
  for (uint64_t frame = 0;; frame++) {
    const double now_ms = ge::web::next_frame();
    ge::render::fetch_moon_face();  // the moon's face, the first night it is up
    const double dt = std::min((now_ms - last_ms) / 1000.0, cl::kMostPlayStep);
    last_ms = now_ms;
    shooters_edge::web::follow_page_size(kCanvas, *device, surface, w, h, {world.get()});
    if (live) {
      std::string line;
      if (!pump(broadcast, playback, t, line, error)) return fail(line, error);
      const cl::ProgramNews news = cl::program_step(program, broadcast.watch, t, playback,
                                                    now_ms / 1000.0, to_node, line, error);
      if (news == cl::ProgramNews::loading) ge::web::say(line);
      if (news == cl::ProgramNews::failed) {
        if (cl::program_count(program) < 2) return fail(line, error);
        std::fprintf(stderr, "shooters_edge_viewer: %s\n", error.c_str());
        ge::web::say(line);
        cl::program_skip(program, 1);
      }
      if (cl::program_listed(program)) {
        if (ge::web::ws_state(broadcast.socket) == ge::web::WsState::closed)
          return fail("The connection to the TV was lost. Load the page again.");
        if (program.entry < 0) continue;  // the first recording is still on its way
      } else if (!broadcast.open) {
        if (ge::web::ws_state(broadcast.socket) == ge::web::WsState::closed)
          return fail(
              "The broadcast stopped before the match was shown. Load the page again to join it.",
              cl::tv_notice(broadcast.watch));
        const std::string said =
            cl::tv_waiting_line(broadcast.live, broadcast.watch, static_cast<int64_t>(now_ms));
        if (waiting != said) ge::web::say(waiting = said);
        const wgpu::TextureView target = surface.acquire(*device);
        if (!target) continue;
        not_yet.draw(*device, files, broadcast.watch, said, target, surface.format(), w, h);
        surface.present();
        continue;
      }
    }
    ge::web::PageInput page;
    for (const std::string& line : ge::web::page_commands()) set.run(line);
    ge::web::take_input(kCanvas, page);
    std::array<bool, 512> keys{};  // went down this paint, by scancode
    for (const int k : page.pressed)
      if (k >= 0 && k < static_cast<int>(keys.size())) keys[static_cast<size_t>(k)] = true;
    if (keys[kTab]) watched.scores = !watched.scores;  // TAB: the scoreboard, and away again
    std::vector<std::string> lines;
    // A node's stream runs on the node's clock; a playlist's recording is a demo played.
    const bool listed = cl::program_listed(program);
    const bool stream = live && !listed;
    cl::take_skip_key(playback, keys);  // before the playlist shuffles on it
    const bool list_keys =
        listed && cl::program_input(program, t, {keys, page.x, page.y, page.button},
                                    static_cast<int>(w), static_cast<int>(h), now_ms / 1000.0);
    if (list_keys) keys.fill(false);  // the playlist is up: the keys are its own
    if (const int to =
            shooters_edge::livemap::watch_keys(live_map, keys, t.demo.state, stream, true);
        to >= 0)
      cl::follow_slot(playback, t, to);  // the map's Space: the next player
    playback.rate = shooters_edge::livemap::watch_fly_step(live_map, dt);  // held, then caught up
    const cl::PlaybackInput in{keys, page.x, page.y, page.button};
    playback.replays.hold = list_keys || live_map.fly.p > 0;
    const int iw = static_cast<int>(w), ih = static_cast<int>(h);
    cl::TimedemoStep st =
        stream ? cl::watch_live_step(playback, t, broadcast.live, broadcast.watch, in, iw, ih, dt,
                                     now_ms / 1000.0, lines, error)
               : cl::playback_step(playback, t, in, iw, ih, dt, now_ms / 1000.0, lines, error);
    if (listed) cl::program_replays(program, t, playback, now_ms / 1000.0);
    for (const std::string& l : lines) std::printf("%s\n", l.c_str());
    if (listed && (st == cl::TimedemoStep::error || st == cl::TimedemoStep::end)) {
      // A recording that stops part way is left as one that ended: the next one follows.
      if (st == cl::TimedemoStep::error)
        std::fprintf(stderr, "shooters_edge_viewer: %s\n", error.c_str());
      cl::program_ended(program, now_ms / 1000.0);
      st = cl::TimedemoStep::frame;  // its last frame held until the next one is in
    }
    if (listed) {
      if (std::string now = cl::program_share(program, t); now != shared)
        ge::web::set_page_fragment(shared = std::move(now));
    }
    if (st == cl::TimedemoStep::error)
      return fail(live ? "The broadcast stopped part way. Open it in the game below."
                       : "The demo stopped part way. Download it and play it in the game.",
                  error);
    if (st == cl::TimedemoStep::end) {
      if (!live) {
        ge::web::say("The demo is over.");
        return 0;
      }
      if (broadcast.watch.ended ||
          ge::web::ws_state(broadcast.socket) == ge::web::WsState::closed) {
        ge::web::say("The broadcast is over.");
        ge::web::ws_close(broadcast.socket);
        return 0;
      }
      cl::tv_live_hold(broadcast.live, broadcast.watch, st, t);  // the last frame held
    }
    const cl::DemoState& read = t.demo.state;
    follow_asked(playback, t, cl::many_eyes(t.demo) || (stream && broadcast.live.eye != nullptr));
    ge::web::page_following(cl::followed_name(read));  // his row lit in the scores beside it
    panel.watched(playback, t);
    if (st == cl::TimedemoStep::new_level) {
      ge::web::say("Loading " + read.map + "...");
      map = cl::load_named_map(files, read.map, error);
      if (!map && fetch_map(game_of(args, read), read.map, files, kept, error))
        map = cl::load_named_map(files, read.map, error);
      finer.map(kept.pack);
      if (!map)
        return fail("This hub does not have the map " + read.map + ", so the demo cannot be shown.",
                    error);
      hearing.level(read, files, &map->bsp.map);
      world.reset();
      watched.level();
      demo_fx = {};
      std::vector<uint8_t> palette = std::move(fx_state.palette);
      fx_state = {};
      fx_state.on = cl::fx_switches(look.picture);
      fx_state.palette = std::move(palette);
      fx_state.book = &book;
    }
    if (!map) continue;
    const bool restyled = look.step(set, watched.hud(), watched.held());
    finer.plain(look.classic());
    playback.lerp_even = !look.classic();  // as first made: each move at the recording's own pace
    if (finer.step(now_ms / 1000.0) || restyled) {
      world.reset();
      watched.forget();
    }
    cl::demo_fx_jump(playback.jumps, read, demo_fx, fx_state, fx);
    cl::demo_fx_frame(read, demo_fx);
    const cl::DemoState& s = cl::demo_drawn(t);
    if (!world || s.models.size() != world_models ||
        cl::figures_due(world.get(), made, read, true)) {
      // The recording's own game: its palette, its models' families.
      const cl::GameAdapter& game = s.module != nullptr && s.module->adapter != nullptr
                                        ? s.module->adapter()
                                        : cl::adapter_of(args.game);
      watched.open(files, game);
      // Before the next is made: a page has no room for two.
      fx_state.models = nullptr;
      world.reset();
      world = cl::create_world_draw(*device, files, *map, w, h, surface.format(), look.picture,
                                    watched.weapons(), error, cl::demo_models(read, made), game);
      if (!world)
        return fail(
            "This browser's graphics cannot draw this game's world yet. Play it in the game "
            "below.",
            error);
      world_models = s.models.size();
      ge::web::say("");
    }
    {  // what the frames read since the last paint started, and the cases that landed in it
      std::vector<std::string> printed;
      std::string centre;
      set.faders(synth);
      cl::hear_fx(fx, t.heard.started);
      hearing.frame(s, t.heard, static_cast<float>(dt), printed, centre);
      ge::web::audio_pump(synth, dt);
    }
    ge::render::FrameView view = cl::demo_view(s, set.fov_y(), t.clock);
    view.frame = frame;
    cl::from_above(*world, shooters_edge::livemap::watch_fly_view(
                               live_map, view, static_cast<int>(w), static_cast<int>(h),
                               playback.bar_bottom_px));
    fx_state.on = shooters_edge::livemap::watch_fx(live_map, cl::fx_switches(look.picture));
    fx_state.models = &cl::world_models(*world);
    cl::demo_fx_scene(s, demo_fx, map.get(), view, scene);
    const double fx_dt = cl::playback_fx_step(playback, !stream, dt);
    cl::step_fx(scene, fx_state, t.clock, fx_dt, fx);
    const bool his_eyes = live_map.fly.p >= 1;  // not the match seen from above
    const shooters_edge::view::HandFrame* hand =
        his_eyes ? watched.hand(s, view, t.clock, fx_dt) : nullptr;
    if (hand != nullptr && hand->flashing)
      fx.lights.push_back(shooters_edge::effects::muzzle_light(hand->flash.position));
    // A game that draws its things and his gun itself (Quake III Arena), and the fire on that gun.
    cl::demo_frame_things(s, fx);
    if (s.module != nullptr && his_eyes)
      cl::own_muzzle_fx(own_hand, cl::fx_of(s.module->id), cl::world_own_muzzle(world.get()), view,
                        fx_state, fx);
    const wgpu::TextureView target = surface.acquire(*device);
    if (!target) continue;
    ge::ui::DrawList overlay;
    overlay.begin(static_cast<int>(w), static_cast<int>(h));
    playback.bar_bottom_px = his_eyes ? watched.bar(overlay, read, s, t.clock, iw, ih) : 0;
    if (his_eyes) view.shift_y = watched.view_rise();
    shooters_edge::livemap::watch_frame(live_map, files, map->file, s, overlay, static_cast<int>(w),
                                        static_cast<int>(h), playback.bar_bottom_px);
    cl::playback_draw(overlay, playback, t, iw, ih, now_ms / 1000.0);
    // The page's pointer goes away with the play bar and the playlist's strip, and a move brings
    // them back.
    ge::web::show_pointer(kCanvas,
                          cl::playback_pointer_shown(playback, now_ms / 1000.0) ||
                              (listed && cl::program_strip_shown(program, now_ms / 1000.0)));
    if (listed)
      cl::program_draw(overlay, program, t, static_cast<int>(w), static_cast<int>(h),
                       now_ms / 1000.0);
    cl::draw_world(*device, *world, view, fx, hand, dt, overlay, target);
    surface.present();
  }
}
