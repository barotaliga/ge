// The materials' table and the reading of one (material.hpp).
//
// ge:summary Name words, the habits' table, and rust, growth and fibres read from the colours
// ge:keywords material habit table hue chroma rust moss verdigris fibre orientation blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/material.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <string>

#include "blueprint/flow.hpp"
#include "blueprint/reader.hpp"

namespace ge::blueprint {
namespace {
constexpr std::array<std::string_view, kKinds> kNames = {"unknown", "stone", "brick", "plaster",
                                                         "metal",   "wood",  "dirt",  "grass",
                                                         "glass",   "fluid", "cloth"};

struct Word {
  std::string_view word;
  Kind kind;
};
// In order: the first word found in the name decides, so the narrower come first.
constexpr Word kWords[] = {
    {"wizmet", Kind::metal},   {"twall", Kind::metal},     {"sfloor", Kind::metal},
    {"grass", Kind::grass},    {"wood", Kind::wood},       {"plank", Kind::wood},
    {"brick", Kind::brick},    {"brk", Kind::brick},       {"rock", Kind::stone},
    {"stone", Kind::stone},    {"window", Kind::glass},    {"glass", Kind::glass},
    {"ground", Kind::dirt},    {"dirt", Kind::dirt},       {"mud", Kind::dirt},
    {"sand", Kind::dirt},      {"metal", Kind::metal},     {"grnmt", Kind::metal},
    {"steel", Kind::metal},    {"iron", Kind::metal},      {"copper", Kind::metal},
    {"cop", Kind::metal},      {"pipe", Kind::metal},      {"tech", Kind::metal},
    {"comp", Kind::metal},     {"door", Kind::metal},      {"box", Kind::metal},
    {"key", Kind::metal},      {"grate", Kind::metal},     {"plat", Kind::metal},
    {"light", Kind::metal},    {"met", Kind::metal},       {"church", Kind::stone},
    {"block", Kind::stone},    {"floor", Kind::stone},     {"wall", Kind::stone},
    {"city", Kind::stone},     {"water", Kind::fluid},     {"lava", Kind::fluid},
    {"slime", Kind::fluid},    {"tele", Kind::fluid},      {"carpet", Kind::cloth},
    {"stucco", Kind::plaster}, {"plaster", Kind::plaster}, {"concrete", Kind::stone},
    {"rivet", Kind::metal}};

constexpr std::array<Habit, kKinds> kHabits = {{
    /*unknown*/ {.ragged = 0.55f, .crisp = 5, .fine = 0.5f, .rough = 0.75f},
    /*stone*/
    {.ragged = 0.75f,
     .crisp = 7,
     .fine = 0.75f,
     .pits = 0.6f,
     .facet = 0.55f,
     .wear = 0.25f,
     .lamp = 0.085f,
     .flake_relief = 3.0f,
     .fine_relief = 2.6f,
     .rough = 0.85f,
     .rough_swing = 0.3f},
    /*brick*/
    {.ragged = 0.7f,
     .crisp = 8,
     .fine = 0.85f,
     .pits = 0.8f,
     .facet = 0.25f,
     .wear = 0.2f,
     .lamp = 0.08f,
     .flake_relief = 2.2f,
     .fine_relief = 2.6f,
     .rough = 0.9f,
     .rough_swing = 0.2f},
    /*plaster*/
    {.ragged = 0.7f,
     .crisp = 4,
     .fine = 0.5f,
     .pits = 0.3f,
     .flake_relief = 1.0f,
     .fine_relief = 1.4f,
     .rough = 0.88f,
     .rough_swing = 0.2f},
    /*metal*/
    {.drawn = 0.85f,
     .ragged = 0.8f,
     .crisp = 5,
     .fine = 0.45f,
     .pits = 0.2f,
     .fibre = 0.35f,
     .facet = 0.05f,
     .scratches = 0.5f,
     .square = 0.9f,
     .wear = 1.0f,
     .lamp = 0.05f,
     .flake_relief = 0.5f,
     .fine_relief = 0.35f,
     .rough = 0.50f,
     .metal = 1.0f,
     .rough_swing = 2.2f},
    /*wood*/
    {.ragged = 0.35f,
     .crisp = 5,
     .stretch = 3.5f,
     .fine = 0.9f,
     .pits = 0.5f,
     .fibre = 1.0f,
     .wear = 0.2f,
     .lamp = 0.07f,
     .flake_relief = 1.6f,
     .fine_relief = 2.0f,
     .rough = 0.7f,
     .rough_swing = 0.8f},
    /*dirt*/
    {.ragged = 0.45f,
     .crisp = 11,
     .fine = 0.8f,
     .pits = -0.7f,
     .facet = 0.35f,
     .lamp = 0.09f,
     .flake_relief = 4.0f,
     .fine_relief = 3.0f,
     .rough = 0.95f,
     .rough_swing = 0.1f},
    /*grass*/
    {.ragged = 0.3f,
     .crisp = 12,
     .stretch = 3.0f,
     .fine = 0.7f,
     .pits = -0.3f,
     .fibre = 1.0f,
     .facet = 0.5f,
     .lamp = 0.09f,
     .flake_relief = 5.0f,
     .fine_relief = 3.0f,
     .rough = 0.85f,
     .rough_swing = 0.3f},
    /*glass*/
    {.drawn = 1,
     .ragged = 0.5f,
     .crisp = 3,
     .fine = 0.1f,
     .flake_relief = 0.3f,
     .fine_relief = 0.2f,
     .rough = 0.12f,
     .rough_swing = 0.3f},
    /*fluid*/
    {.drawn = 0.5f,
     .ragged = 0.6f,
     .crisp = 2,
     .fine = 0.0f,
     .flake_relief = 0.5f,
     .fine_relief = 0,
     .rough = 0.1f,
     .rough_swing = 0},
    /*cloth*/
    {.ragged = 0.3f,
     .crisp = 5,
     .fine = 0.6f,
     .flake_relief = 1.0f,
     .fine_relief = 1.5f,
     .rough = 0.95f,
     .rough_swing = 0},
}};
// What a name counts for against the reader's own squared likelihoods (at most 1 in all): it
// settles a doubt, and does not turn a surface the reader is sure of.
constexpr float kNamed = 0.8f;
// Rust on a metal: flakes that stand off it.
constexpr Habit kCrust{.ragged = 0.8f,
                       .crisp = 11,
                       .fine = 1.0f,
                       .pits = 0.5f,
                       .facet = 0.3f,
                       .lamp = 0.08f,
                       .flake_relief = 2.4f,
                       .fine_relief = 2.4f,
                       .rough = 0.92f,
                       .rough_swing = 0.1f};

// Where grass grows on a texture that is named for it. Green gathered in places and missing in
// others is tufts among stones; green all over, or specks of it everywhere, is a lawn, and all of
// it grows.
Plane lawn_of(const LabPlanes& source) {
  const Plane l = blurred(source.l, 0.6f), a = blurred(source.a, 0.6f), b = blurred(source.b, 0.6f);
  Plane green(l.w, l.h);
  for (size_t i = 0; i < green.v.size(); ++i)
    green.v[i] = ramp(0.015f, 0.055f, (0.6f * b.v[i] - a.v[i]) / std::max(l.v[i], 0.12f));
  const Plane patch = blurred(green, 2.5f);
  if (quantile(patch, 0.15f) < 0.12f && quantile(patch, 0.95f) > 0.25f) return blurred(green, 0.7f);
  return Plane(l.w, l.h, 1.0f);
}

// Rust, if this is metal: a hue that holds over a place and leans to red. Paint and brass do not,
// and a hue purer than rust ever is, is paint or a lamp.
struct Hues {
  Plane rust;
  Plane pure;  // 0..1: painted or lit, on purpose, and the texels round it that outline it
};
Hues hues_of(const LabPlanes& source) {
  const Plane l = blurred(source.l, 1.2f), a = blurred(source.a, 1.2f), b = blurred(source.b, 1.2f);
  Hues out{Plane(l.w, l.h), Plane(l.w, l.h)};
  Plane own(l.w, l.h);
  for (size_t i = 0; i < own.v.size(); ++i) {
    const Lab c = source.get(i);  // each texel by itself: a small lamp is lost in a mean
    const float chroma = std::sqrt(c.a * c.a + c.b * c.b);
    own.v[i] =
        std::max(ramp(0.115f, 0.16f, chroma), ramp(0.26f, 0.33f, chroma / std::max(c.l, 0.2f)));
  }
  for (int y = 0; y < l.h; ++y)
    for (int x = 0; x < l.w; ++x)
      for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i)
          out.pure.at(x, y) = std::max(out.pure.at(x, y), own.wrapped(x + i, y + j));
  for (size_t i = 0; i < own.v.size(); ++i) {
    const float hue = std::sqrt(a.v[i] * a.v[i] + b.v[i] * b.v[i]) / std::max(l.v[i], 0.12f);
    const float red =
        ramp(0.25f, 0.6f, a.v[i] / (std::fabs(b.v[i]) + 0.004f)) * ramp(0.0f, 0.01f, b.v[i]);
    out.rust.v[i] = red * ramp(0.09f, 0.18f, hue) * (1 - out.pure.v[i]);
  }
  return out;
}
}  // namespace

