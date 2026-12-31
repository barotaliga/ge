// games/shooters_edge/client/held/world_held_classic.cpp (with an adapter): one of our own weapons
// held in a 46 map's classic picture (r_quality 0) shows in the middle of the frame, where it is
// held, and nowhere else; put away, the frame is the one before it byte for byte.
//
// ge:summary Test for our held weapon over a 46 map's classic picture: drawn, in place, taken away
// ge:keywords test held-weapon classic-picture quality-0 v46 encode_held_classic draw_world
// ge:skill shooter render testing
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace sc = shooters_edge::client;
namespace vm = ge::viewmodel;

constexpr uint32_t kW = 96, kH = 64;

// A bright red plate 10 cm to a side, half a metre in front of the eye, facing it on both sides.
vm::HeldModel plate() {
  vm::HeldModel m;
  vm::HeldFrame f;
  for (const float side : {-1.0f, 1.0f}) {
    for (int i = 0; i < 4; ++i) {
      const float x = i % 2 == 0 ? -0.05f : 0.05f, y = i < 2 ? -0.05f : 0.05f;
      f.positions.insert(f.positions.end(), {x, y, 0.5f});
      f.normals.insert(f.normals.end(), {0, 0, side});
      m.colour.insert(m.colour.end(), {0.9f, 0.05f, 0.05f});
    }
  }
  m.frames.push_back(f);
  m.indices = {0, 1, 2, 2, 1, 3, 4, 6, 5, 5, 6, 7};
  return m;
}

size_t changed(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, bool middle) {
  size_t n = 0;
  for (uint32_t y = 0; y < kH; ++y) {
    for (uint32_t x = 0; x < kW; ++x) {
      const bool in = x >= kW / 4 && x < kW * 3 / 4 && y >= kH / 4 && y < kH * 3 / 4;
      const size_t at = (size_t{y} * kW + x) * 4;
      if (in == middle && (a[at] != b[at] || a[at + 1] != b[at + 1] || a[at + 2] != b[at + 2])) ++n;
    }
  }
  return n;
}

}  // namespace

TEST(our_held_weapon_shows_in_a_46_maps_classic_picture) {
  const std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  if (!device) return;
  std::string error;
  cc::SearchPath files;
  std::vector<uint8_t> bytes;
  auto set = cc::q3_set_fixture(error);
  for (const auto& f : set)
    if (f.first == std::string("maps/") + cc::kFixtureMap + ".bsp") bytes = f.second;
  CHECK_MSG(cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error), error);
  const std::unique_ptr<sc::LoadedMap> map = sc::map_from_bytes(bytes, cc::kFixtureMap, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  map->from_file = true;

  ge::classic::look::Picture picture;
  picture.classic = true;
  const std::vector<vm::HeldModel> weapons(1, plate());
  constexpr auto kFormat = wgpu::TextureFormat::RGBA8Unorm;
  const sc::WorldDrawPtr world =
      sc::create_world_draw(*device, files, *map, kW, kH, kFormat, picture, weapons, error, {},
                            sc::adapter_of(std::string_view("q3")));
  CHECK_MSG(world != nullptr, error);
  if (!world) return;
  const ge::gpu::Target out = ge::gpu::create_target(*device, "held-classic-test", kW, kH);

  ge::render::FrameView view;
  view.fov_y = 1.2;
  const sc::FxFrame fx;
  shooters_edge::view::HandFrame hand;
  hand.weapon = static_cast<shooters_edge::view::Weapon>(0);
  const auto frame = [&](const shooters_edge::view::HandFrame* held) {
    sc::draw_world(*device, *world, view, fx, held, 0, {}, out.view);
    return ge::gpu::read_now(*device, out).rgba;
  };
  const std::vector<uint8_t> bare = frame(nullptr), held = frame(&hand);
  CHECK(changed(bare, held, true) > 20);
  CHECK(changed(bare, held, false) == 0);
  // Red where it is held: the middle of the frame.
  const size_t middle = (size_t{kH / 2} * kW + kW / 2) * 4;
  CHECK(held[middle] > held[middle + 1] + 20);
  hand.drawn = false;
  CHECK(frame(&hand) == bare);
  CHECK(frame(nullptr) == bare);
  CHECK(device->errors.load() == 0);
}
