// engine/relight/store: a field written and read back gives the same bytes when written again and
// lights the same points alike; bytes that are cut short, changed anywhere, of another version or
// of another scene are refused with what to do about it, and leave the field empty.
//
// ge:summary Tests for the light field kept as bytes: the way there and back, and what is refused
// ge:keywords test relight write_field read_field store cache damage truncated version pack_light
// ge:skill render testing
#include "relight/store.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

namespace b = ge::bake;
namespace rl = ge::relight;

// A floor 6 m square, a slab over a part of it that glows, and two lamps: view pages, links, what
// glows and bounce.
b::Scene yard() {
  b::Scene s;
  s.materials.push_back({{0.4f, 0.3f, 0.2f}, {0, 0, 0}, false});
  s.materials.push_back({{0, 0, 0}, {0.5f, 0.4f, 0.3f}, false});
  const float quads[3][4][3] = {
      {{-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3}},
      {{0, 1, -1}, {0, 1, 1}, {2, 1, 1}, {2, 1, -1}},
      {{0, 0.9f, -1}, {2, 0.9f, -1}, {2, 0.9f, 1}, {0, 0.9f, 1}},
  };
  for (const auto& q : quads) {
    const auto at = static_cast<uint32_t>(s.positions.size() / 3);
    for (const auto& p : q) s.positions.insert(s.positions.end(), p, p + 3);
    for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
    s.tri_material.insert(s.tri_material.end(), 2, &q == quads ? 0 : 1);
    s.tri_chart.insert(s.tri_chart.end(), 2, b::kNoChart);
  }
  for (const double x : {-1.5, 1.0}) {
    b::Light l;
    l.pos[0] = x;
    l.pos[1] = 2.5;
    l.colour[0] = 5;
    l.colour[1] = 4;
    l.colour[2] = 3;
    l.radius = 0.1;
    l.core = 0.3;
    l.reach = 12;
    s.lights.push_back(l);
  }
  return s;
}

rl::Field built(const b::Scene& s) {
  rl::Spec spec;
  spec.mood = 0;
  return rl::build_field(s, spec);
}

bool refused(const std::vector<uint8_t>& bytes, const b::Scene& s, const char* word) {
  rl::Field f;
  std::string why;
  return !rl::read_field(bytes, s, f, why) && f.tiles.empty() && f.sheets.empty() &&
         why.find(word) != std::string::npos && why.find("next:") != std::string::npos;
}

}  // namespace

TEST(a_field_comes_back_as_it_was_written) {
  const b::Scene s = yard();
  const rl::Field f = built(s);
  CHECK(f.page_count() > 0);
  CHECK(!f.links.empty());
  CHECK(!f.glows.empty());
  const std::vector<uint8_t> bytes = rl::write_field(f);
  rl::Field back;
  std::string why;
  CHECK(rl::read_field(bytes, s, back, why));
  CHECK(why.empty());
  CHECK(rl::write_field(back) == bytes);
  CHECK(!f.fixtures.empty() && back.fixtures.size() == f.fixtures.size());
  CHECK(back.fixtures[0].radius == f.fixtures[0].radius);
  double worst = 0;
  for (int i = 0; i < 16; i++) {
    for (int j = 0; j < 15; j++) {
      const double x = -2.9 + i * 0.37, z = -2.9 + j * 0.41;
      const double p[3] = {x, 0, z};
      // The floor's two halves meet on x = z.
      const uint32_t tri = x < z ? 0 : 1;
      float a[3], c[3];
      rl::field_light(f, s, tri, p, nullptr, a);
      rl::field_light(back, s, tri, p, nullptr, c);
      for (int k = 0; k < 3; k++)
        worst = std::max(worst, std::fabs(double{a[k]} - double{c[k]}) / (double{a[k]} + 0.01));
    }
  }
  CHECK(worst < 0.005);
}

