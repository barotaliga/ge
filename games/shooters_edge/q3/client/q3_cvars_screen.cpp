// Quake III Arena's own settings for what the screen shows (q3_cvars.hpp): the HUD's switches,
// whole numbers and measures bound to its screen, the effects' switches, and the view's feel.
//
// ge:summary Quake III Arena's own settings: the HUD's, the effects' and the view's
// ge:keywords q3 cvars add_q3_hud_cvars add_q3_fx_cvars add_q3_view_cvars view-feel
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/q3/client/q3_cvars_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_cvars;

namespace {

// A switch: its name, default, what it asks and what its values mean.
struct Switch {
  const char* name;
  const char* fallback;
  const char* help;
  const char* values;
  bool hud::Q3HudSwitches::*field;
};
constexpr Switch kSwitches[] = {
    {"cg_draw2d", "1", "Whether anything is drawn over the view.",
     "1: the HUD (the default); 0: the bare view", &hud::Q3HudSwitches::draw_2d},
    {"cg_drawstatus", "1", "Whether the status bar is drawn.",
     "1: ammunition, health and armour along the bottom (the default); 0: none",
     &hud::Q3HudSwitches::status},
    {"cg_drawicons", "1", "Whether the HUD's icons are drawn.",
     "1: drawn (the default); 0: numbers and words alone", &hud::Q3HudSwitches::icons},
    {"cg_draw3dicons", "1", "Whether the status bar's figures are turning models.",
     "1: models (the default); 0: flat icons", &hud::Q3HudSwitches::icons_3d},
    {"cg_drawsnapshot", "0", "Whether the newest snapshot is told at the upper right.",
     "0: never (the default); 1: its server time, its number and the server commands read",
     &hud::Q3HudSwitches::snapshot},
    {"cg_drawtimer", "0", "Whether the match's clock is drawn at the upper right.",
     "0: none (the default); 1: minutes and seconds", &hud::Q3HudSwitches::timer},
    {"cg_drawattacker", "1", "Whether whoever last hurt you is shown at the upper right.",
     "1: their head and name for ten seconds (the default); 0: never",
     &hud::Q3HudSwitches::attacker},
    {"cg_drawammowarning", "1", "Whether the screen says when ammunition runs low.",
     "1: it says so (the default); 0: never", &hud::Q3HudSwitches::ammo_warning},
    {"cg_drawrewards", "1", "Whether a reward's medals are shown.",
     "1: shown for three seconds (the default); 0: never", &hud::Q3HudSwitches::rewards},
    {"cg_drawcrosshairnames", "1", "Whether the name of the player under the crosshair is shown.",
     "1: under the crosshair, for a second after you look away (the default); 0: never",
     &hud::Q3HudSwitches::crosshair_names},
    {"cg_crosshairhealth", "1", "Whether the crosshair takes its colour from your health.",
     "1: white when well, yellow to red as it falls (the default); 0: always white",
     &hud::Q3HudSwitches::crosshair_health},
    {"cg_widehud", "1", "Whether the HUD keeps its shape on a wide screen.",
     "1: each piece keeps its proportions, held to its edge of the screen or the middle (the "
     "default); 0: stretched across the whole screen as the original game drew it",
     &hud::Q3HudSwitches::wide},
};

// A whole number and a measure: the same with the range a value is held to. The crosshair's
// place is held to the field's half width and height; its picture to the game's ten.
struct Whole {
  const char* name;
  const char* fallback;
  const char* help;
  const char* values;
  double least, most;
  int hud::Q3HudSwitches::*field;
};
constexpr Whole kWholes[] = {
    {"cg_drawcrosshair", "4", "The crosshair: one of the game's own ten pictures.",
     "0: none; 1..10: one of the game's ten crosshairs (4 the default)", 0, 10,
     &hud::Q3HudSwitches::crosshair},
    {"cg_crosshairx", "0",
     "How far right of the middle the crosshair is drawn, in units of the field.",
     "0: the middle (the default); a number: that far right, left when negative",
     -kQ3FieldWidth / 2, kQ3FieldWidth / 2, &hud::Q3HudSwitches::crosshair_x},
    {"cg_crosshairy", "0",
     "How far below the middle the crosshair is drawn, in units of the field.",
     "0: the middle (the default); a number: that far down, up when negative", -kQ3FieldHeight / 2,
     kQ3FieldHeight / 2, &hud::Q3HudSwitches::crosshair_y},
    {"cg_teamchattime", "3000", "How long a line stays in the team chat box, in milliseconds.",
     "3000: the default; a number: that long; 0: no box", 0, 600000,
     &hud::Q3HudSwitches::team_chat_ms},
    {"cg_teamchatheight", "0", "How many of the team's last lines the team chat box holds.",
     "0: no box (the default); 1..8: that many lines over the status bar in a team game", 0,
     hud::kQ3TeamChatMost, &hud::Q3HudSwitches::team_chat_lines},
    {"cg_drawteamoverlay", "0",
     "Where your team mates' names, places, health, armour and weapons are listed in a team game.",
     "0: nowhere (the default); 1: upper right; 2: lower right; 3: lower left", 0, 3,
     &hud::Q3HudSwitches::team_overlay},
};
struct Measure {
  const char* name;
  const char* fallback;
  const char* help;
  const char* values;
  double least, most;
  float hud::Q3HudSwitches::*field;
};
constexpr Measure kMeasures[] = {
    {"cg_crosshairsize", "24", "The crosshair's side on the game's 640 by 480 field.",
     "24: the default; a number: that many units a side", 1, kQ3FieldHeight,
     &hud::Q3HudSwitches::crosshair_size},
    {"cg_centertime", "3", "How long a centred message stays, in seconds.",
     "3: the default; a number: that long, fading at the end", 0, 60,
     &hud::Q3HudSwitches::centre_seconds},
};

}  // namespace

