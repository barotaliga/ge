// The rows of the staging lab's games (stage_hooks.hpp).
//
// ge:summary The registry of the games se-stage can stage, and the box test their hooks share
// ge:keywords lab se-stage stage-hooks registry add_stage_game stage_within
// ge:skill labs shooter
#include "shooters_edge/labs/stage_hooks.hpp"

#include <algorithm>
#include <fstream>
#include <map>

#include "brush/write.hpp"

namespace shooters_edge::labs {

namespace {
std::map<std::string, StageHooks, std::less<>>& rows() {
  static std::map<std::string, StageHooks, std::less<>> all;
  return all;
}
}  // namespace

bool add_stage_game(const StageHooks& row) {
  return rows().emplace(std::string(row.id), row).second;
}

const StageHooks* stage_hooks(std::string_view id) {
  const auto found = rows().find(id);
  return found == rows().end() ? nullptr : &found->second;
}

std::vector<std::string> stage_games() {
  std::vector<std::string> out;
  for (const auto& [id, row] : rows()) out.push_back(id);
  return out;
}

bool stage_within(ge::shooter::Vec3f at, float radius, ge::shooter::Vec3f lo,
                  ge::shooter::Vec3f hi) {
  const ge::shooter::Vec3f nearest{std::clamp(at.x, lo.x, hi.x), std::clamp(at.y, lo.y, hi.y),
                                   std::clamp(at.z, lo.z, hi.z)};
  return ge::shooter::length(at - nearest) <= radius;
}

std::string stage_hall(const std::filesystem::path& base, ge::brush::Family family,
                       const std::vector<StageKeys>& things, std::string& error) {
  namespace br = ge::brush;
  const auto box = [](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return br::box_brush(lo, hi);
  };
  br::BrushWorld w;
  w.models.push_back({
      box(-16, -16, -16, 528, 528, 0),
      box(-16, -16, 256, 528, 528, 272),
      box(-16, -16, 0, 0, 528, 256),
      box(512, -16, 0, 528, 528, 256),
      box(0, -16, 0, 512, 0, 256),
      box(0, 512, 0, 512, 528, 256),
      box(240, 0, 0, 272, 160, 256),
      box(240, 240, 0, 272, 512, 256),
      box(240, 160, 112, 272, 240, 256),
  });
  w.models.push_back({box(244, 160, 0, 268, 240, 112)});
  w.models.push_back({box(0, 60, 24, 8, 100, 64)});
  w.models.push_back({box(160, 400, 0, 208, 448, 48)});
  const auto put = [&w](StageKeys keys) {
    br::Entity e;
    e.pairs = std::move(keys);
    w.entities.push_back(std::move(e));
  };
  for (const char* at : {"120 200 32", "120 320 32", "400 200 32", "400 400 32"})
    put({{"classname", "info_player_deathmatch"}, {"origin", at}});
  put({{"classname", "info_player_start"}, {"origin", "400 320 32"}});
  for (size_t i = 0; i < things.size(); ++i) {
    StageKeys keys = things[i];
    keys.emplace_back("model", "*" + std::to_string(i + 1));
    put(std::move(keys));
  }
  std::vector<uint8_t> bytes;
  if (!br::write_brush_world(w, &bytes, &error, family)) return {};
  std::error_code ec;
  std::filesystem::create_directories(base / "maps", ec);
  std::ofstream out(base / "maps" / "stage.bsp", std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  if (!out) {
    error = "cannot write " + (base / "maps" / "stage.bsp").string();
    return {};
  }
  return "stage";
}

}  // namespace shooters_edge::labs
