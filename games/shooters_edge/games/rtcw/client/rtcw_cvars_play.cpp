// ge:summary Return to Castle Wolfenstein's HUD, view and blood settings registered and bound
// ge:keywords rtcw add_rtcw_hud_cvars add_rtcw_view_cvars add_rtcw_blood_cvar spelling synonym
// ge:skill console ui
// ge:test tests/rtcw_cvars_play_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"

#include <string>
#include <string_view>

#include "console/cvar.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/menu/pointers.hpp"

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
  bool at_first = true;
};
constexpr OnOff kOnOff[] = {
    {"cg_drawStatus", &hud::RtcwHudSwitches::status, "Whether the status bar is drawn.",
     "0: hidden; 1: drawn (the default)"},
    {"cg_drawIcons", &hud::RtcwHudSwitches::icons, "Whether the status bar's icons are drawn.",
     "0: hidden; 1: drawn (the default)"},
    {"cg_crosshairHealth", &hud::RtcwHudSwitches::crosshair_health,
     "Whether the crosshair takes its colour from your health.",
     "0: always white; 1: by your health (the default)"},
    {"cg_drawCrosshairNames", &hud::RtcwHudSwitches::names,
     "Whether the player under your crosshair is named, in a multiplayer match.",
     "0: never; 1: named (the default)"},
    {"cg_drawCompass", &hud::RtcwHudSwitches::compass,
     "Whether the compass is drawn, in a multiplayer match.", "0: hidden; 1: drawn (the default)"},
    {"cg_descriptiveText", &hud::RtcwHudSwitches::watcher_help,
     "Whether you are told which keys to press while you watch a match.",
     "0: never; 1: told (the default)"},
    {"cg_popupLimboMenu", &hud::RtcwHudSwitches::side_page,
     "Whether the page to pick a side and a class opens by itself when you join, watch or wait to "
     "come back.",
     "0: only by its key; 1: by itself (the default)"},
    {"cg_quickMessageAlt", &hud::RtcwHudSwitches::say_by_number,
     "How you pick from the list of things to say.",
     "0: by a letter each; 1: by a number (the default)"},
    {"cg_drawNotifyText", &hud::RtcwHudSwitches::notices,
     "Whether what happens in a multiplayer match is told at the top of the screen.",
     "0: on the console only; 1: at the top too (the default)"},
    {"cg_lagometer", &hud::RtcwHudSwitches::connection,
     "Whether the graph of your connection is drawn, in a match on another machine's server.",
     "0: hidden (the default); 1: drawn", false},
    {"cg_drawTimer", &hud::RtcwHudSwitches::timer,
     "Whether the level's clock, or the time a match has left, is drawn at the upper right.",
     "0: hidden (the default); 1: drawn", false},
    {"cg_drawFPS", &hud::RtcwHudSwitches::frame_rate,
     "Whether the frame rate is drawn at the upper right.",
     "0: hidden (the default); 1: frames a second", false},
    {"cg_drawSnapshot", &hud::RtcwHudSwitches::snapshot,
     "Whether the newest word from the server is told at the upper right: its time and numbers.",
     "0: hidden (the default); 1: drawn", false},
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
    {"cg_drawTeamOverlay", &hud::RtcwHudSwitches::side_list, "2", 2,
     "The list of your side's players with their health, in a multiplayer match.",
     "0: hidden; 1: names and health; 2: and where each of them is (the default)"},
    {"cg_teamChatTime", &hud::RtcwHudSwitches::chat_ms, "8000", 60000,
     "How long a line of chat stays in a multiplayer match, in milliseconds.",
     "0: never shown; 0..60000: that long (8000 the default)"},
    {"cg_teamChatHeight", &hud::RtcwHudSwitches::chat_rows, "8", 8,
     "How many lines of chat are shown in a multiplayer match.",
     "0: none; 1..8: that many (8 the default)"},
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
    {"cg_runroll", &ge::classic::StrideFeel::run_roll, "0",
     "How far your view leans as you run sideways, by your speed.",
     "0: not at all (the default); 0.005: as the game first had it; more leans further"},
    {"cg_bobup", &ge::classic::StrideFeel::bob_up, "0",
     "How far your eye rises with each stride, by your speed.",
     "0: not at all (the default); 0.005: as the game first had it; more rises higher"},
    {"cg_bobpitch", &ge::classic::StrideFeel::bob_pitch, "0",
     "How far your view nods with each stride, by your speed.",
     "0: not at all (the default); 0.002: as the game first had it; more nods further"},
    {"cg_bobroll", &ge::classic::StrideFeel::bob_roll, "0",
     "How far your view rocks from side to side with each stride, by your speed.",
     "0: not at all (the default); 0.002: as the game first had it; more rocks further"},
};

