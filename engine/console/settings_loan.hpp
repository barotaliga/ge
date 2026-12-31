// A PLAYER'S SETTINGS SET ASIDE AND GIVEN BACK: someone else's settings, binds and aliases put in
// force for a while (a recording of controls played back with its maker's own sensitivity and
// keys), and the player's own again after it, whatever changed in between. While they are out:
//   - nothing is saved by itself (`cfg_save_auto` held at 0) and the save commands are refused, so
//     the borrowed values never reach the player's config;
//   - what `give_back` restores is every setting the player keeps (kArchive) and every one `set`
//     changed. The rest (what a server or a map set meanwhile) stays as the game has it.
//
// ge:summary The player's settings, binds and aliases set aside for borrowed ones, then given back
// ge:keywords settings-loan borrow restore snapshot settings binds aliases temporary give_back
// ge:skill console
// ge:test tests/console_settings_loan_test.cpp
#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>

#include "console/console.hpp"

namespace ge::console {

class SettingsLoan {
 public:
  // Sets the player's own aside. Does nothing while they are out already.
  void take(Console& c);
  // One borrowed value. A name the program lacks, a read-only or a locked one is left alone: false.
  bool set(Console& c, std::string_view name, std::string_view value);
  // Everything borrowed is set: what the console holds now is what was lent.
  void lent(const Console& c);
  // The game may have read the player's config again since `lent` (a new data folder, another
  // game's): what is no longer as lent is the player's own and goes back in the end. The caller
  // then sets what it borrows once more.
  void renew(const Console& c);
  // The player's own back.
  void give_back(Console& c);
  bool out() const { return out_; }

 private:
  bool out_ = false;
  std::map<std::string, std::string> values_;
  std::set<std::string> touched_;
  Binds binds_;
  std::map<std::string, Console::Alias> aliases_;
  std::map<std::string, std::string> lent_values_;
  Binds lent_binds_;
  std::map<std::string, Console::Alias> lent_aliases_;
};

}  // namespace ge::console
