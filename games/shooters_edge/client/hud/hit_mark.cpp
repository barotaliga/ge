// The hit mark every game shares (hit_mark.hpp).
//
// ge:summary The hit mark every game shares: four strokes round the crosshair and a short tick
// ge:keywords hit-marker hit-mark hit_mark draw_hit_mark cl_hit_markers hit-sound tick
// ge:skill shooter ui audio
// ge:test tests/shooters_edge_hit_mark_test.cpp
#include "shooters_edge/client/hud/hit_mark.hpp"

#include <algorithm>
#include <array>

#include "audio/faders.hpp"
#include "audio/sound.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"

namespace shooters_edge::client {

namespace {

namespace au = ge::audio;

// Two small blocks of wood struck together: short enough for a machine gun's hits to stay apart.
constexpr std::array kTickVoices{
    au::tone_voice({.wave = au::Wave::triangle,
                    .from_hz = 1900,
                    .to_hz = 1250,
                    .duration_ms = 45,
                    .volume = 0.3f}),
    au::noise_voice({.duration_ms = 9, .volume = 0.1f}),
};
constexpr au::SoundDef kTick{"hit_tick", "A dry, small tick: your shot landed.", kTickVoices};

// The strokes' ends from the middle and their thickness, as shares of the screen's height.
constexpr float kFrom = 0.011f, kTo = 0.021f, kThick = 0.0025f;

}  // namespace

bool hit_heard(const RemixFiles& remix, const ClientModule* module) {
  return !remix.hitsound.empty() || (module != nullptr && module->beeps_on_hit);
}

void HitMark::frame(const ge::shooter::HitMarkSettings& s, int64_t place, int64_t hits, bool heard,
                    double now_s, au::Synth& synth) {
  if (!watch_.step(place, hits) || s.show <= 0) return;
  at_ = now_s;
  if (s.show < 2 || heard) return;
  au::play_def(synth, kTick, {}, au::kBusEffects);
  ticks_++;
}

void HitMark::draw(ge::ui::DrawList& dl, const ge::shooter::HitMarkSettings& s, const hud::Hud& hud,
                   bool shown, double now_s, int w, int h) const {
  const float alpha = ge::shooter::hit_mark_alpha(s, now_s - at_);
  if (!shown || alpha <= 0) return;
  const float line = static_cast<float>(h) / 480;  // the offsets count the 480 lines
  const float x = static_cast<float>(w) / 2 + static_cast<float>(hud.crosshair.offset[0]) * line;
  const float y = static_cast<float>(h) / 2 + static_cast<float>(hud.crosshair.offset[1]) * line -
                  hud.layout.view_rise;
  draw_hit_mark(dl, x, y, h, alpha);
}

void draw_hit_mark(ge::ui::DrawList& dl, float x, float y, int h, float alpha) {
  const auto high = static_cast<float>(h);
  const float from = std::max(5.0f, high * kFrom), to = std::max(10.0f, high * kTo);
  const float thick = std::max(1.5f, high * kThick);
  // A dark edge under each stroke, so it reads on snow as on a cellar's wall.
  for (const bool edge : {true, false})
    for (const float sx : {-1.0f, 1.0f})
      for (const float sy : {-1.0f, 1.0f})
        dl.line({x + sx * from, y + sy * from}, {x + sx * to, y + sy * to},
                edge ? thick + 2 : thick,
                edge ? ge::ui::Color{0, 0, 0, 0.55f * alpha} : ge::ui::Color{1, 1, 1, alpha});
}

}  // namespace shooters_edge::client
