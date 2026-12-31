// LAB `se-map-tour`: IS A CLASSIC GAME'S MAP THE ORIGINAL'S FROM EVERYWHERE, not only from one
// spot? A map is picked over for a few spots that show most of its materials between them
// (map_tour.hpp), the original game is walked through them in one start (original_tour.sh, which
// runs this lab before and after it), and each picture is held to ours from the same eye at the
// same moment: the map alone, no door, no thing, no weapon, no status bar, at quality 0.
//
// It does one of four things:
// - `--plan=<folder>`: writes `<map>.spots` for each of `--maps`, the list the script walks.
// - `--holes=<folder>`: paints black, in the original's pictures, what the original left undrawn
//   (paint_holes), and tells each view's share of it: a hole there is the map's own, not ours.
// - `--orig=<folder>`: draws every view the folder holds (`<map>-<n>.png` with its `.json`) of
//   each of `--maps`, the world made as the window makes it, the light styles as the game's own
//   rules set them at the map's start, and scores it. Quake's and Quake II's maps; a game whose
//   frame its own client dresses (its fog, its scene behind the sky) is drawn by its world lab
//   (`se-q3-world`, `se-rtcw-world`) from the same folder.
// - `--scores=<folder>,<folder>`: those labs' reports, their scores put in the same table.
// The table is worst first, a row a view; `worst-map.*` and `mean.*` sum it up, and the
// `--sheets` worst views are laid beside the original's with what parts them.
//
// Without an install it picks the spots of the bsp plugin's sample halls (the smoke).
//
// ge:summary Lab: classic maps held to the original game from many spots, the worst views first
// ge:keywords lab se-map-tour map-tour tour many-spots original compare-original classic-compare
// ge:keywords within-4-levels pixel-match worst-first scores spots plan quake quake2 quality-0
// ge:skill classic-compare labs
// ge:test tests/shooters_edge_map_tour_test.cpp
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "console/console.hpp"
#include "core/json_read.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "shooters_edge/labs/map_tour.hpp"
#include "ui/draw.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace fs = std::filesystem;
namespace gl = ge::lab;
namespace lm = ge::classic::labs;
namespace ls = ge::lab::explosion_scene;
namespace st = shooters_edge::labs;
using ge::core::num::to_fixed;
using gl::Det;

// A game's standing eye over the player's origin, and whether this lab draws its maps.
struct Row {
  std::string_view id;
  float eye;
  bool drawn;
};
constexpr Row kRows[] = {
    {"q1", 22, true}, {"q2", 22, true}, {"q3", 26, false}, {"rtcw", 40, false}};

std::vector<std::string> split(const std::string& text) {
  std::vector<std::string> out;
  std::stringstream in(text);
  for (std::string part; std::getline(in, part, ',');)
    if (!part.empty()) out.push_back(part);
  return out;
}

bool open_files(const std::string& install, const cc::Profile& game, bool multiplayer,
                cl::SearchPath& files, std::string& error) {
  return cc::open_game_dir(install, std::string(game.base_dir), files, error, game, multiplayer);
}

// The scores another lab's report holds: its `<view>.within-4` metrics, with the `within-16` and
// the mean beside them where it gives them (else its table's).
bool read_scores(const fs::path& folder, std::vector<st::TourScore>& out, std::string& error) {
  std::ifstream in(folder / "report.json", std::ios::binary);
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  ge::core::FlatJson json;
  if (text.empty() || !ge::core::read_flat(text, json, error, true)) {
    error = (folder / "report.json").string() + (text.empty() ? " is not there" : ": " + error);
    return false;
  }
  // A table whose first column is the view and whose next three are the scores.
  const size_t before = out.size();
  for (int t = 0; json.contains("tables." + std::to_string(t) + ".title"); ++t) {
    const std::string table = "tables." + std::to_string(t) + ".";
    if (json[table + "columns.0"].text != "view") continue;
    for (int r = 0;; ++r) {
      const std::string row = table + "rows." + std::to_string(r) + ".";
      const auto name = json.find(row + "0");
      if (name == json.end()) break;
      st::TourScore s;
      s.view = name->second.text;
      s.map = s.view.substr(0, s.view.rfind('-'));
      double* const into[3] = {&s.within4, &s.within16, &s.mean};
      for (int k = 0; k < 3; ++k)
        *into[k] = std::strtod(json[row + std::to_string(k + 1)].text.c_str(), nullptr);
      out.push_back(std::move(s));
    }
  }
  if (out.size() == before) error = (folder / "report.json").string() + " holds no table of views";
  return out.size() != before;
}

