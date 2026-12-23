// The views a world lab draws a map from, and two frames compared (gpu_world_views.hpp).
//
// ge:summary World labs' views read from the original frames' folder or the map's starts
// ge:keywords lab view views_of starts_of frame_view parted brightness flat-json png
// ge:skill classic labs
#include "shooters_edge/labs/gpu_world_views.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numbers>
#include <system_error>
#include <utility>

#include "assets/image.hpp"
#include "camera/to_view.hpp"
#include "core/json_read.hpp"
#include "shooters_edge/client/view.hpp"

namespace ge::classic::labs {

namespace {

namespace fs = std::filesystem;
namespace br = ge::brush;
namespace gl = ge::lab;

std::string slurp(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

// The views of `folder`: every <name>.json with its <name>.png, in name order.
std::vector<View> views_of(gl::Lab& lab, const std::string& folder, const std::string& only_map,
                           float standing_eye) {
  std::vector<View> out;
  std::vector<fs::path> files;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(folder, ec)) {
    if (e.path().extension() == ".json") files.push_back(e.path());
  }
  std::sort(files.begin(), files.end());
  for (const fs::path& file : files) {
    ge::core::FlatJson json;
    std::string error;
    if (!ge::core::read_flat(slurp(file), json, error, true)) {
      lab.fail(file.string() + " is not a view: " + error,
               "next: write it again with the game's shots script");
      continue;
    }
    const auto number = [&](const std::string& key, double fallback) {
      const auto it = json.find(key);
      return it != json.end() ? it->second.number : fallback;
    };
    View v;
    v.id = file.stem().string();
    v.map = json.count("state.map") != 0 ? json["state.map"].text : std::string();
    // The first game's program names the map by its file, maps/<name>.bsp.
    if (fs::path(v.map).extension() == ".bsp") v.map = fs::path(v.map).stem().string();
    if (v.map.empty() || (!only_map.empty() && v.map != only_map)) continue;
    for (int k = 0; k < 3; ++k) {
      v.eye.eye[k] = float(number("state.eye." + std::to_string(k), 0));
      v.origin[size_t(k)] = float(
          number("state.origin." + std::to_string(k), v.eye.eye[k] - (k == 2 ? standing_eye : 0)));
      v.velocity[size_t(k)] = float(number("state.velocity." + std::to_string(k), 0));
    }
    v.eye_height = float(number("state.viewheight", standing_eye));
    v.dead = number("state.health", 100) <= 0;
    v.program_clock = number("state.realtime", -1);
    v.eye.pitch = float(number("state.angles.0", 0));
    v.eye.yaw = float(number("state.angles.1", 0));
    v.eye.roll = float(number("state.angles.2", 0));
    v.eye.fov_x = float(number("state.fov.0", 90));
    v.eye.fov_y = float(number("state.fov.1", 73.74));
    v.eye.seconds = float(number("state.time", 0));
    fs::path png = file;
    png.replace_extension(".png");
    const std::string bytes = slurp(png);
    const auto* data = reinterpret_cast<const uint8_t*>(bytes.data());
    if (auto img = ge::assets::decode_png({data, bytes.size()})) {
      v.original = gl::Picture{img->width, img->height, std::move(img->rgba)};
    }
    out.push_back(std::move(v));
  }
  return out;
}

// The first `most` places a player starts at in `map`, as views from a standing eye.
std::vector<View> starts_of(const br::Map& map, const std::string& name, int most,
                            float standing_eye) {
  std::vector<View> out;
  for (const char* kind : {"info_player_deathmatch", "info_player_start"}) {
    for (const br::Entity& e : map.entities) {
      if (int(out.size()) >= most || e.get("classname") != kind) continue;
      View v;
      v.map = name;
      v.id = name + "-" + std::to_string(out.size() + 1);
      const char* at = e.get("origin").c_str();
      for (float& coord : v.eye.eye) {
        char* end = nullptr;
        coord = float(std::strtod(at, &end));
        at = end;
      }
      for (size_t k = 0; k < 3; ++k) v.origin[k] = v.eye.eye[k];
      v.eye.eye[2] += standing_eye;
      v.eye_height = standing_eye;
      v.eye.yaw = float(std::strtod(e.get("angle").c_str(), nullptr));
      out.push_back(std::move(v));
    }
    if (!out.empty()) break;
  }
  if (out.empty() && !map.models.empty()) {
    View v;
    v.map = name;
    v.id = name + "-1";
    for (int k = 0; k < 3; ++k) {
      v.eye.eye[k] = (map.models[0].mins[k] + map.models[0].maxs[k]) / 2;
      v.origin[size_t(k)] = v.eye.eye[k] - (k == 2 ? standing_eye : 0);
    }
    v.eye_height = standing_eye;
    out.push_back(std::move(v));
  }
  return out;
}

ge::camera::Pose eye_pose(const ge::brush::app::MaterialView& eye) {
  namespace cl = shooters_edge::client;
  const auto radians = [](float degrees) { return double(degrees) * (std::numbers::pi / 180.0); };
  ge::camera::Pose pose;
  pose.near_m = ge::render::FrameView{}.near_m;
  pose.eye = cl::engine_point({eye.eye[0], eye.eye[1], eye.eye[2]});
  pose.yaw = cl::engine_heading(eye.yaw);
  pose.pitch = cl::engine_pitch(eye.pitch);
  pose.roll = radians(eye.roll);
  pose.fov_y = radians(eye.fov_y);
  return pose;
}

ge::render::FrameView frame_view(const ge::brush::app::MaterialView& eye, double seconds) {
  ge::render::FrameView view;
  view.time_s = seconds;
  ge::camera::to_frame_view(eye_pose(eye), view);
  return view;
}

// How far two frames part at each pixel: black within 4 levels, amber within 16, red beyond.
gl::Picture parted(const gl::Picture& a, const gl::Picture& b, double* within4, double* within16,
                   double* mean) {
  gl::Picture out = gl::create_picture(a.width, a.height, {0, 0, 0});
  size_t close = 0, near = 0;
  double sum = 0;
  const size_t pixels = size_t(a.width) * size_t(a.height);
  for (size_t i = 0; i < pixels; ++i) {
    int most = 0;
    for (size_t c = 0; c < 3; ++c) {
      const int d = std::abs(int(a.rgba[i * 4 + c]) - int(b.rgba[i * 4 + c]));
      most = std::max(most, d);
      sum += d;
    }
    close += most <= 4;
    near += most <= 16;
    uint8_t* t = &out.rgba[i * 4];
    if (most > 16)
      t[0] = 230, t[1] = 40, t[2] = 40;
    else if (most > 4)
      t[0] = 200, t[1] = 150, t[2] = 30;
  }
  *within4 = pixels != 0 ? 100.0 * double(close) / double(pixels) : 0;
  *within16 = pixels != 0 ? 100.0 * double(near) / double(pixels) : 0;
  *mean = pixels != 0 ? sum / double(pixels * 3) : 0;
  return out;
}

// The picture's mean level, 0 .. 255, over its three colours.
double brightness(const gl::Picture& p) {
  uint64_t sum = 0;
  const size_t pixels = size_t(p.width) * size_t(p.height);
  for (size_t i = 0; i < pixels; ++i) sum += p.rgba[i * 4] + p.rgba[i * 4 + 1] + p.rgba[i * 4 + 2];
  return pixels != 0 ? double(sum) / double(pixels * 3) : 0;
}

}  // namespace ge::classic::labs
