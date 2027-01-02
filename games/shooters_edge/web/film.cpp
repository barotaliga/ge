// The web viewer's film mode (film.hpp).
//
// ge:summary A film on the hub's page, defined: fetched, held, sought and drawn under its play bar
// ge:keywords web film page play-bar pause seek film_in_page canvas movie_seek
// ge:skill net movie shooter
#include "shooters_edge/web/film.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/synth.hpp"
#include "console/console.hpp"
#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "movie/plan.hpp"
#include "platform/window.hpp"
#include "render/moon.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/film_player.hpp"
#include "shooters_edge/client/movie/guest_files.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/view/hand.hpp"
#include "shooters_edge/web/finer_look.hpp"
#include "shooters_edge/web/own_level.hpp"
#include "shooters_edge/web/page_size.hpp"
#include "ui/play_bar.hpp"
#include "web/browser.hpp"
#include "web/page_audio.hpp"
#include "web/viewer_args.hpp"

namespace shooters_edge::web {
namespace {

namespace cl = client;
namespace gm = ge::movie;
namespace gu = ge::ui;
namespace fs = std::filesystem;

// The game's folder in the page's memory, where a film is looked for, and the film's name in it.
constexpr const char* kFolder = "/film";
constexpr const char* kName = "film";
constexpr double kMostFrameS = 0.1;  // a longer one (a level made ready) holds the film with it
constexpr double kBarShowS = 2.5;    // the bar stays this long after the pointer or a key
constexpr double kSkipS = 5;
constexpr double kWaitsS = 0.5;  // the picture this far from the film's time: a level is on its way
constexpr double kEndS = 0.05;   // held this long before its end, where the player would close it
// By scancode.
constexpr int kKeyK = 14, kKeySpace = 44, kKeyHome = 74, kKeyRight = 79, kKeyLeft = 80;

int fail(const std::string& line, const std::string& detail = "") {
  if (!detail.empty()) std::fprintf(stderr, "shooters_edge_viewer: %s\n", detail.c_str());
  ge::web::say(line);
  return 1;
}

bool write_film(const std::vector<uint8_t>& bytes) {
  std::error_code ec;
  const fs::path folder = fs::path(kFolder) / "movies";
  fs::create_directories(folder, ec);
  std::ofstream f(folder / (std::string(kName) + ".gesz"), std::ios::binary);
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  return static_cast<bool>(f);
}

// What the visitor does with the film: the bar, the keys, and where that leaves it.
class Remote {
 public:
  Remote(ge::console::Console& console, const gm::MovieDeck& deck)
      : console_(console), deck_(deck) {}

  double length() const { return deck_.plan() != nullptr ? deck_.plan()->seconds : 0; }

  void step(const ge::web::PageInput& in, int w, int h, double now_s) {
    w_ = w, h_ = h;
    if (in.x != x_ || in.y != y_ || in.button) shown_until_ = now_s + kBarShowS;
    x_ = in.x, y_ = in.y;
    const gu::PlayBarLayout bar = gu::play_bar_layout(w, h);
    if (shown(now_s)) {
      const gu::PlayBarAct act =
          gu::play_bar_pointer(pointer_, bar, length(), in.x, in.y, in.button);
      if (act == gu::PlayBarAct::toggle) toggle();
      if (act == gu::PlayBarAct::seek) seek(pointer_.at_s);
    } else {
      pointer_.was_down = in.button;
    }
    for (const int key : in.pressed) {
      if (key == kKeySpace || key == kKeyK)
        toggle();
      else if (key == kKeyRight)
        seek(deck_.at() + kSkipS);
      else if (key == kKeyLeft)
        seek(deck_.at() - kSkipS);
      else if (key == kKeyHome)
        seek(0);
      else
        continue;
      shown_until_ = now_s + kBarShowS;
    }
  }

  // Before the film goes `dt` on: held on its last picture rather than closed.
  void hold_at_end(double dt) {
    if (held_ || length() <= 0 || deck_.at() + dt < length() - kEndS) return;
    seek(length());
    hold(true);
  }

  bool shown(double now_s) const { return held_ || pointer_.dragging || now_s <= shown_until_; }
  bool pointer_shown(double now_s) const { return shown(now_s); }

  void draw(gu::DrawList& list, double now_s) const {
    if (!shown(now_s) || length() <= 0) return;
    gu::PlayBarView v;
    v.length_s = length();
    v.position_s = deck_.at();
    v.playing = !held_;
    v.pointer_x = x_, v.pointer_y = y_;
    v.drag_s = pointer_.dragging ? pointer_.at_s : -1;
    v.title = deck_.plan()->script.title;
    gu::draw_play_bar(list, gu::play_bar_layout(w_, h_), v);
  }

 private:
  void hold(bool on) {
    if (on != held_) console_.execute("movie_pause");
    held_ = on;
  }
  void toggle() {
    if (held_ && deck_.at() >= length() - 2 * kEndS) seek(0);  // over: from the beginning
    hold(!held_);
  }
  void seek(double to) {
    to = std::clamp(to, 0.0, std::max(0.0, length() - kEndS));
    console_.execute("movie_seek " + std::to_string(to));
  }

  ge::console::Console& console_;
  const gm::MovieDeck& deck_;
  gu::PlayBarPointer pointer_;
  bool held_ = false;
  float x_ = -1, y_ = -1;
  int w_ = 0, h_ = 0;
  double shown_until_ = 0;
};

// The picture's settings a film may wear, the visitor's own quality under them.
struct Look {
  look::Picture picture = page_look();
  view::ViewSettings hand;