TEST(damaged_bytes_are_refused_and_say_so) {
  const b::Scene s = yard();
  const std::vector<uint8_t> bytes = rl::write_field(built(s));
  CHECK(refused({}, s, "no head"));
  std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 1);
  CHECK(refused(cut, s, "bytes long"));
  for (const size_t at : {size_t{40}, bytes.size() / 2, bytes.size() - 1}) {
    std::vector<uint8_t> changed = bytes;
    changed[at] ^= 1;
    CHECK(refused(changed, s, "checksum"));
  }
  std::vector<uint8_t> older = bytes;
  older[4]++;
  CHECK(refused(older, s, "version"));
  std::vector<uint8_t> other = bytes;
  other[0] = 'x';
  CHECK(refused(other, s, "not a light field"));
}

TEST(another_scenes_field_is_refused) {
  const b::Scene s = yard();
  const std::vector<uint8_t> bytes = rl::write_field(built(s));
  b::Scene fewer = s;
  fewer.lights.pop_back();
  CHECK(refused(bytes, fewer, "not this scene's"));
  b::Scene smaller = s;
  smaller.indices.resize(smaller.indices.size() - 3);
  CHECK(refused(bytes, smaller, "not this scene's"));
}

TEST(packed_light_comes_back_within_its_step) {
  for (const float most : {0.0001f, 0.02f, 0.7f, 1.0f, 37.0f, 60000.0f}) {
    const float c[3] = {most, most * 0.5f, 0};
    float got[3];
    const uint32_t packed = rl::pack_light(c);
    rl::unpack_light(packed, got);
    for (int k = 0; k < 3; k++) CHECK(std::fabs(got[k] - c[k]) <= most / 500 + 1e-7f);
    CHECK(rl::pack_light(got) == packed);
  }
  for (uint32_t w = 0; w < 1024; w++) CHECK(rl::pack_link_weight(rl::unpack_link_weight(w)) == w);
  CHECK(rl::pack_link_weight(0.8f) == 1023);
}

TEST(what_the_lamps_learnt_is_kept) {
  const b::Scene s = yard();
  rl::Spec spec;
  spec.mood = 0;
  spec.learn = 0.03;
  const rl::Field f = rl::build_field(s, spec, [](uint32_t, const double at[3], float rgb[3]) {
    rgb[0] = 0.5f;
    rgb[1] = at[0] < 0 ? 0.4f : 0.2f;
    rgb[2] = 0.1f;
    return true;
  });
  CHECK(f.learnt.lamps.size() == s.lights.size());
  const std::vector<uint8_t> bytes = rl::write_field(f);
  rl::Field back;
  std::string why;
  CHECK(rl::read_field(bytes, s, back, why));
  CHECK(rl::write_field(back) == bytes);
  for (size_t l = 0; l < s.lights.size(); l++) {
    const b::Light a = rl::field_lamp(f, s.lights, l), c = rl::field_lamp(back, s.lights, l);
    CHECK(std::fabs(a.colour[0] - c.colour[0]) < 1e-3 * (1 + a.colour[0]));
    CHECK(std::fabs(a.core - c.core) < 1e-3 && std::fabs(a.reach - c.reach) < 1e-3);
  }
}

// A sky by its pieces is kept, and what each corner sees of it.
TEST(a_sky_by_its_pieces_is_kept) {
  b::Scene s = yard();
  s.dome.emplace();
  for (size_t p = 0; p < s.dome->light.size(); p++)
    s.dome->light[p] = {0.1f, 0.2f, 0.03f * static_cast<float>(p)};
  const rl::Field f = built(s);
  const auto first = static_cast<uint32_t>(f.tiles.size() + f.glows.size());
  CHECK(f.senders() == size_t{first} + b::kDomePieces);
  CHECK(std::any_of(f.links.begin(), f.links.end(),
                    [&](const rl::Link& l) { return l.tile >= first; }));
  const std::vector<uint8_t> bytes = rl::write_field(f);
  rl::Field back;
  std::string why;
  CHECK_MSG(rl::read_field(bytes, s, back, why), why);
  CHECK(back.dome && back.dome->light == s.dome->light);
  CHECK(rl::write_field(back) == bytes);
}
