// LAB `se-replays`: A RECORDING WATCHED WITH ITS ACTION REPLAYS, filmed. The recording is played
// by the window's own playback (client/demos/demo_playback.hpp with client/demos/demo_replays.hpp)
// one picture of the film at a time, as a person watches it: the match runs, a big moment is shown
// again in slow motion from before the shot that began it, the camera on whose moment it is, and
// the match goes on where it stopped.
//
// By default the recording is the scripted match (`highlight_match`) on the fixture halls;
// `--file=<path>` plays a real one (plain or gzip) with its map from `--basedir`. `--from` starts
// the film there on the recording's timeline and `--seconds` is the film's length.
//
// What it shows: every moment the scan found with what it is worth to a replay and to autotrack,
// every replay the film had (when it began and where it opened, its moment, how slow, where the
// match went on), four pictures of the first one, and the film itself (MP4, or WebM or Matroska by
// `--film`'s name) beside the report. The tables come out the same without a GPU, and fast with
// `--film=` empty.
//
// ge:summary Lab: a recording watched with its action replays, their table and a film of it
// ge:keywords lab se-replays action-replay replay film video slow-motion air-gib streak watched
// ge:keywords demo playback tag autotrack worth
// ge:skill shooter replay labs
// ge:test tests/shooters_edge_demo_replays_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "bsp/write.hpp"
#include "camera/first_person.hpp"
#include "capture/av_export.hpp"
#include "gpu/device.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/staged.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::replay;
namespace cl = shooters_edge::client;
namespace ls = ge::lab::liquid_scene;
namespace se = shooters_edge::hud;

