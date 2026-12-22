// ge:summary Return to Castle Wolfenstein's own screen over a frame of its recordings and servers
// ge:keywords rtcw game-screen hud-window letterbox cutscene-lens play-files crosshair-settings
// ge:skill ui shooter
// ge:test tests/rtcw_game_screen_test.cpp
#include "shooters_edge/rtcw/client/rtcw_game_screen.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include "camera/pose.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"

namespace shooters_edge::client {

extern const ClientModule rtcw_client_module;  // rtcw_module.cpp

namespace {

constexpr float kWide = 640, kHigh = 480;
constexpr float kBand = 36;  // a scene's black bands: 85 of 100 of the height is seen

}  // namespace

RtcwGameScreen::RtcwGameScreen(const ClientModule& m, const ScreenSetup& setup)
    : GameScreen(m),
      pages(art, setup.binds, setup.console),
      files_(setup.files),
      shared_2d_(setup.shared_2d) {
  if (setup.console == nullptr) return;
  using ge::console::Args, ge::console::Console;
  setup.console->add_command("notebook",
                             "notebook: Opens the notebook, in a campaign that has one.",
                             [this](Console&, const Args&) { pages.open_notebook(); });
  setup.console->add_command("credits", "credits: Ends the game with its credits.",
                             [this](Console&, const Args&) { pages.roll_credits(); });
}

void RtcwGameScreen::set_aside() {
  if (opened_) rtcw_play_files(nullptr);
  opened_ = false;
  pages.close();
  art = {};
  on = {};
}

void RtcwGameScreen::pictures(const ClassicPictures& pics) {
  cache_ = pics.enhanced ? pics.cache : std::filesystem::path{};
  opened_ = false;  // the files are another game's, or their pictures are
}

void RtcwGameScreen::open_files() {
  if (opened_ || files_ == nullptr) return;
  opened_ = true;
  open_rtcw_hud_art(art, *files_, cache_);
  auto files = std::make_shared<RtcwPlayFiles>();
  files->open = [from = *files_](const std::string& name, std::string& out) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(from, name, store);
    out.assign(bytes.begin(), bytes.end());
    return !bytes.empty();
  };
  files->has = [from = *files_](const std::string& name) {
    std::vector<uint8_t> store;
    return !find_file(from, name, store).empty();
  };
  files->words = art.words;
  std::string why;  // a script the packs lack is silent
  read_rtcw_sound_book(files->open, &files->sounds, &why);
  pages.read(files->open);
  rtcw_play_files(std::move(files));
}

bool RtcwGameScreen::draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map,
                                  int width, int height) {
  if (game != module->id) return false;
  // The level's first words are read with the packs' texts and sounds at hand.
  open_files();
  return !map.empty() && pages.draw_loading(dl, map, width, height);
}

bool RtcwGameScreen::demo_fov_y(const DemoState& ds, double /*own*/, bool /*recording*/,
                                int /*width*/, int /*height*/, double& out) const {
  const RtcwDemoView* view = rtcw_demo_view(ds);
  if (view == nullptr) return false;
  constexpr double kLevelOver = 90, kRadians = std::numbers::pi / 180;
  const bool scene = view->camera && view->fov > 0;
  const bool lens = !scene && !ds.intermission && view->lens > 0;
  if (!scene && !lens && !ds.intermission) return false;
  const double across = scene ? double(view->fov) : lens ? double(view->lens) : kLevelOver;
  out = ge::camera::fov_y_of(across * kRadians, kWide / kHigh);
  return true;
}

int32_t RtcwGameScreen::clock(const RtcwDemoView& view, double t) {
  constexpr double kMost = 100;  // ms: a stream that stopped holds the clock
  if (view.time_ms != told_ms_) told_ms_ = view.time_ms, told_at_ = t;
  return view.time_ms + int32_t(std::clamp((t - told_at_) * 1000, 0.0, kMost));
}

bool RtcwGameScreen::draw_recorded(ge::ui::DrawList& dl, const DemoState& ds,
                                   const ge::hud::NetHistory* lag, int /*unanswered*/, double t,
                                   int width, int height, std::string_view /*centre*/,
                                   const ge::hud::CrosshairSettings* crosshair) {
  const RtcwDemoView* view = rtcw_demo_view(ds);
  if (view == nullptr) return false;
  open_files();
  if (lag != nullptr)
    pages.follow(*view, ds.map, ds.levels);
  else if (view->waits)
    rtcw_play_starts();
  // The note goes once the notebook was read.
  hud::RtcwHudMemory memory = view->hud;
  if (lag != nullptr) memory.note = pages.pages.notebook.news;
  ops.clear();
  const int draw_2d = shared_2d_ != nullptr ? shared_2d_->draw2d : 2;
  hud::RtcwHudInput in;
  in.player = &view->player;
  in.memory = &memory;
  in.words = &art.words;
  in.time = clock(*view, t);
  in.camera = view->camera;
  in.on = on;
  in.on.draw_2d = on.draw_2d && draw_2d != 0;
  in.on.status = on.status && draw_2d != 1;
  if (crosshair == nullptr) {
    in.on.crosshair = 0;
  } else {
    in.on.crosshair_size = std::clamp(on.crosshair_size * float(crosshair->size), 1.0f, kHigh);
    in.on.crosshair_alpha = float(crosshair->alpha);
    in.on.crosshair_x = on.crosshair_x + float(crosshair->offset[0]);
    in.on.crosshair_y = on.crosshair_y + float(crosshair->offset[1]);
  }
  if (view->camera)
    for (const float y : {0.0f, kHigh - kBand}) {
      hud::RtcwHudOp& band = ops.emplace_back();
      band.kind = hud::RtcwHudOp::Kind::fill;
      band.at = {0, y, kWide, kBand};
      band.tint = {0, 0, 0, 1};
    }
  hud::rtcw_hud_ops(art.file, in, ops);
  draw_rtcw_hud(dl, art, ops, width, height);
  draw_screen_graph(dl, graph_, shared_2d_, t, width, height, std::max(1, height / 480));
  return true;
}

std::unique_ptr<GameScreen> make_rtcw_screen(const ScreenSetup& setup) {
  return std::make_unique<RtcwGameScreen>(rtcw_client_module, setup);
}

}  // namespace shooters_edge::client
