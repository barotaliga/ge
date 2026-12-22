// ge:summary Return to Castle Wolfenstein's HUD, view and blood settings registered and bound
// ge:keywords rtcw add_rtcw_hud_cvars add_rtcw_view_cvars add_rtcw_blood_cvar spelling synonym
// ge:skill console ui
// ge:test tests/rtcw_cvars_play_test.cpp
#include "shooters_edge/rtcw/client/rtcw_cvars_play.hpp"

#include <string>
#include <string_view>

#include "console/cvar.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

// The game's name `theirs` made a spelling of ours by `join`, its number `scale` times ours. A
// config read before the game was loaded left the name as a loose setting: its value becomes ours.
void spell(con::Cvars& v, std::string_view theirs, std::string_view ours) {
  if (v.find(ours) == nullptr) return;
  const con::Cvar* loose = v.find(theirs);
  if (loose != nullptr && (loose->flags & con::kCreated) != 0) {
    const std::string value = loose->value;
    v.remove_created(theirs);
    v.set(ours, value, con::Source::local);
  }
  v.add_synonym(theirs, ours);
}

struct OnOff {
  const char* name;
  bool hud::RtcwHudSwitches::*field;
  const char* help;
  const char* values;
};
constexpr OnOff kOnOff[] = {
    {"cg_drawStatus", &hud::RtcwHudSwitches::status, "Whether the status bar is drawn.",
     "0: hidden; 1: drawn (the default)"},
    {"cg_drawIcons", &hud::RtcwHudSwitches::icons, "Whether the status bar's icons are drawn.",
     "0: hidden; 1: drawn (the default)"},
    {"cg_crosshairHealth", &hud::RtcwHudSwitches::crosshair_health,
     "Whether the crosshair takes its colour from your health.",
     "0: always white; 1: by your health (the default)"},
};

struct Count {
  const char* name;
  int32_t hud::RtcwHudSwitches::*field;
  const char* fallback;
  double most;
  const char* help;
  const char* values;
};
constexpr Count kCounts[] = {
    {"cg_cursorHints", &hud::RtcwHudSwitches::hints, "1", 4,
     "How the sign for what you look at (a door, an item) is shown.",
     "0: never; 1: swelling (the default); 2: growing; 3: fading in and out; 4: still"},
    {"cg_hintFadeTime", &hud::RtcwHudSwitches::hint_fade_ms, "500", 10000,
     "How long that sign takes to fade once you look away, in milliseconds.",
     "0..10000: that long (500 the default)"},
    {"cg_drawSpreadScale", &hud::RtcwHudSwitches::steadiness, "1", 2,
     "When the bar for how steady your aim is is drawn.",
     "0: never; 1: through a scope (the default); 2: always"},
    {"cg_drawCrosshair", &hud::RtcwHudSwitches::crosshair, "4", 10,
     "The crosshair: one of the game's own ten marks.",
     "0: none; 1..10: that mark (4 the default)"},
};

struct Stride {
  const char* name;
  float ge::classic::StrideFeel::*field;
  const char* fallback;
  const char* help;
  const char* values;
};
constexpr Stride kStrides[] = {
    {"cg_runpitch", &ge::classic::StrideFeel::run_pitch, "0.002",
     "How far your view tips down as you run forward, by your speed.",
     "0: not at all; 0.002: the default; more tips further"},
    {"cg_runroll", &ge::classic::StrideFeel::run_roll, "0.005",
     "How far your view leans as you run sideways, by your speed.",
     "0: not at all; 0.005: the default; more leans further"},
    {"cg_bobup", &ge::classic::StrideFeel::bob_up, "0.005",
     "How far your eye rises with each stride, by your speed.",
     "0: not at all; 0.005: the default; more rises higher"},
    {"cg_bobpitch", &ge::classic::StrideFeel::bob_pitch, "0.002",
     "How far your view nods with each stride, by your speed.",
     "0: not at all; 0.002: the default; more nods further"},
    {"cg_bobroll", &ge::classic::StrideFeel::bob_roll, "0.002",
     "How far your view rocks from side to side with each stride, by your speed.",
     "0: not at all; 0.002: the default; more rocks further"},
};

