// Quake III Arena's own settings, its names and commands (q3_cvars.hpp): the values it starts at
// under names it shares, its words for a map, its held buttons, the target and roster commands,
// and the orbit. The spellings its whole generation shares: classic/gen3_spellings.hpp.
//
// ge:summary Quake III Arena's own settings: starting values, map words, held buttons,
// ge:summary target and roster commands
// ge:keywords q3 cvars config-names gen3_spellings unbound target-commands roster-commands orbit
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/q3/client/q3_cvars_internal.hpp"
#include "shooters_edge/q3/hud/q3_roster.hpp"

#include <string_view>

namespace shooters_edge::client {

using namespace detail::q3_cvars;

void add_q3_config_names(con::Console& c) {
  con::Cvars& v = c.cvars();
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
  // The mouse's move without looking, in the game's own unit: a 127th of a held key's full speed
  // each step the mouse reports (times the sensitivity), written to the move's own setting in its
  // unit (a held key's speed). The game's meaning under the name while it is loaded.
  add_q3_mouse_moves(v);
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
  // The spellings every game of the generation shares, once the settings above stand.
  ge::classic::add_gen3_spellings(c);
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
  // Its other words for a map, beside `map`: on this window's own server
  // (client/host_dedicated.hpp).
  const auto starts = [&c](const char* word, const char* help, const std::string& host,
                           const std::string& settings) {
    c.add_command(word, help, [host, settings](con::Console& k, const con::Args& a) {
      if (a.size() < 2)
        k.print("Name the map to play after the word.");
      else
        k.insert(host + " " + std::string(a.rest(0)) + settings + "\n");
    });
  };
  starts("devmap", "devmap <map>: Plays a map with the cheats on (god, give, noclip).",
         "hostdedicated", " cheats 1");
  starts("spmap", "spmap <map>: Plays a map as the single-player game, against its own bots.",
         "hostspmap", " g_gametype 2 g_dowarmup 0");
  starts("spdevmap", "spdevmap <map>: The same as spmap; the cheats stay off.", "hostspmap",
         " g_gametype 2 g_dowarmup 0");
  // The game's numbered buttons: the second is the held item's use.
  c.add_command_synonym("+button2", "+use");
  c.add_command_synonym("-button2", "-use");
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

std::string q3_unbound_line(std::string_view key) {
  key = key.substr(
      key.rfind('+') == std::string_view::npos || key.size() == 1 ? 0 : key.rfind('+') + 1);
  static constexpr std::string_view kHat[] = {"pad_up", "pad_right", "pad_down", "pad_left"};
  for (size_t i = 0; i < std::size(kHat); ++i)
    if (key == kHat[i])
      return "AUX" + std::to_string(i + 1) + " is unbound, use controls menu to set.";
  return {};
}

void add_q3_target_commands(con::Console& c, const hud::Q3HudMemory& memory,
                            con::ConsoleView* view) {
  // A line for one player, aimed by the HUD's memory: none goes when nobody is aimed at. The words
  // are sent as typed, kept to the one line.
  const auto tell = [&memory](int (*whom)(const hud::Q3HudMemory&)) {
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
                tell(hud::q3_hud_target));
  c.add_command("tell_attacker", "tell_attacker <words>: Says the words to whoever last hurt you.",
                tell(hud::q3_hud_last_attacker));
  // The chat line to one of them, the prompt naming the player: none opens when nobody is aimed
  // at or nobody has hurt the player.
  if (view != nullptr) {
    const auto chat = [&memory, view](int (*whom)(const hud::Q3HudMemory&)) {
      return [&memory, view, whom](con::Console&, const con::Args&) {
        const int to = whom(memory);
        if (to < 0) return;
        std::string name = std::to_string(to);
        for (const hud::Q3RosterPlayer& p : hud::q3_roster().players)
          if (p.slot == to) name = p.name;
        view->open_chat_to(std::to_string(to), name);
      };
    };
    c.add_command("chat_target", "chat_target: Opens a chat line to the player you aim at.",
                  chat(hud::q3_hud_target));
    c.add_command("chat_attacker", "chat_attacker: Opens a chat line to whoever last hurt you.",
                  chat(hud::q3_hud_last_attacker));
    c.add_command_own("messagemode3", "chat_target");
    c.add_command_synonym("messagemode4", "chat_attacker");
  }
  // An order to a bot of the team: the player aimed at is the one who carries it out.
  c.add_command(
      "tcmd", "tcmd <order>: Gives the player you aim at an order by its number.",
      [&memory](con::Console& k, const con::Args& a) {
        const int to = hud::q3_hud_target(memory);
        if (to < 0) return;
        k.execute("gc " + std::to_string(to) + " " + std::to_string(std::atoi(a[1].c_str())));
      });
}

void add_q3_mouse_moves(con::Cvars& v) {
  struct Move {
    const char* name;
    const char* help;
    const char* values;
  };
  static constexpr Move kMoves[] = {
      {"m_forward",
       "How far the mouse's up and down moves you when it does not look (freelook 0, +mlook not "
       "held).",
       "-10..10: a 127th of a full key's speed a step at sensitivity 1 (0.25 the default)"},
      {"m_side",
       "How far the mouse's sideways moves sidestep you when they do (+strafe held, or "
       "lookstrafe with +mlook).",
       "-10..10: a 127th of a full key's speed a step at sensitivity 1 (0.25 the default)"}};
  for (const Move& m : kMoves) {
    const con::Cvar* earlier = v.find(m.name);
    double* const* field = earlier != nullptr ? std::get_if<double*>(&earlier->target) : nullptr;
    if (field == nullptr || *field == nullptr) continue;  // no move reads it here
    double* const into = *field;
    v.add({.name = m.name,
           .fallback = "0.25",
           .flags = con::kArchive,
           .help = m.help,
           .min = -10,
           .max = 10,
           .values = m.values,
           .overlap = con::Overlap::own,
           .related = "sensitivity freelook +strafe"});
    const auto write = [into](const con::Cvar& cv) { *into = cv.number * kQ3MouseMoveScale; };
    v.on_change(m.name, write);
    if (const con::Cvar* now = v.find(m.name)) write(*now);
  }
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

}  // namespace shooters_edge::client
