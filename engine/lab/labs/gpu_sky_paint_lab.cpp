// LAB `sky-paint`: THE PAINTED SKIES (render/sky_paint.hpp), each type seen from under it: the four
// sides and overhead, with nothing before the sky, so its whole mood is on one sheet. The sides run
// as a classic map's compass does: a looks along its +x (heading 90), then each a quarter turn to
// the left. `--hour` puts the real sun anywhere: a painted sky is the same at every hour, which the
// lab checks by drawing the first view at noon and at midnight and measuring how far they differ.
// `--film` writes one view's frames for ffmpeg to join, so its motion can be judged; `--bench`
// times the pass. `--walk` takes the eye that many metres ahead under the sky: the cloud must
// shift, and the motion the pass writes for the temporal pass must say by how much, which the lab
// checks by fetching the first picture along it and measuring what is left against the second.
//
// The digest holds each type's mean light (`paint_light`, the CPU's); the pictures are the GPU's.
//
// ge:summary Lab: every painted sky type from all sides, the same at any hour, films, its cost
// ge:keywords lab sky painted-sky sky-paint sky-type sides overhead film hour-independent bench
// ge:keywords walk parallax motion-vectors reprojection
// ge:skill render labs
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/frame.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/sky_style.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace libm = ge::core::libm;
namespace ls = ge::lab::liquid_scene;
using gl::Det;
constexpr double kDeg = 3.14159265358979 / 180;

struct Side {
  const char* id;
  double heading, pitch;  // degrees
};
constexpr Side kSides[] = {
    {"a", 90, 15}, {"b", 0, 15}, {"c", 270, 15}, {"d", 180, 15}, {"up", 90, 70},
};

struct Rig {
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  gr::FrameHistory history;
  wgpu::BindGroupLayout layout;
  gr::FrameGroup frame;
  wgpu::BindGroup post_group, plain_group;

  gr::Sky sky;
  gr::CloudPass clouds;
  gr::Bloom bloom;
  gr::Post post, plain;  // through the whole tone curve, and through one with no toe

  gr::FrameRecorder rec;
  ge::gpu::Target out;
  uint32_t w = 0, h = 0;
  uint64_t number = 0;
};

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < s.size()) {
    const size_t comma = std::min(s.find(',', at), s.size());
    if (comma > at) out.push_back(s.substr(at, comma - at));
    at = comma + 1;
  }
  return out;
}

gr::FrameView view_of(const gr::SkyType& type, double heading, double pitch, double fov, double t,
                      double hour, double ahead = 0) {
  gr::FrameView v;
  v.eye[0] = ahead * libm::sin(heading * kDeg);
  v.eye[1] = 12;
  v.eye[2] = ahead * libm::cos(heading * kDeg);
  v.heading = heading * kDeg;
  v.pitch = pitch * kDeg;
  v.fov_y = 2 * libm::atan(libm::tan(fov * kDeg / 2) * 9 / 16);
  v.near_m = 0.1;
  v.time_s = t;
  v.sun_elevation = -60 * kDeg * libm::cos(hour * 15 * kDeg);
  v.sun_azimuth = hour * 15 * kDeg;
  v.style = type.style;
  return v;
}

void draw(ge::gpu::Device& d, Rig& f, gr::FrameView v) {
  v.frame = f.number++;
  f.rec.begin_frame(d);
  gr::fill_uniforms(f.staged, v, f.w, f.h, &f.history);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::prepare_sky(f.sky, v);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(f.sky, f.pipelines, f.rec, e);
  {
    // Nothing stands before the sky: the depth cleared to it.
    wgpu::RenderPassColorAttachment c[2]{};
    c[0].view = f.targets.hdr_view;
    c[1].view = f.targets.motion_view;
    for (auto& a : c) {
      a.loadOp = wgpu::LoadOp::Clear;
      a.storeOp = wgpu::StoreOp::Store;
    }
    wgpu::RenderPassDepthStencilAttachment z{};
    z.view = f.targets.depth_view;
    z.depthLoadOp = wgpu::LoadOp::Clear;
    z.depthStoreOp = wgpu::StoreOp::Store;
    z.depthClearValue = 0;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 2;
    desc.colorAttachments = c;
    desc.depthStencilAttachment = &z;
    f.rec.render(e, desc, "clear").End();
  }
  gr::encode_sky(f.sky, f.pipelines, f.rec, e, f.targets, f.frame);
  gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, v, f.staged);
  gr::encode_bloom(f.bloom, f.pipelines, f.rec, e, 0);
  gr::encode_post(v.toe ? f.post : f.plain, f.pipelines, f.rec, e, f.frame,
                  v.toe ? f.post_group : f.plain_group, f.out.view);
  f.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
}

