// engine/render/slime.hpp: a thing in the acid pushes, boils and froths it by its matter and the
// look's bite, its first frame hits the surface once, one sunk deep hardly shows; the drops thrown
// off what is eaten and off a burst dome fall back onto the level; and on a device, the field boils
// where a body stands and nowhere else, dies down when it has gone, keeps its marbling, and runs
// the same twice.
//
// ge:summary Tests for the acid's field: contacts as pushes, the drops, the field on a device
// ge:keywords test render slime acid field slime_push slime_spatter reaction froth marbling gpu
// ge:skill render water testing
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/liquid.hpp"
#include "render/slime.hpp"
#include "water/contacts.hpp"
#include "water/liquids.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;

gw::Contact body(double x, double z, double t_in, gw::Matter matter = gw::Matter::flesh) {
  gw::Contact c;
  c.id = 7;
  c.body = 0;
  c.x = x;
  c.z = z;
  c.y = 0.4;
  c.depth = 0.6;
  c.height = 1.6;
  c.matter = matter;
  c.soaked = t_in;
  c.entered = t_in == 0;
  return c;
}

// A box of slime 12 m across round the origin, its top at 1 m.
gw::World pool() {
  ge::wind::Field field;
  field.mean = 1;
  gw::World world(field);
  gw::Hull h;
  h.planes = {{0, 1, 0, 1},  {0, -1, 0, 2}, {1, 0, 0, 6},
              {-1, 0, 0, 6}, {0, 0, 1, 6},  {0, 0, -1, 6}};
  const std::vector<gw::Hull> hulls{h};
  gw::Body& b =
      world.bodies[static_cast<size_t>(gw::add_volume(world, hulls, gw::liquid("slime")))];
  b.level = 1;
  b.box[0] = b.box[1] = -6;
  b.box[2] = b.box[3] = 6;
  return world;
}

float from_half(uint16_t h) {
  const int e = (h >> 10) & 31, m = h & 1023;
  const float v = e == 0 ? std::ldexp(static_cast<float>(m), -24)
                         : std::ldexp(static_cast<float>(m + 1024), e - 25);
  return (h & 0x8000) != 0 ? -v : v;
}

// The field's newest `stuff` (reaction, froth, pigment, stain), four floats a cell.
std::vector<float> stuff_of(ge::gpu::Device& d, const r::SlimeField& f) {
  constexpr uint32_t kRow = r::kSlimeSide * 8;  // a multiple of 256 as it stands
  wgpu::BufferDescriptor bd{};
  bd.size = uint64_t{kRow} * r::kSlimeSide;
  bd.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
  wgpu::Buffer out = d.device.CreateBuffer(&bd);
  wgpu::TexelCopyTextureInfo src{};
  src.texture = f.stuff[f.flip];
  wgpu::TexelCopyBufferInfo dst{};
  dst.buffer = out;
  dst.layout.bytesPerRow = kRow;
  dst.layout.rowsPerImage = r::kSlimeSide;
  const wgpu::Extent3D size{r::kSlimeSide, r::kSlimeSide, 1};
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  e.CopyTextureToBuffer(&src, &dst, &size);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  bool done = false;
  const wgpu::Future future =
      out.MapAsync(wgpu::MapMode::Read, 0, bd.size, wgpu::CallbackMode::WaitAnyOnly,
                   [&done](wgpu::MapAsyncStatus s, wgpu::StringView) {
                     done = s == wgpu::MapAsyncStatus::Success;
                   });
  d.instance.WaitAny(future, UINT64_MAX);
  CHECK(done);
  std::vector<float> v(size_t{r::kSlimeSide} * r::kSlimeSide * 4);
  if (!done) return v;
  const auto* half = static_cast<const uint16_t*>(out.GetConstMappedRange());
  for (size_t i = 0; i < v.size(); ++i) v[i] = from_half(half[i]);
  return v;
}

// The mean of channel `k` within `reach` m of (x, z).
double mean_at(const std::vector<float>& v, int k, double x, double z, double reach) {
  const int side = static_cast<int>(r::kSlimeSide);
  double sum = 0;
  int n = 0;
  const int w = static_cast<int>(reach / r::kSlimeCell);
  const int ci = static_cast<int>(std::floor(x / r::kSlimeCell)),
            cj = static_cast<int>(std::floor(z / r::kSlimeCell));
  for (int j = cj - w; j <= cj + w; ++j) {
    for (int i = ci - w; i <= ci + w; ++i) {
      const size_t a = static_cast<size_t>(((i % side) + side) % side),
                   b = static_cast<size_t>(((j % side) + side) % side);
      sum += v[(b * static_cast<size_t>(side) + a) * 4 + static_cast<size_t>(k)];
      ++n;
    }
  }
  return sum / n;
}

}  // namespace