struct Drawn {
  st::TourScore score;
  gl::Picture sheet;
};

// The map's light as its rules set it when it starts: the game's own server run for a moment, so
// a lamp a switch lights later is dark and a torch has its pattern.
// `progs` outlives the server: it runs on them.
bool started(const cl::SearchPath& files, const std::string& name, ge::quakec::Progs& progs,
             cl::Listen& l, std::string& error) {
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, name, error);
  if (!map) return false;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
  const bool program = bytes.empty() ? cl::baseline_progs(progs, error)
                                     : ge::quakec::load_progs(bytes.data(), bytes.size(), progs,
                                                              error, ge::quakec::every_form());
  if (!program) return false;
  cl::ListenOptions options = shooters_edge::net::listen_options();
  options.files = &files;
  options.console = {"deathmatch 0", "coop 0", "skill 1"};
  return cl::listen_start(l, progs, std::move(map), options, error);
}

bool draw_map(gl::Lab& lab, ge::gpu::Device& d, const cl::SearchPath& files, const Row& game,
              const std::string& name, const std::vector<lm::View>& views, std::vector<Drawn>& out,
              std::string& error) {
  ge::quakec::Progs progs;
  cl::Listen l;
  if (!started(files, name, progs, l, error)) return false;
  cl::ViewState shown;
  cl::FxState state = cl::fx_state_for(nullptr);
  cl::FxFrame ran;
  ge::shooter::MoveCmd still;
  still.msec = 13;
  constexpr double kTic = 0.013;
  for (int n = 1; n <= 8; ++n) {
    cl::listen_frame(l, still);
    cl::frame_view(l, shown, 1, n * kTic, kTic);
    cl::step_fx(l, shown, state, n * kTic, kTic, ran);
  }
  cl::FxFrame fx;  // the map alone: no model, no light but its own
  fx.light_styles = ran.light_styles;

  shooters_edge::look::Picture picture;
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, picture);
  con.execute("vid_classic 1");
  con.execute(lab.cvars());
  const auto w = uint32_t(views.front().original.width),
             h = uint32_t(views.front().original.height);
  cl::WorldDrawPtr world =
      cl::create_world_draw(d, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                            error, {}, cl::adapter_of(game.id));
  if (!world) return false;
  ge::gpu::Target target = ge::gpu::create_target(d, "se-map-tour.final", w, h);
  ge::ui::DrawList overlay;
  overlay.begin(int(w), int(h));
  for (const lm::View& v : views) {
    if (v.original.width != int(w) || v.original.height != int(h)) {
      error = v.id + "'s picture is not the size of the first's";
      return false;
    }
    // A program that scrolls its sky and ripples its liquids on its own clock told what it read.
    if (v.program_clock >= 0) cl::wave_clock(*world, v.program_clock);
    cl::draw_world(d, *world, lm::frame_view(v.eye, v.eye.seconds), fx, nullptr, 1.0 / 60, overlay,
                   target.view);
    ge::gpu::Image img = ge::gpu::read_now(d, target);
    const gl::Picture ours{int(img.width), int(img.height), std::move(img.rgba)};
    Drawn one;
    one.score.map = name, one.score.view = v.id;
    const gl::Picture apart =
        lm::parted(v.original, ours, &one.score.within4, &one.score.within16, &one.score.mean);
    one.sheet = ls::sheet_of(
        {v.original, ours, apart},
        {"THE ORIGINAL", "OURS", "APART: BLACK WITHIN 4, AMBER WITHIN 16, RED BEYOND"}, 3);
    out.push_back(std::move(one));
  }
  return true;
}