gl::Picture picture(ge::gpu::Device& d, Rig& f) {
  const ge::gpu::Image img = ge::gpu::read_now(d, f.out);
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

void size_to(ge::gpu::Device& d, Rig& f, uint32_t w, uint32_t h) {
  f.w = w;
  f.h = h;
  f.targets = gr::create_targets(d, "sky-paint-lab", w, h);
  gr::bind_cloud_targets(d, f.clouds, f.targets);
  const wgpu::TextureView inputs[2] = {f.targets.hdr_view, f.targets.hdr_view};
  gr::create_bloom_targets(d, f.bloom, w, h, inputs);
  f.post_group = gr::post_group(d, f.post, f.targets.hdr_view, f.bloom.view);
  f.plain_group = gr::post_group(d, f.plain, f.targets.hdr_view, f.bloom.view);

  f.out = ge::gpu::create_target(d, "sky-paint-lab.final", w, h);
  f.history = {};
}

bool create(ge::gpu::Device& d, Rig& f) {
  f.uniforms = gr::make_buffer(d, "sky-paint-lab.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  f.layout = gr::frame_layout(d);
  gr::create_sky(d, f.pipelines, f.sky, f.uniforms, f.layout);
  gr::create_clouds(d, f.pipelines, f.clouds, f.layout);
  gr::BloomSettings bs;
  bs.strength = 0.04;
  gr::create_bloom_pipelines(d, f.pipelines, f.bloom, bs);
  gr::PostSettings ps;
  ps.bloom = 0.04;
  gr::create_post(d, f.pipelines, f.post, f.layout, wgpu::TextureFormat::RGBA8Unorm, ps);
  ps.toe = false;
  gr::create_post(d, f.pipelines, f.plain, f.layout, wgpu::TextureFormat::RGBA8Unorm, ps);

  if (!f.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  f.frame = gr::frame_group(d, f.layout, f.uniforms, f.sky);
  f.rec.init(d, "sky-paint-lab.timer", 24);
  return true;
}

// The mean of how far two pictures' bytes are apart.
double apart(const gl::Picture& a, const gl::Picture& b) {
  double sum = 0;
  for (size_t i = 0; i < a.rgba.size(); ++i)
    sum += std::abs(static_cast<int>(a.rgba[i]) - static_cast<int>(b.rgba[i]));
  return a.rgba.empty() ? 0 : sum / static_cast<double>(a.rgba.size());
}

// The motion the last frame wrote: uv x and y a pixel.
std::vector<float> motion_of(ge::gpu::Device& d, const Rig& f) {
  ge::gpu::Target t;
  t.name = "sky-paint-lab.motion";
  t.texture = f.targets.motion;
  t.format = gr::kMotionFormat;
  t.width = f.w;
  t.height = f.h;
  ge::gpu::Readback back;
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  back.copy(d, e, t);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  back.request(d);
  back.wait_mapped(d);
  std::vector<uint8_t> bytes;
  back.take_bytes(bytes);
  std::vector<float> out;
  for (size_t at = 0; at + 8 <= bytes.size(); at += 8)
    for (size_t k = 0; k < 4; k += 2) {
      const int h = bytes[at + k] | bytes[at + k + 1] << 8;
      const int power = h >> 10 & 31;
      const double part = power ? 1024 + (h & 1023) : h & 1023;
      out.push_back(
          static_cast<float>((h & 0x8000 ? -1 : 1) * std::ldexp(part, std::max(power, 1) - 25)));
    }
  return out;
}

// `was` fetched along the motion, as the temporal pass fetches its history: each pixel from where
// it was; what came from outside the picture is taken from `now`, so it counts for nothing.
gl::Picture followed(const gl::Picture& was, const gl::Picture& now,
                     const std::vector<float>& motion) {
  gl::Picture out = now;
  for (int y = 0; y < now.height; ++y)
    for (int x = 0; x < now.width; ++x) {
      const size_t at =
          static_cast<size_t>(y) * static_cast<size_t>(now.width) + static_cast<size_t>(x);
      const double mx = static_cast<double>(motion[2 * at]) * now.width;
      const double my = static_cast<double>(motion[2 * at + 1]) * now.height;
      const double fx = x - mx, fy = y - my;
      if (fx < 0 || fy < 0 || fx > now.width - 2 || fy > now.height - 2) continue;
      const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
      for (size_t k = 0; k < 3; ++k) {
        const auto texel = [&](int px, int py) {
          return static_cast<double>(
              was.rgba[4 * (static_cast<size_t>(py) * static_cast<size_t>(now.width) +
                            static_cast<size_t>(px)) +
                       k]);
        };
        const double tx = fx - ix, ty = fy - iy;
        const double top = texel(ix, iy) * (1 - tx) + texel(ix + 1, iy) * tx;
        const double low = texel(ix, iy + 1) * (1 - tx) + texel(ix + 1, iy + 1) * tx;
        out.rgba[4 * at + k] = static_cast<uint8_t>(std::lround(top * (1 - ty) + low * ty));
      }
    }
  return out;
}

void run(gl::Lab& lab) {
  std::vector<const gr::SkyType*> types;
  for (const std::string& id : split(lab.arg("types"))) {
    bool found = false;
    for (const gr::SkyType& t : gr::painted_sky_types()) {
      if (id != "all" && id != t.name) continue;
      types.push_back(&t);
      found = true;
    }
    if (!found) {
      lab.fail("--types names no painted sky: " + id,
               "next: pick from painted_sky_types() in engine/render/sky_paints.cpp, or all.");
      return;
    }
  }
  gl::LabTable table;
  table.title = "EACH SKY'S MEAN LIGHT, THE DISPLAY'S WHITE 1";
  table.columns = {"type", "red", "green", "blue"};
  for (const gr::SkyType* t : types) {
    const gr::PaintColour c = gr::paint_light(t->style.paint);
    const double rgb[3] = {c.r, c.g, c.b};
    std::vector<std::string> row = {std::string(t->name)};
    for (int i = 0; i < 3; ++i) {
      char text[32];
      std::snprintf(text, sizeof text, "%.3f", rgb[i]);
      row.emplace_back(text);
      lab.metric(std::string(t->name) + "." + "rgb"[i], std::round(rgb[i] * 1000) / 1000, "white");
    }
    table.rows.push_back(row);
  }
  lab.table(table);

  std::vector<Side> sides;
  for (const std::string& id : split(lab.arg("sides"))) {
    for (const Side& s : kSides)
      if (id == "all" || id == s.id) sides.push_back(s);
  }
  if (lab.arg_num("pitch") > -90)
    for (Side& s : sides) s.pitch = lab.arg_num("pitch");
  const double fov = lab.arg_num("fov"), time = lab.arg_num("time"), hour = lab.arg_num("hour");
  const uint32_t w = static_cast<uint32_t>(std::max(64.0, lab.arg_num("width")));

  auto device = ge::gpu::create_device({.label = "sky-paint-lab", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    lab.note("No GPU adapter on this machine: no pictures.");
    if (lab.arg("film").empty()) {
      for (const gr::SkyType* t : types)
        for (const Side& s : sides)
          ls::placeholders(lab, {(std::string(t->name) + "." + s.id).c_str()});
    }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  Rig f;
  if (!create(d, f)) {
    lab.fail("the painted sky's pipelines did not build",
             "Read the gpu: lines above (engine/render/sky_paint.wgsl). Skill: render.");
    return;
  }
  size_to(d, f, w, w * 9 / 16);

  const auto still = [&](const gr::SkyType& t, const Side& s, double at, double when,
                         bool toe = true) {
    f.history = {};
    gr::FrameView v = view_of(t, s.heading, s.pitch, fov, at, when);
    v.toe = toe;
    for (int k = 0; k < 2; ++k) draw(d, f, v);

    return picture(d, f);
  };
  const double walk = lab.arg_num("walk");
  const std::string film = lab.arg("film");
  if (film.empty()) {
    for (const gr::SkyType* t : types) {
      const std::string name(t->name);
      for (const Side& s : sides) {
        const std::string id = name + "." + s.id;
        if (!lab.wants(id)) continue;
        gl::Shot shot{
            id,
            name + " " + s.id,
            std::string(t->caption),
            "the mood from every side: no seam, no repeat, nothing the type does not name",
            {{"heading", std::to_string(static_cast<int>(s.heading))},
             {"pitch", std::to_string(static_cast<int>(s.pitch))}}};
        lab.shot(shot, still(*t, s, time, hour), Det::measured);
      }
      if (walk > 0 && !sides.empty()) {
        const Side& s = sides[0];
        f.history = {};
        draw(d, f, view_of(*t, s.heading, s.pitch, fov, time, hour));
        const gl::Picture was = picture(d, f);
        draw(d, f, view_of(*t, s.heading, s.pitch, fov, time, hour, walk));
        const gl::Picture now = picture(d, f);
        const double shift = apart(was, now);
        const double left = apart(followed(was, now, motion_of(d, f)), now);
        lab.metric(name + ".walk", shift, "bytes", Det::measured);
        lab.metric(name + ".walk-left", left, "bytes", Det::measured);
        if (left > 0.8 * shift + 0.1) {
          lab.fail(name + ": " + std::to_string(left) + " of the " + std::to_string(shift) +
                       " bytes a pixel its walk changes are left when the motion is followed",
                   "next: sky_paint.wgsl's `seen_before` must undo `on_sheet` for the sheet that "
                   "shows, or the temporal pass smears the cloud as one walks.");
        }
      }
      if (lab.arg_bool("hours") && !sides.empty()) {
        const double off = apart(still(*t, sides[0], time, 12), still(*t, sides[0], time, 0));
        lab.metric(name + ".noon-midnight", off, "bytes", Det::measured);
        if (off > 1.0) {
          lab.fail(
              name + " differs by " + std::to_string(off) + " bytes a pixel from noon to midnight",
              "next: sky_paint.wgsl's `shown` must undo the exposure and the tone curve, and "
              "frame.wgsl's `rod_share` must read 0 under a painted sky.");
        }
        const double toe =
            apart(still(*t, sides[0], time, 12), still(*t, sides[0], time, 12, false));
        lab.metric(name + ".toe-off", toe, "bytes", Det::measured);
        if (toe > 1.0) {
          lab.fail(name + " differs by " + std::to_string(toe) +
                       " bytes a pixel with the tone curve's toe off",
                   "next: sky_paint.wgsl's `shown` must undo the toe only where FrameView::toe is "
                   "true, the same as PostSettings::toe.");
        }
      }
    }
  } else if (!sides.empty() && !types.empty()) {
    const int frames = std::max(1, static_cast<int>(lab.arg_num("film-frames")));
    const double rate = lab.arg_num("film-rate");
    for (int k = 0; k < frames; ++k) {
      draw(d, f,
           view_of(*types[0], sides[0].heading, sides[0].pitch, fov, time + k * rate, hour,
                   walk * k * rate));
      char name[64];
      std::snprintf(name, sizeof name, "film-%04d.png", k);
      lab.attach(name, gl::encode_png(picture(d, f)), Det::measured);
    }
  }

  const int bench = static_cast<int>(lab.arg_num("bench"));
  if (bench > 0) {
    size_to(d, f, 1920, 1080);
    for (const gr::SkyType* t : types) {
      std::vector<double> frames;
      for (int k = 0; k < bench + 3; ++k) {
        draw(d, f, view_of(*t, 0, 20, fov, time + k / 60.0, hour));
        f.rec.wait(d);
        if (k >= 3) frames.push_back(f.rec.stats.gpu_span_ms());
      }
      std::sort(frames.begin(), frames.end());
      lab.metric(std::string(t->name) + ".frame-ms", frames[frames.size() / 2], "ms",
                 Det::measured);
    }
  }
  ls::checked(lab, static_cast<int>(d.errors.load()), static_cast<int>(d.pipelines_after_load));
}

const gl::LabSpec kSpec{
    "sky-paint",
    gl::LabKind::picture,
    "engine",
    "engine/render/sky_paint.hpp",
    "render",
    "Does each painted sky hold its mood from every side, the same at noon and at midnight?",
    {{"types", "all", "the painted types drawn, by name, or all"},
     {"sides", "all", "a, b, c, d (every 90 degrees), up, or all"},
     {"pitch", "-90", "the sides' pitch, degrees; -90 their own"},
     {"fov", "90", "the lens across, degrees"},
     {"width", "640", "a still's width, px (16:9)"},
     {"time", "100", "the clock at the first frame, s"},
     {"hour", "12", "where the real sun stands: 12 noon, 0 midnight"},
     {"hours", "0", "1: draw noon and midnight, and with no toe, and measure how far they differ"},
     {"walk", "0", "metres walked ahead between two pictures; in a film, metres a second"},
     {"film", "", "1: the first side of the first type as numbered frames"},
     {"film-frames", "120", "how many"},
     {"film-rate", "0.0333", "seconds a film's frame"},
     {"bench", "0", "frames timed a type at 1080p; 0: none"}},
    "--types=maroon,lavender --sides=a --width=192 --hours=1 --walk=2",
    run};
GE_LAB(kSpec);

}  // namespace