std::string fixed(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

std::string kinds_of(const gr::Highlight& h) {
  std::string s;
  for (const std::string& k : h.kinds) s += (s.empty() ? "" : " + ") + k;
  return s;
}

// A replay the film had.
struct Shown {
  gr::Highlight moment;
  double film_s = 0;    // when it began, s of the film
  double left_s = 0;    // where the match was then
  double opened_s = 0;  // where it opened
  double slowest = 1;
  double film_end_s = -1;  // when it was over (-1: the film ended first)
  double back_s = 0;       // where the match went on
};

// The recording watched a film picture at a time.
struct Watch {
  cl::DemoPlayback p;
  cl::Timedemo t;
  std::vector<Shown> shown;
  std::vector<std::string> said;
  bool on = false;

  bool step(double film_s, double dt, int w, int h, std::string& error, cl::TimedemoStep& got) {
    const double before = t.timeline.t;
    got = cl::playback_step(p, t, {}, w, h, dt, film_s, said, error);
    if (got == cl::TimedemoStep::error) return false;
    const bool now_on = cl::replay_on(p.replays);
    if (now_on && !on) shown.push_back({p.replays.view.on, film_s, before, t.timeline.t, 1, -1, 0});
    if (now_on && p.replays.played > 0)
      shown.back().slowest = std::min(shown.back().slowest, p.replays.played / dt);
    if (!now_on && on) {
      shown.back().film_end_s = film_s;
      shown.back().back_s = t.timeline.t;
    }
    on = now_on;
    return true;
  }
};

// The film's pictures and sound.
struct Film {
  cl::SearchPath files;
  std::unique_ptr<cl::LoadedMap> map;
  cl::WorldDrawPtr world;
  size_t world_models = 0;
  cl::MapLoad made;
  cl::DemoFx demo_fx;
  cl::FxState fx_state;
  cl::FxFrame fx;
  cl::DemoEyes eyes;
  ge::particles::Book book;
  shooters_edge::look::Picture look;
  se::Hud hud = se::make_hud();
  se::HudArt art;

  bool level(const cl::DemoState& s, std::string& error) {
    map = cl::load_named_map(files, s.map, error);
    if (!map) return false;
    world.reset();
    demo_fx = {};
    std::vector<uint8_t> palette = std::move(fx_state.palette);
    fx_state = {};
    fx_state.palette = std::move(palette);
    fx_state.on = cl::fx_switches(look);
    fx_state.book = &book;
    return true;
  }
};

void run(gl::Lab& lab) {
  const std::string file = lab.arg("file");
  std::vector<uint8_t> bytes;
  if (file.empty()) {
    bytes = cl::write_multiview_match(cl::highlight_match());
  } else {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
      lab.fail("se-replays: " + file + " does not open",
               "Pass --file=<a recording's path>. Skill: replay.");
      return;
    }
    bytes.assign(std::istreambuf_iterator<char>(in), {});
  }
  std::string error;
  Watch watch;
  cl::Timedemo& t = watch.t;
  if (!cl::open_demo(std::move(bytes), t.demo, error)) {
    lab.fail("se-replays: " + error, "Check the file. Skill: shooter.");
    return;
  }
  t.demo.track = static_cast<int>(lab.arg_num("track"));
  t.start = t.demo;
  t.active = t.paced = t.smooth = t.hear = true;
  cl::DemoPlayback& p = watch.p;
  p.lerp = 2;
  p.autotrack = lab.arg_num("autotrack") > 0 ? 1 : 0;
  p.replays.watched = true;
  if (!cl::playback_begin(p, t, error)) {
    lab.fail("se-replays: the scan stopped: " + error, "Read the reason above. Skill: shooter.");
    return;
  }

  gl::LabTable found{
      "every moment", {"time", "whose", "kinds", "replay", "track", "opens", "what"}, {}};
  for (const gr::Highlight& h : cl::demo_highlights(p.scan, -1).list)
    found.rows.push_back({fixed(h.at_s, 2), cl::player_name(p.scan.names, h.subject), kinds_of(h),
                          fixed(h.replay_worth, 2), fixed(h.track_worth, 2), fixed(h.from_s, 2),
                          h.text});
  lab.metric("moments", static_cast<double>(found.rows.size()), "count");
  lab.table(found);

  const double fps = lab.arg_num("fps"), dt = 1 / fps;
  const int w = static_cast<int>(lab.arg_num("width")), h = static_cast<int>(lab.arg_num("height"));
  const auto pictures = static_cast<int64_t>(std::llround(lab.arg_num("seconds") * fps));
  if (lab.arg_num("from") > 0) p.seek_ask = lab.arg_num("from");
  const bool filmed = !lab.arg("film").empty();
  auto device = filmed ? ge::gpu::create_device({.label = "se-replays", .validation = 0}) : nullptr;
  if (filmed && !device && ls::gpu_required())
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");

  Film film;
  ge::audio::Synth synth(1);
  cl::DemoHearing hearing(synth);
  ge::capture::AvExport out;
  // Written aside under a name of its own: two films may be made at once.
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const std::string path = (std::filesystem::temp_directory_path() /
                            ("ge-" + std::to_string(stamp) + "-" + lab.arg("film")))
                               .string();
  if (device) {
    lab.note("adapter: " + ge::gpu::adapter_line(*device));
    if (!lab.arg("basedir").empty()) {
      if (!cl::open_game_dir(lab.arg("basedir"), lab.arg("game"), film.files, error)) {
        lab.fail(error, "Pass --basedir=<the folder that holds the game folder>. Skill: shooter.");
        return;
      }
    } else {
      std::vector<uint8_t> bsp, pak;
      if (!ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error) ||
          !ge::vfs::write_pak({{"maps/halls.bsp", std::move(bsp)}}, &pak, &error) ||
          !cl::add_archive(film.files, "pak9.pak", std::move(pak), error)) {
        lab.fail(error, "Read the reason above. Skill: shooter.");
        return;
      }
    }
    if (!shooters_edge::labs::stage_asked(lab, film.files)) return;
    ge::capture::AvExportOptions eo;
    eo.file = path;
    eo.width = w, eo.height = h, eo.fps = fps;
    eo.codec = ge::capture::encoders_built() ? "auto" : "";
    eo.synth = &synth;
    if (!out.open(eo, error)) {
      lab.fail("se-replays: the film: " + error, "Pass --film=<name>.mkv. Skill: replay.");
      return;
    }
    cl::read_fx_palette(film.files, film.fx_state.palette);
    std::vector<std::string> faults;
    cl::load_effects(film.files, film.book, faults);
    film.art = cl::load_classic_pictures(film.files, film.look.ce.pictures).hud;
    if (film.art.bar.empty()) film.art = se::free_art();
    film.art.finish();
    film.hud.chat = nullptr;
  }
  ge::gpu::Target target;
  if (device)
    target = ge::gpu::create_target(*device, "replays.frame", static_cast<uint32_t>(w),
                                    static_cast<uint32_t>(h));
  const ge::camera::FirstPersonRow row = ge::camera::classic_first_person(ge::bsp::kUnitM);
  std::vector<gl::Picture> stills;
  std::vector<std::string> still_of;
  double next_still = 0;
  int levels = -1;

  for (int64_t k = 0; k < pictures; k++) {
    const double film_s = static_cast<double>(k) * dt;
    cl::TimedemoStep got{};
    if (!watch.step(film_s, dt, w, h, error, got)) {
      lab.fail("se-replays: " + error, "Read the reason above. Skill: shooter.");
      return;
    }
    if (got == cl::TimedemoStep::end) break;
    if (!device) continue;
    const cl::DemoState& read = t.demo.state;
    if (levels != t.levels || !film.map) {
      levels = static_cast<int>(t.levels);
      if (read.map.empty()) continue;
      if (!film.level(read, error)) {
        lab.fail("se-replays: the map " + read.map + ": " + error,
                 "Pass --basedir with the packs that hold it. Skill: shooter.");
        return;
      }
      hearing.level(read, film.files, &film.map->bsp.map);
    }
    out.sound_to(std::llround(film_s * ge::audio::kRate));
    std::vector<std::string> lines;
    std::string centre;
    hearing.frame(read, t.heard, static_cast<float>(dt), lines, centre);
    for (const std::string& line : lines) se::told_frag(film.hud, line, film_s);

    const cl::DemoState& s = cl::demo_drawn(t);
    cl::demo_fx_jump(p.jumps, read, film.demo_fx, film.fx_state, film.fx);
    if (!film.world || s.models.size() != film.world_models ||
        cl::figures_due(film.world.get(), film.made, read, true)) {
      film.world.reset();
      film.world = cl::create_world_draw(*device, film.files, *film.map, static_cast<uint32_t>(w),
                                         static_cast<uint32_t>(h), wgpu::TextureFormat::RGBA8Unorm,
                                         film.look, {}, error, cl::demo_models(read, film.made),
                                         cl::home_adapter());
      if (!film.world) {
        lab.fail("se-replays: the world: " + error, "Read the reason above. Skill: render.");
        return;
      }
      film.world_models = s.models.size();
    }
    const ge::shooter::BrushModel* ground =
        film.map->spec.models.empty() ? nullptr : &film.map->spec.models[0];
    const double fx_dt = cl::playback_fx_step(p, true, dt), fx_t = p.fx_t;
    ge::render::FrameView view =
        cl::demo_eyes_view(s, read, film.eyes, row, ground, {}, ge::camera::FirstPersonRow{}.fov_y,
                           t.clock < 0 ? s.time : t.clock, fx_t);
    view.frame = static_cast<uint64_t>(k);
    film.fx_state.models = &cl::world_models(*film.world);
    cl::demo_fx_step(s, film.demo_fx, film.map.get(), view, film.fx_state, fx_t, fx_dt, film.fx);
    ge::ui::DrawList overlay;
    overlay.begin(w, h);
    if (!s.intermission) {
      cl::overlay_frame(film.hud, read, {});
      se::fill_hud(film.hud, cl::demo_status(s, film_s), film.art);
      film.hud.layout.draw(overlay, film.hud.layout.frame(w, h, se::hud_style()),
                           se::hud_style(film.art));
    }
    cl::playback_draw(overlay, p, t, w, h, film_s);
    cl::draw_world(*device, *film.world, view, film.fx, nullptr, fx_dt, overlay, target.view);
    const ge::gpu::Image img = ge::gpu::read_now(*device, target);
    const gl::Picture pic{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
    if (!out.frame(pic, error)) {
      lab.fail("se-replays: the film: " + error, "Read the reason above. Skill: replay.");
      return;
    }
    if (watch.on && watch.shown.size() == 1 && stills.size() < 4 && film_s >= next_still) {
      const Shown& r = watch.shown.back();
      stills.push_back(gl::shrink(pic, 640));
      still_of.push_back(fixed(t.timeline.t - r.moment.at_s, 1) + " s from the kill");
      next_still = film_s + 1.5;
    }
  }

  gl::LabTable had{
      "every replay in the film",
      {"film", "match", "whose", "kinds", "opened", "the kill", "slowest", "over", "match went on"},
      {}};
  for (const Shown& r : watch.shown)
    had.rows.push_back({fixed(r.film_s, 2), fixed(r.left_s, 2),
                        cl::player_name(p.scan.names, r.moment.subject), kinds_of(r.moment),
                        fixed(r.opened_s, 2), fixed(r.moment.at_s, 2), fixed(r.slowest, 2),
                        r.film_end_s < 0 ? "-" : fixed(r.film_end_s, 2),
                        r.film_end_s < 0 ? "-" : fixed(r.back_s, 2)});
  lab.metric("replays", static_cast<double>(had.rows.size()), "count");
  lab.table(had);
  for (const std::string& line : watch.said) lab.note(line);
  if (!filmed) return;
  if (!device) {
    ls::placeholders(lab, {"replay"});
    return;
  }
  if (!out.close(error)) {
    lab.fail("se-replays: the film: " + error, "Read the reason above. Skill: replay.");
    return;
  }
  std::ifstream in(path, std::ios::binary);
  std::vector<uint8_t> film_bytes{std::istreambuf_iterator<char>(in), {}};
  in.close();
  std::filesystem::remove(path);
  lab.metric("film.bytes", static_cast<double>(film_bytes.size()), "bytes", gl::Det::measured);
  lab.attach(lab.arg("film"), std::move(film_bytes), gl::Det::measured);
  for (size_t i = 0; i < stills.size(); i++)
    lab.shot({"replay-" + std::to_string(i + 1),
              watch.shown[0].moment.text + ", " + still_of[i],
              "The film's first action replay, a picture every 1.5 s of it.",
              "the camera on whose moment it is, the replay's tag over the picture",
              {{"file", file.empty() ? "(the scripted match)" : file}}},
             stills[i], gl::Det::measured);
}