struct Muted {
  const char* name;
  bool RtcwCallSwitches::*field;
  const char* help;
  const char* values;
};
constexpr Muted kMuted[] = {
    {"cg_teamChatsOnly", &RtcwCallSwitches::side_only,
     "Whether you only read and hear what is said to your own side, in a multiplayer match.",
     "0: everything (the default); 1: your side only"},
    {"cg_noTaunt", &RtcwCallSwitches::no_taunts,
     "Whether taunts and praise called out in a multiplayer match are left out.",
     "0: heard (the default); 1: left out"},
    {"cg_noVoiceChats", &RtcwCallSwitches::no_voices,
     "Whether what players call out is only written, not heard.",
     "0: heard (the default); 1: only written"},
    {"cg_noVoiceText", &RtcwCallSwitches::no_lines,
     "Whether what players call out is only heard, not written.",
     "0: written too (the default); 1: only heard"},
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
  // Its menus draw a pointer of their own, and start on it.
  if (v.find("m_pointer") != nullptr)
    v.add({.name = "m_pointer",
           .fallback = "0",
           .flags = con::kArchive,
           .help = "The mouse pointer in the menus: the game's own, or one of its weapons.",
           .min = 0,
           .max = menu::kPointerChoices,
           .values = "0: the game's own (the default); 1: the knife; 2: the Luger; 3: the "
                     "Panzerfaust",
           .overlap = con::Overlap::same});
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
            .fallback = s.at_first ? "1" : "0",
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
  v.add({.name = "cl_language",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "The language the menus, the match and the keys' names are told in, where the "
                 "game's own files have it.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = hud::kRtcwLanguages - 1,
         .values = "0: English (the default); 1: French; 2: German; 3: Italian; 4: Spanish"});
  const auto spoken = [](const con::Cvar& c) { hud::rtcw_language_is(int32_t(c.number)); };
  v.on_change("cl_language", spoken);
  if (const con::Cvar* c = v.find("cl_language")) spoken(*c);
  spell_ours(v);
}

namespace {

// What he last picked for a match, which the page of the sides opens on and a recording of his
// controls joins with (menu::RtcwMatchPick).
void add_picks(con::Cvars& v) {
  v.add({.name = "mp_team",
         .fallback = "0",
         .flags = con::kArchive,
         .help =
             "The side you last played on in a multiplayer match: the page to pick one opens on "
             "it.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1,
         .values = "0: Axis (the default); 1: Allies"});
  v.add({.name = "mp_playerType",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "The class you last picked for a multiplayer match.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 3,
         .values = "0: soldier (the default); 1: medic; 2: engineer; 3: lieutenant"});
  v.add({.name = "mp_weapon",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "The weapon you last picked for a multiplayer match, where your class has a "
                 "choice.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 10,
         .values = "0: your side's own (the default); 3: MP 40; 4: Thompson; 5: Sten; 6: Mauser; "
                   "8: Panzerfaust; 9: Venom; 10: Flamethrower"});
}

}  // namespace

void add_rtcw_view_cvars(con::Cvars& v, RtcwOwnView& view) {
  view = {};
  add_picks(v);
  for (const Stride& s : kStrides)
    v.bind({.name = s.name,
            .fallback = s.fallback,
            .flags = con::kArchive,
            .help = s.help,
            .values = s.values},
           &(view.stride.*s.field));
  for (const Muted& m : kMuted)
    v.bind({.name = m.name,
            .fallback = "0",
            .flags = con::kArchive,
            .help = m.help,
            .kind = con::CvarKind::boolean,
            .values = m.values},
           &(view.calls.*m.field));
  v.bind({.name = "cg_drawCrosshairPickups",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether an item brightens as you look at it from near by.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: never; 1: the one looked at (the default); 2: every one, always"},
         &view.finds);
  v.bind({.name = "cg_voiceSpriteTime",
          .fallback = "6000",
          .flags = con::kArchive,
          .help = "How long the sign of a player who called something out is shown, in "
                  "milliseconds; a call for something special keeps its sign twice as long.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 60000,
          .values = "0: never; 1..60000: that long (6000 the default)"},
         &view.calls.sign_ms);
  v.bind({.name = "r_wolffog",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "Whether the air grows thick with distance where a map says so, and under water.",
          .kind = con::CvarKind::boolean,
          .values = "0: clear air everywhere (a cheat); 1: the map's fog (the default)"},
         &view.fog);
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
