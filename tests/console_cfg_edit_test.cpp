// Tests: one setting's line in a cfg replaced, added or taken out (engine/console/cfg_edit.hpp),
// by its own name and by a game's spellings, every other byte kept.
//
// ge:summary Tests: one setting changed in a cfg's text by each kind of name, the rest kept
// ge:keywords test cfg-edit cfg_with cfg_sets one-line synonym scoped
// ge:skill console testing
#include <optional>
#include <string>

#include "check.hpp"
#include "console/cfg_edit.hpp"
#include "console/console.hpp"

namespace con = ge::console;

namespace {

void settings(con::Console& c) {
  for (const char* n : {"gamma", "volume", "turn", "size"})
    c.cvars().add({.name = n, .fallback = "1", .flags = con::kArchive});
  c.cvars().add_synonym("vid_gamma", "gamma");
  c.cvars().add_scaled_synonym("s_volume", "volume", 10);
  c.cvars().add_split_synonym("turn_size", {{"turn", 1}, {"size", 1}});
}

}  // namespace

TEST(a_setting_is_replaced_added_and_removed_where_it_stands) {
  con::Console c{false};
  settings(c);
  const std::string cfg =
      "// seta gamma 3\r\nbind x \"gamma 4; volume 2\"\r\n  seta gamma 2 // dim\r\nvolume 1; turn "
      "2";
  CHECK(con::cfg_with(c, cfg, "GAMMA", "1.5") ==
        "// seta gamma 3\r\nbind x \"gamma 4; volume 2\"\r\n  gamma \"1.5\" // dim\r\n"
        "volume 1; turn 2");
  CHECK(con::cfg_with(c, cfg, "gamma", std::nullopt) ==
        "// seta gamma 3\r\nbind x \"gamma 4; volume 2\"\r\nvolume 1; turn 2");
  CHECK(con::cfg_with(c, "volume 1; turn 2; size 3\n", "turn", std::nullopt) ==
        "volume 1; size 3\n");
  CHECK(con::cfg_with(c, "volume 1; turn 2 // x\n", "turn", std::nullopt) == "volume 1 // x\n");
  CHECK(con::cfg_with(c, "volume 1", "size", "2") == "volume 1\nsize \"2\"\n");
  CHECK(con::cfg_with(c, "", "size", "a$b") == "size \"a$$b\"\n");
  // Set twice: the last stands, the other goes.
  CHECK(con::cfg_with(c, "size 1\nturn 1\nsize 2\n", "size", "3") == "turn 1\nsize \"3\"\n");
  // A name no code registered keeps the word that makes it.
  CHECK(con::cfg_with(c, "setinfo team red\n", "team", "blue") == "setinfo team \"blue\"\n");
  CHECK(con::cfg_with(c, "", "mine", "1") == "seta mine \"1\"\n");
  CHECK(con::cfg_sets(c, cfg, "gamma") && !con::cfg_sets(c, cfg, "size"));
}

TEST(a_games_spelling_is_that_games_value_and_the_settings_name_both) {
  con::Console c{false};
  settings(c);
  c.cvars().set_scope("toy");
  const std::string cfg = "gamma 1\nvid_gamma 0.9\nturn 1\n";
  CHECK(con::cfg_with(c, cfg, "vid_gamma", "0.8") == "gamma 1\nvid_gamma \"0.8\"\nturn 1\n");
  CHECK(con::cfg_with(c, "gamma 1\n", "vid_gamma", "0.8") == "gamma 1\nvid_gamma \"0.8\"\n");
  CHECK(con::cfg_with(c, cfg, "gamma", "2") == "gamma \"2\"\nturn 1\n");
  CHECK(con::cfg_with(c, "seta toy:gamma 3\nseta other:gamma 4\n", "gamma", "2") ==
        "gamma \"2\"\nseta other:gamma 4\n");
  // A spelling in other units is the same common value, written by the setting's own name.
  CHECK(con::cfg_with(c, "s_volume 5\n", "volume", "0.7") == "volume \"0.7\"\n");
  // One that sets several is kept, and the new line goes below it so it wins.
  CHECK(con::cfg_with(c, "turn 1\nturn_size 2 3\ngamma 1\n", "turn", "4") ==
        "turn_size 2 3\nturn \"4\"\ngamma 1\n");
  CHECK(con::cfg_sets(c, "turn_size 2 3\n", "size"));
}
