// LAB `gpu-assemble`: SOMEBODY BUILT FROM PIECES (render/assemble.hpp): a figure appearing on a dry
// teleporter's pad out of dust and glowing flakes, and the weapon coming together in the hands of
// the one who arrived. In the living-light labs' rooms, or in a scene file's world with a figure
// and a weapon read from .glb files.
//
//   FIRST     the first moment: he must be seen, and be a man, before a tenth of a second
//   HALF, LATE  the pieces' line on its way up, the embers thinning
//   HANDS     the weapon half built, from the eye
//   CROWD     six at once, each at an age of his own
//
// Checks: gone draws the empty room and whole draws the plain figure, bit for bit; the first frames
// of it already stand out from the empty room; nothing is compiled after the load. Measured: the
// frame's passes with six arriving and with the same six whole. `--film=<fps>` writes the whole of
// it as numbered pictures.
//
// ge:summary Lab: a figure and a held weapon built from dust and glowing flakes, checked and filmed
// ge:keywords lab gpu assemble construct flakes embers teleport arrival appear pad film crowd cost
// ge:skill render labs
// ge:test tests/render_assemble_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "assets/gltf.hpp"
#include "gpu_relight_stage.hpp"
#include "lab/lab.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/png.hpp"
#include "relight_scene.hpp"
#include "render/assemble.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/place.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace rl = ge::relight;
namespace rs = ge::lab::relight_scene;
namespace st = ge::lab::relight_stage;
namespace vm = ge::viewmodel;
using gl::Det;

constexpr double kPoseHz = 10;  // the classic games' frames a second

// A figure's model from a file: its mesh and each of its morph targets a frame, its first picture.
bool read_figure(const std::string& path, gr::MorphModel& out, std::string& why) {
  const ge::assets::LoadResult r = ge::assets::load_gltf_file(path, {.keep_textures = true});
  if (!r.ok || r.model.meshes.empty() || r.model.images.empty()) {
    why = r.ok ? path + " has no mesh or no picture" : r.error;
    return false;
  }
  const ge::assets::Mesh& m = r.model.meshes[0];
  out.positions.push_back(m.positions);
  out.normals.push_back(m.normals);
  for (const ge::assets::MorphTarget& t : m.targets) {
    std::vector<float> p = m.positions, n = m.normals;
    for (size_t i = 0; i < p.size(); ++i) p[i] += t.positions[i];
    for (size_t i = 0; i < std::min(n.size(), t.normals.size()); ++i) n[i] += t.normals[i];
    out.positions.push_back(std::move(p));
    out.normals.push_back(std::move(n));
  }
  out.uv = m.uv;
  out.indices = m.indices;
  const ge::assets::Image& skin = r.model.images[0];
  out.skin.width = static_cast<uint32_t>(skin.width);
  out.skin.height = static_cast<uint32_t>(skin.height);
  out.skin.rgba = skin.rgba;
  return true;
}