void tell(gl::Lab& lab, std::vector<st::TourScore> scores) {
  st::worst_first(scores);
  gl::LabTable table{"Every view against the original's picture, the worst first",
                     {"view", "within 4 levels, %", "within 16 levels, %", "mean difference"},
                     {}};
  double four = 0, sixteen = 0;
  int under = 0;
  for (const st::TourScore& s : scores) {
    table.rows.push_back(
        {s.view, to_fixed(s.within4, 2), to_fixed(s.within16, 2), to_fixed(s.mean, 2)});
    four += s.within4, sixteen += s.within16;
    under += s.within16 < 99;
  }
  lab.table(table, Det::measured);
  const double n = double(scores.size());
  lab.metric("views", n, "count", Det::measured);
  lab.metric("mean.within-4", four / n, "%", Det::measured);
  lab.metric("mean.within-16", sixteen / n, "%", Det::measured);
  lab.metric("worst.within-16", scores.front().within16, "%", Det::measured);
  lab.metric("under-99.within-16", under, "count", Det::measured);
  if (const double hold = lab.arg_num("hold"); scores.front().within16 < hold)
    lab.fail(
        "se-map-tour: " + scores.front().view + " holds " + to_fixed(scores.front().within16, 2) +
            "% of its pixels within 16 levels of the original's, under " + to_fixed(hold, 0) + "%",
        "Open that view's sheet: the right pane shows where the two part. Skill: "
        "classic-compare.");
}

// The spots of each map, written for the script and told in a table.
void plan(gl::Lab& lab, const std::string& name, const ge::bsp::Map& map, float eye,
          const std::string& folder, gl::LabTable& table) {
  const st::TourPick pick = st::tour_spots(map, int(lab.arg_num("views")), eye);
  if (pick.spots.empty()) {
    lab.fail(
        "se-map-tour: " + name + " has no spot to look from",
        "Pass its views by hand: a <map>.spots file of '<map>-1 x y z pitch yaw' lines. Skill: "
        "classic-compare.");
    return;
  }
  for (size_t n = 0; n < pick.spots.size(); ++n) {
    const st::TourSpot& s = pick.spots[n];
    table.rows.push_back(
        {name + "-" + std::to_string(n + 1),
         to_fixed(s.origin[0], 0) + " " + to_fixed(s.origin[1], 0) + " " + to_fixed(s.origin[2], 0),
         to_fixed(s.pitch, 0) + " " + to_fixed(s.yaw, 0), std::to_string(s.materials),
         std::to_string(s.fresh)});
  }
  lab.metric(name + ".places", pick.places, "count");
  lab.metric(name + ".materials-shown", pick.shown, "count");
  lab.metric(name + ".materials-seen", pick.seen, "count");
  if (folder.empty()) return;
  std::error_code ec;
  fs::create_directories(folder, ec);
  std::ofstream(fs::path(folder) / (name + ".spots"), std::ios::binary)
      << st::tour_text(name, pick.spots);
}

// The original's pictures with their holes painted black, and the views that have any.
void holes(gl::Lab& lab, const std::string& folder, const std::vector<std::string>& maps) {
  gl::LabTable table{"Where the original drew nothing", {"view", "of the frame, %"}, {}};
  int pictures = 0;
  std::error_code ec;
  std::vector<fs::path> paths;
  for (const fs::directory_entry& e : fs::directory_iterator(folder, ec)) paths.push_back(e.path());
  std::sort(paths.begin(), paths.end());
  for (const fs::path& path : paths) {
    const std::string view = path.stem().string();
    if (path.extension() != ".png" ||
        std::find(maps.begin(), maps.end(), view.substr(0, view.rfind('-'))) == maps.end())
      continue;
    std::optional<gl::Picture> picture = gl::read_png(path.string());
    if (!picture) continue;  // the comparison names a picture it cannot read
    ++pictures;
    const size_t found = st::paint_holes(picture->rgba);
    if (found == 0) continue;
    if (!gl::write_png(path.string(), *picture))
      lab.fail("se-map-tour: --holes: " + path.string() + " was not written",
               "Make the folder writable, or free some disk. Skill: classic-compare.");
    table.rows.push_back(
        {view, to_fixed(100.0 * double(found) / (double(picture->width) * picture->height), 2)});
  }
  if (pictures == 0)
    lab.fail("se-map-tour: --holes=" + folder + " holds no picture of --maps",
             "Name the folder original_tour.sh wrote its pictures to. Skill: classic-compare.");
  lab.metric("views-with-holes", double(table.rows.size()), "count", Det::measured);
  lab.table(table, Det::measured);
}

