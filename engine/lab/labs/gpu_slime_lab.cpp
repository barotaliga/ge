// LAB `gpu-slime`: SLIME DRAWN (render/liquid.hpp), on the software adapter, in a pit 40 m across
// in a quarry floor with stones on its bed. Named views: the five named slimes side by side from
// the rim (toxic, gel, mucus, sludge, tar); each close up, where the bubbles, the scum and the
// oily film show; the toxic slime glowing at night; the gel seen into, the stones on the bed
// through it; one gale over three slimes, the ripples each keeps after its viscosity; and the far
// wall mirrored in the tar, the scene's reflections off and on; and the eye under the level of
// the toxic slime and the gel, looking across and up; and the acid at work: a body dropped into the
// toxic slime, standing in it and gone. It fails on a GPU error, a pipeline made
// after the load, or a view with no slime in it.
//
// ge:summary Lab: slime drawn: five looks, close, glowing, seen into, gale, reflections, from below
// ge:keywords lab gpu slime toxic gel mucus sludge tar bubbles scum film iridescence ripples
// ge:keywords kubelka-munk glow picture software-adapter reflections ssr mirror from-below
// ge:keywords acid reaction froth contact
// ge:skill render water labs
// ge:test tests/render_slime_field_test.cpp
#include <cctype>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "render/liquid.hpp"
#include "water/contacts.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace gw = ge::water;
namespace ls = ge::lab::liquid_scene;
using gl::Det;
constexpr double kHallCd = 3000;  // cd/m^2: the eye in a lit hall, by the frame's own white
constexpr uint8_t kConcrete[3] = {118, 114, 104};
const std::vector<std::string> kSlimes = {"slime", "slime-gel", "slime-mucus", "slime-sludge",
                                          "slime-tar"};

void put(ge::gpu::Device& d, ls::Scene& s, const std::string& name, double wind) {
  const gw::World world = ls::pit_world(name, wind);
  const gr::LiquidLook& look = *gr::find_liquid_look(name);
  const double toward = world.wind.from + 3.14159265358979;
  if (s.liquids.bodies.empty()) {
    gr::add_liquid_body(d, s.liquids, world.bodies[0], look, wind, toward, 2 * ls::kHalf);
  } else {
    gr::set_liquid_body(d, s.liquids, 0, world.bodies[0], look, wind, toward, 2 * ls::kHalf);
  }
}

gl::Picture strip(const std::vector<gl::Picture>& pics, const std::vector<std::string>& labels,
                  int columns) {
  const int tw = pics[0].width, th = pics[0].height;
  const int rows = (static_cast<int>(pics.size()) + columns - 1) / columns;
  gl::Picture sheet =
      gl::create_picture(columns * (tw + 10) + 10, rows * (th + 14) + 6, {250, 250, 248});
  for (size_t i = 0; i < pics.size(); ++i) {
    const int ox = 10 + static_cast<int>(i % columns) * (tw + 10);
    const int oy = 4 + static_cast<int>(i / columns) * (th + 14);
    gl::draw_text(sheet, ox, oy, labels[i], {24, 26, 32});
    ls::paste(sheet, pics[i], ox, oy + 10);
  }
  return sheet;
}

