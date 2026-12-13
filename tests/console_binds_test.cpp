// Binds: key names, modifiers in canonical order, the tables by mode.
//
// ge:summary Tests binds: key names, modifier order, modes, press and release of + commands
// ge:keywords test bind key-name normalize_key modifier mode on_unbound_key unbound
// ge:keywords game-key-names set_game_key_names
// ge:skill console testing
#include "check.hpp"
#include "console/binds.hpp"
#include "console/console.hpp"

using namespace ge::console;

TEST(key_names) {
  std::string k;
  CHECK(normalize_key("SPACE", k) && k == "space");
  CHECK(normalize_key("shift+ctrl+A", k) && k == "ctrl+shift+a");
  CHECK(normalize_key("alt+f12", k) && k == "alt+f12");
  CHECK(normalize_key("mouse8", k) && normalize_key("kp_0", k) && normalize_key("pad_rt", k));
  CHECK(normalize_key("-", k) && k == "-");
  CHECK(normalize_key("+", k) && k == "shift+=");  // typed as shift and =
  CHECK(normalize_key("ctrl++", k) && k == "ctrl+shift+=");
  CHECK(!normalize_key("f13", k) && !normalize_key("f0", k) && !normalize_key("mouse9", k));
  CHECK(!normalize_key("f01", k) && !normalize_key("meta+a", k) && !normalize_key("ctrl+", k));
  CHECK(!normalize_key("", k) && k.empty());
}

// Every punctuation key by its character, and each character typed with shift as shift and its
// key, so a classic config's `bind _ sizedown` is read.
TEST(punctuation_keys_and_their_shifted_characters) {
  std::string k;
  for (const char* key : {"-", "=", "[", "]", "'", ",", ".", "/", "\\", "`"})
    CHECK_MSG(normalize_key(key, k) && k == key, key);
  CHECK(normalize_key(";", k) && k == "semicolon");
  const std::pair<const char*, const char*> shifted[] = {
      {"_", "shift+-"},  {"+", "shift+="},         {"{", "shift+["},  {"}", "shift+]"},
      {"|", "shift+\\"}, {":", "shift+semicolon"}, {"\"", "shift+'"}, {"<", "shift+,"},
      {">", "shift+."},  {"?", "shift+/"},         {"!", "shift+1"},  {"@", "shift+2"},
      {"#", "shift+3"},  {"$", "shift+4"},         {"%", "shift+5"},  {"^", "shift+6"},
      {"&", "shift+7"},  {"*", "shift+8"},         {"(", "shift+9"},  {")", "shift+0"},
  };
  for (const auto& [typed, key] : shifted) CHECK_MSG(normalize_key(typed, k) && k == key, typed);
  CHECK(normalize_key("ctrl+_", k) && k == "ctrl+shift+-");
  CHECK(normalize_key("shift+_", k) && k == "shift+-");
  Console c;
  c.execute("bind _ sizedown\nbind - sizedown\nbind \";\" messagemode\n");
  CHECK(c.binds().get(BindMode::game, "shift+-") == "sizedown");
  CHECK(c.binds().get(BindMode::game, "-") == "sizedown");
  CHECK(c.binds().get(BindMode::game, "semicolon") == "messagemode");
}

TEST(older_key_names_are_read_as_the_key_they_name) {
  std::string k;
  CHECK(normalize_key("UPARROW", k) && k == "up");
  CHECK(normalize_key("LCTRL", k) && k == "ctrl");
  CHECK(normalize_key("RCTRL", k) && k == "ctrl");
  CHECK(normalize_key("KP_HOME", k) && k == "kp_7");
  CHECK(normalize_key("KP_DOWNARROW", k) && k == "kp_2");
  CHECK(normalize_key("~", k) && k == "`");
  CHECK(normalize_key("rshift+leftarrow", k) && k == "shift+left");
}

// A game's own spellings: its numbered joystick buttons as our pad keys, a button past the pad's
// as nothing, and the spellings gone again once the game clears them.
static std::string joystick_names(std::string_view part) {
  if (part == "joy1") return "pad_a";
  if (part == "joy2") return "pad_b";
  if (part == "joy32") return "joy32";  // no key of ours: the name names nothing
  return {};
}

TEST(a_game_s_own_key_names_bind_the_key_they_name) {
  std::string k;
  CHECK(!normalize_key("joy1", k));
  set_game_key_names(joystick_names);
  CHECK(normalize_key("JOY1", k) && k == "pad_a");
  CHECK(normalize_key("ctrl+joy2", k) && k == "ctrl+pad_b");
  CHECK(!normalize_key("joy32", k) && k.empty());
  CHECK(normalize_key("uparrow", k) && k == "up");  // the older spellings still read
  set_game_key_names(nullptr);
  CHECK(!normalize_key("joy1", k));
}

TEST(modes_keep_their_own_tables) {
  Console c;
  c.execute("bind escape togglemenu; bind -menu escape \"menu_back\"; bind -demo space");
  CHECK(c.binds().get(BindMode::game, "escape") == "togglemenu");
  CHECK(c.binds().get(BindMode::menu, "escape") == "menu_back");
  CHECK(c.output().back() == "space is not bound");
  c.execute("unbind -menu escape");
  CHECK(c.binds().get(BindMode::menu, "escape").empty());
  CHECK(c.binds().get(BindMode::game, "escape") == "togglemenu");
}

