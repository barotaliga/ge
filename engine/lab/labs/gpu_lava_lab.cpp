// LAB `gpu-lava`: LAVA DRAWN (render/liquid.hpp), on the software adapter, in a pit 40 m across in
// a quarry floor. Named views: the molten lake by day, at dusk and at night (its light the black
// body's glow of its temperature, so it reads dim by day and blinding by night with no change
// to the look); the pit at night lit by its lava (the glow handed to the frame's lamps), without
// and with its lamps; the crust's cover from open melt to crusted over; a close look at the
// plates, their cracks and the ropy folds; the crust carried by a flow, four moments two seconds
// apart; the surface frame to frame over 20 s, still and flowing (no plate or phase popping); the
// heat shimmer across the lake, off and on; three stones breaking the crust, at four moments; legs
// wading and a body falling in; the eye under the level; and the named looks side by side. It holds
// the glow's brightness to the black body's (a molten pixel's luminance at night against the
// table's), and fails on a GPU error, a pipeline made after the load, or a view with no lava in it.
//
// ge:summary Lab: lava drawn: day, dusk, night, cover, close, flow, shimmer, crust, from below
// ge:keywords lab gpu lava crust plates cracks glow blackbody night dusk flow cover pahoehoe
// ge:keywords lava-light walls liquid_lamps heat-shimmer crust-broken break_liquid_crust
// ge:keywords from-below under-lava
// ge:keywords picture software-adapter
// ge:skill render water labs
// ge:test tests/render_liquid_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "lab/chart.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "render/liquid.hpp"
#include "water/glow.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace gw = ge::water;
namespace ls = ge::lab::liquid_scene;
using gl::Det;
constexpr double kPi = 3.14159265358979323846;
constexpr uint8_t kBasalt[3] = {58, 54, 52};

gr::LiquidLook look_of(const std::string& name) { return *gr::find_liquid_look(name); }

void put(ge::gpu::Device& d, ls::Scene& s, const std::string& liquid, const gr::LiquidLook& look) {
  const gw::World world = ls::pit_world(liquid, 2);
  if (s.liquids.bodies.empty()) {
    gr::add_liquid_body(d, s.liquids, world.bodies[0], look);
  } else {
    gr::set_liquid_body(d, s.liquids, 0, world.bodies[0], look);
  }
  // Its light on the pit's walls and the quarry round it.
  s.lamps.clear();
  gr::liquid_lamps(world.bodies[0], look, s.lamps);
}

// A sheet of `pics` side by side with a label over each.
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

// THE GLOW'S NUMBERS: the black body's luminance by temperature (no GPU needed).
void glow_table(gl::Lab& lab) {
  gl::LabTable table{
      "A black body's glow (water/glow.hpp)", {"T (C)", "luminance (cd/m^2)", "r", "g", "b"}, {}};
  for (const double c : {500.0, 600.0, 700.0, 800.0, 900.0, 1000.0, 1100.0, 1150.0, 1200.0}) {
    const gw::Glow g = gw::glow_of(c + 273.15, 0.9);
    table.rows.push_back({ls::fixed(c, 0), ls::fixed(g.luminance, 3), ls::fixed(g.colour.r, 3),
                          ls::fixed(g.colour.g, 3), ls::fixed(g.colour.b, 3)});
    lab.metric("glow." + ls::fixed(c, 0), g.luminance, "cd/m^2");
  }
  lab.table(table);
}

