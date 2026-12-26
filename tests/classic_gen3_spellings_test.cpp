// The third generation's spellings (classic/gen3_spellings.hpp) on a console holding a few of our
// settings: a line of a game's config sets ours, the two that run the other way turned round, a
// name whose setting is missing left alone, `vstr`, and the pad by joystick numbers.
//
// ge:summary Test: the third generation's config names, vstr and key names set ours
// ge:keywords test gen3 spellings synonym inverse mapped loose-setting vstr joy1 hex-key-name
// ge:skill classic console testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/binds.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"

namespace con = ge::console;
namespace gc = ge::classic;

TEST(a_config_of_the_generation_sets_our_settings) {
  con::Console c;
  con::Cvars& v = c.cvars();
  double volume = 0.5, gamma = 1, cap = 0;
  bool ramp = true;
  v.bind({.name = "volume", .fallback = "0.5", .min = 0, .max = 1}, &volume);
  v.bind({.name = "gamma", .fallback = "1", .min = 0.3, .max = 3}, &gamma);
  v.bind({.name = "vid_hwgamma", .fallback = "1", .kind = con::CvarKind::boolean}, &ramp);
  v.bind({.name = "cl_maxfps", .fallback = "0", .min = 0, .max = 1000}, &cap);
  // Read before the game was loaded: a loose name, carried to ours.
  c.execute("seta com_maxfps 85\n");
  gc::add_gen3_spellings(c);
  CHECK(cap == 85);
  c.execute("seta s_volume 0.8; seta r_gamma 1.25; seta r_ignorehwgamma 1\n");
  CHECK(volume == 0.8 && std::abs(gamma - 0.8) < 1e-9 && !ramp);
  CHECK(v.find("s_musicvolume") == nullptr);  // ours is not here, so neither is its spelling
  // A setting run as commands, the one it names next.
  c.execute("set loud \"s_volume 1; set act vstr quiet\"; set quiet \"s_volume 0.2\"\n");
  c.execute("vstr loud; vstr act\n");
  CHECK(volume == 0.2);
}

TEST(the_generations_view_size_is_its_own_setting_with_its_spelling) {
  con::Console c;
  int bars = 100, share = 100;
  c.cvars().bind({.name = "viewsize", .fallback = "100", .min = 100, .max = 120}, &bars);
  c.execute("seta cg_viewsize 70\n");  // read before the game was loaded
  c.cvars().set_layer("game:toy");
  gc::bind_gen3_view_size(c.cvars(), share);
  CHECK(share == 70);
  c.execute("cg_viewsize 10\n");
  CHECK(share == 30 && c.cvars().find("viewsize")->value == "30");
  c.execute("viewsize 200\n");
  CHECK(share == 100 && bars == 100);
}

TEST(a_key_by_joystick_number_hat_or_hex_is_ours) {
  CHECK(gc::gen3_key_spelling("joy1") == "pad_a" && gc::gen3_key_spelling("joy12") == "pad_rt");
  CHECK(gc::gen3_key_spelling("aux4") == "pad_left" && gc::gen3_key_spelling("0x41") == "a");
  CHECK(gc::gen3_key_spelling("joy13").empty() && gc::gen3_key_spelling("aux5").empty());
  CHECK(gc::gen3_key_spelling("0x01").empty() && gc::gen3_key_spelling("space").empty());
}

TEST(the_programs_own_names_stand_and_the_freeze_holds_a_demo) {
  con::Console c;
  std::vector<std::string> held;
  c.add_command("demo_pause", "demo_pause <0|1>: a stand-in.",
                [&held](con::Console&, const con::Args& a) { held.push_back(a[1]); });
  int log = 0;
  c.cvars().bind({.name = "con_logfile", .fallback = "0", .min = 0, .max = 2}, &log);
  gc::add_gen3_spellings(c);
  CHECK(c.cvars().find("com_introplayed")->value == "0");
  c.execute("cl_freezeDemo 1; cl_freezeDemo 0; logfile 2\n");
  CHECK(held == std::vector<std::string>({"1", "0"}) && log == 2);
}

TEST(a_numbered_button_is_in_the_moves_while_held_and_a_tap_reaches_one) {
  con::Console c;
  gc::add_gen3_buttons(c);
  gc::add_gen3_button(c, "gesture", 3, "Your figure makes its gesture");
  c.execute("+button1\n");
  CHECK(gc::take_gen3_buttons() == 1 << 1 && gc::take_gen3_buttons() == 1 << 1);
  c.execute("+button4; -button4; +gesture; -gesture\n");  // between two moves
  CHECK(gc::take_gen3_buttons() == (1 << 1 | 1 << 3 | 1 << 4));
  c.execute("-button1\n");
  CHECK(gc::take_gen3_buttons() == 0);
}
