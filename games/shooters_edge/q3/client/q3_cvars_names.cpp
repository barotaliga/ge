// Quake III Arena's own settings, its names and commands (q3_cvars.hpp): the config's names the
// game spells its own way, the keys' spellings, the target and roster commands, and the orbit.
//
// ge:summary Quake III Arena's own settings: config names, key spellings, target and roster
// ge:summary commands
// ge:keywords q3 cvars config-names key-spelling unbound target-commands roster-commands orbit
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#include "shooters_edge/q3/client/q3_cvars_internal.hpp"
#include "shooters_edge/q3/hud/q3_roster.hpp"

#include <string_view>
#include <tuple>

namespace shooters_edge::client {

using namespace detail::q3_cvars;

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
      {"debuggraph", "scr_debuggraph"}};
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
  // Its switch for everything over the view is ours for the whole 2D: its 1 is our 2.
  spelled(
      "cg_draw2D", "scr_draw2d",
      [&v] { v.add_mapped_synonym("cg_draw2D", "scr_draw2d", {{"0", "0"}, {"1", "2"}}); }, true);
  // Its crosshair's size and place are ours: its side is 24 units of its 640 by 480 field at our
  // 1, and its place is in the field's units, which are its pictures' own.
  spelled(
      "cg_crosshairSize", "crosshair_size",
      [&v] { v.add_scaled_synonym("cg_crosshairSize", "crosshair_size", 24); }, true);
  for (const auto& [theirs, ours] :
       {std::pair<std::string_view, std::string_view>{"cg_crosshairX", "crosshair_x"},
        {"cg_crosshairY", "crosshair_y"}})
    spelled(theirs, ours, [&v, theirs, ours] { v.add_synonym(theirs, ours); });
  // Its own weapon's switch and the cheats that move it are ours, in the same game units: its
  // forward, left and up are our r_viewmodel_z, the right turned round, and r_viewmodel_y.
  spelled("cg_drawGun", "r_viewmodel", [&v] { v.add_synonym("cg_drawGun", "r_viewmodel"); });
  for (const auto& [theirs, ours, scale] :
       {std::tuple<std::string_view, std::string_view, double>{"cg_gunX", "r_viewmodel_z", 1},
        {"cg_gunY", "r_viewmodel_x", -1},
        {"cg_gunZ", "r_viewmodel_y", 1}})
    spelled(
        theirs, ours,
        [&v, theirs, ours, scale] { v.add_scaled_synonym(theirs, ours, scale, true); }, true);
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
  const int key = ge::gen3::key_number(part);
  if (key < 0) return {};
  std::string name = ge::gen3::key_name(key);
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
