// engine/render/glass.hpp's pure half: a body stands in the pane's mirror picture when it is before
// the pane or reaches into it, never when it is behind, and never while no mirror is drawn. The GPU
// half is held by the gpu-glass lab's digest.
//
// ge:summary Tests for the window glass's mirror: who stands before the pane and who does not
// ge:keywords test glass window mirror in_glass_mirror figures pane
// ge:skill render testing
#include "render/glass.hpp"

#include "check.hpp"

namespace {

namespace gr = ge::render;

gr::GlassMirror facing_z() {  // a pane in the plane z = 2, seen from beyond it
  gr::GlassMirror m;
  m.on = true;
  m.normal[2] = 1;
  m.from = 2;
  return m;
}

}  // namespace

TEST(before_the_pane) {
  const gr::GlassMirror m = facing_z();
  const double before[3] = {5, 1, 3}, behind[3] = {5, 1, 1};
  CHECK(gr::in_glass_mirror(m, before, 0.5));
  CHECK(!gr::in_glass_mirror(m, behind, 0.5));
  CHECK(gr::in_glass_mirror(m, behind, 1.5));  // its arm reaches through
}

TEST(no_mirror_no_one) {
  gr::GlassMirror m = facing_z();
  m.on = false;
  const double before[3] = {0, 0, 9};
  CHECK(!gr::in_glass_mirror(m, before, 0.5));
}
