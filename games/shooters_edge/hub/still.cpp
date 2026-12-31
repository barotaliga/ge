// A map's still for the hub: the intermission view in the classic look, and its key (still.hpp).
//
// ge:summary A map's still drawn in the classic look; its key off the map and the code stamp
// ge:keywords hub still draw_still still_key classic-look r_enhance source-stamp lavapipe
// ge:skill net render shooter
// ge:test tests/shooters_edge_hub_cards_test.cpp
#include "shooters_edge/hub/still.hpp"

#include <cstdio>
#include <memory>
#include <mutex>

#include "gpu/device.hpp"
#include "shooters_edge/client/content/map_still.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "stamps/still_code_stamp.hpp"

namespace shooters_edge::hub {

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;

namespace {

uint64_t fnv(uint64_t h, const void* data, size_t n) {
  const auto* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
  return h;
}

// One device for every still (made on first use, on the stills' worker).
std::mutex device_mu;
std::unique_ptr<ge::gpu::Device> device;

}  // namespace

std::string still_key(std::string_view content, std::string_view game, std::string_view map,
                      int width, int height) {
  cl::SearchPath files;
  std::string error;
  const std::vector<uint8_t> bytes = open_hub_map(content, game, map, files, error);
  if (bytes.empty()) return "";
  uint64_t h = 14695981039346656037ull;
  h = fnv(h, bytes.data(), bytes.size());
  h = fnv(h, kStillCodeStamp, sizeof kStillCodeStamp);
  const int size[2] = {width, height};
  h = fnv(h, size, sizeof size);
  char out[17];
  std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(h));
  return out;
}

bool draw_still(std::string_view content, std::string_view game, std::string_view map, int width,
                int height, std::vector<uint8_t>& rgba, std::string& error) {
  cl::SearchPath files;
  const std::vector<uint8_t> bytes = open_hub_map(content, game, map, files, error);
  if (bytes.empty()) return false;
  std::lock_guard<std::mutex> l(device_mu);
  if (!device) device = ge::gpu::create_device({.label = "hub.still"});
  if (!device) {
    error = "no GPU adapter (install Mesa's Vulkan drivers for lavapipe)";
    return false;
  }
  return cl::draw_map_still(*device, files, cl::adapter_of(*pf::find_game(game)), bytes,
                            std::string(map), width, height, rgba, error);
}

}  // namespace shooters_edge::hub
