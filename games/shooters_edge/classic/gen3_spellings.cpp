// The third generation's spellings (gen3_spellings.hpp), each beside ours.
//
// ge:summary The third generation's spellings of our settings, commands and keys, registered
// ge:keywords gen3 spellings synonym inverse mapped scaled loose-setting setting_run key-spelling
// ge:skill classic console
// ge:test tests/classic_gen3_spellings_test.cpp
#include "shooters_edge/classic/gen3_spellings.hpp"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "console/binds.hpp"
#include "console/console.hpp"
#include "gen3/keys.hpp"

namespace ge::classic {

namespace con = ge::console;

namespace {

// Makes `theirs` a spelling of `ours` by `add`; nothing when ours is not registered.
// A config read before the game was loaded left the game's name as a loose setting: its value is
// carried to ours through the synonym `add` makes. (The console keeps a loose name it once made,
// so that name stays a setting of its own until the config is saved without it.) A plain
// spelling's value is set by our name, a mapped one's by the game's (it means another value of
// ours).
template <class Add>
void spell(con::Cvars& v, std::string_view theirs, std::string_view ours, const Add& add,
           bool mapped = false) {
  if (v.find(ours) == nullptr) return;
  std::string kept;
  const con::Cvar* loose = v.find(theirs);
  const bool was_loose = loose != nullptr && (loose->flags & con::kCreated) != 0;
  if (was_loose) kept = loose->value;
  if (was_loose) v.remove_created(theirs);
  add();
  if (was_loose) v.set(mapped ? theirs : ours, kept, con::Source::local);
}

void spell_settings(con::Cvars& v) {
  // The spellings of settings ours has under another name: a config written for the game
  // sets ours, and the game's menu rows find them.
  const auto spelled = [&v](std::string_view theirs, std::string_view ours, const auto& add,
                            bool mapped = false) { spell(v, theirs, ours, add, mapped); };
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
      {"cl_mouseaccel", "m_accel"},  // read by the game's own rule
      {"s_initsound", "s_enable"},
      {"con_notifytime", "con_notify_time"},
      {"logfile", "con_logfile"},
      // the graph along the bottom of the screen (client/hud/screen_2d.hpp)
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
  spelled("cg_thirdperson", "cam_chase", [&v] { v.add_synonym("cg_thirdperson", "cam_chase"); });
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
}

void spell_commands(con::Console& c) {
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
  // A spelling stands whether or not ours is registered yet: it finds its command when typed.
  // Its jump is an up move, so its `+moveup` is our `+jump`: either key jumps, and a bind of it
  // is saved as `+jump` (Quake's `+moveup` only swims up).
  c.add_command_own("+moveup", "+jump");
  c.add_command_own("-moveup", "-jump");
  // Its spellings of commands ours has under another name.
  for (const auto& [theirs, ours] :
       {std::pair{"s_list", "soundlist"}, std::pair{"s_info", "soundinfo"},
        std::pair{"s_stop", "stopsound"}, std::pair{"cvar_restart", "resetall"},
        std::pair{"screenshotjpeg", "screenshotjpg"}, std::pair{"fs_openedlist", "path"},
        std::pair{"stoprecord", "stop"}, std::pair{"demo", "playdemo"},
        std::pair{"+button0", "+attack"}, std::pair{"-button0", "-attack"}})
    c.add_command_synonym(theirs, ours);
  // Its key for the scoreboard.
  c.add_command_synonym("+scores", "+showscores");
  c.add_command_synonym("-scores", "-showscores");
}

// The program's own names no setting of ours stands for.
void add_program_names(con::Console& c) {
  con::Cvars& v = c.cvars();
  // Whether the intro film has played at a start (install_configs.hpp's start_films).
  v.add({.name = "com_introplayed",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Whether the game's intro film has been shown: it plays after the logo at the "
                 "first start with nothing on the command line.",
         .kind = con::CvarKind::boolean,
         .values = "0: not yet, so the next such start plays it (the default); 1: shown"});
  // The game's demo freeze: 1 holds the demo playing on its frame (our demo_pause), 0 plays on.
  v.add({.name = "cl_freezeDemo",
         .fallback = "0",
         .help = "1 holds the demo playing on its frame; 0 lets it play on.",
         .values = "0 (the default) or 1",
         .related = "demo_pause timescale"});
  v.on_change("cl_freezeDemo", [&c](const con::Cvar& cv) {
    if (c.has_command("demo_pause")) c.run_now(cv.number != 0 ? "demo_pause 1" : "demo_pause 0");
  });
}

}  // namespace

void bind_gen3_view_size(con::Cvars& v, int& share) {
  v.bind({.name = "viewsize",
          .fallback = "100",
          .flags = con::kArchive,
          .help = "How much of the screen the view fills, the border round it tiled.",
          .kind = con::CvarKind::integer,
          .min = 30,
          .max = 100,
          .values = "30..100: that share of the screen's width and height, centred (100 the "
                    "default: all of it)",
          .overlap = con::Overlap::own,
          .related = "sizeup sizedown"},
         &share);
  spell(v, "cg_viewsize", "viewsize", [&v] { v.add_synonym("cg_viewsize", "viewsize"); });
}

void add_gen3_spellings(con::Console& c) {
  spell_settings(c.cvars());
  spell_commands(c);
  add_program_names(c);
}

namespace {

struct HeldButtons {
  int32_t held = 0;     // down now
  int32_t pressed = 0;  // went down since the last move was made
};

HeldButtons& held_buttons() {
  static HeldButtons b;
  return b;
}

}  // namespace

int32_t take_gen3_buttons() {
  HeldButtons& b = held_buttons();
  return b.held | std::exchange(b.pressed, 0);
}

void add_gen3_button(con::Console& c, const std::string& name, int bit, std::string_view does) {
  if (c.has_command("+" + name)) return;
  const int32_t mask = int32_t{1} << bit;
  c.add_command("+" + name, "+" + name + ": " + std::string(does) + " while held.",
                [mask](con::Console&, const con::Args&) {
                  held_buttons().held |= mask;
                  held_buttons().pressed |= mask;
                });
  c.add_command("-" + name, "-" + name + ": Lets the button go.",
                [mask](con::Console&, const con::Args&) { held_buttons().held &= ~mask; });
}

void add_gen3_buttons(con::Console& c) {
  add_gen3_button(c, "button1", 1, "Shows the chat balloon over your figure");
  add_gen3_button(c, "button4", 4, "Walks: quiet steps, the legs at a walk");
}

std::string gen3_key_spelling(std::string_view part) {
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
  if (name.starts_with("joy") || name.starts_with("aux")) return gen3_key_spelling(name);
  std::string ours;
  return con::normalize_key(name, ours) ? ours : std::string();
}

}  // namespace ge::classic
