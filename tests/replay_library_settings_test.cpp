// engine/replay/library_settings.hpp: folders as words and back, the commands that change them,
// and what a player reads.
//
// ge:summary Test: the demo_folders setting's words, the folder commands, demo_find's lines
// ge:keywords test demo_folders demo_find demo_folder_add console settings quotes
// ge:skill testing replay console
#include "replay/library_settings.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"

namespace {

using namespace ge::replay;
using Words = std::vector<std::string>;

TEST(folders_are_words_and_back) {
  const Words all = {"/a", "/my demos", "C:\\Games\\it's here", "'odd", "/o'neil"};
  CHECK(folder_words(folder_setting(all)) == all);
  CHECK(folder_words("  /a   '/b c'  ") == (Words{"/a", "/b c"}));
  CHECK(folder_words("'/never closed") == (Words{"'/never", "closed"}));
  CHECK(folder_words("").empty());
}

struct Table {
  ge::console::Console con;
  RecordingLibrary lib;
  LibrarySettings settings{.library = &lib, .own = {}, .folders = ""};
  Table() { add_library_settings(con, settings); }
  std::string say(const std::string& line) {
    std::string out;
    con.set_sink([&](std::string_view l) { out += std::string(l) + '\n'; });
    con.execute(line);
    return out;
  }
};

TEST(the_commands_change_the_setting) {
  Table t;
  CHECK(t.say("demo_folder_add /my demos").find("listed from now on") != std::string::npos);
  t.say("demo_folder_add \"/b\"");
  CHECK_MSG(t.settings.folders == "'/my demos' /b", t.settings.folders);
  CHECK(t.say("demo_folder_add /b").find("already") != std::string::npos);
  CHECK(change_recording_folder(t.con.cvars(), 1, "/c"));
  CHECK(!change_recording_folder(t.con.cvars(), 2, "/d"));
  CHECK(t.say("demo_folder_add").find("2. /c") != std::string::npos);
  t.say("demo_folder_remove 1");
  CHECK(t.settings.folders == "/c");
  CHECK(t.say("demo_folder_remove /nowhere").find("no such folder") != std::string::npos);
  t.say("demo_folder_remove /c");
  CHECK(t.settings.folders.empty());
}

TEST(find_prints_a_line_a_demo) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge library settings";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  std::ofstream(dir / "x.rec") << "x";
  Table t;
  t.lib.set_extensions({".rec"});
  t.lib.set_settling(0);
  t.lib.set_reader(
      [](const std::string&, RecordingFacts& out, std::string&) {
        out.map = "keep";
        out.start_s = 1079700000;  // 19 March 2004, at noon and some
        out.teams = {{"red", 30}, {"blue", 12}};
        return true;
      },
      "1");
  t.say("demo_folder_add " + dir.string());
  t.lib.run_now();
  const std::string said = t.say("demo_find map:keep 30-12");
  CHECK_MSG(said.find("2004-03-19  keep  red 30, blue 12  ") == 0, said);
  CHECK_MSG(said.find("1 demo.") != std::string::npos, said);
  // Names drawn in the high half of a game's own letters are printed as the game reads them.
  t.lib.set_reader(
      [](const std::string&, RecordingFacts& out, std::string&) {
        out.map = "keep";
        out.players.resize(1);
        out.players[0].name = "\xf2\xe5\xe4";
        out.players[0].score = 7;
        return true;
      },
      "2");
  t.lib.set_plain_name([](std::string_view name) {
    std::string out(name);
    for (char& c : out) c = static_cast<char>(c & 0x7f);
    return out;
  });
  t.lib.run_now();
  CHECK_MSG(t.say("demo_find red").find("  keep  red 7  ") != std::string::npos,
            t.say("demo_find red"));
  CHECK(t.say("demo_find elsewhere") == "No demos found.\n");
  CHECK(t.say("demo_index") == "1 of 1 demos read.\n");
  // Marks: by the file's name or by words that find one.
  CHECK(t.say("demo_favourite x").empty());  // this game keeps none
  RecordingMarks marks;
  t.settings.marks = &marks;
  CHECK(t.say("demo_favourite nosuch") == "There is no demo \"nosuch\".\n");
  CHECK(t.say("demo_favourite x") == "x.rec is a favourite.\n");
  CHECK(t.say("demo_tag map:keep final cup") == "x.rec: final cup\n");
  CHECK(t.say("demo_tag x.rec -cup") == "x.rec: final\n");
  CHECK(t.say("demo_note x the best one") == "x.rec: the best one\n");
  const std::string marked = t.say("demo_find is:fav best");
  CHECK_MSG(marked.find("  (favourite, final)\n1 demo.") != std::string::npos, marked);
  CHECK(t.say("demo_note x \"\"") == "x.rec has no note.\n");
  CHECK(t.say("demo_favourite x") == "x.rec is no longer a favourite.\n");
  ge::test::clear_dir(dir);
}

}  // namespace