TEST(a_thing_in_the_acid_boils_it_by_what_it_is_made_of) {
  r::SlimePush first;
  const r::SlimePush flesh = r::slime_push(body(0, 0, 0), 1, first);
  CHECK(first.weight > 0 && first.give[3] == 1);  // its first frame: once, whole
  const r::SlimePush later = r::slime_push(body(0, 0, 5), 1, first);
  CHECK(first.weight == 0);
  CHECK(later.give[0] < 0.6f * flesh.give[0] && later.give[0] > 0);
  const r::SlimePush metal = r::slime_push(body(0, 0, 0, gw::Matter::metal), 1, first);
  CHECK(metal.give[0] < flesh.give[0]);
  CHECK(r::slime_push(body(0, 0, 0), 0.12, first).give[0] < 0.2f * flesh.give[0]);
  gw::Contact deep = body(0, 0, 0);
  deep.depth = 4;
  CHECK(r::slime_push(deep, 1, first).give[0] < 0.2f * flesh.give[0]);
}

TEST(drops_are_thrown_off_a_burst_and_off_what_is_eaten) {
  r::Liquids liquids;
  r::Liquids::Slot slot;
  slot.staged.info[0] = 1;
  slot.staged.info[1] = 1;
  slot.acid = 1;
  liquids.bodies.push_back(slot);
  std::vector<r::Particle> out;
  r::slime_spatter(liquids, 1.0 / 60, 3, out);
  CHECK(out.empty());
  liquids.slime.bursts.push_back({0, 1, 0, 0.1});
  r::slime_spatter(liquids, 1.0 / 60, 3, out);
  const size_t small = out.size();
  CHECK(small >= 4);
  out.clear();
  liquids.slime.bursts[0].radius = 0.4;
  r::slime_spatter(liquids, 1.0 / 60, 3, out);
  CHECK(out.size() > small);
  for (const r::Particle& p : out) CHECK(p.v[1] > 0 && p.fall == 1 && p.floor_y == 1 && p.p[1] > 1);
  liquids.slime.bursts.clear();
  // Over a second: many off flesh just in, fewer off metal, none off a body sunk under it.
  const auto spits = [&](const gw::Contact& c) {
    out.clear();
    liquids.contacts.now = {c};
    for (uint32_t i = 0; i < 60; ++i) r::slime_spatter(liquids, 1.0 / 60, i, out);
    return out.size();
  };
  const size_t flesh = spits(body(0, 0, 0)), metal = spits(body(0, 0, 0, gw::Matter::metal));
  CHECK_MSG(flesh > 2 * metal && metal > 0, std::to_string(flesh) + " " + std::to_string(metal));
  gw::Contact deep = body(0, 0, 0);
  deep.depth = 3;
  CHECK(spits(deep) == 0);
}

TEST(the_field_boils_where_a_body_stands_and_dies_down_after_it) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::gpu::PipelineSet pipelines;
  const wgpu::BindGroupLayout layout = r::frame_layout(d);
  const gw::World world = pool();
  std::vector<float> seen[2];
  r::Liquids made;
  r::create_liquid(d, pipelines, made, layout);
  CHECK(pipelines.finish(d));
  ge::gpu::end_load(d);
  for (std::vector<float>& end : seen) {
    r::Liquids liquids = made;
    CHECK(r::add_liquid_body(d, liquids, world.bodies[0], *r::find_liquid_look("slime"), 1, 0) ==
          0);
    r::FrameRecorder rec;
    rec.init(d, "test.timer", 9);
    r::FrameView v;
    v.eye[1] = 2.6;
    const auto run = [&](double from, double secs, bool in) {
      const int frames = static_cast<int>(secs * 30);
      for (int i = 0; i < frames; ++i) {
        v.time_s = from + i / 30.0;
        if (in) gw::note_contact(liquids.contacts, body(2, 1, 0), v.time_s);
        gw::contacts_at(liquids.contacts, v.time_s);
        rec.begin_frame(d);
        r::prepare_slime(d, liquids, v);
        wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
        r::encode_slime_field(liquids, pipelines, rec, e);
        rec.end_frame(e);
        wgpu::CommandBuffer c = e.Finish();
        d.queue.Submit(1, &c);
        rec.after_submit(d);
      }
    };
    run(10, 1.5, true);
    const r::SlimeField& f = liquids.slime.fields[0];
    CHECK(liquids.slime.field_of[0] == 0 && !f.domes.empty());
    const std::vector<float> hot = stuff_of(d, f);
    const double here = mean_at(hot, 0, 2, 1, 0.6), froth = mean_at(hot, 1, 2, 1, 0.6),
                 there = mean_at(hot, 0, -4.5, -4.5, 0.5);
    CHECK_MSG(here > 0.3 && here > 10 * there, std::to_string(here) + " " + std::to_string(there));
    CHECK_MSG(froth > 0.1, std::to_string(froth));
    run(11.5, 6, false);
    end = stuff_of(d, f);
    const double left = mean_at(end, 0, 2, 1, 0.6);
    CHECK_MSG(left < 0.2 * here, std::to_string(left));
    // Its marbling still has its light and its dark.
    double mean = 0, var = 0;
    const size_t cells = end.size() / 4;
    for (size_t i = 0; i < cells; ++i) mean += end[i * 4 + 2] / static_cast<double>(cells);
    for (size_t i = 0; i < cells; ++i)
      var += (end[i * 4 + 2] - mean) * (end[i * 4 + 2] - mean) / static_cast<double>(cells);
    CHECK_MSG(mean > 0.2 && mean < 0.8 && std::sqrt(var) > 0.15,
              std::to_string(mean) + " " + std::to_string(std::sqrt(var)));
  }
  CHECK(seen[0] == seen[1]);
  CHECK(d.errors.load() == 0);
  CHECK(d.pipelines_after_load == 0);
}

