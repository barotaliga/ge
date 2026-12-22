// The materials' table and the reading of one (material.hpp).
//
// ge:summary Name words, the habits' table, and rust, growth and fibres read from the colours
// ge:keywords material habit table hue chroma rust moss verdigris fibre orientation blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/material.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "blueprint/flow.hpp"

namespace ge::blueprint {
namespace {
constexpr size_t kKinds = static_cast<size_t>(Kind::count);
constexpr std::array<std::string_view, kKinds> kNames = {"unknown", "stone", "brick", "plaster",
                                                         "metal",   "wood",  "dirt",  "grass",
                                                         "glass",   "fluid", "cloth"};

struct Word {
  std::string_view word;
  Kind kind;
};
// In order: the first word found in the name decides, so the narrower come first.
constexpr Word kWords[] = {
    {"wizmet", Kind::metal},   {"grass", Kind::grass},    {"wood", Kind::wood},
    {"plank", Kind::wood},     {"brick", Kind::brick},    {"brk", Kind::brick},
    {"rock", Kind::stone},     {"stone", Kind::stone},    {"window", Kind::glass},
    {"glass", Kind::glass},    {"ground", Kind::dirt},    {"dirt", Kind::dirt},
    {"mud", Kind::dirt},       {"sand", Kind::dirt},      {"metal", Kind::metal},
    {"grnmt", Kind::metal},    {"steel", Kind::metal},    {"iron", Kind::metal},
    {"copper", Kind::metal},   {"cop", Kind::metal},      {"pipe", Kind::metal},
    {"tech", Kind::metal},     {"comp", Kind::metal},     {"door", Kind::metal},
    {"box", Kind::metal},      {"key", Kind::metal},      {"grate", Kind::metal},
    {"plat", Kind::metal},     {"light", Kind::metal},    {"met", Kind::metal},
    {"church", Kind::stone},   {"block", Kind::stone},    {"floor", Kind::stone},
    {"wall", Kind::stone},     {"city", Kind::stone},     {"water", Kind::fluid},
    {"lava", Kind::fluid},     {"slime", Kind::fluid},    {"tele", Kind::fluid},
    {"carpet", Kind::cloth},   {"stucco", Kind::plaster}, {"plaster", Kind::plaster},
    {"concrete", Kind::stone}, {"cobble", Kind::stone},   {"ashlar", Kind::stone},
    {"slab", Kind::stone},     {"bolt", Kind::metal},     {"rivet", Kind::metal},
    {"rust", Kind::metal},     {"patina", Kind::metal}};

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
    {.ragged = 0.8f,
     .crisp = 5,
     .fine = 0.45f,
     .pits = 0.2f,
     .fibre = 0.35f,
     .facet = 0.05f,
     .scratches = 0.5f,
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
    {.ragged = 0.5f,
     .crisp = 3,
     .fine = 0.1f,
     .flake_relief = 0.3f,
     .fine_relief = 0.2f,
     .rough = 0.12f,
     .rough_swing = 0.3f},
    /*fluid*/
    {.ragged = 0.6f,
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

Makeup read_makeup(const LabPlanes& source, const Structure& s, Kind hint) {
  const int w = source.l.w, h = source.l.h;
  Makeup m;
  m.kind = hint;
  if (hint == Kind::unknown) {
    // Green all over is grass; a smooth picture is worked metal; the rest is stone.
    const float a = mean_of(source.a), b = mean_of(source.b), grain = mean_of(s.noise);
    m.kind = a < -0.035f && b > 0.03f ? Kind::grass : grain < 0.02f ? Kind::metal : Kind::stone;
  }
  m.rust = Plane(w, h);
  m.growth = Plane(w, h);
  LabPlanes near(w, h);
  near.l = blurred(source.l, 0.6f), near.a = blurred(source.a, 0.6f),
  near.b = blurred(source.b, 0.6f);
  for (size_t i = 0; i < m.rust.v.size(); ++i) {
    const Lab c = near.get(i);
    const float light = std::max(c.l, 0.12f);
    // The hue's pull against the lightness, so a dark rust is as rusty as a lit one.
    const float warm = (0.75f * c.a + 0.66f * c.b) / light, green = -c.a / light;
    if (m.kind == Kind::metal) {
      m.rust.v[i] = ramp(0.10f, 0.24f, warm);
      m.growth.v[i] = ramp(0.05f, 0.13f, green);
    } else if (m.kind != Kind::grass && m.kind != Kind::glass && m.kind != Kind::fluid) {
      m.growth.v[i] = ramp(0.06f, 0.14f, green);
    }
  }
  m.coat = Plane(w, h);
  if (m.kind == Kind::metal) {
    // Bare metal is all but grey. A hue that holds over a place is a coat on it: rust where it
    // leans to red, paint where it does not.
    LabPlanes wide(w, h);
    wide.l = blurred(source.l, 2.2f), wide.a = blurred(source.a, 2.2f),
    wide.b = blurred(source.b, 2.2f);
    for (size_t i = 0; i < m.rust.v.size(); ++i) {
      const Lab c = wide.get(i);
      const float light = std::max(c.l, 0.12f);
      const float hue = std::sqrt(c.a * c.a + c.b * c.b) / light;
      const float red = ramp(0.25f, 0.6f, c.a / (std::fabs(c.b) + 0.004f)) * ramp(0.0f, 0.01f, c.b);
      const float coated = ramp(0.045f, 0.095f, hue);
      m.rust.v[i] = std::max(m.rust.v[i], red * ramp(0.07f, 0.15f, hue));
      m.coat.v[i] = coated * (1 - m.rust.v[i]);
      m.growth.v[i] *= 1 - m.coat.v[i];
    }
  }
  m.blades = Plane(w, h, m.kind == Kind::grass ? 1.0f : 0.0f);
  if (m.kind == Kind::grass) {
    // Tufts among stones: green gathered in places and missing in others. Green all over, or
    // specks of it everywhere, is a lawn, and all of it grows.
    Plane green(w, h);
    for (size_t i = 0; i < green.v.size(); ++i) {
      const Lab c = near.get(i);
      green.v[i] = ramp(0.015f, 0.055f, (0.6f * c.b - c.a) / std::max(c.l, 0.12f));
    }
    const Plane patch = blurred(green, 2.5f);
    if (quantile(patch, 0.15f) < 0.12f && quantile(patch, 0.95f) > 0.25f)
      m.blades = blurred(green, 0.7f);
  }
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