// The lab's own weapon, in the held frame: a barrel, a body and a grip of boxes.
vm::HeldModel plain_weapon() {
  vm::HeldModel w;
  w.frames.resize(1);
  auto box = [&](const float lo[3], const float hi[3], float grey) {
    for (int axis = 0; axis < 3; ++axis) {
      for (int side = 0; side < 2; ++side) {
        const auto first = static_cast<uint32_t>(w.colour.size() / 3);
        const int u = (axis + 1) % 3, v = (axis + 2) % 3;
        for (int c = 0; c < 4; ++c) {
          float p[3], n[3] = {0, 0, 0};
          p[axis] = side ? hi[axis] : lo[axis];
          p[u] = c == 1 || c == 2 ? hi[u] : lo[u];
          p[v] = c >= 2 ? hi[v] : lo[v];
          n[axis] = side ? 1.0f : -1.0f;
          w.frames[0].positions.insert(w.frames[0].positions.end(), p, p + 3);
          w.frames[0].normals.insert(w.frames[0].normals.end(), n, n + 3);
          w.colour.insert(w.colour.end(), {grey, grey * 0.9f, grey * 0.8f});
        }
        // Fronts clockwise seen from outside, by the engine's rule.
        const uint32_t out[6] = {0, 1, 2, 0, 2, 3}, in[6] = {0, 2, 1, 0, 3, 2};
        for (int k = 0; k < 6; ++k) w.indices.push_back(first + (side ? out[k] : in[k]));
      }
    }
  };
  const float parts[4][2][3] = {{{-0.03f, 0.02f, 0.1f}, {0.03f, 0.08f, 0.62f}},
                                {{-0.045f, -0.01f, -0.12f}, {0.045f, 0.09f, 0.2f}},
                                {{-0.02f, -0.14f, -0.08f}, {0.02f, 0, 0.0f}},
                                {{-0.025f, -0.05f, 0.24f}, {0.025f, 0.02f, 0.42f}}};
  const float greys[4] = {0.35f, 0.28f, 0.12f, 0.16f};
  for (int i = 0; i < 4; ++i) box(parts[i][0], parts[i][1], greys[i]);
  return w;
}

// Only what stands within `far` m of `at`: a whole level's light takes minutes to work out.
void keep_near(rs::World& w, const double at[3], double far) {
  size_t kept = 0;
  const size_t tris = w.scene.indices.size() / 3;
  for (size_t t = 0; t < tris; ++t) {
    double off = 0;
    for (size_t k = 0; k < 3; ++k) {
      double lo = 1e30, hi = -1e30;
      for (size_t c = 0; c < 3; ++c) {
        const double p = w.scene.positions[size_t{w.scene.indices[t * 3 + c]} * 3 + k];
        lo = std::min(lo, p);
        hi = std::max(hi, p);
      }
      off = std::max({off, lo - at[k], at[k] - hi});
    }
    if (off > far) continue;
    std::copy_n(&w.scene.indices[t * 3], 3, &w.scene.indices[kept * 3]);
    w.scene.tri_material[kept] = w.scene.tri_material[t];
    std::copy_n(&w.uv[t * 6], 6, &w.uv[kept * 6]);
    if (!w.light_uv.empty()) std::copy_n(&w.light_uv[t * 6], 6, &w.light_uv[kept * 6]);
    ++kept;
  }
  w.scene.indices.resize(kept * 3);
  w.scene.tri_material.resize(kept);
  w.scene.tri_chart.resize(kept);
  w.uv.resize(kept * 6);
  if (!w.light_uv.empty()) w.light_uv.resize(kept * 6);
  size_t lamps = 0;
  for (size_t l = 0; l < w.scene.lights.size(); ++l) {
    double off = 0;
    for (int k = 0; k < 3; ++k) off = std::max(off, std::abs(w.scene.lights[l].pos[k] - at[k]));
    if (off > far) continue;
    w.scene.lights[lamps] = w.scene.lights[l];
    w.styles[lamps] = w.styles[l];
    w.flames[lamps++] = w.flames[l];
  }
  w.scene.lights.resize(lamps);
  w.styles.resize(lamps);
  w.flames.resize(lamps);
}

struct Stage {
  st::Stage stage;
  rs::World world;
  rl::Field field;
  double eye[3] = {0.4, 1.6, 3.2}, heading = -2.1, pitch = -0.16;
  double at[3] = {-1.6, 0, 1.4}, turn = 0.9;
  float feet = 0, head = 1.8f;
  uint32_t pose = 0, poses = 1;
  float back = -0.14f, front = 0.62f;
  double hold[3] = {0.13, -0.16, 0.2};
  gr::AssembleLook look;
};