  void open(ge::console::Console& con) {
    look::add_picture_cvars(con, picture);
    view::add_view_cvars(con.cvars(), hand);
    menu::add_quality(con);
  }
  void wear(ge::console::Console& con, const cl::PageSettings& set) {
    if (set.classic())
      con.execute("vid_classic 1");
    else if (set.quality() != menu::kQualityShipped)
      con.execute("r_quality " + std::to_string(set.quality()));
    hand.classic = set.classic();
    hand.lerp = picture.lerp_models;
  }
};

}  // namespace

int film_in_page(const ge::web::ViewerArgs& args, const client::SearchPath& files,
                 const char* canvas) {
  std::string error;
  {
    std::vector<uint8_t> film;
    if (!ge::web::fetch_bytes(args.film, film, error, "Loading the film..."))
      return fail("The film did not load. Try again in a moment.", error);
    if (!write_film(film))
      return fail("This browser has no room for the film.", "could not write the film's pack");
  }
  ge::web::say("Starting the picture...");
  std::unique_ptr<ge::gpu::Device> device = ge::gpu::create_device();
  ge::platform::NativeWindow window;
  window.kind = ge::platform::NativeWindow::Kind::canvas;
  window.canvas = canvas;
  ge::gpu::Surface surface;
  if (!device || !surface.create(*device, window))
    return fail("This browser cannot draw the film. Play it in the game below.");
  uint32_t w = 0, h = 0;
  ge::web::canvas_size(canvas, w, h);
  if (w == 0 || h == 0) return fail("The picture has no room on this page.");
  surface.configure(*device, w, h);

  hud::Hud unused;
  cl::PageSettings set(unused);  // the visitor's sound and quality
  set.run(ge::web::page_config());
  ge::console::Console console;  // the film's own
  std::string said;              // the last line: why a film stopped
  console.set_sink([&](std::string_view line) {
    said = line;
    std::printf("shooters_edge_viewer: %s\n", said.c_str());
  });
  Look look;
  look.open(console);
  look.wear(console, set);

  decltype(&cl::record_set) level = nullptr;  // none: the levels came with the film
#ifdef SE_WEB_PLAY
  own_level_files(files);
  level = own_level;
#endif
  cl::SearchPath mixed;  // the film's guests with their own games' files
  std::vector<cl::KnownGame> guests;
  if (!cl::mix_guests(files, args.game, ge::web::guest_prefix, mixed, guests, error))
    return fail("The film's files are damaged. Load the page again.", error);
  const cl::GameAdapter& adapter = cl::adapter_of(args.game);
  const cl::FilmGame game = {.reel = {.files = &files,
                                      .basedir = kFolder,
                                      .folder = "",
                                      .id = args.game,
                                      .module = cl::client_module(args.game),
                                      .adapter = &adapter,
                                      .picture = &look.picture,
                                      .hand = &look.hand,
                                      .record_set = level,
                                      .installed = [&] { return guests; },
                                      .mixed = &mixed},
                             .device = device.get()};
  ge::audio::Synth synth;
  cl::FilmPlayer player({.game = [&] { return &game; }});
  player.window = {.view = {}, .width = w, .height = h, .format = surface.format()};
  gm::MovieHost host;
  host.folder = [] { return fs::path(kFolder); };
  host.synth = &synth;
  player.open(console, std::move(host));
  ge::web::audio_open();
  Remote remote(console, player.deck());
  double now_s = ge::web::next_frame() / 1000;
  player.over = [&](gu::DrawList& list) { remote.draw(list, now_s); };

  ge::web::say("Loading the film...");
  ge::web::next_frame();  // the line is seen before the film's first level is read
  if (args.speed != 1) console.execute("movie_speed " + std::to_string(args.speed));
  console.execute(std::string("movie_play ") + kName);
  bool seen = false, waiting = false;
  double last_s = now_s;
  for (;;) {
    now_s = ge::web::next_frame() / 1000;
    ge::render::fetch_moon_face();
    const double dt = std::min(now_s - last_s, kMostFrameS);
    last_s = now_s;
    follow_page_size(canvas, *device, surface, w, h, {});
    player.window.width = w, player.window.height = h;
    for (const std::string& line : ge::web::page_commands()) set.run(line);
    ge::web::PageInput in;
    ge::web::take_input(canvas, in);
    remote.step(in, static_cast<int>(w), static_cast<int>(h), now_s);
    ge::web::show_pointer(canvas, remote.pointer_shown(now_s));
    remote.hold_at_end(dt * args.speed);
    const gm::Moment* const m = player.frame(dt);
    if (m == nullptr) {
      if (player.deck().playing()) continue;  // its first level is being made
      return fail(said.empty() ? "The film stopped. Play it in the game below." : said);
    }
    set.faders(synth);
    const wgpu::TextureView target = surface.acquire(*device);
    if (!target) continue;
    if (!player.shown(*m, target, synth, error))
      return fail("The film stopped part way. Play it in the game below.", error);
    surface.present();
    ge::web::audio_pump(synth, dt);
    const bool waits = std::abs(m->t - player.deck().at()) > kWaitsS;
    if (!std::exchange(seen, true) || waits != waiting)
      ge::web::say(waits ? "Loading the scene..." : "");
    waiting = waits;
  }
}

}  // namespace shooters_edge::web
