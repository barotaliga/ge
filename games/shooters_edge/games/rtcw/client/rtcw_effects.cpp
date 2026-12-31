// ge:summary Return to Castle Wolfenstein's effect settings registered, and what -1 leaves
// ge:keywords rtcw rtcw_effects add_rtcw_effect_cvars cg_brasstime cg_marktime
// ge:skill console render
// ge:test tests/rtcw_effects_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"

#include <algorithm>

#include "console/cvar.hpp"

namespace shooters_edge::client {

namespace {

namespace con = ge::console;
namespace gc = ge::classic;

struct Whole {
  const char* name;
  int32_t RtcwEffects::*field;
  const char* fallback;
  double least, most;
  const char* help;
  const char* values;
};
constexpr Whole kWholes[] = {
    {"cg_brassTime", &RtcwEffects::cases_ms, "-1", -1, 60000,
     "How long a spent case lies before it is gone, in milliseconds.",
     "-1: as the game has it, 1250 in the campaign and 2500 in a match (the default); 0: no cases; "
     "more: that long"},
    {"cg_marktime", &RtcwEffects::marks_ms, "-1", -1, 600000,
     "How long bullet holes and scorch marks stay, in milliseconds.",
     "-1: as the game has it, 20000 in the campaign and 10000 in a match (the default); 0: no "
     "marks; more: that long"},
    {"cg_bloodTime", &RtcwEffects::stains_s, "120", 0, 3600,
     "How long blood stays on walls and floors, in seconds.",
     "0: none is left; more: that long (120 the default)"},
    {"cg_shadows", &RtcwEffects::shadows, "1", 0, 3,
     "Shadows: a soft one under everyone who stands on something, or those cast by what people "
     "hold and wear and by what lies about. Ripples round those who wade come with any but 0.",
     "0: none, and no ripples; 1: the soft one (the default); 2: cast, in the classic picture; "
     "3: none, ripples alone. With r_shadows_live on the lights throw everyone's own shadow "
     "instead, and no soft one is drawn"},
    {"cg_coronas", &RtcwEffects::glows, "1", 0, 2, "The glow round a lamp you look towards.",
     "0: none; 1: near enough (cg_coronafardist; the default); 2: from any distance"},
    {"cg_particleLOD", &RtcwEffects::particles_thin, "0", 0, 64,
     "Thins out smoke, dust and falling snow, for speed.",
     "0, 1: all of it (0 the default); more: one in so many"},
    {"cg_blinktime", &RtcwEffects::blink_ms, "100", 0, 10000,
     "How long eyes stay shut in a blink, in milliseconds.",
     "0 and up: that long (100 the default)"},
};

struct Part {
  const char* name;
  float RtcwEffects::*field;
  const char* fallback;
  double most;
  const char* help;
  const char* values;
};
// The game's own tuning of what it draws: a cheat each.
constexpr Part kParts[] = {
    {"cg_tracerchance", &RtcwEffects::streak_chance, "0.4", 1,
     "How many of the rounds that meet a body are seen to fly.",
     "0: no round is seen, whatever it meets; 1: all; between: that share (0.4 the default)"},
    {"cg_tracerwidth", &RtcwEffects::streak_half_wide, "0.8", 64,
     "Half the width of a round's streak, in map units.", "0..64 (0.8 the default)"},
    {"cg_tracerlength", &RtcwEffects::streak_long, "160", 8192,
     "How long a round's streak is, in map units.", "0..8192 (160 the default)"},
    {"cg_tracerSpeed", &RtcwEffects::streak_speed, "4500", 100000,
     "How fast a round's streak flies, in map units a second.", "0..100000 (4500 the default)"},
    {"cg_swingSpeed", &RtcwEffects::turn_rate, "0.1", 10,
     "How fast a figure's legs, torso and head turn after its view.",
     "0: they do not turn; up to 10 (0.1 the default)"},
};

}  // namespace

RtcwEffects& rtcw_effects() {
  static RtcwEffects on;
  return on;
}

int32_t rtcw_case_ms(const RtcwEffects& on, gc::RtcwRelease release) {
  if (on.cases_ms >= 0) return on.cases_ms;
  return release == gc::RtcwRelease::kSingle ? 1250 : 2500;
}

int32_t rtcw_mark_ms(const RtcwEffects& on, gc::RtcwRelease release) {
  if (on.marks_ms >= 0) return on.marks_ms;
  return release == gc::RtcwRelease::kSingle ? 20000 : 10000;
}

void add_rtcw_effect_cvars(con::Cvars& v, RtcwEffects& on) {
  on = {};
  for (const Whole& w : kWholes)
    v.bind({.name = w.name,
            .fallback = w.fallback,
            .flags = con::kArchive,
            .help = w.help,
            .kind = con::CvarKind::integer,
            .min = w.least,
            .max = w.most,
            .values = w.values},
           &(on.*w.field));
  for (const Part& p : kParts)
    v.bind({.name = p.name,
            .fallback = p.fallback,
            .flags = con::kCheat,
            .help = p.help,
            .min = 0,
            .max = p.most,
            .values = p.values},
           &(on.*p.field));
  v.bind({.name = "cg_drawGamemodels",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "The map's models that stand about.",
          .kind = con::CvarKind::boolean,
          .values = "0: none; 1: drawn (the default)"},
         &on.scenery);
  v.bind({.name = "cg_coronafardist",
          .fallback = "1536",
          .flags = con::kArchive,
          .help = "How far off a lamp's glow is still seen, in map units.",
          .min = 0,
          .max = 65536,
          .values = "0..65536: that far (1536 the default)",
          .related = "cg_coronas"},
         &on.glows_reach);
  v.bind({.name = "cg_particleDist",
          .fallback = "1024",
          .flags = con::kArchive,
          .help = "How far off smoke, dust and falling snow are still drawn, in map units.",
          .min = 0,
          .max = 65536,
          .values = "0..65536: that far (1024 the default)",
          .related = "cg_wolfparticles cg_particleLOD"},
         &on.particles_reach);
  v.bind({.name = "cg_wolfparticles",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Smoke, fire, dust, splashes and falling snow.",
          .kind = con::CvarKind::boolean,
          .values = "0: none, for speed; 1: drawn (the default)"},
         &on.particles);
}

}  // namespace shooters_edge::client