std::string_view kind_name(Kind k) { return kNames[static_cast<size_t>(k)]; }
const Habit& habit_of(Kind k) { return kHabits[static_cast<size_t>(k)]; }

Kind kind_of_name(std::string_view name) {
  std::string low(name);
  for (char& c : low)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  for (const Word& w : kWords)
    if (low.find(w.word) != std::string::npos) return w.kind;
  return Kind::unknown;
}

Makeup makeup_of(const LabPlanes& source, const Reading& r, Kind hint) {
  Makeup m;
  m.w = source.l.w, m.h = source.l.h;
  const size_t count = source.l.v.size();
  // Lone texels of another material are the reader's doubt, not a material.
  std::array<Plane, kKinds> share;
  float most = -1;
  for (size_t k = 0; k < kKinds; ++k) {
    share[k] = blurred(r.kind[k], 0.8f);
    if (const float mean = mean_of(share[k]); mean > most)
      most = mean, m.kind = static_cast<Kind>(k);
  }
  if (hint != Kind::unknown) m.kind = hint;
  const Plane metal = shrunk(r.metal, r.scale), rough = shrunk(r.rough, r.scale);
  const auto [rust, pure] = hues_of(source);
  constexpr size_t kFields = sizeof(Habit) / sizeof(float);
  using Fields = std::array<float, kFields>;
  m.habit.resize(count);
  m.blades = Plane(m.w, m.h);
  m.rougher = Plane(m.w, m.h), m.metaller = Plane(m.w, m.h);
  for (size_t i = 0; i < count; ++i) {
    Fields sum{};
    float all = 0, crusted = 0, seen = 0, seen_rough = 0, seen_metal = 0;
    const auto add = [&](const Habit& h, float w) {
      const Fields f = std::bit_cast<Fields>(h);
      for (size_t q = 0; q < kFields; ++q) sum[q] += w * f[q];
      all += w;
    };
    for (size_t k = 0; k < kKinds; ++k) {
      float w = share[k].v[i];
      w *= w;  // the likeliest leads
      seen += w, seen_rough += w * kHabits[k].rough, seen_metal += w * kHabits[k].metal;
      const Kind kind = static_cast<Kind>(k);
      if (kind == hint) w += kNamed;
      if (kind == Kind::metal) {  // where it is no longer bare, it is crusted or painted over
        const float crust =
            std::max(rust.v[i], ramp(0.6f, 0.3f, metal.v[i]) * ramp(0.68f, 0.85f, rough.v[i])) *
            (1 - pure.v[i]);
        crusted = w * crust;
        add(kCrust, crusted);
        w *= 1 - crust;
      }
      add(kHabits[k], w);
    }
    for (float& f : sum) f /= all;
    m.habit[i] = std::bit_cast<Habit>(sum);
    if (hint != Kind::fluid) {  // signs, lamps and buttons: all of it meant, hardly any grain
      m.habit[i].drawn = std::max(m.habit[i].drawn, pure.v[i]);
      m.habit[i].fine *= 1 - 0.7f * pure.v[i];
    }
    if (hint != Kind::unknown) {
      const Habit& named = habit_of(hint);
      const float say = kNamed / (seen + kNamed);
      m.rougher.v[i] = say * (named.rough - seen_rough / seen);
      m.metaller.v[i] = say * (named.metal - seen_metal / seen);
    }
    crusted *= rust.v[i] / all;
    m.rougher.v[i] = mix(m.rougher.v[i], kCrust.rough - rough.v[i], crusted);
    m.metaller.v[i] = mix(m.metaller.v[i], 0.15f - metal.v[i], crusted);
    m.blades.v[i] = ramp(0.35f, 0.7f, share[static_cast<size_t>(Kind::grass)].v[i]);
  }
  if (hint == Kind::grass) m.blades = lawn_of(source);
  if (hint == Kind::fluid) m.blades = Plane(m.w, m.h);  // sparks on dark water are no lawn
  const Flow f = flow_of(source, 3.5f, 1.0f);
  m.fibre_x = f.x;
  m.fibre_y = f.y;
  if (m.kind == Kind::wood) {
    // Boards run one way: the whole picture votes, and only a clear local grain disagrees.
    float xx = 0, yy = 0;
    for (size_t i = 0; i < f.x.v.size(); ++i) {
      xx += f.x.v[i] * f.x.v[i] * f.slope.v[i];
      yy += f.y.v[i] * f.y.v[i] * f.slope.v[i];
    }
    const bool across = xx > yy;
    for (size_t i = 0; i < f.x.v.size(); ++i)
      if (f.sure.v[i] < 0.6f)
        m.fibre_x.v[i] = across ? 1.0f : 0.0f, m.fibre_y.v[i] = across ? 0.0f : 1.0f;
  } else if (m.kind == Kind::grass) {
    for (size_t i = 0; i < f.x.v.size(); ++i) m.fibre_x.v[i] = 0, m.fibre_y.v[i] = 1;
  }
  return m;
}

}  // namespace ge::blueprint