void add_q3_hud_cvars(con::Cvars& v, Q3GameScreen& screen) {
  for (const Switch& s : kSwitches)
    v.bind({.name = s.name,
            .fallback = s.fallback,
            .flags = con::kArchive,
            .help = s.help,
            .kind = con::CvarKind::boolean,
            .values = s.values},
           &(screen.on.*s.field));
  v.bind({.name = "cg_viewsize",
          .fallback = "100",
          .flags = con::kArchive,
          .help = "How much of the screen the view of the arena fills, the border round it tiled.",
          .kind = con::CvarKind::integer,
          .min = 30,
          .max = 100,
          .values = "30..100: that share of the screen's width and height, centred (100 the "
                    "default: all of it)",
          .related = "viewsize"},
         &screen.view_share);
  v.bind({.name = "cg_drawfps",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Whether the frame rate is drawn at the upper right.",
          .kind = con::CvarKind::boolean,
          .values = "0: none (the default); 1: frames a second"},
         &screen.show_fps);
  v.bind({.name = "cg_lagometer",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether the lag graph is drawn at the lower right of a game joined.",
          .kind = con::CvarKind::boolean,
          .values = "0: none; 1: the graph (the default)"},
         &screen.show_lag);
  for (const Whole& w : kWholes)
    v.bind({.name = w.name,
            .fallback = w.fallback,
            .flags = con::kArchive,
            .help = w.help,
            .kind = con::CvarKind::integer,
            .min = w.least,
            .max = w.most,
            .values = w.values},
           &(screen.on.*w.field));
  for (const Measure& m : kMeasures)
    v.bind({.name = m.name,
            .fallback = m.fallback,
            .flags = con::kArchive,
            .help = m.help,
            .min = m.least,
            .max = m.most,
            .values = m.values},
           &(screen.on.*m.field));
}

