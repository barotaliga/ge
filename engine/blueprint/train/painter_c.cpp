// The painter as a C function, for the trainer (train.py), which compiles it into a library of its
// own. No game and no build target links this file.
//
// ge:summary The painter behind one C function, for the offline trainer
// ge:keywords painter train ctypes shared library synthetic blueprint reader
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include <algorithm>

#include "blueprint/painter/painter.hpp"
#include "core/parallel.hpp"

// The trainer paints on many threads, a texture each, so one texture is painted on one: this stands
// in for core/parallel.cpp in the trainer's library.
void ge::core::detail::run_bands(const BandJob& job) { job.run(job.body, 0, job.count); }

// Fills: small 3*64*64, lit 3*512*512, light, height, rough and metal 512*512 each, kind 64*64.
extern "C" void ge_paint(uint32_t seed, float* small, float* lit, float* light, float* height,
                         float* rough, float* metal, uint8_t* kind) {
  const ge::blueprint::painter::Painted p = ge::blueprint::painter::paint_one(seed);
  const auto put = [](std::initializer_list<const ge::blueprint::Plane*> planes, float* out) {
    for (const ge::blueprint::Plane* q : planes) out = std::copy(q->v.begin(), q->v.end(), out);
  };
  put({&p.small.l, &p.small.a, &p.small.b}, small);
  put({&p.lit.l, &p.lit.a, &p.lit.b}, lit);
  put({&p.light}, light), put({&p.height}, height), put({&p.rough}, rough), put({&p.metal}, metal);
  std::copy(p.kind.begin(), p.kind.end(), kind);
}
