// engine/render/stars.hpp: the table decodes to the catalogue's 9,096 stars, brightest first, the
// sky's own counts to each magnitude; the brightest is where the sky has it and the pole star
// stands at the pole; a catalogue line parses to its place and magnitude, and a table round-trips;
// the field the GPU draws holds the catalogue and the faint stars dealt after it.
//
// ge:summary Tests for the real stars: the table, the counts, the parse, the field
// ge:keywords test render stars star-catalogue magnitude parse encode decode star_field pack_star
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "render/stars.hpp"

namespace {

namespace gr = ge::render;
constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180;

}  // namespace

TEST(the_table_is_the_catalogues_stars_brightest_first) {
  const auto& stars = gr::star_catalogue();
  CHECK(stars.size() == 9096);
  for (size_t i = 1; i < stars.size(); ++i) CHECK(stars[i].mag >= stars[i - 1].mag);
  auto brighter = [&](double m) {
    return std::count_if(stars.begin(), stars.end(), [m](const gr::Star& s) { return s.mag < m; });
  };
  // The sky's own counts: some fifteen stars to the first magnitude, five thousand to the sixth.
  CHECK(brighter(1) >= 12 && brighter(1) <= 18);
  CHECK(brighter(6) >= 4600 && brighter(6) <= 5200);
}

TEST(the_brightest_star_and_the_pole_star_are_in_their_places) {
  const gr::Star& brightest = gr::star_catalogue().front();
  CHECK(std::fabs(brightest.mag + 1.46) < 0.06);
  CHECK(std::fabs(brightest.ra - (6 + 45.15 / 60) / 12 * kPi) < 0.01);
  CHECK(std::fabs(brightest.dec + 16.72 * kDeg) < 0.01);
  // The second-magnitude star within a degree of the north pole.
  int near_pole = 0;
  for (const gr::Star& s : gr::star_catalogue())
    if (s.dec > 89 * kDeg && s.mag < 2.2) ++near_pole;
  CHECK(near_pole == 1);
}

TEST(a_catalogue_line_parses_and_a_table_round_trips) {
  // A line in the catalogue's columns: right ascension 06 45 08.9, declination -16 42 58,
  // magnitude -1.46, B-V 0.00.
  std::string line(147, ' ');
  line.replace(75, 15, "064508.9-164258");
  line.replace(102, 5, "-1.46");
  line.replace(109, 5, " 0.00");
  gr::Star s;
  CHECK(gr::parse_catalogue_line(line, s));
  CHECK(std::fabs(s.ra - (6 + 45 / 60.0 + 8.9 / 3600) / 12 * kPi) < 1e-9);
  CHECK(std::fabs(s.dec + (16 + 42 / 60.0 + 58 / 3600.0) * kDeg) < 1e-9);
  CHECK(s.mag == -1.46 && s.bv == 0);
  std::string blank(147, ' ');
  CHECK(!gr::parse_catalogue_line(blank, s));

  std::vector<gr::Star> in = {{1.0, -0.4, 3.21, 0.48}, {6.0, 1.2, -0.7, 1.6}};
  std::vector<gr::Star> out;
  CHECK(gr::decode_stars(gr::encode_stars(in), out));
  CHECK(out.size() == 2);
  for (size_t i = 0; i < 2; ++i) {
    CHECK(std::fabs(out[i].ra - in[i].ra) < 1e-4);
    CHECK(std::fabs(out[i].dec - in[i].dec) < 1e-4);
    CHECK(std::fabs(out[i].mag - in[i].mag) <= 0.025 + 1e-9);
    CHECK(std::fabs(out[i].bv - in[i].bv) <= 0.0072);
  }
  CHECK(!gr::decode_stars("not base64!", out));
}

TEST(the_field_is_the_catalogue_and_the_faint_after_it) {
  const std::vector<gr::Star>& stars = gr::star_catalogue();
  const std::vector<float>& field = gr::star_field();
  CHECK(field.size() == 4 * (stars.size() + gr::kFaintStars));
  CHECK(&field == &gr::star_field());  // worked once
  for (size_t i = 0; i < field.size() / 4; ++i) {
    const float* row = &field[4 * i];
    const double r2 = double(row[0]) * row[0] + double(row[1]) * row[1] + double(row[2]) * row[2];
    CHECK(std::fabs(r2 - 1) < 1e-5);
    double mag = 0, bv = 0;
    gr::unpack_star(row[3], &mag, &bv);
    if (i < stars.size()) {
      CHECK(std::fabs(mag - stars[i].mag) < 0.02);
    } else {
      CHECK(mag > 6 && mag <= gr::kFaintestDealt + 0.02);
    }
  }
}

TEST(a_stars_magnitude_and_colour_pack_into_one_float) {
  for (int row = 0; row < 27; ++row) {
    for (int column = 0; column < 11; ++column) {
      const double mag = -1.4 + 0.37 * row, bv = -0.3 + 0.21 * column;
      double m = 0, b = 0;
      gr::unpack_star(gr::pack_star(mag, bv), &m, &b);
      CHECK(std::fabs(m - mag) <= 1.0 / 64 && std::fabs(b - bv) < 0.02);
    }
  }
}
