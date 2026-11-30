// engine/render/room_probe.hpp: every face's view sends a screen point along the direction a cube
// texture samples that face's texel by (the cube's own face table: the major axis picks the face,
// the other two its column and row), and back: a camera-relative point lands where the view puts
// it and at the reversed depth near / distance along the face's axis.
//
// ge:summary Tests for the room probe's face views: the cube's face table, there and back
// ge:keywords test render room-probe cube_face_matrices cubemap face-table reversed-depth
// ge:skill render testing
#include <cmath>

#include "check.hpp"
#include "render/room_probe.hpp"

namespace {

namespace r = ge::render;

// The cube texture's sampling rule: the face of the major axis, and its (s, t) in 0..1, t down.
void sample_face(const double d[3], int& face, double& s, double& t) {
  const double ax = std::fabs(d[0]), ay = std::fabs(d[1]), az = std::fabs(d[2]);
  double sc, tc, ma;
  if (ax >= ay && ax >= az) {
    face = d[0] > 0 ? 0 : 1;
    sc = d[0] > 0 ? -d[2] : d[2];
    tc = -d[1];
    ma = ax;
  } else if (ay >= az) {
    face = d[1] > 0 ? 2 : 3;
    sc = d[0];
    tc = d[1] > 0 ? d[2] : -d[2];
    ma = ay;
  } else {
    face = d[2] > 0 ? 4 : 5;
    sc = d[2] > 0 ? d[0] : -d[0];
    tc = -d[1];
    ma = az;
  }
  s = 0.5 * (sc / ma + 1);
  t = 0.5 * (tc / ma + 1);
}

void mul(const float m[16], const double in[4], double out[4]) {
  for (int row = 0; row < 4; ++row) {
    out[row] = 0;
    for (int col = 0; col < 4; ++col) out[row] += m[col * 4 + row] * in[col];
  }
}

}  // namespace

TEST(each_face_s_screen_samples_back_on_that_face_at_that_texel) {
  for (int f = 0; f < 6; ++f) {
    float vp[16], inv[16];
    r::cube_face_matrices(f, r::kRoomProbeNear, vp, inv);
    for (int i = 0; i < 5; ++i) {
      for (int j = 0; j < 5; ++j) {
        const double u = 0.1 + 0.2 * i, v = 0.1 + 0.2 * j;  // the screen, v down
        const double ndc[4] = {2 * u - 1, 1 - 2 * v, 0.5, 1};
        double w[4];
        mul(inv, ndc, w);
        const double dir[3] = {w[0] / w[3], w[1] / w[3], w[2] / w[3]};
        int face = -1;
        double s = 0, t = 0;
        sample_face(dir, face, s, t);
        CHECK(face == f);
        CHECK(std::fabs(s - u) < 1e-5);
        CHECK(std::fabs(t - v) < 1e-5);
      }
    }
  }
}

TEST(a_point_lands_where_the_face_puts_it_at_the_reversed_depth) {
  const double p[6][4] = {{3, 0.5, -0.7, 1},  {-2, 0.3, 0.4, 1}, {0.2, 4, -1, 1},
                          {-0.6, -5, 0.8, 1}, {0.1, -0.9, 6, 1}, {1.2, 0.4, -2.5, 1}};
  for (int f = 0; f < 6; ++f) {
    float vp[16], inv[16];
    r::cube_face_matrices(f, r::kRoomProbeNear, vp, inv);
    double clip[4];
    mul(vp, p[f], clip);
    CHECK(clip[3] > 0);  // in front of the face that holds it
    const double ndc[4] = {clip[0] / clip[3], clip[1] / clip[3], clip[2] / clip[3], 1};
    const double axis = std::fabs(p[f][f / 2]);
    CHECK(std::fabs(ndc[2] - r::kRoomProbeNear / axis) < 1e-6);
    int face = -1;
    double s = 0, t = 0;
    sample_face(p[f], face, s, t);
    CHECK(face == f);
    CHECK(std::fabs(s - 0.5 * (ndc[0] + 1)) < 1e-5);
    CHECK(std::fabs(t - 0.5 * (1 - ndc[1])) < 1e-5);
    double back[4];
    mul(inv, ndc, back);
    for (int k = 0; k < 3; ++k) CHECK(std::fabs(back[k] / back[3] - p[f][k]) < 1e-4);
  }
}