// The frame of `age` seconds since each of `count` arrived (those after the first a step apart).
st::Shot shot_at(const Stage& s, double age, int count, double apart) {
  st::Shot shot;
  std::copy_n(s.eye, 3, shot.eye);
  shot.heading = s.heading;
  shot.pitch = s.pitch;
  for (int i = 0; i < count; ++i) {
    const double mine = age - i * apart;
    st::Figure f;
    f.at[0] = s.at[0] + 0.75 * (i % 3) * (i % 2 ? -1 : 1);
    f.at[1] = s.at[1];
    const int row = i / 3;
    f.at[2] = s.at[2] - 0.9 * row + 0.35 * (i % 3);
    f.turn = s.turn + 0.7 * i;
    const double step = std::max(age, 0.0) * kPoseHz;
    const auto k = static_cast<uint32_t>(step);
    f.pose = s.pose + k % s.poses;
    f.next = s.pose + (k + 1) % s.poses;
    f.blend = static_cast<float>(step - k);
    f.warp = gr::assemble_body(s.look, mine, s.feet, s.head, 3.7f + 5.3f * static_cast<float>(i));
    const float glow = gr::assemble_glow(s.look, mine);
    if (glow > 0 && i < 2) {
      ge::bake::Light l;
      for (int c = 0; c < 3; ++c) {
        l.pos[c] = f.at[c] + (c == 1 ? 0.5 * double(s.head + s.feet) : 0);
        l.colour[c] = 6 * double(glow) * double(s.look.glow[c]);
      }
      l.radius = 0.4;
      l.core = 0.7;
      l.reach = 4;
      shot.guests.push_back(l);
    }
    shot.figures.push_back(f);
  }
  return shot;
}

gr::HeldDraw hands_at(const Stage& s, double age) {
  gr::HeldDraw d;
  vm::PlaceState state;
  vm::PlaceRow row = vm::classic_row();
  std::copy_n(s.hold, 3, row.offset_m);
  d.now = vm::frame_viewmodel(row, {}, state, 0);
  d.last = d.now;
  d.light.ambient[0] = 0.30f;
  d.light.ambient[1] = 0.27f;
  d.light.ambient[2] = 0.24f;
  d.light.direct[0] = 0.5f;
  d.light.direct[1] = 0.44f;
  d.light.direct[2] = 0.36f;
  d.light.toward[0] = -0.4f;
  d.light.toward[1] = 0.8f;
  d.light.toward[2] = -0.45f;
  d.lamps = false;
  d.warp = gr::assemble_held(s.look, age, s.back, s.front, 11.3f);
  return d;
}

// The share of the pixels that differ by more than `by` of 255.
double changed(const gl::Picture& a, const gl::Picture& b, int by) {
  size_t n = 0;
  for (size_t i = 0; i + 3 < a.rgba.size(); i += 4) {
    int most = 0;
    for (size_t k = 0; k < 3; ++k) most = std::max(most, std::abs(a.rgba[i + k] - b.rgba[i + k]));
    n += most > by;
  }
  return static_cast<double>(n) / (static_cast<double>(a.rgba.size()) / 4);
}

// The middle time of the frame's passes that draw the figures, ms.
double world_ms(ge::gpu::Device& d, Stage& s, const st::Shot& shot, int frames) {
  std::vector<double> ms;
  for (int i = 0; i < frames; ++i) {
    st::draw_stage(d, s.stage, s.world, s.field, shot, false);
    s.stage.rec.wait(d);
    for (int p = 0; p < s.stage.rec.stats.count; ++p) {
      const gr::PassStat& pass = s.stage.rec.stats.passes[static_cast<size_t>(p)];
      if (std::string_view(pass.name) == "world" && pass.gpu_ms >= 0) ms.push_back(pass.gpu_ms);
    }
  }
  if (ms.empty()) return 0;
  std::sort(ms.begin(), ms.end());
  return ms[ms.size() / 2];
}

