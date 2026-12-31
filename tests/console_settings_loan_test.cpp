// A player's settings set aside and given back (engine/console/settings_loan.hpp).
//
// ge:summary Tests: borrowed settings, binds and aliases go back, and are never saved meanwhile
// ge:keywords test settings-loan borrow restore cfg_save_auto binds aliases
// ge:skill console testing
#include "check.hpp"
#include "console/auto_save.hpp"
#include "console/settings_loan.hpp"

using namespace ge::console;

TEST(borrowed_settings_go_back_and_are_never_saved) {
  Console c;
  add_auto_save(c);
  c.cvars().add({.name = "sensitivity", .fallback = "3", .flags = kArchive, .help = "Speed."});
  c.cvars().add({.name = "sv_gravity", .fallback = "800", .flags = kServer, .help = "Fall."});
  c.cvars().add({.name = "sv_state", .fallback = "0", .flags = kServer, .help = "Now."});
  c.execute("sensitivity 5; bind w +forward; alias a \"echo a\"");
  SettingsLoan loan;
  loan.take(c);
  CHECK(loan.set(c, "sensitivity", "9") && loan.set(c, "sv_gravity", "100"));
  CHECK(!loan.set(c, "no_such_setting", "1"));
  c.execute("sv_state 4; bind w +back; bind e +use; alias b \"echo b\"");
  CHECK(auto_save(c) == SaveTo::nothing);
  loan.give_back(c);
  CHECK(c.cvars().find("sensitivity")->value == "5");
  CHECK(c.cvars().find("sv_gravity")->value == "800");
  CHECK(c.cvars().find("sv_state")->value == "4");  // the game's own meanwhile
  CHECK(c.binds().get(BindMode::game, "w") == "+forward");
  CHECK(c.binds().get(BindMode::game, "e").empty());
  CHECK(c.aliases().contains("a") && !c.aliases().contains("b"));
  CHECK(auto_save(c) == SaveTo::config);
}
