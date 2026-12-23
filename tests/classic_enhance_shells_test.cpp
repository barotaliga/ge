// games/shooters_edge/classic/enhance/shells.hpp: each case is one of the engine's cases, drawn a
// little larger than life; its sound lands loud and ends silent, the same variant the same sound, a
// soft floor duller than a hard one, metal ringing longer; the sounds' names round-trip and a
// stranger's name is refused.
//
// ge:summary Test: the spent cases' looks, landing sounds and their names
// ge:keywords test classicenhance shells casing look sound name
// ge:skill classicenhance testing
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "render/casing.hpp"
#include "shooters_edge/classic/enhance/shells.hpp"

namespace {

namespace gd = ge::detail;

// The share of a sound's energy in its last half.
double tail_share(const ge::audio::Pcm& p) {
  double all = 0, tail = 0;
  for (size_t i = 0; i < p.samples.size(); ++i) {
    const double e = double(p.samples[i]) * p.samples[i];
    all += e;
    if (i > p.samples.size() / 8) tail += e;
  }
  return all > 0 ? tail / all : 0;
}

// The share of a sound's energy in its high band (a first difference's against the sound's).
double bright(const ge::audio::Pcm& p) {
  double all = 0, high = 0;
  for (size_t i = 1; i < p.samples.size(); ++i) {
    all += double(p.samples[i]) * p.samples[i];
    const double d = double(p.samples[i]) - p.samples[i - 1];
    high += d * d;
  }
  return all > 0 ? high / all : 0;
}

}  // namespace

TEST(each_case_is_one_of_the_engines_a_little_larger_than_life) {
  for (int k = 0; k < ge::classic::kCasings; ++k) {
    const ge::classic::CasingSize z = ge::classic::casing_size(static_cast<ge::classic::Casing>(k));
    const ge::render::CasingLook* look = ge::render::casing_look(z.look);
    CHECK_MSG(look != nullptr, std::string(z.look));
    if (look == nullptr) continue;
    const double scale = z.length_u * 0.025 / look->length_m;
    CHECK(scale >= 1 && scale < 1.4);
  }
}

TEST(a_case_lands_loud_rings_by_what_it_lands_on_and_ends_silent) {
  for (int k = 0; k < ge::classic::kCasings; ++k) {
    const auto c = static_cast<ge::classic::Casing>(k);
    const ge::audio::Pcm stone = ge::classic::casing_sound(c, gd::SurfaceClass::stone, 1);
    CHECK(stone.rate == ge::classic::kCasingRate && !stone.samples.empty());
    float peak = 0;
    for (const float s : stone.samples) peak = std::max(peak, std::fabs(s));
    CHECK(std::fabs(peak - 0.6f) < 1e-5f);
    CHECK(stone.samples.back() == 0);
    // The same variant is the same sound; another is not.
    CHECK(ge::classic::casing_sound(c, gd::SurfaceClass::stone, 1).samples == stone.samples);
    CHECK(ge::classic::casing_sound(c, gd::SurfaceClass::stone, 2).samples != stone.samples);
    // Dirt is duller than stone; brass on metal rings longer than on dirt.
    const ge::audio::Pcm dirt = ge::classic::casing_sound(c, gd::SurfaceClass::dirt, 1);
    CHECK(bright(dirt) < bright(stone));
    const ge::audio::Pcm metal = ge::classic::casing_sound(c, gd::SurfaceClass::metal, 1);
    CHECK(tail_share(metal) > tail_share(dirt));
  }
}

TEST(the_sounds_names_round_trip_and_a_strangers_is_refused) {
  for (int k = 0; k < ge::classic::kCasings; ++k)
    for (int s = 0; s < gd::kSurfaceClasses; ++s)
      for (int v = 0; v < ge::classic::kCasingVariants; ++v) {
        const std::string name = ge::classic::casing_sound_name(
            static_cast<ge::classic::Casing>(k), static_cast<gd::SurfaceClass>(s), v);
        ge::classic::Casing c{};
        gd::SurfaceClass on{};
        int variant = -1;
        CHECK(ge::classic::parse_casing_sound(name, &c, &on, &variant));
        CHECK(int(c) == k && int(on) == s && variant == v);
      }
  CHECK(ge::classic::casing_sound_name(ge::classic::Casing::brass, gd::SurfaceClass::metal, 6) ==
        "ce/shell/brass/metal/2");
  ge::classic::Casing c{};
  gd::SurfaceClass on{};
  int v = 0;
  for (const char* bad :
       {"weapons/guncock.wav", "ce/shell/brass/metal", "ce/shell/tin/metal/1",
        "ce/shell/brass/glass/1", "ce/shell/brass/metal/9", "ce/shell/brass/metal/12"})
    CHECK(!ge::classic::parse_casing_sound(bad, &c, &on, &v));
}