// Gone is the empty room; whole is the plain figure. Before any picture with his lamp in it, whose
// light stays on the walls a while.
template <class Draw>
void check_ends(gl::Lab& lab, const Stage& s, const Draw& draw) {
  const gl::Picture empty = draw(shot_at(s, 0, 0, 0));
  st::Shot gone = shot_at(s, 0, 1, 0), whole = shot_at(s, 0, 1, 0);
  gone.guests.clear();
  whole.figures[0].warp = gr::assemble_body(s.look, s.look.body_s, s.feet, s.head, 3.7f);
  st::Shot plain = whole;
  plain.figures[0].warp = {};
  // The living light still settles between two pictures of the same thing: what they differ by.
  draw(plain);
  const gl::Picture stands = draw(plain);
  const double noise = changed(draw(plain), stands, 2);
  // His shadow is thrown from the first, so the room round him is not the empty one: only what the
  // whole figure covers is held to it, by how far the two pictures lie apart.
  const double hidden = changed(draw(gone), stands, 24), covers = changed(empty, stands, 24);
  const double same = changed(draw(whole), stands, 2);
  st::Shot early = shot_at(s, 0.05, 1, 0);
  early.guests.clear();
  const double seen = changed(draw(early), draw(gone), 24);
  lab.metric("covers", covers, "share", Det::measured);
  lab.metric("gone", hidden, "share", Det::measured);
  lab.metric("whole", same, "share", Det::measured);
  lab.metric("noise", noise, "share", Det::measured);
  lab.metric("seen-at-50ms", seen, "share", Det::measured);
  if (hidden < 0.5 * covers || same > noise + 1e-4)
    lab.fail("gone or whole is not what it should be: gone differs from the plain figure over " +
                 std::to_string(hidden) + " of the picture (he covers " + std::to_string(covers) +
                 "), whole over " + std::to_string(same),
             "next: warp.wgsl's warp_burn at shown 0 and 1, and flake_count; skill: render");
  if (seen < 0.1 * covers)
    lab.fail("he can hardly be seen 50 ms after he arrived: " + std::to_string(seen) +
                 " of the picture against " + std::to_string(covers) + " when whole",
             "next: warp.wgsl's warp_grain; skill: render");
}

bool set_up(gl::Lab& lab, Stage& s, std::vector<gr::MorphModel>& models) {
  std::string why;
  const std::string& scene = lab.arg("scene");
  if (scene.empty()) {
    s.world = rs::built_in_world();
  } else if (!rs::read_relight_scene(scene, s.world, why)) {
    lab.fail("the scene could not be read", why + "; next: leave --scene out");
    return false;
  }
  if (const std::vector<double> v = lab.arg_nums("view"); v.size() == 5) {
    std::copy_n(v.begin(), 3, s.eye);
    s.heading = v[3];
    s.pitch = v[4];
  }
  if (const std::vector<double> v = lab.arg_nums("at"); v.size() == 4) {
    std::copy_n(v.begin(), 3, s.at);
    s.turn = v[3];
  }
  if (const double far = lab.arg_num("near"); far > 0) keep_near(s.world, s.at, far);
  models = {st::stand_in()};
  if (const std::string& file = lab.arg("figure"); !file.empty()) {
    models[0] = {};
    if (!read_figure(file, models[0], why)) {
      lab.fail("the figure could not be read", why + "; next: leave --figure out");
      return false;
    }
  }
  if (const std::vector<double> v = lab.arg_nums("poses"); v.size() == 2) {
    const auto all = static_cast<uint32_t>(models[0].positions.size());
    s.pose = std::min(static_cast<uint32_t>(v[0]), all - 1);
    s.poses = std::clamp(static_cast<uint32_t>(v[1]), 1u, all - s.pose);
  }
  s.feet = 1e9f;
  s.head = -1e9f;
  for (size_t i = 1; i < models[0].positions[s.pose].size(); i += 3) {
    s.feet = std::min(s.feet, models[0].positions[s.pose][i]);
    s.head = std::max(s.head, models[0].positions[s.pose][i]);
  }
  s.stage.weapons = {plain_weapon()};
  if (const std::string& file = lab.arg("weapon"); !file.empty()) {
    const ge::assets::LoadResult r = ge::assets::load_gltf_file(file, {.keep_textures = true});
    if (!r.ok) {
      lab.fail("the weapon could not be read", r.error + "; next: leave --weapon out");
      return false;
    }
    s.stage.weapons[0] = vm::held_from_model(r.model);
    vm::Mount mount;
    mount.grip_at_origin = true;
    vm::fit_mount(s.stage.weapons[0], mount);
    float lo[3], hi[3];
    vm::held_bounds(s.stage.weapons[0], lo, hi);
    s.back = std::max(lo[2], -0.3f);  // the arms reach on behind the eye
    s.front = hi[2];
  }
  if (const std::vector<double> v = lab.arg_nums("hold"); v.size() == 3)
    std::copy_n(v.begin(), 3, s.hold);
  s.look.body_s = lab.arg_num("body");
  s.look.held_s = lab.arg_num("held");
  s.look.flakes = static_cast<float>(lab.arg_num("flakes"));
  return true;
}

