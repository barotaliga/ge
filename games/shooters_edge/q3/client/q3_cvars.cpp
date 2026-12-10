// Quake III Arena's own settings: q3_cvars.hpp.
//
// ge:summary Quake III Arena's own settings: the HUD's switches bound to its screen
// ge:keywords q3 cvars add_q3_cvars add_q3_hud_cvars
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/q3/client/q3_cvars.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>

#include "console/binds.hpp"
#include "core/num_text.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/q3/client/q3_music.hpp"
#include "shooters_edge/q3/client/q3_net_cvars.hpp"
#include "shooters_edge/q3/defs/q3_keys.hpp"
#include "shooters_edge/q3/defs/q3_video_modes.hpp"
#include "shooters_edge/q3/hud/q3_roster.hpp"

namespace shooters_edge::client {

namespace con = ge::console;
using hud::kQ3FieldHeight;
using hud::kQ3FieldWidth;

extern const ClientModule q3_client_module;

namespace {

// `+<name>` and `-<name>`: the game's numbered button `bit` held in every join's moves.
void add_q3_held_button(con::Console& c, const std::string& name, int bit, std::string_view does) {
  if (c.has_command("+" + name)) return;
  c.add_command("+" + name, "+" + name + ": " + std::string(does) + " while held.",
                [bit](con::Console&, const con::Args&) {
                  Q3HeldButtons& b = q3_held_buttons();
                  b.held |= 1 << bit;
                  b.pressed |= 1 << bit;
                });
  c.add_command("-" + name, "-" + name + ": Lets the button go.",
                [bit](con::Console&, const con::Args&) { q3_held_buttons().held &= ~(1 << bit); });
}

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

void add_q3_config_names(con::Console& c) {
  con::Cvars& v = c.cvars();
  // The game's spellings of settings ours has under another name: a config written for the game
  // sets ours, and the game's menu rows find them.
  // A config read before the game was loaded left the game's name as a loose setting: its value
  // is carried to ours through the synonym `add` makes. (The console keeps a loose name it once
  // made, so that name stays a setting of its own until the config is saved without it.)
  // A plain spelling's value is set by our name, a mapped one's by the game's (it means another
  // value of ours).
  const auto spelled = [&v](std::string_view theirs, std::string_view ours, const auto& add,
                            bool mapped = false) {
    if (v.find(ours) == nullptr) return;
    std::string kept;
    const con::Cvar* loose = v.find(theirs);
    const bool was_loose = loose != nullptr && (loose->flags & con::kCreated) != 0;
    if (was_loose) kept = loose->value;
    if (was_loose) v.remove_created(theirs);
    add();
    if (was_loose) v.set(mapped ? theirs : ours, kept, con::Source::local);
  };
  static constexpr std::pair<std::string_view, std::string_view> kSpellings[] = {
      {"cl_freelook", "freelook"},
      {"rconpassword", "rcon_password"},
      {"r_fullscreen", "vid_fullscreen"},
      {"r_swapinterval", "vid_vsync"},
      {"r_dynamiclight", "r_dynamic"},
      {"s_volume", "volume"},
      {"s_musicvolume", "bgmvolume"},
      {"com_maxfps", "cl_maxfps"},
      {"cg_fov", "fov"},
      {"cl_mouseaccel", "m_accel"},  // read by the game's own rule (add_q3_cvars)
      {"s_initsound", "s_enable"},
      {"con_notifytime", "con_notify_time"},
      // the graph along the bottom of the screen (client/screen_2d.hpp)
      {"timegraph", "scr_timegraph"},
      {"debuggraph", "scr_debuggraph"},
      {"graphheight", "scr_debuggraph_height"},
      {"graphscale", "scr_debuggraph_scale"},
      {"graphshift", "scr_debuggraph_shift"}};
  for (const auto& p : kSpellings)
    spelled(p.first, p.second, [&v, &p] { v.add_synonym(p.first, p.second); });
  // The game's brightness runs the other way to ours: higher is brighter, 1 over our gamma.
  spelled("r_gamma", "gamma", [&] { v.add_inverse_synonym("r_gamma", "gamma"); }, true);
  // Its switch away from the display's gamma ramp: 1 is ours at 0.
  spelled(
      "r_ignorehwgamma", "vid_hwgamma",
      [&] { v.add_mapped_synonym("r_ignorehwgamma", "vid_hwgamma", {{"0", "1"}, {"1", "0"}}); },
      true);
  // Its server list's switches show what ours hides: 1 is ours at 0.
  for (const auto& [theirs, ours] :
       {std::pair<std::string_view, std::string_view>{"ui_browsershowfull", "sb_hidefull"},
        {"ui_browsershowempty", "sb_hideempty"}})
    spelled(
        theirs, ours,
        [&v, theirs, ours] { v.add_mapped_synonym(theirs, ours, {{"0", "1"}, {"1", "0"}}); }, true);
  // Yourself seen from behind: free to switch in this game, the camera 40 units back; its range
  // and its angle round you are cheats, the angle turning the other way to ours.
  if (v.find("cam_chase") != nullptr)
    v.add({.name = "cam_chase",
           .fallback = "0",
           .help = "Whether you see yourself from behind.",
           .kind = con::CvarKind::boolean,
           .values = "0: through your own eyes (the default); 1: from behind you",
           .overlap = con::Overlap::same,
           .related = "cam_dist cam_chase_angle"});
  spelled("cg_thirdperson", "cam_chase", [&v] { v.add_synonym("cg_thirdperson", "cam_chase"); });
  if (v.find("cam_dist") != nullptr)
    v.add({.name = "cam_dist",
           .fallback = "40",
           .flags = con::kArchive,
           .help = "How far behind the player the camera sits when he is seen from behind, in "
                   "units.",
           .min = 0,
           .max = 1000,
           .values = "40: the default; 0..1000: that many units, nearer where a wall is in the way",
           .overlap = con::Overlap::same,
           .related = "cam_chase cam_chase_angle"});
  spelled(
      "cg_thirdpersonrange", "cam_dist",
      [&v] { v.add_scaled_synonym("cg_thirdpersonrange", "cam_dist", 1, true); }, true);
  spelled(
      "cg_thirdpersonangle", "cam_chase_angle",
      [&v] { v.add_scaled_synonym("cg_thirdpersonangle", "cam_chase_angle", -1, true); }, true);
  // The mouse starts at the game's own speed.
  if (v.find("sensitivity") != nullptr)
    v.add({.name = "sensitivity",
           .fallback = "5",
           .flags = con::kArchive,
           .help = "How fast the mouse turns you. Each step the mouse reports turns you this "
                   "many times m_yaw degrees sideways and m_pitch up or down.",
           .min = 0.001,
           .max = 100,
           .values = "0.001..100: that speed, higher turns faster (5 the default)",
           .overlap = con::Overlap::same,
           .related = "m_yaw m_pitch m_accel +zoom"});
  // A line at the top of the screen stays the game's three seconds.
  if (v.find("con_notify_time") != nullptr)
    v.add({.name = "con_notify_time",
           .fallback = "3",
           .flags = con::kArchive,
           .help = "How long a line stays at the top of the screen, in seconds.",
           .min = 0,
           .max = 60,
           .values = "0..60: that many seconds (3 the default)",
           .overlap = con::Overlap::same});
  // The walls' detail as the game keeps it: one step down from the full detail by default.
  if (v.find("r_picmip") != nullptr)
    v.add({.name = "r_picmip",
           .fallback = "1",
           .flags = con::kArchive,
           .help = "How much detail the walls' textures lose.",
           .kind = con::CvarKind::integer,
           .min = 0,
           .max = 16,
           .values = "0: their full detail; 1..16: each step halves it (1 the default)",
           .overlap = con::Overlap::same,
           .related = "r_texturemode"});
  // The look keys pitch at the game's own speed, the same as its turn keys'.
  if (v.find("cl_pitchspeed") != nullptr)
    v.add({.name = "cl_pitchspeed",
           .fallback = "140",
           .flags = con::kArchive,
           .help = "How fast +lookup, +lookdown and +klook's keys look, in degrees a second.",
           .min = 0,
           .max = 1000,
           .values = "0..1000: that many degrees (140 the default)",
           .overlap = con::Overlap::same});
  // Whether the intro film has played at a start (install_configs.hpp's start_films).
  v.add({.name = "com_introplayed",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Whether the game's intro film has been shown: it plays after the logo at the "
                 "first start with nothing on the command line.",
         .kind = con::CvarKind::boolean,
         .values = "0: not yet, so the next such start plays it (the default); 1: shown"});
  // The demo loop: what a recording that plays to its end runs next (team_chat.hpp's demo_event).
  v.add({.name = "nextdemo",
         .fallback = "",
         .help = "A line of commands run once when a recording plays to its end, then cleared: "
                 "how the game loops its demos.",
         .kind = con::CvarKind::text,
         .values = "\"\": nothing (the default); COMMANDS: run at the next recording's end",
         .related = "demo"});
  // What a join tells the server of the player beside the name, the rate and the figure.
  v.add({.name = "snaps",
         .fallback = "40",
         .flags = con::kArchive,
         .help = "How many snapshots of the match you ask a server for each second. A server "
                 "sends no more than its own frames.",
         .kind = con::CvarKind::integer,
         .min = 1,
         .max = 125,
         .values = "1..125: that many a second (40 the default)",
         .related = "rate"});
  v.add({.name = "handicap",
         .fallback = "100",
         .flags = con::kArchive,
         .help = "A handicap you give yourself: the most health you hold, and the share of the "
                 "damage you deal that counts.",
         .kind = con::CvarKind::integer,
         .min = 5,
         .max = 100,
         .values = "100: none (the default); 5..95: that many in a hundred"});
  v.add({.name = "color1",
         .fallback = "4",
         .flags = con::kArchive,
         .help = "The colour of your railgun's beam.",
         .kind = con::CvarKind::integer,
         .min = 1,
         .max = 7,
         .values = "1: red; 2: green; 3: yellow; 4: blue (the default); 5: cyan; 6: magenta; "
                   "7: white",
         .related = "color2"});
  v.add({.name = "color2",
         .fallback = "5",
         .flags = con::kArchive,
         .help = "The colour of the rings round your railgun's beam.",
         .kind = con::CvarKind::integer,
         .min = 1,
         .max = 7,
         .values = "1: red; 2: green; 3: yellow; 4: blue; 5: cyan (the default); 6: magenta; "
                   "7: white",
         .related = "color1"});
  // A setting's value run as commands: what the game's configs toggle and cycle things with
  // (`set next "say hi; set act vstr other"`, `bind x "vstr act"`). The words go to the front of
  // the buffer, so they run before whatever follows on the line.
  if (!c.has_command("setting_run"))
    c.add_command("setting_run",
                  "setting_run <setting>: Runs a setting's value as a line of commands.",
                  [](con::Console& k, const con::Args& a) {
                    if (a.size() != 2) {
                      k.print("Give one setting's name: its value is run as commands.");
                      return;
                    }
                    const con::Cvar* held = k.cvars().find(a[1]);
                    if (held == nullptr) {
                      k.print("There is no setting named " + std::string(a[1]) + ".");
                      return;
                    }
                    k.insert(held->value + "\n");
                  });
  c.add_command_synonym("vstr", "setting_run");
  // The game's numbered buttons: the second is the held item's use. (A spelling stands whether
  // or not ours is registered yet: it finds its command when typed.)
  // Its jump is an up move, so its `+moveup` is our `+jump`: either key jumps, and a bind of it
  // is saved as `+jump` (Quake's `+moveup` only swims up).
  c.add_command_own("+moveup", "+jump");
  c.add_command_own("-moveup", "-jump");
  c.add_command_synonym("+button2", "+use");
  c.add_command_synonym("-button2", "-use");
  // Its spellings of commands ours has under another name.
  for (const auto& [theirs, ours] :
       {std::pair{"s_list", "soundlist"}, std::pair{"s_info", "soundinfo"},
        std::pair{"s_stop", "stopsound"}, std::pair{"cvar_restart", "resetall"},
        std::pair{"screenshotjpeg", "screenshotjpg"}, std::pair{"fs_openedlist", "path"},
        std::pair{"+button0", "+attack"}, std::pair{"-button0", "-attack"}})
    c.add_command_synonym(theirs, ours);
  // Its key for the scoreboard.
  c.add_command_synonym("+scores", "+showscores");
  c.add_command_synonym("-scores", "-showscores");
  // The rest a join's moves carry while held: the third is the gesture, the others by number.
  add_q3_held_button(c, "gesture", 3, "Your figure makes its gesture");
  c.add_command_synonym("+button3", "+gesture");
  c.add_command_synonym("-button3", "-gesture");
  add_q3_held_button(c, "button1", 1, "Shows the chat balloon over your figure");
  add_q3_held_button(c, "button4", 4, "Walks: quiet steps, the legs at a walk");
  constexpr std::array<std::string_view, 6> kOrders = {"Says yes to the team",
                                                       "Says no to the team",
                                                       "Tells the team you go for the flag",
                                                       "Tells the team you guard the base",
                                                       "Tells the team you patrol",
                                                       "Asks the team to follow you"};
  for (int n = 5; n <= 14; ++n)
    add_q3_held_button(c, "button" + std::to_string(n), n,
                       n <= 10 ? kOrders[size_t(n - 5)] : "A button a mod may read");
}

std::string q3_key_spelling(std::string_view part) {
  // The pad's buttons by the game's joystick numbers, the face buttons first; its hat as the first
  // four auxiliary buttons, clockwise from up.
  static constexpr std::string_view kJoy[] = {"pad_a",  "pad_b",  "pad_x",    "pad_y",
                                              "pad_lb", "pad_rb", "pad_back", "pad_start",
                                              "pad_ls", "pad_rs", "pad_lt",   "pad_rt"};
  static constexpr std::string_view kAux[] = {"pad_up", "pad_right", "pad_down", "pad_left"};
  const auto numbered = [part](std::string_view prefix, int& n) {
    if (!part.starts_with(prefix) || part.size() == prefix.size()) return false;
    n = 0;
    for (const char ch : part.substr(prefix.size())) {
      if (ch < '0' || ch > '9' || n > 1000) return false;
      n = n * 10 + (ch - '0');
    }
    return true;
  };
  int n = 0;
  if (numbered("joy", n))
    return n >= 1 && n <= static_cast<int>(std::size(kJoy)) ? std::string(kJoy[n - 1]) : "";
  if (numbered("aux", n))
    return n >= 1 && n <= static_cast<int>(std::size(kAux)) ? std::string(kAux[n - 1]) : "";
  // A key by its number in hex, as the game writes a key that has no name.
  if (part.size() != 4 || !part.starts_with("0x")) return {};
  const int key = ge::classic::q3_key_number(part);
  if (key < 0) return {};
  std::string name = ge::classic::q3_key_name(key);
  if (name.empty() || name.starts_with("0x")) return {};
  for (char& ch : name)
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  if (name.starts_with("joy") || name.starts_with("aux")) return q3_key_spelling(name);
  std::string ours;
  return con::normalize_key(name, ours) ? ours : std::string();
}

std::string q3_unbound_line(std::string_view key) {
  key = key.substr(
      key.rfind('+') == std::string_view::npos || key.size() == 1 ? 0 : key.rfind('+') + 1);
  static constexpr std::string_view kHat[] = {"pad_up", "pad_right", "pad_down", "pad_left"};
  for (size_t i = 0; i < std::size(kHat); ++i)
    if (key == kHat[i])
      return "AUX" + std::to_string(i + 1) + " is unbound, use controls menu to set.";
  return {};
}

void add_q3_target_commands(con::Console& c, const Q3HudMemory& memory) {
  // A line for one player, aimed by the HUD's memory: none goes when nobody is aimed at. The words
  // are sent as typed, kept to the one line.
  const auto tell = [&memory](int (*whom)(const Q3HudMemory&)) {
    return [&memory, whom](con::Console& k, const con::Args& a) {
      const int to = whom(memory);
      if (to < 0) return;
      std::string words;
      for (const char ch : a.rest(0))
        if (ch != ';' && ch != '\n') words += ch;
      k.execute("tell " + std::to_string(to) + " " + words);
    };
  };
  c.add_command("tell_target", "tell_target <words>: Says the words to the player you aim at.",
                tell(q3_hud_target));
  c.add_command("tell_attacker", "tell_attacker <words>: Says the words to whoever last hurt you.",
                tell(q3_hud_last_attacker));
  // An order to a bot of the team: the player aimed at is the one who carries it out.
  c.add_command(
      "tcmd", "tcmd <order>: Gives the player you aim at an order by its number.",
      [&memory](con::Console& k, const con::Args& a) {
        const int to = q3_hud_target(memory);
        if (to < 0) return;
        k.execute("gc " + std::to_string(to) + " " + std::to_string(std::atoi(a[1].c_str())));
      });
}

void add_q3_roster_commands(con::Console& c) {
  // REMOVE BOTS's line: the bot of the match joined, by its label, sent away by the server this
  // machine started (the one its bots are on).
  c.add_command("kickbot",
                "kickbot <bot>: Sends a bot of the match you host away, by the name REMOVE BOTS "
                "shows.",
                [](con::Console& k, const con::Args& a) {
                  const int slot = hud::q3_roster_slot(hud::q3_roster(), a.size() > 1 ? a[1] : "");
                  if (slot < 0) {
                    k.print("No bot in this match is called " + (a.size() > 1 ? a[1] : "") + ".");
                    return;
                  }
                  k.execute("hostline clientkick " + std::to_string(slot));
                });
  c.set_command_related("kickbot", "hostline addbot");
  // TEAM ORDERS's line: the order said to the team in the bots' own words.
  c.add_command("teamorder",
                "teamorder <who> <order>: Tells Everyone, or one of your team's bots, an order "
                "TEAM ORDERS shows.",
                [](con::Console& k, const con::Args& a) {
                  const std::string line = hud::q3_order_line(
                      hud::q3_roster(), a.size() > 1 ? a[1] : "", a.size() > 2 ? a[2] : "");
                  if (line.empty()) {
                    k.print("There is no such order, or no such bot on your team.");
                    return;
                  }
                  k.execute("say_team \"" + line + "\"");
                });
  c.set_command_related("teamorder", "say_team tcmd");
}

void add_q3_orbit(con::Console& c) {
  con::Cvars& v = c.cvars();
  v.add({.name = "cg_cameraOrbit",
         .fallback = "0",
         .flags = con::kCheat,
         .help = "How many degrees the camera behind you circles you at each step.",
         .values = "0: it stays (the default); any other: that many degrees a step",
         .related = "cg_cameraOrbitDelay startOrbit cam_chase"});
  v.add({.name = "cg_cameraOrbitDelay",
         .fallback = "50",
         .flags = con::kArchive,
         .help = "How long the circling camera waits between its steps, in milliseconds.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 10000,
         .values = "50: the default; 0..10000: that many milliseconds",
         .related = "cg_cameraOrbit"});
  if (c.has_command("startOrbit")) return;
  c.add_command("startOrbit",
                "startOrbit: Sets the camera circling you from behind, or stops it (developer "
                "only).",
                [](con::Console& k, const con::Args&) {
                  con::Cvars& w = k.cvars();
                  const con::Cvar* developer = w.find("developer");
                  if (developer == nullptr || !developer->on()) return;
                  const con::Cvar* orbit = w.find("cg_cameraOrbit");
                  const bool going = orbit != nullptr && orbit->on();
                  w.set("cg_cameraOrbit", going ? "0" : "5", con::Source::code);
                  w.set("cam_chase", going ? "0" : "1", con::Source::code);
                  if (going) return;
                  w.set("cam_chase_angle", "0", con::Source::code);
                  w.set("cam_dist", "100", con::Source::code);
                });
}

void q3_orbit_step(con::Cvars& v, int time_ms, int& next_ms) {
  const con::Cvar* orbit = v.find("cg_cameraOrbit");
  if (orbit == nullptr || !orbit->on() || time_ms <= next_ms) return;
  const con::Cvar* delay = v.find("cg_cameraOrbitDelay");
  next_ms = time_ms + (delay != nullptr ? static_cast<int>(delay->number) : 0);
  const con::Cvar* angle = v.find("cam_chase_angle");
  if (angle == nullptr) return;
  // The game's angle grows the other way to ours; kept within one turn either side.
  const double turned = std::fmod(angle->number - orbit->number, 360.0);
  v.set("cam_chase_angle", ge::core::num::to_string(turned), con::Source::code);
}

void add_q3_cvars(con::Console& c, GameCvarValues& v, const GameBindings& b) {
  add_q3_config_names(c);
  add_q3_orbit(c);
  // A line typed in the console with no slash: a command when its first word is one (or an alias
  // or a setting), else said to everyone, as the game says a bare line in a match (con_chat 2;
  // the view's `game_chat` is another game's own scale, where 2 says every line to the team).
  if (c.cvars().find("con_chat") != nullptr)
    c.cvars().add({.name = "con_chat",
                   .fallback = "2",
                   .help = "What a line typed in the console without a / is: a command, or "
                           "something said.",
                   .kind = con::CvarKind::integer,
                   .min = 0,
                   .max = 3,
                   .values = "0: a command; 1: said to everyone; 2: a command when its first word "
                             "is a command, alias or setting, else said (the default); 3: said to "
                             "the team",
                   .overlap = con::Overlap::same,
                   .related = "say say_team"});
  if (b.q3fx != nullptr) add_q3_fx_cvars(c.cvars(), *b.q3fx);
  add_q3_view_cvars(c.cvars());
  // Its music from its packs: `music <file> [loop]` and the level's music line (q3_music.hpp).
  if (b.music != nullptr) add_q3_music(c, *b.music, b.files);
  // Its mouse acceleration (cl_mouseAccel): the counts over the frame's whole milliseconds.
  if (b.controls != nullptr) b.controls->mouse.rule = ge::shooter::AccelRule::per_whole_ms;
  // The lens +zoom narrows to (ours keeps its own in every other game).
  if (b.controls != nullptr)
    c.cvars().bind({.name = "cg_zoomfov",
                    .fallback = "22.5",
                    .flags = con::kArchive,
                    .help = "How narrow your view gets while the zoom key is held, in degrees.",
                    .min = 1,
                    .max = 160,
                    .values = "1..160: 22.5 the default",
                    .related = "+zoom cg_fov"},
                   &b.controls->zoom_lens);
  // The game's `weapon <n>`: that weapon taken in hand when it is carried (the join's hand checks),
  // one number and no list; numbers past the BFG (a mod's) are let be. Ours, a list chosen from
  // by the other games' rules, is set aside while this game is loaded.
  if (b.controls != nullptr && !c.has_command("weapon_pick"))
    c.add_command("weapon_pick", "weapon_pick <n>: Takes weapon n in hand when you carry it.",
                  [controls = b.controls](con::Console& k, const con::Args& a) {
                    double n = 0;
                    if (a.size() != 2 || !con::parse_number(a[1], n)) {
                      k.print("Give one weapon's number, 1 to 9.");
                      return;
                    }
                    if (n >= 1 && n <= 9) controls->buttons.impulse = static_cast<int>(n);
                  });
  c.add_command_own("weapon", "weapon_pick");
  // The game's `sizeup` and `sizedown` step its own view size (`cg_viewsize`, held to 30..100),
  // not the status bars' `viewsize` the other games' step.
  for (const auto& [word, own, step] :
       {std::tuple<const char*, const char*, int>{"sizeup", "view_bigger", 10},
        {"sizedown", "view_smaller", -10}}) {
    if (!c.has_command(own))
      c.add_command(own,
                    std::string(own) + ": Makes the view of the arena " +
                        (step > 0 ? "bigger" : "smaller") + " by 10.",
                    [step](con::Console& k, const con::Args&) {
                      if (const con::Cvar* size = k.cvars().find("cg_viewsize"))
                        k.cvars().set("cg_viewsize",
                                      std::to_string(static_cast<int>(size->number) + step),
                                      con::Source::local);
                    });
    c.add_command_own(word, own);
  }
  // A config's keys by the game's own names (cleared again by the next game's cvars).
  con::set_game_key_names(&q3_key_spelling);
  // The game's line for a press no bind takes, said only for its higher numbered buttons (the
  // pad's hat, by the game's AUX names); our keys of lower numbers stay silent, as its do.
  c.on_unbound_key([&c](std::string_view key, con::BindMode mode) {
    if (mode != con::BindMode::game) return;
    if (const std::string said = q3_unbound_line(key); !said.empty()) c.print(said);
  });
  // The window's size by the game's own mode numbers (r_mode, r_customwidth, modelist).
  ge::classic::add_classic_mode_settings(c, {.table = ge::classic::kQ3VideoModes});
  // The textures' brightness: the game multiplies their colours, ours the light they are lit by,
  // which shows the same; the game's 1 is the light as the maps were lit (our 2).
  if (b.light_intensity != nullptr) {
    c.cvars().add({.name = "r_intensity",
                   .fallback = "1",
                   .help = "How bright the walls' textures are: their colours times this.",
                   .min = 1,
                   .max = 2.5,
                   .values = "1..2.5: 1 the default, as the textures were painted",
                   .related = "r_gamma"});
    c.cvars().on_change("r_intensity",
                        [p = b.light_intensity](const con::Cvar& cv) { *p = 2 * cv.number; });
  }
  for (const std::unique_ptr<GameScreen>& s : v.screens)
    if (s->module == &q3_client_module) {
      add_q3_hud_cvars(c.cvars(), static_cast<Q3GameScreen&>(*s));
      add_q3_target_commands(c, static_cast<Q3GameScreen&>(*s).memory);
    }
  add_q3_roster_commands(c);
  add_q3_net_cvars(c);
  // The game's demo freeze: 1 holds the demo playing on its frame (our demo_pause), 0 plays on.
  c.cvars().add({.name = "cl_freezeDemo",
                 .fallback = "0",
                 .help = "1 holds the demo playing on its frame; 0 lets it play on.",
                 .values = "0 (the default) or 1",
                 .related = "demo_pause timescale"});
  c.cvars().on_change("cl_freezeDemo", [&c](const con::Cvar& cv) {
    if (c.has_command("demo_pause")) c.run_now(cv.number != 0 ? "demo_pause 1" : "demo_pause 0");
  });
  // The single-player ladder's own record, kept between sessions: the skill played, the best place
  // on each level at each skill, the medals counted over every arena (q3/menu/q3_postgame.hpp),
  // and whether the screen after an arena lists the placings.
  c.cvars().add({.name = "g_spSkill",
                 .fallback = "2",
                 .flags = con::kArchive,
                 .help = "The skill the single-player arenas are played at, 1 to 5.",
                 .min = 1,
                 .max = 5,
                 .values = "1: I Can Win; 2: Bring It On (the default); 3: Hurt Me Plenty; 4: "
                           "Hardcore; 5: Nightmare!",
                 .related = "g_spScores1 g_spAwards"});
  for (int skill = 1; skill <= 5; skill++)
    c.cvars().add({.name = "g_spScores" + std::to_string(skill),
                   .fallback = "",
                   .flags = con::kArchive,
                   .help = "Your best place on each single-player level at skill " +
                           std::to_string(skill) + ", kept by the game.",
                   .kind = con::CvarKind::text,
                   .related = "g_spSkill"});
  c.cvars().add({.name = "g_spAwards",
                 .fallback = "",
                 .flags = con::kArchive,
                 .help = "The medals you won in the single-player arenas, counted by the game.",
                 .kind = con::CvarKind::text,
                 .related = "g_spScores1"});
  c.cvars().add({.name = "g_spVideos",
                 .fallback = "",
                 .flags = con::kArchive,
                 .help = "The tiers whose film you have seen, kept by the game.",
                 .kind = con::CvarKind::text,
                 .related = "g_spScores1"});
  c.cvars().add({.name = "com_errorMessage",
                 .fallback = "",
                 .help = "Why the last game joined was left (a kick, a refusal, a lost "
                         "connection), shown over the main page until a key is pressed.",
                 .kind = con::CvarKind::text});
  // GAME SERVER's limits kept for each game type, shown again when that type is picked.
  struct Kept {
    const char *name, *fallback, *help;
  };
  constexpr Kept kKept[] = {
      {"ui_ffa_fraglimit", "20", "The frag limit GAME SERVER offers for a free for all."},
      {"ui_ffa_timelimit", "0", "The time limit GAME SERVER offers for a free for all."},
      {"ui_tourney_fraglimit", "0", "The frag limit GAME SERVER offers for a tournament."},
      {"ui_tourney_timelimit", "15", "The time limit GAME SERVER offers for a tournament."},
      {"ui_team_fraglimit", "0", "The frag limit GAME SERVER offers for team deathmatch."},
      {"ui_team_timelimit", "20", "The time limit GAME SERVER offers for team deathmatch."},
      {"ui_team_friendly", "1", "Whether GAME SERVER offers team deathmatch with friendly fire."},
      {"ui_ctf_capturelimit", "8", "The capture limit GAME SERVER offers for capture the flag."},
      {"ui_ctf_timelimit", "30", "The time limit GAME SERVER offers for capture the flag."},
      {"ui_ctf_friendly", "0", "Whether GAME SERVER offers capture the flag with friendly fire."}};
  for (const Kept& k : kKept)
    if (c.cvars().find(k.name) == nullptr)
      c.cvars().add(
          {.name = k.name, .fallback = k.fallback, .flags = con::kArchive, .help = k.help});
  c.cvars().add({.name = "ui_spSelection",
                 .fallback = "",
                 .help = "The arena CHOOSE LEVEL opens on: its tier times four and its place in "
                         "the tier; empty, the first arena not yet won.",
                 .kind = con::CvarKind::text,
                 .related = "levelselect"});
  // The ladder's commands: the level select opened, and its record changed through the menu's
  // own screen (q3/menu/q3_postgame.hpp's `q3_ladder_command`). Each runs its line next, ahead of
  // what waits in the buffer, as an alias would (a cfg's later lines come after it).
  const auto order = [&c](const std::string& name, const std::string& help,
                          const std::string& line) {
    if (c.has_command(name)) return;
    c.add_command(name, help, [line](con::Console& k, const con::Args&) { k.insert(line); });
  };
  order("levelselect", "levelselect: Opens CHOOSE LEVEL, the single-player arenas.",
        "pushmenu single");
  order("ui_cinematics", "ui_cinematics: Opens CINEMATICS, the game's films.",
        "pushmenu cinematics");
  order("iamacheater", "iamacheater: Opens every single-player level at the first skill.",
        "menu_own iamacheater");
  order("iamamonkey", "iamamonkey: Gives you a hundred of every single-player medal.",
        "menu_own iamamonkey");
  c.cvars().add({.name = "ui_spScoreboard",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether the screen after a single-player arena lists everyone's place.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: listed (the default); 0: not"});
  // The weapon in hand (q3/defs/q3_hand.hpp): read by the join's own hand, and told to the
  // window's own server in the player's info.
  c.cvars().add({.name = "cg_autoswitch",
                 .fallback = "1",
                 .flags = con::kArchive | con::kUserInfo,
                 .help = "Whether a weapon you pick up is taken in hand at once.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: taken in hand, the machinegun apart (the default); 0: the weapon "
                           "in hand stays",
                 .related = "weapnext weapprev"});
  // The game's own spellings of the recording commands, while it is the game loaded. A spelling
  // finds its command when it is typed, so these stand whichever is registered first: a window
  // that starts on this game binds its settings before its record commands exist.
  c.add_command_synonym("stoprecord", "stop");
  c.add_command_synonym("demo", "playdemo");
  // Its `record` needs no name: the recording is the first free of demo0000 to demo9999.
  c.add_command_own("record", "record_next");
}

}  // namespace shooters_edge::client
