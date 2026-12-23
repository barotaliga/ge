// A lamp's flares joined into one glow (brush/lamp_flares.hpp).
//
// ge:summary Flares on one lamp become one glow, a lone flare is handed on as it stands
// ge:keywords flare lamp lamp_flares lamp_flare_at lamp_faces r_flares
// ge:skill brush
#include "brush/lamp_flares.hpp"

#include <vector>

#include "check.hpp"

namespace {

namespace br = ge::brush;

br::Flare flare(float x, float y, float z, float nx, float ny, float nz) {
  br::Flare f;
  f.origin[0] = x, f.origin[1] = y, f.origin[2] = z;
  f.normal[0] = nx, f.normal[1] = ny, f.normal[2] = nz;
  f.colour[0] = 1, f.colour[1] = 0.5f, f.colour[2] = 0.25f;
  return f;
}

TEST(a_lone_flare_is_handed_on_as_it_stands) {
  const std::vector<br::Flare> one = {flare(8, 16, 24, 1, 0, 0), flare(300, 16, 24, 0, 0, -1)};
  const std::vector<br::LampFlare> lamps = br::lamp_flares(one);
  CHECK(lamps.size() == 2);
  if (lamps.size() != 2) return;
  CHECK(lamps[0].radius == 0 && lamps[0].flare.origin[0] == 8 && lamps[0].flare.normal[0] == 1);
  const float before[3] = {100, 16, 24}, behind[3] = {-100, 16, 24};
  CHECK(br::lamp_faces(lamps[0], before) && !br::lamp_faces(lamps[0], behind));
  float at[3];
  br::lamp_flare_at(lamps[0], before, at);
  CHECK(at[0] == 8 && at[1] == 16 && at[2] == 24);
}

TEST(a_shade_lit_on_every_side_is_one_glow_out_of_the_shade) {
  const std::vector<br::Flare> shade = {
      flare(10, 0, 0, 1, 0, 0),
      flare(-10, 0, 0, -1, 0, 0),
      flare(0, 10, 0, 0, 1, 0),
      flare(0, -10, 0, 0, -1, 0),
  };
  const std::vector<br::LampFlare> lamps = br::lamp_flares(shade);
  CHECK(lamps.size() == 1);
  if (lamps.size() != 1) return;
  CHECK(lamps[0].radius == 10 && lamps[0].flare.origin[0] == 0 && lamps[0].flare.normal[0] == 0);
  CHECK(lamps[0].flare.colour[1] == 0.5f);
  const float eye[3] = {-140, 0, 0};
  CHECK(br::lamp_faces(lamps[0], eye));
  float at[3];
  br::lamp_flare_at(lamps[0], eye, at);
  CHECK(at[0] < -10 && at[0] > -20 && at[1] == 0);
}

TEST(pieces_of_one_panel_keep_its_side) {
  const std::vector<br::Flare> panel = {flare(0, 0, 0, 0, 0, -1), flare(20, 0, 0, 0, 0, -1)};
  const std::vector<br::LampFlare> lamps = br::lamp_flares(panel);
  CHECK(lamps.size() == 1 && lamps[0].flare.normal[2] == -1 && lamps[0].flare.origin[0] == 10);
}

}  // namespace
