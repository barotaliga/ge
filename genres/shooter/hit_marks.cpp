// Hit marks: the settings, the watch and the fade (hit_marks.hpp).
//
// ge:summary Hit marks for any shooter: the settings, when a blow landed, how the mark fades
// ge:keywords hit-marker hit-mark cl_hit_markers scr_hit_marker_time add_hit_mark_cvars
// ge:skill shooter variables
// ge:test tests/shooter_hit_marks_test.cpp
#include "shooter/hit_marks.hpp"

namespace ge::shooter {

void add_hit_mark_cvars(console::Cvars& cvars, HitMarkSettings& s) {
  cvars.bind({.name = "cl_hit_markers",
              .fallback = "0",
              .flags = console::kArchive,
              .help = "What tells you that your shot hurt someone, on servers that say so.",
              .kind = console::CvarKind::integer,
              .min = 0,
              .max = 2,
              .values = "0: nothing (the default); 1: a mark round your crosshair; 2: the mark and "
                        "a short sound",
              .related = "scr_hit_marker_time cr_hitsound"},
             &s.show);
  cvars.bind({.name = "scr_hit_marker_time",
              .fallback = "500",
              .flags = console::kArchive,
              .help = "Milliseconds the hit mark takes to fade.",
              .kind = console::CvarKind::integer,
              .min = 0,
              .max = 10000,
              .values = "1..10000: that many milliseconds (500 the default); 0: no mark",
              .related = "cl_hit_markers"},
             &s.fade_ms);
}

bool HitWatch::step(int64_t at, int64_t now) {
  const bool fresh = known && place == at && now > hits;
  known = true;
  place = at;
  hits = now;
  return fresh;
}

float hit_mark_alpha(const HitMarkSettings& s, double age_s) {
  if (s.show <= 0 || s.fade_ms <= 0 || age_s < 0) return 0;
  const double gone = age_s * 1000 / s.fade_ms;
  return gone >= 1 ? 0.0f : static_cast<float>(1 - gone * gone);
}

}  // namespace ge::shooter