void run(gl::Lab& lab) {
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  auto device = ge::gpu::create_device({.label = "gpu-lava", .validation = 1});
  if (!device) {
    if (ls::gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    // The same deterministic numbers as a run with pictures, so the digest is the same on every
    // row.
    lab.note("No GPU adapter on this machine: no pictures.");
    ls::placeholders(
        lab, {"day", "dusk", "night", "night-walls-off", "night-walls", "cover", "close", "flow",
              "steady", "shimmer", "crust-broken", "from-below", "looks"});
    // The steady view's film by the same name (a file's name is in the digest).
    lab.attach("steady.gif", {}, Det::measured);
    glow_table(lab);
    ls::checked(lab, 0, 0);
    return;
  }
  std::vector<std::unique_ptr<ge::gpu::Device>> devices;
  devices.push_back(std::move(device));
  const auto fresh = [&]() -> ge::gpu::Device& {
    devices.push_back(ge::gpu::create_device({.label = "gpu-lava", .validation = 1}));
    return *devices.back();
  };
  ge::gpu::Device& d = *devices.front();
  ls::Scene big;
  if (!ls::make_scene(d, big, kBasalt, w, h)) {
    lab.fail("the liquid's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  put(d, big, "lava", look_of("lava"));
  // From the pit's south rim, 5 m over the floor, looking north and down into it.
  const double t = 30;
  struct Case {
    std::string id, title, caption, look_for;
    double sun;
  };
  for (const Case& c : std::vector<Case>{
           {"day", "A LAVA LAKE BY DAY",
            "Basalt lava at 1150 C in a pit 40 m across, its crust 45 % over in plates 1 m "
            "across, seen from the rim 6 m up; the sun 35 degrees up behind the camera's left.",
            "black glassy plates with glints of the sun, thin orange cracks between them, open "
            "patches of melt orange-yellow; the glow modest beside the sunlit rock",
            0.6},
           {"dusk", "THE SAME AT DUSK",
            "The same lake with the sun just under the horizon: nothing in the look has changed, "
            "only the light round it.",
            "the cracks and the melt now the brightest things in the picture, a bloom round the "
            "open melt, the crust's plates dark red at their young edges",
            -0.03},
           {"night", "THE SAME AT NIGHT",
            "The same lake on a moonless night: the eye adapted to the dark sky, the lava's own "
            "light is all that shows.",
            "the open melt blown out yellow-white with a wide glow, every crack a bright line, "
            "the crust's older plates black between them",
            -0.4}}) {
    gr::FrameView v =
        ls::view_at(ls::kPitX - 4, ls::kFloor + 6, ls::kPitZ - 30, 0.12, -0.32, c.sun, 2.4, t);
    v.adapt_cd = gr::adapt_for(look_of("lava"), 1.5);
    const gl::Picture pic = ls::draw(d, big, v);
    const gl::Picture dry = ls::draw(d, big, v, false);
    const double share = ls::changed(pic, dry);
    lab.metric(c.id + ".lava-share", share, "", Det::measured);
    if (share < 0.05) {
      lab.fail("the " + c.id + " view shows no lava (" + ls::fixed(share * 100, 1) + "% changed)",
               "Check prepare_liquid and the body's box (engine/render/liquid.cpp). "
               "Skill: render.");
    }
    lab.shot({c.id, c.title, c.caption, c.look_for, {{"sun", ls::fixed(c.sun, 2) + " rad"}}}, pic,
             Det::measured);
  }

  // THE WALLS AT NIGHT: the lava's light on the pit's walls and the quarry floor round it
  // (`liquid_lamps`), the eye adapted to the lit rock rather than the melt; without its lamps, then
  // with them.
  {
    gr::FrameView v =
        ls::view_at(ls::kPitX - 4, ls::kFloor + 6, ls::kPitZ - 30, 0.12, -0.32, -0.4, 2.4, t);
    v.adapt_cd = gr::adapt_for(look_of("lava"), 0.02);
    const std::vector<gr::LocalLight> lamps = big.lamps;
    big.lamps.clear();
    const gl::Picture dark = ls::draw(d, big, v);
    big.lamps = lamps;
    const gl::Picture lit = ls::draw(d, big, v);
    double cd = 0;
    for (const gr::LocalLight& l : lamps) cd += l.candela;
    lab.metric("walls.lamps", static_cast<double>(lamps.size()), "count", Det::measured);
    lab.metric("walls.candela", cd, "cd", Det::measured);
    const double share = ls::changed(lit, dark);
    lab.metric("walls.lit-share", share, "", Det::measured);
    if (lamps.empty() || share < 0.02) {
      lab.fail("the lava lights none of the pit round it (" + ls::fixed(share * 100, 1) +
                   "% changed by its lamps)",
               "Check liquid_lamps (engine/render/liquid.cpp) and that liquid_scene's frame_group "
               "binds Lights::buffer. Skill: render.");
    }
    const std::string caption =
        "The night view with the eye adapted to the rock, not the melt: the lava's own glow "
        "handed to the frame's lamps as " +
        std::to_string(lamps.size()) + " point lights over its plan (" + ls::fixed(cd / 1000, 0) +
        " kcd in all).";
    lab.shot({"night-walls-off",
              "THE PIT AT NIGHT, THE LAVA LIGHTING NOTHING",
              caption,
              "the lake glowing but the pit's walls and the floor round it black",
              {}},
             dark, Det::measured);
    lab.shot({"night-walls",
              "THE PIT AT NIGHT, LIT BY ITS LAVA",
              caption,
              "the pit's walls and the rim lit a warm orange from below, brightest nearest the "
              "melt, the floor behind the rim falling off into the dark",
              {{"lamps", std::to_string(lamps.size())}}},
             lit, Det::measured);
  }

  const int tw = static_cast<int>(w / 2), th = static_cast<int>(h / 2);
  // THE COVER: from open melt to crusted over, at dusk from above.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    for (const double cover : {0.15, 0.45, 0.75, 0.97}) {
      gr::LiquidLook l = look_of("lava");
      l.lava.cover = cover;
      put(ds, small, "lava", l);
      gr::FrameView over =
          ls::view_at(ls::kPitX, ls::kFloor + 14, ls::kPitZ - 12, 0.0, -1.0, 0.25, 2.4, t);
      over.adapt_cd = gr::adapt_for(l, 1.5);
      pics.push_back(ls::draw(ds, small, over));
      labels.push_back("COVER " + ls::fixed(cover * 100, 0) + "%");
    }
    lab.shot({"cover",
              "THE CRUST'S COVER",
              "The same lake from 15 m up, the sun 14 degrees up, its crust laid over 15, 45, 75 "
              "and 97 % of it (LavaLook::cover).",
              "open melt bright between rafts of crust at the low covers; at the high ones the "
              "melt only in the cracks and a few windows",
              {}},
             strip(pics, labels, 2), Det::measured);
  }
  // THE PLATES CLOSE UP: from 2.5 m over the crust by day and at night.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    gr::LiquidLook l = look_of("lava");
    l.lava.cover = 0.8;
    put(ds, small, "lava", l);
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    for (const double sun : {0.7, -0.4}) {
      gr::FrameView close =
          ls::view_at(ls::kPitX + 3, ls::kLevel + 2.5, ls::kPitZ - 4, 0.5, -0.75, sun, 2.4, t);
      close.adapt_cd = gr::adapt_for(l, 1.5);
      pics.push_back(ls::draw(ds, small, close));
      labels.push_back(sun > 0 ? "BY DAY" : "AT NIGHT");
    }
    lab.shot({"close",
              "THE CRUST'S PLATES CLOSE UP",
              "The crust from 2.5 m over it, by day and at night.",
              "torn plates of black clinkery crust, the ropy folds running across the flow, "
              "cracks glowing orange where young and narrow and dark where old; no stripes or "
              "grain from the cracks at the far edge",
              {}},
             strip(pics, labels, 2), Det::measured);
  }
  // THE FLOW: the crust carried at 0.6 m/s, four moments 2 s apart, from above at dusk.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    gr::LiquidLook l = look_of("lava");
    l.flow[0] = 0.6;
    put(ds, small, "lava", l);
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    for (int i = 0; i < 4; ++i) {
      const double at = t + 2.0 * i;
      gr::FrameView over =
          ls::view_at(ls::kPitX, ls::kLevel + 9, ls::kPitZ, 0.0, -kPi / 2 + 0.01, 0.1, 2.4, at);
      over.adapt_cd = gr::adapt_for(l, 1.5);
      pics.push_back(ls::draw(ds, small, over));
      labels.push_back("T = " + ls::fixed(at - t, 0) + " S");
    }
    lab.shot({"flow",
              "THE CRUST CARRIED BY THE FLOW",
              "Straight down from 9 m over the lake, its surface flowing east (right) at 0.6 m/s; "
              "four moments 2 s apart.",
              "the plates moving right by about a metre between frames without stretching; "
              "each plate the same plate in every frame, never jumping",
              {{"flow", "0.6 m/s"}}},
             strip(pics, labels, 2), Det::measured);
  }
  // The steady view's film, attached after the last shot as the no-GPU path attaches its own.
  std::vector<gl::Picture> film;
  // THE SURFACE OVER TIME: a still pool and a flowing one straight down from 6 m at dusk, drawn
  // every 0.2 s for 20 s, and the share of each frame's pixels that jumped (moved by more than a
  // sixth of their range) since the frame before. The crust only ever changes by degrees: a plate
  // congeals, cools, melts back and sinks, and the flow's two phases swap where each is unseen,
  // so a jump anywhere is a plate or the whole surface popping.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    constexpr int kFrames = 101;
    constexpr double kStep = 0.2;
    std::vector<gl::Trace> traces;
    double worst = 0;
    for (const double flow : {0.0, 0.6}) {
      gr::LiquidLook l = look_of("lava");
      l.flow[0] = flow;
      l.flow[1] = 0;
      put(ds, small, "lava", l);
      gl::Trace tr{flow > 0 ? "flowing 0.6 m/s" : "still", {}, {}};
      gl::Picture last;
      const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < kFrames; ++i) {
        const double at = t + kStep * i;
        gr::FrameView over =
            ls::view_at(ls::kPitX, ls::kLevel + 6, ls::kPitZ, 0.0, -kPi / 2 + 0.01, -0.03, 2.4, at);
        over.adapt_cd = gr::adapt_for(l, 1.5);
        gl::Picture pic = ls::draw(ds, small, over);
        if (i > 0) {
          const double jumped = ls::changed(last, pic, 40);
          tr.x.push_back(at - t);
          tr.y.push_back(jumped * 100);
        }
        if (flow == 0 && i < 60) film.push_back(gl::shrink(pic, 320));
        last = std::move(pic);
      }
      // The cost of a frame filled with lava looking straight down into it (the software
      // adapter's time, so the shader's work: a GPU's differs in scale, not in order).
      const double ms =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() /
          kFrames;
      lab.metric(std::string("steady.") + (flow > 0 ? "flowing" : "still") + ".frame-ms", ms, "ms",
                 Det::measured);
      if (flow == 0) {
        // The same frames with no liquid drawn: what is left is the lava's own cost.
        const auto b0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 20; ++i) {
          gr::FrameView over = ls::view_at(ls::kPitX, ls::kLevel + 6, ls::kPitZ, 0.0,
                                           -kPi / 2 + 0.01, -0.03, 2.4, t + kStep * i);
          over.adapt_cd = gr::adapt_for(l, 1.5);
          (void)ls::draw(ds, small, over, false);
        }
        const double bare =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - b0)
                .count() /
            20;
        lab.metric("steady.still.lava-ms", ms - bare, "ms", Det::measured);
      }
      // A spike over the trace's own run: a flowing surface changes every frame by its motion,
      // so what counts is a frame far over the usual one.
      std::vector<double> sorted = tr.y;
      std::sort(sorted.begin(), sorted.end());
      const double usual = sorted[sorted.size() / 2] / 100;
      const double spike = sorted.back() / 100 - usual;
      worst = std::max(worst, spike);
      lab.metric(std::string("steady.") + (flow > 0 ? "flowing" : "still") + ".worst-spike", spike,
                 "", Det::measured);
      traces.push_back(std::move(tr));
    }
    if (worst > 0.1) {
      lab.fail("the lava's surface jumps between frames 0.2 s apart (" + ls::fixed(worst * 100, 1) +
                   "% of the pixels at once over the usual frame's change)",
               "A raft appears, breaks or wraps where it is seen: check step_lava's grow and "
               "freeze rates in engine/water/lava_rafts.cpp and lava_seen in "
               "engine/render/lava.wgsl. Skill: render.");
    }
    gl::LineChart line;
    line.frame = {"THE LAVA'S SURFACE FRAME TO FRAME",
                  "straight down from 6 m at dusk, a frame every 0.2 s", "t (s)",
                  "pixels jumped (%)"};
    line.traces = std::move(traces);
    line.rules = {2.0};
    line.spikes = false;
    const gl::Chart chart = gl::line_chart(line);
    lab.shot(
        {"steady",
         chart.title,
         "A still pool and one flowing at 0.6 m/s, straight down from 6 m at dusk, drawn every "
         "0.2 s for 20 s: the share of the pixels that changed by more than 40 of 255 since "
         "the frame before (the flowing one's level is its motion; a spike is a pop). The still "
         "pool's first 12 s are steady.gif.",
         "both lines flat, the still one near zero, no spikes: no plate vanishing at once and no "
         "swap of the "
         "whole surface every 8 s",
         {{"step", "0.2 s"}}},
        gl::to_picture(chart.plot), Det::measured);
  }
  // THE SHIMMER: across the lake from 1.6 m over the near rim at dusk, the far wall and the
  // quarry beyond seen through the hot air, without the shimmer and with it.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th), 0.05,
                   true);
    gr::LiquidLook l = look_of("lava");
    const gr::FrameView v =
        ls::view_at(ls::kPitX - 2, ls::kFloor + 1.6, ls::kPitZ - 23, 0.05, -0.05, -0.03, 2.4, t);
    gr::FrameView lit = v;
    lit.adapt_cd = gr::adapt_for(l, 0.3);
    std::vector<gl::Picture> pics;
    l.lava.shimmer = 0;
    put(ds, small, "lava", l);
    pics.push_back(ls::draw(ds, small, lit));
    l.lava.shimmer = look_of("lava").lava.shimmer;
    put(ds, small, "lava", l);
    pics.push_back(ls::draw(ds, small, lit));
    gr::FrameView later = lit;
    later.time_s = t + 0.15;
    pics.push_back(ls::draw(ds, small, later));
    const double share = ls::changed(pics[0], pics[1]);
    lab.metric("shimmer.changed-share", share, "", Det::measured);
    if (share < 0.005) {
      lab.fail("the shimmer bends nothing (" + ls::fixed(share * 100, 2) + "% changed by it)",
               "Check bend in engine/render/wgsl/liquid_heat.wgsl and fs_air in liquid.wgsl. "
               "Skill: render.");
    }
    lab.shot({"shimmer",
              "THE HEAT SHIMMER",
              "Across the lake at dusk from 1.6 m over the near rim: without the shimmer, with it, "
              "and with it 0.15 s later (LavaLook::shimmer, " +
                  ls::fixed(l.lava.shimmer * 1000, 1) +
                  " mrad a metre of hot air, in a layer 3 m deep).",
              "the far rim's edge and the lava's far part wavering, rippled differently in the "
              "last frame; the near lava and the sky over the layer steady",
              {}},
             strip(pics, {"NO SHIMMER", "SHIMMER", "0.15 S LATER"}, 3), Det::measured);
  }
  // THE CRUST BROKEN: three stones fall into a crusted lake, seen from above at dusk at four
  // moments after.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    gr::LiquidLook l = look_of("lava-crusted");
    put(ds, small, "lava-crusted", l);
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    // Drawn every 0.4 s between the moments kept: the lake is stepped by the frames drawn.
    const auto shoot = [&](double from, double to, const std::string& label) {
      const int frames = std::max(1, static_cast<int>(std::ceil((to - from) / 0.4 - 0.5)));
      for (int k = 1; k <= frames; ++k) {
        const double at = from + 0.4 * k;
        gr::FrameView over = ls::view_at(ls::kPitX, ls::kLevel + 12, ls::kPitZ, 0.0,
                                         -kPi / 2 + 0.01, 0.1, 2.4, std::min(at, to));
        over.adapt_cd = gr::adapt_for(l, 1.5);
        gl::Picture pic = ls::draw(ds, small, over);
        if (k == frames) pics.push_back(std::move(pic));
      }
      labels.push_back(label);
    };
    shoot(t - 1, t, "BEFORE");
    gr::break_liquid_crust(small.liquids, 0, ls::kPitX - 3, ls::kPitZ + 1, 1.2, t);
    gr::break_liquid_crust(small.liquids, 0, ls::kPitX + 3.5, ls::kPitZ - 2, 0.6, t);
    gr::break_liquid_crust(small.liquids, 0, ls::kPitX + 1, ls::kPitZ + 4, 2.0, t);
    shoot(t, t + 0.4, "T = 0.4 S");
    shoot(t + 0.4, t + 4, "T = 4 S");
    shoot(t + 4, t + 20, "T = 20 S");
    const double share = ls::changed(pics[0], pics[1]);
    lab.metric("crust-broken.changed-share", share, "", Det::measured);
    if (share < 0.01) {
      lab.fail("the crust shows no break where the stones fell in",
               "Check break_liquid_crust and touch_lava in engine/water/lava_rafts.cpp. "
               "Skill: render.");
    }
    lab.shot({"crust-broken",
              "THE CRUST BROKEN",
              "The crusted lake from 12 m over it: three stones fall in at once (breaks of 0.6, "
              "1.2 and 2 m), shown before, and 0.4, 4 and 20 s after.",
              "three holes of bright melt with torn edges, the crust round them broken into "
              "shards with glowing cracks, and a crest running out in the first moment; the "
              "holes skinning over, the small one shrunk to a spot by the end",
              {}},
             strip(pics, labels, 2), Det::measured);
  }
  // WADED: legs walking through the crust and a body falling in, seen from the rim at night, with
  // the level a lamp of the pool would be given over the seconds (lava_lamp_level).
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    const gr::LiquidLook l = look_of("lava");
    put(ds, small, "lava", l);
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    double least = 1e9, most = 0;
    for (int i = 0; i <= 200; ++i) {
      const double at = i * 0.05;
      if (at > 1 && at < 6) {
        for (const double side : {-0.12, 0.12}) {
          gr::touch_lava_body(small.liquids, 0,
                              {.x = ls::kPitX - 3 + 1.2 * (at - 1),
                               .z = ls::kPitZ - 9 + side,
                               .vx = 1.2,
                               .vz = 0,
                               .radius = 0.12});
        }
      }
      if (i == 140) gr::break_liquid_crust(small.liquids, 0, ls::kPitX, ls::kPitZ - 8, 0.9, t + at);
      gr::FrameView v =
          ls::view_at(ls::kPitX, ls::kLevel + 3.2, ls::kPitZ - 14, 0.0, -0.5, -0.2, 2.4, t + at);
      v.adapt_cd = gr::adapt_for(l, 1.5);
      gl::Picture pic = ls::draw(ds, small, v);
      const double level = gr::lava_lamp_level(small.liquids, 0, ls::kPitX, ls::kPitZ - 8, 2.5);
      least = std::min(least, level);
      most = std::max(most, level);
      if (i == 18 || i == 80 || i == 116 || i == 143 || i == 160 || i == 200) {
        pics.push_back(std::move(pic));
        labels.push_back("T = " + ls::fixed(at, 1) + " S");
      }
    }
    const double share = ls::changed(pics[0], pics[1]);
    lab.metric("waded.changed-share", share, "", Det::measured);
    lab.metric("waded.lamp-level-least", least, "ratio", Det::measured);
    lab.metric("waded.lamp-level-most", most, "ratio", Det::measured);
    if (!(most > least + 0.05)) {
      lab.fail("a lamp of the pool keeps one level while legs and a body break its crust",
               "Check lava_lamp_level in engine/render/liquid.cpp and lava_level in "
               "engine/water/lava_rafts.cpp. Skill: water.");
    }
    lab.shot(
        {"waded",
         "WADED, THEN SOMETHING FALLS IN",
         "From 3 m over the lake at night: nothing yet, legs walking east through the crust "
         "from 1 to 6 s, and a body falling in at 7 s (a break of 0.9 m).",
         "a bright torn wake behind the legs, the plates beside it pushed and cracked, a white "
         "hot hole with thrown drops at the fall, both skinning over",
         {}},
        strip(pics, labels, 2), Det::measured);
  }
  // FROM BELOW: the eye 0.6 m under the level in the lake, looking across and up.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    put(ds, small, "lava", look_of("lava"));
    std::vector<gl::Picture> pics;
    // As thick as it is, then with a game's reach of 3 m: the goo a player sees round them.
    for (const double reach : {0.0, 3.0}) {
      small.liquids.under_reach = reach;
      for (const double pitch : {-0.1, 0.75}) {
        gr::FrameView v =
            ls::view_at(ls::kPitX - 2, ls::kLevel - 0.6, ls::kPitZ - 6, 0.1, pitch, -0.03, 2.4, t);
        v.adapt_cd = gr::adapt_for(look_of("lava"), 1.5);
        pics.push_back(ls::draw(ds, small, v));
      }
    }
    small.liquids.under_reach = 0;
    gr::FrameView v =
        ls::view_at(ls::kPitX - 2, ls::kLevel - 0.6, ls::kPitZ - 6, 0.1, -0.1, -0.03, 2.4, t);
    v.adapt_cd = gr::adapt_for(look_of("lava"), 1.5);
    const double share = ls::changed(pics[0], ls::draw(ds, small, v, false));
    lab.metric("from-below.changed-share", share, "", Det::measured);
    if (share < 0.5) {
      lab.fail("the lava seen from under its level does not fill the view",
               "Check fs_under in engine/render/lava.wgsl and Liquids::eye_under. "
               "Skill: render.");
    }
    lab.shot({"from-below",
              "FROM BELOW",
              "The eye 0.6 m under the molten lake's level at dusk, looking across and up: lava "
              "as thick as it is (top), its own glow filling the view, the eye keyed to the "
              "melt; then with a game's reach of 3 m (bottom), a thick light-red glowing goo the "
              "eye sees a few metres into.",
              "top: the whole view molten orange, darker streaks of cooler melt rising through "
              "it, none of the pit's walls or the sky; bottom: the pit's near walls reddened "
              "through a light-red glow, the far ones lost in it, the surface overhead the "
              "opaque churning melt",
              {}},
             strip(pics, {"ACROSS", "UP AT THE SURFACE", "ACROSS, REACH 3 M", "UP, REACH 3 M"}, 2),
             Det::measured);
  }
  // THE LOOKS.
  {
    ls::Scene small;
    ge::gpu::Device& ds = fresh();
    ls::make_scene(ds, small, kBasalt, static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    std::vector<gl::Picture> pics;
    std::vector<std::string> labels;
    for (const std::string name : {"lava", "lava-crusted"}) {
      put(ds, small, name, look_of(name));
      for (const double sun : {0.6, -0.2}) {
        gr::FrameView v =
            ls::view_at(ls::kPitX - 4, ls::kFloor + 6, ls::kPitZ - 30, 0.12, -0.32, sun, 2.4, t);
        v.adapt_cd = gr::adapt_for(look_of(name), 1.5);
        pics.push_back(ls::draw(ds, small, v));
        labels.push_back(name + (sun > 0 ? " BY DAY" : " AT NIGHT"));
      }
    }
    lab.shot({"looks",
              "THE NAMED LAVA LOOKS",
              "'lava' (molten, 1150 C, flowing) and 'lava-crusted' (near its solidus, 1100 C, "
              "crusted over) by day and at night.",
              "the crusted lake mostly black with a net of fine glowing cracks, the molten one "
              "with open melt",
              {}},
             strip(pics, labels, 2), Det::measured);
  }
  lab.attach("steady.gif", film.empty() ? std::vector<uint8_t>{} : gl::encode_gif_frames(film, 20),
             Det::measured);
  glow_table(lab);
  int errors = 0, late = 0;
  for (const auto& dev : devices) {
    errors += static_cast<int>(dev->errors.load());
    late += static_cast<int>(dev->pipelines_after_load);
  }
  ls::checked(lab, errors, late);
}

const gl::LabSpec kSpec{
    "gpu-lava",
    gl::LabKind::picture,
    "engine",
    "engine/render/liquid.hpp",
    "render",
    "Does lava draw as a black body's glow through a crust of plates, by day, at dusk and at "
    "night, at every cover, close up and flowing?",
    {{"width", "640", "a view's width, px (16:9)"}},
    "--width=256",
    run};
GE_LAB(kSpec);

}  // namespace
