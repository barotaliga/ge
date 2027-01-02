// The web viewer's preview mode (preview.hpp).
//
// ge:summary The web viewer's preview mode: the still player drawn again as the settings change
// ge:keywords web preview settings still-scene preview_in_page page_commands
// ge:skill net shooter
#include "shooters_edge/web/preview.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/tv/still_scene.hpp"
#include "shooters_edge/client/tv/watched_player.hpp"
#include "shooters_edge/client/window/page_look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/web/finer_look.hpp"
#include "shooters_edge/web/page_size.hpp"
#include "web/browser.hpp"

namespace shooters_edge::web {

namespace cl = shooters_edge::client;

namespace {

// How long after a change the picture is still drawn: the weapon coming up, a frame that reads the
// last one. After it a frame is drawn every `kIdleS`, for what in a map moves by itself.
constexpr double kSettleS = 1.5, kIdleS = 0.25;

int fail(const std::string& line, const std::string& detail) {
  std::fprintf(stderr, "shooters_edge_viewer: %s\n", detail.c_str());
  ge::web::say(line);
  return 1;
}

}  // namespace

int preview_in_page(const ge::web::ViewerArgs& args, const cl::SearchPath& files,
                    ge::web::FileStore& kept, const char* canvas) {
  const cl::GameAdapter& game = cl::adapter_of(args.game);
  std::string error;
  const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, args.map, error);
  if (!map) return fail("The preview has nothing to show.", error);
  const cl::StillPlace at = cl::still_place(game.game->id, args.map, map->bsp.map);
  const std::unique_ptr<ge::gpu::Device> device = ge::gpu::create_device();
  ge::platform::NativeWindow page;
  page.kind = ge::platform::NativeWindow::Kind::canvas;
  page.canvas = canvas;
  ge::gpu::Surface surface;
  uint32_t w = 0, h = 0;
  ge::web::canvas_size(canvas, w, h);
  if (!device || w == 0 || h == 0 || !surface.create(*device, page))
    return fail("This browser cannot draw the game.", "no device or no canvas");
  surface.configure(*device, w, h);

  cl::WatchedPlayer player;
  cl::PageSettings set(player.hud());
  set.run(ge::web::page_config());
  cl::PageLook look(page_look());
  look.step(set, player.hud(), player.held());
  FinerLook finer(args, kept);
  finer.plain(look.classic());
  finer.first();
  const cl::DemoState s = cl::still_state(at, game);
  cl::MapLoad made;
  cl::WorldDrawPtr world;

  double changed_s = 0, drawn_s = 0;
  for (uint64_t frame = 0;;) {
    const double now_s = ge::web::next_frame() / 1000;
    for (const std::string& line : ge::web::page_commands()) {
      set.run(line);
      changed_s = now_s;
    }
    if (follow_page_size(canvas, *device, surface, w, h, {world.get()})) changed_s = now_s;
    const bool restyled = look.step(set, player.hud(), player.held());
    finer.plain(look.classic());
    if (finer.step(now_s) || restyled) {
      world.reset();
      player.forget();
    }
    if (!world) {
      player.open(files, game);
      world = cl::create_world_draw(*device, files, *map, w, h, surface.format(), look.picture,
                                    player.weapons(), error, cl::demo_models(s, made), game);
      if (!world) return fail("This browser cannot draw the game.", error);
      changed_s = now_s;
      ge::web::say("");
    }
    if (now_s - changed_s > kSettleS && now_s - drawn_s < kIdleS) continue;
    const double dt = std::min(now_s - drawn_s, 0.1);
    const wgpu::TextureView target = surface.acquire(*device);
    if (!target) continue;
    drawn_s = now_s;
    ge::render::FrameView view = cl::demo_view(s, set.fov_y(), now_s);
    view.frame = frame++;
    ge::ui::DrawList overlay;
    const cl::StillFrame f = cl::still_frame(player, s, view, now_s, dt, static_cast<int>(w),
                                             static_cast<int>(h), overlay);
    cl::draw_world(*device, *world, view, f.fx, f.hand, dt, overlay, target);
    surface.present();
  }
}

}  // namespace shooters_edge::web
