// games/shooters_edge/client/world/world_draw_warm.cpp (with an adapter): a map's world warmed up
// before it is shown has drawn what a shot draws (its specks' step and the pass they are laid in),
// so the player's first shot finds it ready; and nothing of that shot is left: the first frame
// shown is the one a world never warmed shows, byte for byte in the classic look.
//
// ge:summary Test for warm_world: a shot's passes drawn before the first frame, no trace left
// ge:keywords test warm_world warm-up first-shot stall freeze particles first-frame
// ge:skill render perf testing
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/particles.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/world/world_draw.hpp"

namespace {

namespace br = ge::bsp;
namespace sc = shooters_edge::client;

constexpr uint32_t kW = 96, kH = 64;

bool drew(const sc::WorldDraw& w, std::string_view pass) {
  const ge::render::FrameStats& s = sc::world_stats(w);
  for (int i = 0; i < s.count; ++i) {
    const ge::render::PassStat& p = s.passes[static_cast<size_t>(i)];
    if (p.name == pass && (p.draws > 0 || p.dispatches > 0)) return true;
  }
  return false;
}

}  // namespace

TEST(a_warmed_world_has_drawn_a_shot_and_shows_none_of_it) {
  const std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  if (!device) return;
  std::string error;
  std::vector<uint8_t> bytes;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error), error);
  const std::unique_ptr<sc::LoadedMap> map = sc::map_from_bytes(bytes, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;

  ge::classic::look::Picture picture;
  picture.classic = true;
  const ge::classic::content::SearchPath files;
  const auto make = [&] {
    sc::WorldDrawPtr w = sc::create_world_draw(*device, files, *map, kW, kH,
                                               wgpu::TextureFormat::RGBA8Unorm, picture, {}, error);
    CHECK_MSG(w != nullptr, error);
    return w;
  };
  const sc::WorldDrawPtr plain = make(), warmed = make();
  if (!plain || !warmed) return;
  ge::render::FrameView view;
  view.fov_y = 1.2;
  view.eye[0] = 6, view.eye[1] = 2, view.eye[2] = 5;

  bool ready = false;
  for (int i = 0; i < 40 && !ready; ++i) ready = sc::warm_world(*device, *warmed, view, 2, i == 39);
  CHECK(ready);
  CHECK(drew(*warmed, "particles.sim"));
  CHECK(drew(*warmed, "over"));
  CHECK(ge::render::live_particles(sc::world_particles(*device, *warmed)) == 0);

  const ge::gpu::Target out = ge::gpu::create_target(*device, "warm-test", kW, kH);
  const auto frame = [&](sc::WorldDraw& w) {
    sc::draw_world(*device, w, view, {}, nullptr, 0, {}, out.view);
    return ge::gpu::read_now(*device, out).rgba;
  };
  CHECK(frame(*plain) == frame(*warmed));
  CHECK(!drew(*warmed, "over"));

  // A speck in the air stays there from frame to frame, and goes with its moment on a jump.
  sc::FxFrame fx;
  ge::render::Particle speck{};
  speck.life = 100, speck.size = 0.1f, speck.opacity = 1;
  fx.births.push_back(speck);
  const auto in_the_air = [&] {
    sc::draw_world(*device, *plain, view, fx, nullptr, 0.01, {}, out.view);
    fx.births.clear();
    return ge::render::live_particles(sc::world_particles(*device, *plain));
  };
  CHECK(in_the_air() == 1);
  CHECK(in_the_air() == 1);
  fx.jumps = 1;
  CHECK(in_the_air() == 0);
  CHECK(device->errors.load() == 0);
}
