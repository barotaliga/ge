// A map's still drawn by the window's world draw, and the program that writes one (map_still.hpp).
//
// ge:summary draw_map_still and -mapstill: a map from its intermission view in the classic look
// ge:keywords draw_map_still map_still_main mapstill classic-look r_enhance world-draw png beside
// ge:skill shooter render
#include <cmath>
#include <filesystem>
#include <memory>

#include "bsp/read.hpp"
#include "console/console.hpp"
#include "core/output.hpp"
#include "core/side_work.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/png.hpp"
#include "render/view.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/borrowed_textures.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/map_still.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace pf = shooters_edge::profiles;

bool draw_map_still(ge::gpu::Device& device, const SearchPath& files, const GameAdapter& adapter,
                    std::span<const uint8_t> bytes, const std::string& map, int width, int height,
                    std::vector<uint8_t>& rgba, std::string& error) {
  ge::bsp::Map read;
  if (!ge::bsp::read_bsp(bytes, &read, &error)) return false;
  const std::vector<StillView> views = still_views(read);
  std::vector<uint8_t> dressed(bytes.begin(), bytes.end());
  ge::classic::content::borrow_textures(files.vfs, map, dressed);
  auto loaded = map_from_bytes(dressed, map, error);
  if (!loaded) return false;

  // The classic look, classic enhance off, everything else the defaults.
  shooters_edge::look::Picture picture;
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, picture);
  con.execute("vid_classic 1; r_enhance 0\n");
  shooters_edge::look::apply_enhance(picture, con.cvars());

  const auto w = static_cast<uint32_t>(width), h = static_cast<uint32_t>(height);
  WorldDrawPtr world =
      create_world_draw(device, files, *loaded, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                        error, {}, adapter);
  if (!world) return false;
  ge::gpu::Target out = ge::gpu::create_target(device, "map.still", w, h);
  double best = -1;
  for (const StillView& at : views) {
    ge::render::FrameView view;
    const ge::camera::Vec3 eye = engine_point({at.origin[0], at.origin[1], at.origin[2]});
    view.eye[0] = eye.x;
    view.eye[1] = eye.y;
    view.eye[2] = eye.z;
    view.heading = engine_heading(at.yaw);
    view.pitch = engine_pitch(at.pitch);
    // The classic 90 degrees across, the height what the picture's shape leaves of it.
    view.fov_y = 2 * std::atan(double(h) / double(w));
    view.time_s = 1;
    const FxFrame fx;
    // Two frames: the first fills the history a frame reads (the sky's tables, the cull's depth).
    for (int k = 0; k < 2; k++) draw_world(device, *world, view, fx, nullptr, 0, {}, out.view);
    std::vector<uint8_t> drawn = ge::gpu::read_now(device, out).rgba;
    // The first view that shows something, else the brightest of them.
    const double light = still_light(drawn);
    if (light > best) {
      best = light;
      rgba = std::move(drawn);
    }
    if (best >= kStillBlack) break;
  }
  return rgba.size() == size_t(w) * size_t(h) * 4;
}

int map_still_main(const Args& args, const SearchPath& open) {
  if (args.beside != 0) ge::core::give_way();  // before the device: its threads give way too
  const auto refuse = [&](const std::string& why) {
    ge::core::output::error("shooters_edge: -mapstill " + args.mapstill + ": " + why +
                            "; see docs/shooters-edge.md");
    return 2;
  };
  const pf::GameProfile* game = pf::find_game(args.profile);
  if (game == nullptr) return refuse("no game \"" + args.profile + "\"");
  std::string error;
  std::vector<uint8_t> store;
  const std::string name =
      ge::classic::content::asset_path(pf::content_of(*game).maps, args.mapstill);
  // A map of the game's other program (load_order.hpp's `two_programs`) is drawn from its packs.
  std::span<const uint8_t> bytes = find_file(open, name, store);
  SearchPath apart;
  const ge::classic::content::Profile& content = pf::content_of(*game);
  const bool other =
      bytes.empty() && ge::classic::content::two_programs(content) &&
      open_game_dir(args.basedir, args.game, apart, error, content, !open.multiplayer);
  const SearchPath& files = other ? apart : open;
  if (other) bytes = find_file(files, name, store);
  if (bytes.empty()) return refuse("the game's files hold no '" + name + "'");
  auto device = ge::gpu::create_device({.label = "mapstill", .validation = 0});
  if (!device) return refuse("no GPU device");
  ge::lab::Picture pic;
  pic.width = args.width & ~1, pic.height = args.height & ~1;
  if (!draw_map_still(*device, files, adapter_of(*game), bytes, args.mapstill, pic.width,
                      pic.height, pic.rgba, error))
    return refuse(error);
  // Whole under its name or not there: a window looks for it meanwhile.
  const fs::path file = args.video;
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  const fs::path part = file.string() + ".part";
  if (!ge::lab::write_file(part.string(), ge::lab::encode_png_rgb(pic.width, pic.height, pic.rgba)))
    return refuse("it could not be written to " + part.string());
  fs::rename(part, file, ec);
  if (ec) return refuse("it could not be put at " + file.string());
  return 0;
}

}  // namespace shooters_edge::client