std::string upper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  auto device = ge::gpu::create_device({.label = "gpu-slime", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    // The same deterministic numbers as a run with pictures, so the digest is the same on every
    // row.
    lab.note("No GPU adapter on this machine: no pictures.");
    ls::placeholders(lab, {"looks", "close", "glow", "gel", "gale", "reflections", "from-below",
                           "acid", "hall"});
    ls::checked(lab, 0, 0);
    return;
  }
  std::vector<std::unique_ptr<ge::gpu::Device>> devices;
  devices.push_back(std::move(device));
  const auto fresh = [&]() -> ge::gpu::Device& {
    devices.push_back(ge::gpu::create_device({.label = "gpu-slime", .validation = 1}));
    return *devices.back();
  };
  const double t = 20;
  const int tw = static_cast<int>(w / 2), th = static_cast<int>(h / 2);
  // THE LOOKS from the rim, by day.
  {
    ge::gpu::Device& d = *devices.front();
    ls::Scene s;
    if (!ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th))) {
      lab.fail("the liquid's pipelines did not build", "Read the gpu: lines above. Skill: render.");
      return;
    }
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    const gr::FrameView v =
        ls::view_at(ls::kPitX - 4, ls::kFloor + 5, ls::kPitZ - 28, 0.12, -0.3, 0.6, 2.4, t);
    for (const std::string& name : kSlimes) {
      put(d, s, name, 3);
      const gl::Picture pic = ls::draw(d, s, v);
      const gl::Picture dry = ls::draw(d, s, v, false);
      const double share = ls::changed(pic, dry);
      lab.metric(name + ".share", share, "", Det::measured);
      if (share < 0.05) {
        lab.fail("the " + name + " view shows no slime (" + ls::fixed(share * 100, 1) + "%)",
                 "Check the body's box and prepare_liquid (engine/render/liquid.cpp). "
                 "Skill: render.");
      }
      pics.push_back(pic);
      labels.push_back(upper(name));
    }
    pics.push_back(ls::draw(d, s, v, false));
    labels.push_back("THE PIT EMPTY");
    lab.shot({"looks",
              "THE FIVE SLIMES",
              "A pit 40 m across, 3 m deep with stones on its bed, filled with each named slime "
              "and seen from its rim 5 m up under a light air; the sun 35 degrees up. The last "
              "tile is the pit empty.",
              "the toxic slime an opaque bright green; the gel clear green-cyan with the stones "
              "showing through; the mucus a pale milky yellow-green and glossy; the sludge "
              "olive-brown under drifting grey-brown scum; the tar black glass mirroring the sky",
              {}},
             strip(pics, labels, 3), Det::measured);
  }
  // CLOSE UP: 1 m over each, looking down.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    const gr::FrameView v =
        ls::view_at(ls::kPitX + 2, ls::kLevel + 1.0, ls::kPitZ - 6, 0.3, -0.7, 0.5, 2.0, t);
    for (const std::string& name : kSlimes) {
      put(d, s, name, 3);
      pics.push_back(ls::draw(d, s, v));
      labels.push_back(upper(name));
    }
    lab.shot({"close",
              "THE SLIMES CLOSE UP",
              "Each slime from 1 m over it, looking down and out toward the sun's side.",
              "bubbles swelling and bursting into rings on the toxic slime, the mucus and the "
              "sludge; the scum's patches matte against the sludge's gloss with an oily rainbow "
              "between; the tar's slow fat bubble and its film's interference colours",
              {}},
             strip(pics, labels, 3), Det::measured);
  }
  // THE TOXIC SLIME AT DUSK AND AT NIGHT, keyed to its own glow.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    put(d, s, "slime", 2);
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    for (const double sun : {0.6, -0.05, -0.4}) {
      gr::FrameView v =
          ls::view_at(ls::kPitX - 4, ls::kFloor + 5, ls::kPitZ - 28, 0.12, -0.3, sun, 2.4, t);
      v.adapt_cd = gr::adapt_for(*gr::find_liquid_look("slime"), 1.0);
      pics.push_back(ls::draw(d, s, v));
      labels.push_back(sun > 0 ? "BY DAY" : (sun > -0.2 ? "AT DUSK" : "AT NIGHT"));
    }
    lab.shot({"glow",
              "THE TOXIC SLIME'S OWN LIGHT",
              "The toxic slime by day, at dusk and at night, the eye keyed to its glow (60 cd/m^2 "
              "of green, pulsing slowly).",
              "by day an opaque green; at dusk and at night a green glow brighter in the bubbles, "
              "the pit's rim lit only by the sky",
              {}},
             strip(pics, labels, 3), Det::measured);
  }
  // THE GEL SEEN INTO: from over the stones.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, w, h);
    put(d, s, "slime-gel", 1);
    const gr::FrameView v =
        ls::view_at(ls::kPitX - 6, ls::kLevel + 3, ls::kPitZ - 10, 0.2, -0.55, 0.9, 2.0, t);
    lab.shot({"gel",
              "THE GEL SEEN INTO",
              "The clear gel from 3 m over it, looking down toward the stones on the pit's bed "
              "2 to 3 m under its surface.",
              "the stones visible through the gel, greener and dimmer the deeper they lie; the "
              "sky's reflection on top only where the view grazes",
              {}},
             ls::draw(d, s, v), Det::measured);
  }
  // A GALE OVER THREE SLIMES: the ripples each keeps.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    const gr::FrameView v =
        ls::view_at(ls::kPitX - 4, ls::kLevel + 2, ls::kPitZ - 16, 0.1, -0.25, 0.25, 0.3, t);
    for (const std::string name : {"slime-mucus", "slime", "slime-gel"}) {
      put(d, s, name, 18);
      pics.push_back(ls::draw(d, s, v));
      const gw::Stuff st = gw::liquid(name);
      labels.push_back(upper(name) + " " + ls::fixed(st.liquid.viscosity, 2) + " PA S");
    }
    lab.shot({"gale",
              "ONE GALE OVER THREE SLIMES",
              "18 m/s over the pit (fetch 40 m) on the mucus (0.05 Pa s), the toxic slime (2 Pa s) "
              "and the gel (30 Pa s, a 20 Pa yield), into the low sun: the wind's ripples are "
              "each cut by the slime's viscosity (water/liquid.hpp's wind_keep).",
              "the mucus rippled across its surface and the sun's glint broken up; the toxic "
              "slime and the gel glassy, the glint one smooth streak",
              {{"wind", "18 m/s"}}},
             strip(pics, labels, 3), Det::measured);
  }
  // THE SCENE IN THE TAR: the far rim and the quarry beyond it mirrored in the tar, from 1.5 m
  // over its near edge, with the scene's reflections off (the sky's alone) and on.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th), 0.05,
                   true);
    put(d, s, "slime-tar", 0);
    const gr::FrameView v =
        ls::view_at(ls::kPitX - 3, ls::kLevel + 1.5, ls::kPitZ - 19, 0.05, -0.06, 0.35, 0.3, t);
    std::vector<gl::Picture> pics;
    s.liquids.reflections = false;
    pics.push_back(ls::draw(d, s, v));
    s.liquids.reflections = true;
    pics.push_back(ls::draw(d, s, v));
    const double share = ls::changed(pics[0], pics[1]);
    lab.metric("reflections.changed-share", share, "", Det::measured);
    if (share < 0.01) {
      lab.fail(
          "the tar mirrors nothing of the scene (" + ls::fixed(share * 100, 1) +
              "% changed by its reflections)",
          "Check scene_mirror in engine/render/wgsl/liquid_light.wgsl and Liquids::reflections. "
          "Skill: render.");
    }
    lab.shot({"reflections",
              "THE SCENE IN THE TAR",
              "The tar from 1.5 m over its near edge, looking across the pit at the far wall and "
              "the quarry floor beyond, with the scene's reflections off (the sky's alone) and on "
              "(the reflected ray marched through the scene's depth).",
              "on the right the far wall and the rim standing upside down in the black glass, "
              "fading toward the near edge where the view looks down into it",
              {}},
             strip(pics, {"SKY ONLY", "THE SCENE MIRRORED"}, 2), Det::measured);
  }
  // FROM BELOW: the eye 0.6 m under the level in the pit's middle, looking across and up at the
  // surface, in the toxic slime (with a game's least view of 4 m) and the clear gel (as thick as
  // it is).
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th), 0.05,
                   true);
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    for (const std::string name : {"slime", "slime-gel"}) {
      put(d, s, name, 2);
      s.liquids.under_reach = name == "slime" ? 4 : 0;
      for (const double pitch : {-0.1, 0.75}) {
        const gr::FrameView v =
            ls::view_at(ls::kPitX - 2, ls::kLevel - 0.6, ls::kPitZ - 6, 0.1, pitch, 0.6, 2.4, t);
        pics.push_back(ls::draw(d, s, v));
        labels.push_back(name + (pitch < 0 ? ", ACROSS" : ", UP AT THE SURFACE"));
      }
    }
    s.liquids.under_reach = 0;
    const gr::FrameView v =
        ls::view_at(ls::kPitX - 2, ls::kLevel - 0.6, ls::kPitZ - 6, 0.1, 0.75, 0.6, 2.4, t);
    const double share = ls::changed(pics[3], ls::draw(d, s, v, false));
    lab.metric("from-below.changed-share", share, "", Det::measured);
    if (share < 0.05) {
      lab.fail("the gel seen from under its level draws nothing round the eye",
               "Check engine/render/slime_under.wgsl and Liquids::eye_under. "
               "Skill: render.");
    }
    lab.shot({"from-below",
              "FROM BELOW",
              "The eye 0.6 m under the level in the pit, by day, looking across it and up at the "
              "surface: the toxic slime (under_reach 4 m, a game's least view; as thick as it is "
              "it shows nothing past 2 cm) and the clear gel (as it is).",
              "the toxic slime a green fog with the pit's floor fading into it a few metres off "
              "and its surface overhead the slime itself, no window up out of it (only water "
              "has one); the gel clear, the bed and walls tinted, its surface overhead the gel "
              "with no sky through it",
              {}},
             strip(pics, labels, 2), Det::measured);
  }
  // THE ACID AT WORK: a body dropped into the toxic slime, standing in it, and gone from it.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    put(d, s, "slime", 1);
    const double x = ls::kPitX, z = ls::kPitZ - 6;
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    // Tenths of a second, the six steps a frame may take: in at 1 s, out at 5 s.
    constexpr int kIn = 10, kOut = 50, kLast = 110;
    double fiercest = 0, after = 0;
    gl::Picture still;
    for (int i = 0; i <= kLast; ++i) {
      const double at = t + 0.1 * i;
      if (i >= kIn && i < kOut) {
        gw::Contact c;
        c.id = 1;
        c.body = 0;
        c.x = x, c.y = ls::kLevel - 0.7, c.z = z;
        c.vy = i == kIn ? -5 : 0;
        c.push = i == kIn ? 1.4 : 0;
        c.depth = 0.7;
        c.height = 1.7;
        gw::note_contact(s.liquids.contacts, c, at);
      }
      gw::contacts_at(s.liquids.contacts, at);
      const gr::FrameView v = ls::view_at(x, ls::kLevel + 1.9, z - 3.2, 0, -0.5, 0.5, 2.0, at);
      const gl::Picture pic = ls::draw(d, s, v);
      for (const int k : {kIn - 1, kIn + 1, kIn + 10, kOut - 5, kOut + 15, kLast}) {
        if (i != k) continue;
        pics.push_back(pic);
        labels.push_back(i < kIn ? "BEFORE"
                                 : (i < kOut ? "IN " + ls::fixed(0.1 * (i - kIn), 1) + " S"
                                             : "OUT " + ls::fixed(0.1 * (i - kOut), 1) + " S"));
      }
      if (i == kIn - 1) still = pic;
      if (i == kIn + 1) fiercest = ls::changed(still, pic);
      if (i == kLast) after = ls::changed(still, pic);
    }
    lab.metric("acid.changed-share", fiercest, "", Det::measured);
    lab.metric("acid.changed-share.after", after, "", Det::measured);
    if (fiercest < 0.05) {
      lab.fail("the slime does not react to a body dropped into it (" +
                   ls::fixed(fiercest * 100, 1) + "% changed)",
               "Check slime_push and prepare_slime (engine/render/slime.cpp), and that the "
               "contact was noted at the frame's time. Skill: water.");
    }
    lab.shot({"acid",
              "THE ACID AT WORK",
              "A body dropped into the toxic slime 3 m in front of the eye, standing in it for "
              "four seconds and then gone: the body itself is not drawn.",
              "a pit punched into the surface with a boiling rim, froth and bright gas running "
              "out along the marbling's threads, a stain where it stood; then the froth thinning "
              "and the marbling closing over the place",
              {}},
             strip(pics, labels, 3), Det::measured);
  }
  // UNDER A ROOF: the acid by the room's light alone, from a lit hall to a dark one. Its glow must
  // fall with the light: what glows as in a lit room reads as a lamp under the pool.
  {
    ge::gpu::Device& d = fresh();
    ls::Scene s;
    ls::make_scene(d, s, kConcrete, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    const gw::World world = ls::pit_world("slime", 0);
    gr::LiquidLook look = *gr::find_liquid_look("slime");
    look.open_sky = 0;
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    double shown[3] = {0, 0, 0};
    const double rooms[3] = {0.6, 0.15, 0.03};
    for (int i = 0; i < 3; ++i) {
      look.room = rooms[i];
      if (i == 0)
        gr::add_liquid_body(d, s.liquids, world.bodies[0], look, 0, 0, 2 * ls::kHalf);
      else
        gr::set_liquid_body(d, s.liquids, 0, world.bodies[0], look, 0, 0, 2 * ls::kHalf);
      gr::FrameView v =
          ls::view_at(ls::kPitX, ls::kLevel + 1.7, ls::kPitZ - 9, 0, -0.45, -0.4, 2.0, t);
      v.adapt_cd = kHallCd;
      pics.push_back(ls::draw(d, s, v));
      labels.push_back("ROOM " + ls::fixed(rooms[i], 2));
      for (size_t k = 0; k < pics.back().rgba.size(); k += 4) {
        const double g = pics.back().rgba[k + 1] / 255.0;
        shown[i] += 4 * g * g / static_cast<double>(pics.back().rgba.size());
      }
      lab.metric("hall.room-" + ls::fixed(rooms[i], 2), shown[i], "", Det::measured);
    }
    if (!(shown[2] < 0.09 * shown[0] && shown[2] > 0)) {
      lab.fail(
          "the acid in a dark hall shows " + ls::fixed(shown[2] / shown[0], 2) +
              " of what it does in a lit one",
          "Check slime_glows (engine/render/wgsl/slime_read.wgsl) and what slime.wgsl scales by "
          "it. Skill: water.");
    }
    lab.shot({"hall",
              "THE ACID UNDER A ROOF",
              "The toxic slime by a room's light alone (a share of a white face's), the eye held.",
              "the same threads in each; bright in the lit hall, a glimmer in the dark one",
              {}},
             strip(pics, labels, 3), Det::measured);
  }
  int errors = 0, late = 0;
  for (const auto& dev : devices) {
    errors += static_cast<int>(dev->errors.load());
    late += static_cast<int>(dev->pipelines_after_load);
  }
  ls::checked(lab, errors, late);
}

const gl::LabSpec kSpec{
    "gpu-slime",
    gl::LabKind::picture,
    "engine",
    "engine/render/liquid.hpp",
    "render",
    "Do the five slimes draw as five different stuffs (opaque, clear, milky, scummed, black), "
    "close up, glowing at night, seen into and in a gale, and does the acid react to a body?",
    {{"width", "640", "a view's width, px (16:9)"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