void add_q3_fx_cvars(con::Cvars& v, ge::classic::Q3FxSwitches& on) {
  v.bind({.name = "com_blood",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Blood where a body is struck, and the pieces of one that bursts.",
          .values = "0: neither; 1: both (the default)",
          .related = "cg_gibs"},
         &on.blood);
  v.bind({.name = "cg_gibs",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Every piece of a body that bursts.",
          .values = "0: its skull or its brain alone; 1: all of them (the default)",
          .related = "com_blood"},
         &on.gibs);
  v.bind({.name = "cg_drawFriend",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "The mark over the heads of your own team in a team game.",
          .values = "0: none; 1: drawn (the default)",
          .related = "cg_draw2D"},
         &on.friend_marks);
  v.bind({.name = "cg_brassTime",
          .fallback = "2500",
          .flags = con::kArchive,
          .help = "How long a shell thrown by the machinegun lies, in milliseconds; the "
                  "shotgun's lie three times as long.",
          .values = "0: no shells are thrown; 2500 (the default)",
          .related = "cg_gibs"},
         &on.shells_ms);
  v.bind({.name = "cg_marks",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether shots, blasts and blood leave marks on walls and floors, and a "
                  "figure its shadow under it.",
          .values = "0: none, the ones made already hidden too; 1: marks left (the default)",
          .related = "cg_shadows"},
         &on.marks);
  v.bind({.name = "cg_shadows",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "The shadow under a figure.",
          .values = "0: none; 1: a soft dark blob (the default); 2, 3: none in this picture",
          .related = "cg_marks"},
         &on.shadows);
  v.bind({.name = "cg_scorePlums",
          .fallback = "1",
          .flags = con::kArchive | con::kUserInfo,
          .help = "Whether the points of a kill rise over it.",
          .values = "0: no; 1: yes (the default)",
          .related = "cg_draw2D"},
         &on.plums);
  v.bind({.name = "cg_noProjectileTrail",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Whether rockets and grenades fly without the smoke behind them.",
          .values = "0: smoke behind them (the default); 1: none",
          .related = "cg_marks"},
         &on.no_trails);
  v.bind({.name = "cg_simpleItems",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Whether items lying about are drawn as their flat icons in place of their "
                  "models.",
          .values = "0: models (the default); 1: icons",
          .related = "cg_marks"},
         &on.simple_items);
  v.bind({.name = "cg_oldRail",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether a rail is its core alone, or rings in the shooter's second colour "
                  "wound round it.",
          .kind = con::CvarKind::boolean,
          .values = "1: the core alone (the default); 0: rings wound round it",
          .related = "color2"},
         &on.old_rail);
  v.bind({.name = "r_railCoreWidth",
          .fallback = "6",
          .flags = con::kArchive,
          .help = "How wide a rail's glowing core is, in units each side of its line.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 64,
          .values = "6: the default; 0..64: that many units each side (0: no core)",
          .related = "cg_oldRail cg_railTrailTime"},
         &on.rail_core);
  v.bind({.name = "cg_oldPlasma",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether a plasma ball flies alone, or throws sparks behind it.",
          .kind = con::CvarKind::boolean,
          .values = "1: alone (the default); 0: sparks behind it",
          .related = "cg_noProjectileTrail"},
         &on.old_plasma);
  v.bind({.name = "cg_oldRocket",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether a rocket's burst is its fireball alone, or a film of flame over it.",
          .kind = con::CvarKind::boolean,
          .values = "1: the fireball alone (the default); 0: a film of flame over it",
          .related = "cg_oldRail cg_oldPlasma"},
         &on.old_rocket);
  v.bind({.name = "cg_swingSpeed",
          .fallback = "0.3",
          .flags = con::kCheat,
          .help = "How fast a figure's torso and legs turn after where it looks, in degrees a "
                  "millisecond."},
         &on.swing_rate);
  v.bind({.name = "cg_animspeed",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "Whether the figures play their animations; 0 holds every one on its first "
                  "frame.",
          .related = "cg_noplayeranims"},
         &on.anim_speed);
  v.bind({.name = "cg_noplayeranims",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "Whether every figure is held on its first frame.",
          .related = "cg_animspeed"},
         &on.no_player_anims);
  // Read by the run ahead as it lays the player's own lightning (q3_scene_true_bolt).
  v.add({.name = "cg_trueLightning",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "How far your own lightning follows where you look now rather than where the "
                 "server last had you aim.",
         .min = 0,
         .max = 1,
         .values = "0: the server's aim (the default); 1: the view's; between: that share of the "
                   "way"});
  // Read by the join as it plays (q3_remote.cpp's fade_timescale): the game speed of the
  // window's own server fades, told to it a few times a second.
  v.add({.name = "cg_timescaleFadeEnd",
         .fallback = "1",
         .help = "The game speed a fade ends at, on a server of your own.",
         .min = 0,
         .max = 1000,
         .values = "1: the usual speed (the default); 0..1000: that many times as fast",
         .related = "cg_timescaleFadeSpeed"});
  v.add({.name = "cg_timescaleFadeSpeed",
         .fallback = "0",
         .help = "How fast the game speed fades to cg_timescaleFadeEnd, a second.",
         .min = 0,
         .max = 1000,
         .values = "0: no fade (the default); more: the speed moves by that much each second of "
                   "game time",
         .related = "cg_timescaleFadeEnd"});
  v.bind({.name = "cg_debugAnim",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "Whether the console tells each animation a figure starts.",
          .related = "cg_debugPosition"},
         &on.debug_anim);
  v.bind({.name = "cg_debugPosition",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "Whether the console tells each figure set afresh where it faces.",
          .related = "cg_debugAnim"},
         &on.debug_position);
  v.bind({.name = "cg_drawGun",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether your own weapon is drawn in front of you; 0 hides it."},
         &on.draw_gun);
  const auto gun_offset = [&](const char* name, const char* way, float* field) {
    v.bind(
        {.name = name, .fallback = "0", .flags = con::kCheat, .help = way, .related = "cg_drawGun"},
        field);
  };
  gun_offset("cg_gunX", "Moves your own weapon forward, in units (a cheat).", &on.gun_ahead);
  gun_offset("cg_gunY", "Moves your own weapon to the left, in units (a cheat).", &on.gun_left);
  gun_offset("cg_gunZ", "Moves your own weapon up, in units (a cheat).", &on.gun_up);
  // Its maps' flames are pictures played in turn, not the fires our own looks grow: the setting
  // is this game's own here, read when a map is loaded.
  v.bind({.name = "r_fire_speed",
          .fallback = "2.5",
          .flags = con::kArchive,
          .help = "How fast the maps' torch flames flicker, in either look; a bigger fire "
                  "flickers slower.",
          .min = 0,
          .max = 5,
          .values = "1: every flame as the original game plays it; 2.5: livelier torches, a big "
                    "fire near its original pace (the default); 0: frozen",
          .overlap = con::Overlap::own},
         &on.flame_pace);
}

ge::classic::Q3ViewFeel& q3_view_feel() {
  static ge::classic::Q3ViewFeel feel;
  return feel;
}

// The view's motion settings: each one's field in `Q3ViewFeel` (its default there too), whether
// it is a cheat, and what it does.
struct ViewFeelRow {
  const char* name;
  float ge::classic::Q3ViewFeel::*field;
  bool cheat;
  const char* help;
};
constexpr ViewFeelRow kViewFeelRows[] = {
    {"cg_bobpitch", &ge::classic::Q3ViewFeel::bob_pitch, false,
     "How far your view nods with each stride, by your speed."},
    {"cg_bobroll", &ge::classic::Q3ViewFeel::bob_roll, false,
     "How far your view rocks side to side with each stride, by your speed."},
    {"cg_bobup", &ge::classic::Q3ViewFeel::bob_up, true,
     "How far your eye rises with each stride, by your speed (a cheat)."},
    {"cg_runpitch", &ge::classic::Q3ViewFeel::run_pitch, false,
     "How far your view tips down as you run forward, by your speed."},
    {"cg_runroll", &ge::classic::Q3ViewFeel::run_roll, false,
     "How far your view leans as you run sideways, by your speed."},
};

void add_q3_view_cvars(con::Cvars& v) {
  q3_force_figures() = false;
  v.bind({.name = "cg_forceModel",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Whether every player is drawn as one figure: yours, or the team figure in "
                  "each team's colours in a team game.",
          .kind = con::CvarKind::boolean,
          .values = "0: each as he chose (the default); 1: all as one",
          .related = "model"},
         &q3_force_figures());
  Q3PlaySwitches& play = q3_play_switches();
  play = {};
  v.bind({.name = "cg_railTrailTime",
          .fallback = "400",
          .flags = con::kArchive,
          .help = "How long a railgun's line stays in the air, in milliseconds.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .values = "0: gone at once; 400 (the default); more stays longer",
          .related = "color1 color2"},
         &play.rail_ms);
  v.bind({.name = "cg_footsteps",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "Whether players' steps are heard, and their splashes and strokes in water.",
          .kind = con::CvarKind::boolean,
          .values = "0: silent (a cheat); 1: heard (the default)"},
         &play.footsteps);
  v.bind({.name = "cg_teamChatsOnly",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Whether only your team's lines are printed: everyone else's chat is dropped.",
          .kind = con::CvarKind::boolean,
          .values = "0: everyone's (the default); 1: your team's alone",
          .related = "cg_teamChatTime"},
         &play.team_chats_only);
  v.bind({.name = "cg_tracerChance",
          .fallback = "0.4",
          .flags = con::kCheat,
          .help = "The share of machinegun bullets drawn with a streak along their way.",
          .values = "0: none; 0.4 (the default); 1: every bullet",
          .related = "cg_tracerLength cg_tracerWidth"},
         &play.tracer_chance);
  v.bind({.name = "cg_tracerLength",
          .fallback = "100",
          .flags = con::kCheat,
          .help = "How long a bullet's streak is, in units.",
          .related = "cg_tracerChance"},
         &play.tracer_length);
  v.bind({.name = "cg_tracerWidth",
          .fallback = "1",
          .flags = con::kCheat,
          .help = "How wide a bullet's streak is to each side of its line, in units.",
          .related = "cg_tracerChance"},
         &play.tracer_width);
  v.bind({.name = "cg_debugevents",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "Whether every event is printed by its entity, number and name as it is played.",
          .kind = con::CvarKind::boolean,
          .values = "0: quiet (the default); 1: printed (a cheat)"},
         &play.debug_events);
  v.bind({.name = "cg_smoothClients",
          .fallback = "0",
          .flags = con::kArchive | con::kUserInfo,
          .help = "Whether players the server sends moving on are drawn along their line, and on "
                  "past the newest frame for a moment when the next is late.",
          .kind = con::CvarKind::boolean,
          .values = "0: each where it was sent (the default); 1: along its line"},
         &play.smooth_clients);
  ge::classic::Q3ViewFeel& feel = q3_view_feel();
  feel = {};
  for (const ViewFeelRow& row : kViewFeelRows) {
    float& field = feel.*row.field;
    const std::string fallback = ge::core::num::to_fixed(double(field), 3);
    v.bind({.name = row.name,
            .fallback = fallback,
            .flags = row.cheat ? con::kCheat : con::kArchive,
            .help = row.help,
            .values = "0: still; larger moves the view further",
            .related = "cg_bobpitch cg_runpitch"},
           &field);
  }
}

bool& q3_force_figures() {
  static bool force = false;
  return force;
}

Q3PlaySwitches& q3_play_switches() {
  static Q3PlaySwitches on;
  return on;
}

Q3HeldButtons& q3_held_buttons() {
  static Q3HeldButtons held;
  return held;
}

}  // namespace shooters_edge::client
