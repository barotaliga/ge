// COLOUR as the blueprint reasons about it: OKLab (lightness and two hue axes, even steps look
// even), and the linear light a texel is an average in.
//
// ge:summary sRGB, linear light and OKLab, as planes and as single colours
// ge:keywords colour color srgb linear oklab lab chroma hue blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "blueprint/plane.hpp"

namespace ge::blueprint {

struct Rgb {
  float r = 0, g = 0, b = 0;
};
struct Lab {
  float l = 0, a = 0, b = 0;
};

inline Lab operator+(Lab x, Lab y) { return {x.l + y.l, x.a + y.a, x.b + y.b}; }
inline Lab operator-(Lab x, Lab y) { return {x.l - y.l, x.a - y.a, x.b - y.b}; }
inline Lab operator*(Lab x, float k) { return {x.l * k, x.a * k, x.b * k}; }
inline float dot(Lab x, Lab y) { return x.l * y.l + x.a * y.a + x.b * y.b; }

float to_linear(uint8_t srgb);
uint8_t to_srgb(float linear);
Lab lab_of(Rgb linear);
Rgb rgb_of(Lab lab);

// Three planes that go together: a colour a texel.
struct LabPlanes {
  Plane l, a, b;
  LabPlanes() = default;
  LabPlanes(int w, int h) : l(w, h), a(w, h), b(w, h) {}
  Lab get(size_t i) const { return {l.v[i], a.v[i], b.v[i]}; }
  void set(size_t i, Lab c) {
    l.v[i] = c.l;
    a.v[i] = c.a;
    b.v[i] = c.b;
  }
};

}  // namespace ge::blueprint