TEST(plus_binds_run_both_edges_once) {
  Console c;
  Button& fire = c.add_button("attack", "fire while held");
  c.execute("bind mouse1 +attack");
  c.key("mouse1", true, BindMode::game);
  c.key("mouse1", true, BindMode::game);  // a repeat: no second press
  c.run();
  CHECK(fire.held == 1);
  // Rebinding while held still releases what went down.
  c.execute("bind mouse1 \"echo other\"");
  c.key("mouse1", false);
  c.run();
  CHECK(fire.held == 0);
  // A key with no bind in this mode does nothing.
  c.key("mouse1", true, BindMode::menu);
  c.run();
  CHECK(c.output().empty());
}

TEST(a_button_keeps_the_true_length_of_a_tap_shorter_than_a_frame) {
  Console c;
  Button& fwd = c.add_button("forward", "walk forward while held");
  c.execute("bind w +forward; bind uparrow +forward");
  // A 3 ms tap, both edges inside one frame: the key's own times, not when the frame ran them.
  c.key("w", true, BindMode::game, 1'000'000'000);
  c.key("w", false, BindMode::game, 1'003'000'000);
  c.run();
  CHECK(fwd.held == 0 && fwd.pressed && fwd.down_at_ns == 1'000'000'000);
  CHECK(fwd.take_held_ns(1'016'000'000) == 3'000'000);
  CHECK(fwd.take_held_ns(1'032'000'000) == 0);  // taken: reset
  // Held across takes: each take counts to its own now; a second key holding it keeps the start.
  c.key("w", true, BindMode::game, 1'040'000'000);
  c.key("uparrow", true, BindMode::game, 1'045'000'000);
  c.run();
  CHECK(fwd.held == 2 && fwd.down_at_ns == 1'040'000'000);
  CHECK(fwd.take_held_ms(1'048'000'000) == 8.0);
  c.key("w", false, BindMode::game, 1'050'000'000);
  c.key("uparrow", false, BindMode::game, 1'052'000'000);
  c.run();
  CHECK(fwd.held == 0 && fwd.take_held_ns(1'064'000'000) == 4'000'000);
  // Run by hand (no key word): the edge is now.
  c.execute("+forward");
  CHECK(fwd.down_at_ns > 0 && fwd.down_at_ns <= steady_now_ns());
}

TEST(setting_a_scaled_synonym_says_what_it_set_in_ours) {
  Console c;
  c.cvars().add({.name = "host_framerate", .fallback = "0"});
  c.cvars().add_scaled_synonym("fixedtime", "host_framerate", 1000);
  c.execute("fixedtime 25");
  CHECK_MSG(c.output().back() == "fixedtime 25 (host_framerate: 0.025)", c.output().back());
  c.execute("fixedtime");
  CHECK_MSG(c.output().back() ==
                "\"fixedtime\" is \"25\" (host_framerate: 0.025); it takes a "
                "number (host_framerate's times 1000)",
            c.output().back());
}

TEST(setting_a_mapped_synonym_says_what_it_set_in_ours) {
  Console c;
  c.cvars().add({.name = "scr_draw2d", .fallback = "2", .kind = CvarKind::integer});
  c.cvars().add_mapped_synonym("r_drawhud", "scr_draw2d", {{"0", "0"}, {"1", "2"}});
  c.execute("r_drawhud 0");
  CHECK(!c.output().empty() && c.output().back() == "r_drawhud 0 (scr_draw2d: 0)");
  c.execute("r_drawhud");
  CHECK_MSG(c.output().back() ==
                "\"r_drawhud\" is \"0\" (scr_draw2d: 0); it takes 0 (scr_draw2d 0); 1 "
                "(scr_draw2d 2)",
            c.output().back());
  c.execute("r_drawhud 5");  // a value its map lacks: refused, ours untouched
  CHECK(c.cvars().find("scr_draw2d")->value == "0");
}

// A press no bind takes is told to the game, once per press (not while it repeats) and by the
// key's own name; a bound key, a release and an unknown name tell nothing.
TEST(a_press_no_bind_takes_is_told_once) {
  Console c;
  std::vector<std::string> told;
  c.on_unbound_key([&](std::string_view key, BindMode mode) {
    told.push_back(std::string(key) + (mode == BindMode::menu ? " menu" : ""));
  });
  c.execute("bind space \"echo jump\"");
  c.key("SPACE", true);
  c.key("space", false);
  c.key("x", true);
  c.key("x", true);  // held: a repeat
  c.key("x", false);
  c.key("x", true);
  c.key("ctrl+k", true);
  c.key("space", true, BindMode::menu);
  c.key("no_such_key", true);
  CHECK(told.size() == 4);
  if (told.size() != 4) return;
  CHECK(told[0] == "x" && told[1] == "x" && told[2] == "ctrl+k" && told[3] == "space menu");
  c.on_unbound_key(nullptr);
  c.key("y", true);
  CHECK(told.size() == 4);
}

// `unbindall` clears the player's keys but leaves the console's own: every console-mode bind, and
// a key that opens the console in any mode, so a config starting with it never locks the console.
TEST(unbindall_keeps_the_consoles_own_keys) {
  Console c;
  c.execute(
      "bind ` toggleconsole; bind w +forward; bind -console ` toggleconsole; "
      "bind -console pgup \"echo up\"; bind -menu escape menu_back");
  c.execute("unbindall");
  CHECK(c.binds().get(BindMode::game, "`") == "toggleconsole");
  CHECK(c.binds().get(BindMode::game, "w").empty());
  CHECK(c.binds().get(BindMode::menu, "escape").empty());
  CHECK(c.binds().get(BindMode::console, "`") == "toggleconsole");
  CHECK(c.binds().get(BindMode::console, "pgup") == "echo up");
}