const gl::LabSpec kSpec{
    "se-replays",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client: action replays over what is watched (demo_replays, "
    "demo_playback; genres/shooter/match_highlights, engine/replay/live_view)",
    "shooter",
    "What does a person watching a recording see when a big moment is shown again: which moments, "
    "from where, how slow, and does the match go on where it stopped?",
    {
        {"file", "", "a recording's path (plain or gzip); empty: the scripted match"},
        {"track", "-1", "the player watched (-1: the lowest playing)"},
        {"autotrack", "0", "1: the camera on the hottest player"},
        {"basedir", "", "a folder holding a game folder: the recording's map from there"},
        {"game", ge::classic::content::kProfiles[0].base_dir.data(),
         "the game folder under --basedir"},
        {"from", "0", "where the film starts on the recording's timeline, s"},
        {"seconds", "30", "the film's length, s"},
        {"fps", "30", "the film's pictures a second"},
        {"width", "960", "px, even"},
        {"height", "540", "px, even"},
        {"film", "replays.mp4",
         "the film's name beside the report: .mp4, .webm or .mkv (empty: the tables "
         "alone)"},
    },
    "off",  // no smoke run: tests/shooters_edge_demo_replays_test.cpp holds what it checks
    run,
};
GE_LAB(kSpec);

}  // namespace