// A setting every game's window has, in this game's name; those its whole generation shares are
// classic/gen3_spellings.hpp's.
void spell_ours(con::Cvars& v) {
  // Its crosshair is half see-through.
  if (v.find("crosshair_alpha") != nullptr)
    v.add({.name = "crosshair_alpha",
           .fallback = "0.5",
           .flags = con::kArchive,
           .help = "How solid the crosshair is.",
           .min = 0,
           .max = 1,
           .values = "0: not seen; 0..1: see-through (0.5 the default); 1: solid",
           .overlap = con::Overlap::same});
  spell(v, "cg_crosshairAlpha", "crosshair_alpha");
}

}  // namespace

RtcwOwnView& rtcw_own_view() {
  static RtcwOwnView view;
  return view;
}

void add_rtcw_hud_cvars(con::Cvars& v, hud::RtcwHudSwitches& on) {
  on = {};
  for (const OnOff& s : kOnOff)
    v.bind({.name = s.name,
            .fallback = "1",
            .flags = con::kArchive,
            .help = s.help,
            .kind = con::CvarKind::boolean,
            .values = s.values},
           &(on.*s.field));
  for (const Count& c : kCounts)
    v.bind({.name = c.name,
            .fallback = c.fallback,
            .flags = con::kArchive,
            .help = c.help,
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = c.most,
            .values = c.values},
           &(on.*c.field));
  v.bind({.name = "cg_hudAlpha",
          .fallback = "0.8",
          .flags = con::kArchive,
          .help = "How solid the status bar is drawn.",
          .min = 0,
          .max = 1,
          .values = "0: not seen; 0..1: see-through (0.8 the default); 1: solid",
          .related = "cg_drawStatus"},
         &on.alpha);
  v.bind({.name = "cg_reticleBrightness",
          .fallback = "0.7",
          .flags = con::kArchive,
          .help = "How bright the picture in the night scope is.",
          .min = 0,
          .max = 1,
          .values = "0: black; 0..1: that bright (0.7 the default)"},
         &on.night_sight);
  v.bind({.name = "cg_centertime",
          .fallback = "3",
          .flags = con::kCheat,
          .help = "How long a message in the middle of the screen stays, in seconds.",
          .min = 0,
          .max = 60,
          .values = "0..60: that many seconds (3 the default)"},
         &on.centre_seconds);
  spell_ours(v);
}

void add_rtcw_view_cvars(con::Cvars& v, RtcwOwnView& view) {
  v.add({.name = "cg_nopredict",
         .fallback = "0",
         .help = "Whether you are drawn only where the server had you, not run ahead of it.",
         .kind = con::CvarKind::boolean,
         .values = "0: run ahead (the default); 1: as the server last had you",
         .related = "cg_errordecay"});
  v.add({.name = "cg_errordecay",
         .fallback = "100",
         .help = "How long your view glides to where the server put you when a guess of where you "
                 "are was wrong, in milliseconds.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1000,
         .values = "0: there at once; 1..1000: that long (100 the default)",
         .related = "cg_nopredict"});
  view = {};
  for (const Stride& s : kStrides)
    v.bind({.name = s.name,
            .fallback = s.fallback,
            .flags = con::kArchive,
            .help = s.help,
            .values = s.values},
           &(view.stride.*s.field));
  v.bind({.name = "cg_footsteps",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "Whether steps are heard, and splashes and strokes in water.",
          .kind = con::CvarKind::boolean,
          .values = "0: silent (a cheat); 1: heard (the default)"},
         &view.footsteps);
}

void add_rtcw_blood_cvar(con::Cvars& v, ge::classic::Q3FxSwitches& on) {
  v.bind({.name = "com_blood",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Blood where a body is struck, and the pieces of one that is blown apart.",
          .kind = con::CvarKind::boolean,
          .values = "0: neither; 1: both (the default)"},
         &on.blood);
  spell(v, "cg_showblood", "com_blood");  // the match's name for it
}

}  // namespace shooters_edge::client