// The views whose eye was the player's own: a scene's camera, or a spot the game moved him from,
// is no view of the place asked for, and its score says nothing.
void hold_eyes(gl::Lab& lab, const std::vector<lm::View>& views) {
  for (const lm::View& v : views) {
    const float off =
        std::max(std::abs(v.eye.eye[0] - v.origin[0]), std::abs(v.eye.eye[1] - v.origin[1]));
    if (off <= 8) continue;
    lab.fail("se-map-tour: in the original's " + v.id + " the eye is " + to_fixed(off, 0) +
                 " units from the player: a scene's camera held it",
             "Let the map's opening scene run out before the first spot (original_tour.sh's "
             "kOpening), and take the pictures again. Skill: classic-compare.");
  }
}

void run(gl::Lab& lab) {
  const std::string install = lab.arg("install"), plan_to = lab.arg("plan"), orig = lab.arg("orig");
  const std::vector<std::string> maps = split(lab.arg("maps"));
  if (const std::string cleared = lab.arg("holes"); !cleared.empty()) {
    holes(lab, cleared, maps);
    return;
  }
  std::string error;
  gl::LabTable spots{"The spots picked", {"view", "origin", "pitch yaw", "materials", "new"}, {}};

  std::vector<st::TourScore> scores;
  for (const std::string& folder : split(lab.arg("scores")))
    if (!read_scores(folder, scores, error))
      lab.fail("se-map-tour: --scores: " + error,
               "Name the folder a world lab wrote (its --out, then its id). Skill: "
               "classic-compare.");

  if (install.empty() && !orig.empty())
    for (const std::string& name : maps) hold_eyes(lab, lm::views_of(lab, orig, name, 0));

  if (install.empty() && scores.empty() && orig.empty()) {
    std::vector<uint8_t> bytes;
    ge::bsp::Map halls;
    if (!ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bytes, &error) ||
        !ge::bsp::read_bsp(bytes, &halls, &error)) {
      lab.fail("se-map-tour: the sample halls: " + error, "Read the reason above. Skill: bsp.");
      return;
    }
    plan(lab, "halls", halls, kRows[0].eye, plan_to, spots);
    lab.table(spots);
    return;
  }

  std::vector<Drawn> drawn;
  if (!install.empty()) {
    const auto* game = std::find_if(std::begin(kRows), std::end(kRows),
                                    [&](const Row& r) { return r.id == lab.arg("game"); });
    const cc::Profile* content = cc::find_profile(lab.arg("game"));
    if (game == std::end(kRows) || content == nullptr) {
      lab.fail("se-map-tour: --game=" + lab.arg("game") + " is no game with an original to run",
               "Pass --game=q1, q2, q3 or rtcw. Skill: classic-compare.");
      return;
    }
    if (maps.empty() || (plan_to.empty() && orig.empty())) {
      lab.fail("se-map-tour: --install needs --maps=<a,b> and --plan=<folder> or --orig=<folder>",
               "Run games/shooters_edge/labs/original_tour.sh, which passes them. Skill: "
               "classic-compare.");
      return;
    }
    if (!orig.empty() && !game->drawn) {
      lab.fail("se-map-tour: " + lab.arg("game") + "'s maps are drawn by its own world lab",
               "Run se-" + lab.arg("game") + "-world --orig=" + orig +
                   ", then this lab with --scores=<its report's folder>. Skill: classic-compare.");
      return;
    }
    std::unique_ptr<ge::gpu::Device> device;
    if (!orig.empty()) {
      device = ge::gpu::create_device({.label = "se-map-tour", .validation = 1});
      if (!device) {
        lab.fail("se-map-tour: no GPU device to draw ours on",
                 "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
        return;
      }
    }
    for (const std::string& name : maps) {
      cl::SearchPath files;
      // A match's maps lie in packs the game's multiplayer program reads (load_order.hpp).
      const bool match = content->id == "rtcw" && name.starts_with("mp_");
      if (!open_files(install, *content, match, files, error)) {
        lab.fail("se-map-tour: the files did not mount: " + error,
                 "Point --install at the folder that holds " + std::string(content->base_dir) +
                     "/. Skill: classic.");
        return;
      }
      if (!plan_to.empty()) {
        const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, name, error);
        if (map)
          plan(lab, name, map->bsp.map, game->eye, plan_to, spots);
        else
          lab.fail("se-map-tour: " + error, "Name a map the install holds. Skill: classic.");
        continue;
      }
      std::vector<lm::View> views = lm::views_of(lab, orig, name, game->eye);
      std::erase_if(views, [](const lm::View& v) { return v.original.width == 0; });
      if (views.empty()) {
        lab.fail(
            std::string("se-map-tour: ").append(orig).append(" holds no picture of ").append(name),
            "Read the original's log beside it (original_tour.sh). Skill: classic-compare.");
        continue;
      }
      hold_eyes(lab, views);
      if (!draw_map(lab, *device, files, *game, name, views, drawn, error))
        lab.fail(std::string("se-map-tour: ").append(name).append(" was not drawn: ").append(error),
                 "Read the gpu: lines above. Skill: render.");
    }
    if (!plan_to.empty()) {
      lab.table(spots);
      return;
    }
  }
  for (const Drawn& one : drawn) scores.push_back(one.score);
  if (scores.empty()) return;
  tell(lab, scores);
  std::sort(drawn.begin(), drawn.end(), [](const Drawn& a, const Drawn& b) {
    return a.score.within16 != b.score.within16 ? a.score.within16 < b.score.within16
                                                : a.score.view < b.score.view;
  });
  const auto most = std::min(drawn.size(), size_t(std::max(0.0, lab.arg_num("sheets"))));
  for (size_t n = 0; n < most; ++n) {
    const st::TourScore& s = drawn[n].score;
    lab.shot({s.view,
              s.view + ": " + to_fixed(s.within16, 1) + "% WITHIN 16 LEVELS",
              "Left the original's own picture, middle ours from the same eye at the same moment, "
              "right where they part.",
              "The right pane black: every pixel within 4 levels of the original's.",
              {{"map", s.map}, {"within 4", to_fixed(s.within4, 2) + "%"}}},
             drawn[n].sheet, Det::measured);
  }
}

const gl::LabSpec kSpec{
    "se-map-tour",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world/world_draw.hpp against the original games' own pictures",
    "classic-compare",
    "Does a classic game's map look as the original drew it from every part of the map, and which "
    "views are furthest off?",
    {{"install", "", "the folder that holds the game's own folder of packs; empty: the halls"},
     {"game", "q1", "whose maps: q1, q2, q3 or rtcw"},
     {"maps", "", "the maps, a comma between"},
     {"views", "8", "with --plan: how many spots a map"},
     {"plan", "", "a folder: write <map>.spots there, the views for the original to be walked to"},
     {"orig", "",
      "a folder of the original's pictures, <map>-<n>.png and .json: ours held to them"},
     {"holes", "",
      "a folder of the original's pictures: what it left undrawn there painted black, and told"},
     {"scores", "",
      "reports of the games' own world labs (their folders, a comma between), put in the table"},
     {"sheets", "8", "how many of the worst views are laid beside the original's"},
     {"hold", "0", "fail when a view is under this share within 16 levels, %"}},
    "--views=4",
    run,
};
GE_LAB(kSpec);

}  // namespace