void film(gl::Lab& lab, ge::gpu::Device& d, Stage& s, int fps) {
  const std::filesystem::path dir = lab.arg("film-out");
  std::filesystem::create_directories(dir);
  const int count = static_cast<int>(lab.arg_num("crowd"));
  const double apart = 0.35, lead = 0.3, slow = lab.arg_num("slow");
  const bool hands = lab.arg_num("hands") != 0;
  const double whole = hands ? s.look.held_s : s.look.body_s + (count - 1) * apart;
  const int frames = static_cast<int>((lead + whole + 0.6) * fps * slow);
  for (int i = 0; i < frames; ++i) {
    const double age = i / (fps * slow) - lead;
    st::Shot shot = shot_at(s, age, hands ? 0 : count, apart);
    if (hands) shot.held = {hands_at(s, age)};
    const gl::Picture p = st::draw_stage(d, s.stage, s.world, s.field, shot);
    char name[32];
    std::snprintf(name, sizeof name, "%04d.png", i);
    gl::write_png((dir / name).string(), p);
  }
  lab.metric("film.frames", frames, "count", Det::measured);
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  Stage s;
  std::vector<gr::MorphModel> models;
  if (!set_up(lab, s, models)) return;
  auto device = ge::gpu::create_device({});
  if (!device) {
    if (ge::lab::water_scene::gpu_required()) {
      lab.fail("no GPU adapter (GE_GPU_REQUIRE is set)",
               "next: install a Vulkan driver (lavapipe) or unset GE_GPU_REQUIRE; skill: gpu");
      return;
    }
    ge::lab::water_scene::placeholders(lab, {"first", "half", "late", "hands", "crowd"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  rl::Spec spec;
  if (lab.arg("scene").empty()) spec.fill = 1;
  s.field = rl::build_field(s.world.scene, spec, rs::mood_of(s.world));
  if (!st::create_stage(d, s.stage, s.world, s.field, w, h, std::move(models))) {
    lab.fail("the stage's pipelines failed",
             "next: read the error lines above; run make shaders-check; skill: render");
    return;
  }
  auto draw = [&](const st::Shot& shot) {
    return st::draw_stage(d, s.stage, s.world, s.field, shot);
  };
  if (const int fps = static_cast<int>(lab.arg_num("film")); fps > 0) {
    film(lab, d, s, fps);
    return;
  }

  check_ends(lab, s, draw);

  struct Still {
    const char *id, *title, *caption, *look_for;
    double share;
  };
  const Still stills[] = {
      {"first", "THE FIRST MOMENT", "A tenth of a second in.",
       "a man already, head to foot, in glowing specks; dust and embers streaming to his feet",
       0.1},
      {"half", "HALF WAY", "The pieces have climbed to his middle.",
       "chips glowing as they land and cooling into cloth below; flakes still flying above", 0.45},
      {"late", "NEARLY WHOLE", "The last pieces.",
       "his own colours up to the shoulders; few embers left", 0.75}};
  for (const Still& k : stills) {
    if (!lab.wants(k.id)) continue;
    const st::Shot shot = shot_at(s, k.share * s.look.body_s, 1, 0);
    // His own light takes a while to reach every wall: a moment's worth of frames.
    for (int i = 0; i < 12; ++i) st::draw_stage(d, s.stage, s.world, s.field, shot, false);
    lab.shot({k.id, k.title, k.caption, k.look_for, {}}, draw(shot), Det::measured);
  }
  if (lab.wants("hands")) {
    st::Shot shot = shot_at(s, 0, 0, 0);
    shot.held = {hands_at(s, 0.4 * s.look.held_s)};
    lab.shot({"hands",
              "IN HIS OWN HANDS",
              "The weapon coming together from the grip.",
              "nothing over the middle of the view; the gun's shape readable; no flake at the eye",
              {}},
             draw(shot), Det::measured);
  }
  if (lab.wants("crowd"))
    lab.shot({"crowd",
              "SIX AT ONCE",
              "Six arriving a tenth of a second apart.",
              "each on a wind of his own, no two alike",
              {}},
             draw(shot_at(s, 0.7, 6, 0.1)), Det::measured);

  if (const int frames = static_cast<int>(lab.arg_num("frames")); frames > 0) {
    st::Shot six = shot_at(s, 0.4 * s.look.body_s, 6, 0);
    six.guests.clear();
    lab.metric("world.arriving", world_ms(d, s, six, frames), "ms", Det::measured);
    for (st::Figure& f : six.figures) f.warp = {};
    lab.metric("world.whole", world_ms(d, s, six, frames), "ms", Det::measured);
  }
  const int errors = static_cast<int>(d.errors.load());
  const int late = static_cast<int>(d.pipelines_after_load);
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0 || late != 0)
    lab.fail("the device reported " + std::to_string(errors) + " errors and " +
                 std::to_string(late) + " pipelines built after the load",
             "next: read the validation lines above; run make shaders-check; skill: gpu");
}

const gl::LabSpec kSpec{
    "gpu-assemble",
    gl::LabKind::picture,
    "engine",
    "engine/render/assemble.hpp",
    "render",
    "Does somebody appearing on a dry pad read as being put together from dust and glowing flakes, "
    "is he seen from the first moment, and what do six at once cost?",
    {{"width", "640", "a view's width, px (16:9)"},
     {"scene", "", "a scene file instead of the built-in rooms (relight_scene.hpp)"},
     {"view", "", "the eye: x,y,z,heading,pitch (m, rad)"},
     {"near", "0", "keep only the scene within this many m of him (0: all of it)"},
     {"at", "", "where he appears: x,y,z,turn (m, rad)"},
     {"figure", "", "a .glb whose morph targets are its frames, instead of the stand-in"},
     {"poses", "", "the frames he goes round while he appears: first,count"},
     {"weapon", "", "a held weapon's .glb, built round its grip"},
     {"hold", "", "the weapon's own origin from the eye: right,up,forward (m)"},
     {"body", "0.8", "s from nothing to whole"},
     {"held", "0.6", "the same for the weapon"},
     {"flakes", "1", "0..1: how many flakes and specks"},
     {"film", "0", "write a film at this many frames a second instead"},
     {"film-out", "previews/gpu-assemble-film", "the film's directory"},
     {"slow", "1", "the film's time stretched this many times"},
     {"crowd", "1", "how many arrive in the film"},
     {"hands", "0", "1: film the weapon in the hands instead"},
     {"frames", "0", "frames the cost is timed over (0: untimed)"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