TEST(a_pool_out_of_sight_stands_still_and_one_far_off_steps_half_as_often) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::gpu::PipelineSet pipelines;
  const wgpu::BindGroupLayout layout = r::frame_layout(d);
  const gw::World world = pool();
  r::Liquids liquids;
  r::create_liquid(d, pipelines, liquids, layout);
  CHECK(r::add_liquid_body(d, liquids, world.bodies[0], *r::find_liquid_look("slime"), 1, 0) == 0);
  r::FrameView v;
  v.eye[1] = 2.6;
  const r::SlimeField& f = liquids.slime.fields[0];
  // The steps of a second at 60 frames, from `from` s.
  const auto steps = [&](double from) {
    int n = 0;
    for (int i = 0; i < 60; ++i) {
      v.time_s = from + i / 60.0;
      r::prepare_slime(d, liquids, v);
      n += f.steps;
    }
    return n;
  };
  bool& seen = liquids.bodies[0].seen;
  // Never seen: nothing is made for it, let alone stepped.
  seen = false;
  CHECK(steps(10) == 0 && !f.view);
  // First seen: laid with its warm-up behind it.
  seen = true;
  const int first = steps(11);
  CHECK_MSG(first >= r::kSlimeWarm + 59 && first <= r::kSlimeWarm + 61, std::to_string(first));
  // Turned away from and back to: it goes on from where it stood, not from a new pool.
  seen = false;
  const double ran = f.ran;
  CHECK(steps(12) == 0 && f.away > 0.9);
  seen = true;
  const int back = steps(13);
  CHECK_MSG(back >= 58 && back <= 61, std::to_string(back));
  CHECK(f.away == 0 && f.ran > ran && f.ran < ran + 1.1);
  // Far off: half the steps.
  v.eye[1] = 2.6 + r::kSlimeFar;
  const int far = steps(14);
  CHECK_MSG(far >= 28 && far <= 31, std::to_string(far));
  // A late frame takes few wide steps.
  v.eye[1] = 2.6;
  v.time_s = 15.1;
  r::prepare_slime(d, liquids, v);
  CHECK_MSG(f.steps == r::kSlimeSteps, std::to_string(f.steps));
}

TEST(a_level_keeps_its_field_until_one_on_the_screen_needs_it) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  ge::gpu::PipelineSet pipelines;
  const wgpu::BindGroupLayout layout = r::frame_layout(d);
  const gw::World world = pool();
  r::Liquids liquids;
  r::create_liquid(d, pipelines, liquids, layout);
  for (int i = 0; i < 4; ++i) {
    gw::Body body = world.bodies[0];
    body.level += 0.5 * i;
    CHECK(r::add_liquid_body(d, liquids, body, *r::find_liquid_look("slime"), 1, 0) == i);
  }
  r::FrameView v;
  v.eye[1] = 4;
  // The fields laid anew over a frame that shows the levels `on`.
  double t = 10;
  const auto laid = [&](std::array<bool, 4> on) {
    for (size_t i = 0; i < 4; ++i) liquids.bodies[i].seen = on[i];
    v.time_s = t += 1.0 / 60;
    r::prepare_slime(d, liquids, v);
    int n = 0;
    for (const r::SlimeField& f : liquids.slime.fields) n += f.fresh ? 1 : 0;
    return n;
  };
  static_assert(r::kSlimeFields == 3);
  CHECK(laid({true, false, false, false}) == 1);
  CHECK(laid({false, true, true, false}) == 2);
  // The fourth, nearest of all, takes nothing while it is out of sight.
  CHECK(laid({true, true, true, false}) == 0);
  CHECK(laid({false, true, true, false}) == 0);
  // On the screen it takes the field that stands still.
  CHECK(laid({false, true, true, true}) == 1);
  CHECK(liquids.slime.field_of[0] == -1);
  for (size_t i = 1; i < 4; ++i) CHECK(liquids.slime.field_of[i] >= 0);
  CHECK(laid({false, true, true, true}) == 0);
}
