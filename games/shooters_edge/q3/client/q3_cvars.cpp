// Quake III Arena's own settings: q3_cvars.hpp.
//
// ge:summary Quake III Arena's own settings: the HUD's switches bound to its screen
// ge:keywords q3 cvars add_q3_cvars add_q3_hud_cvars
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/q3/client/q3_cvars.hpp"

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/q3/client/q3_net_cvars.hpp"

namespace shooters_edge::client {

namespace con = ge::console;
using hud::kQ3FieldHeight;
using hud::kQ3FieldWidth;

extern const ClientModule q3_client_module;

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
}

void add_q3_cvars(con::Console& c, GameCvarValues& v, const GameBindings& b) {
  if (b.q3fx != nullptr) add_q3_fx_cvars(c.cvars(), *b.q3fx);
  for (const std::unique_ptr<GameScreen>& s : v.screens)
    if (s->module == &q3_client_module) add_q3_hud_cvars(c.cvars(), static_cast<Q3GameScreen&>(*s));
  add_q3_net_cvars(c);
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
