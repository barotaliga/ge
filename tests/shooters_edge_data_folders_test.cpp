// The data folders of the player's choosing (client/content/data_folders.hpp), the move of what the
// old one held (client/content/data_move.hpp) and the question asked first
// (menu/question_page.hpp), over fixtures in temporary folders: the choice is remembered beside the
// data folder and per game; a game's own install opens in place with no second copy; a folder that
// is not there is said and never replaced; a move compares, writes over nothing, says what it left
// and takes nothing from the old folder before the end.
//
// ge:summary Tests fs_data and fs_data_game: remembered, settled, moved safely, asked about
// ge:keywords test fs_data fs_data_game folders-cfg data-move move_copy move_remove question-page
// ge:keywords out_of_reach settle_installs
// ge:skill shooter testing
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/data_move.hpp"
#include "shooters_edge/client/content/data_switch.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace sm = shooters_edge::menu;
namespace fs = std::filesystem;

namespace {

void put(const fs::path& at, const std::string& text) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary) << text;
}

std::string get(const fs::path& at) {
  std::ifstream in(at, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

fs::path fresh(const char* name) {
  const fs::path top = fs::temp_directory_path() / name;
  ge::test::clear_dir(top);
  fs::create_directories(top);
  return top;
}

}  // namespace

TEST(a_folder_chosen_is_remembered_beside_the_data_folder_and_per_game) {
  const fs::path top = fresh("ge_data_folders_kept");
  const std::string prefs = (top / "prefs").string();
  fs::create_directories(top / "mine");
  fs::create_directories(top / "other");
  cl::DataFolders f = cl::open_folders("", prefs, {});
  CHECK(fs::path(f.root) == top / "prefs/data" && f.root == f.library && f.missing.empty());
  CHECK(fs::path(f.of("q1")) == top / "prefs/data/q1");
  CHECK(cl::take_change(
      f,
      {.asked = true, .game = "q1", .from = f.of("q1"), .to = (top / "mine").string(), .own = true},
      false));
  CHECK(cl::take_change(
      f, {.asked = true, .from = f.root, .to = (top / "other").string(), .own = true}, false));
  const cl::DataFolders again = cl::open_folders("", prefs, {});
  CHECK(fs::path(again.root) == top / "other" && fs::path(again.of("q1")) == top / "mine");
  CHECK(fs::path(again.of("q2")) == top / "other/q2");  // the others follow fs_data
  CHECK(fs::exists(top / "prefs/folders.cfg"));
  // A run's own words over the choice, which stays as it was.
  std::vector<std::string> plus{"+set", "fs_homedir", (top / "trial").string(), "+map", "e1m1"};
  const cl::FolderWords said = cl::take_folder_words(&plus);
  CHECK((plus == std::vector<std::string>{"+map", "e1m1"}));
  const cl::DataFolders run = cl::open_folders("", prefs, said);
  CHECK(fs::path(run.root) == top / "trial" && run.games.empty());
  CHECK(fs::path(cl::open_folders("", prefs, {}).root) == top / "other");
  ge::test::clear_dir(top);
}

TEST(a_folder_that_is_not_there_is_said_and_nothing_starts_over_in_it) {
  const fs::path top = fresh("ge_data_folders_away");
  const std::string prefs = (top / "prefs").string();
  put(top / "prefs/folders.cfg", "fs_data \"" + (top / "drive/data").string() +
                                     "\"\nfs_data_q1 \"" + (top / "drive/Quake").string() + "\"\n");
  const cl::DataFolders f = cl::open_folders("", prefs, {});
  CHECK(fs::path(f.missing) == top / "drive/data" && fs::path(f.root) == top / "prefs/data");
  CHECK(!f.out_of_reach("q1").empty() && !f.out_of_reach("q2").empty());
  CHECK(cl::folders_note(f, "q1").find("is not there") != std::string::npos);
  CHECK(!fs::exists(top / "drive"));  // never made
  cl::BaseGame base;
  base.game = "q2";
  base.dirs["q2"] = (top / "drive/data/q2").string();
  cl::settle_installs(base, f, {});
  CHECK(base.dir("q2").empty());
  std::string why;
  CHECK(cl::chosen_install(f, "q1", &why).empty() && !why.empty());
  ge::test::clear_dir(top);
}

#if SE_BUILT_Q1
TEST(a_games_own_install_opens_in_place_and_is_never_copied) {
  const fs::path top = fresh("ge_data_folders_own");
  const std::string prefs = (top / "prefs").string();
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"gfx/palette.lmp", std::vector<uint8_t>(768, 3)}}, &pak, &error));
  put(top / "Quake/id1/pak0.pak", std::string(pak.begin(), pak.end()));
  put(top / "prefs/folders.cfg", "fs_data_q1 \"" + (top / "Quake").string() + "\"\n");
  const cl::DataFolders f = cl::open_folders("", prefs, {});
  cl::BaseGame base;
  base.game = "q1";
  cl::settle_installs(base, f, {});
  CHECK(fs::path(base.dir("q1")) == top / "Quake");
  CHECK(cl::take_in_basedir(&base, f, false).empty());
  CHECK(fs::path(base.dir("q1")) == top / "Quake" && !fs::exists(top / "prefs/data/q1"));
  std::string why;
  CHECK(fs::path(cl::chosen_install(f, "q1", &why)) == top / "Quake");
  CHECK(cl::chosen_install(f, "q2", &why).empty() && why.empty());  // none chosen for it
  // A game pointed at elsewhere is copied into its own folder, where the packs are the same.
  put(top / "cd/ID1/PAK0.PAK", std::string(pak.begin(), pak.end()));
  std::string basedir, said;
  CHECK_MSG(cl::take_in((top / "cd").string(), f, &basedir, &said, &error), error);
  CHECK(fs::path(basedir) == top / "Quake" && !fs::exists(top / "prefs/data/q1"));
  ge::test::clear_dir(top);
}
#endif

TEST(a_change_asked_for_names_the_folders_or_says_why_not) {
  const fs::path top = fresh("ge_data_folders_change");
  const cl::DataFolders f = cl::open_folders("", (top / "prefs").string(), {});
  fs::create_directories(top / "Quake");
  ge::console::Console con;
  cl::add_data_settings(con, f, "q1");
  const auto change = [&](std::string_view name, const std::string& to, std::string_view game) {
    cl::show_folders(con, f, game);
    con.cvars().set(std::string(name), to, ge::console::Source::local);
    return cl::folder_change(con, f, game, "");
  };
  CHECK(!cl::folder_change(con, f, "q1", "").asked);
  cl::FolderChange ch = change("fs_data_game", (top / "Quake/").string(), "q1");
  CHECK(ch.asked && ch.own && ch.game == "q1" && fs::path(ch.to) == top / "Quake");
  CHECK(fs::path(ch.from) == top / "prefs/data/q1");
  ch = change("fs_homedir", (top / "New").string(), "q1");  // the setting's older name
  CHECK(ch.asked && ch.game.empty() && fs::path(ch.to) == top / "New" && !fs::exists(top / "New"));
  CHECK(!change("fs_data", (top / "no/such").string(), "q1").error.empty());
  CHECK(!change("fs_data", (top / "prefs/data/q1").string(), "q1").error.empty());  // inside it
  CHECK(!change("fs_data_game", (top / "Quake").string(), "se").error.empty());     // no game
  put(top / "file", "x");
  CHECK(!change("fs_data", (top / "file").string(), "q1").error.empty());
  // Saved only by what the player types.
  bool saved = false;
  con.add_command("cfg_save", "cfg_save", [](ge::console::Console&, const ge::console::Args&) {});
  cl::watch_saves(con, &saved);
  con.execute("cfg_save mine");
  CHECK(!saved);
  con.execute("cfg_save");
  CHECK(saved);
  ge::test::clear_dir(top);
}

TEST(a_move_writes_over_nothing_and_removes_only_what_arrived) {
  const fs::path top = fresh("ge_data_move");
  const fs::path from = top / "old", to = top / "Quake";
  const std::string pack(3 << 20, 'p');
  put(from / "id1/pak0.pak", pack);
  put(from / "id1/pak1.pak", "ours");
  put(from / "id1/settings/config.cfg", "name one");
  put(from / "ctf/maps/a.bsp", "map");
  put(from / "big.dem", pack + "d");
  put(to / "ID1/PAK0.PAK", pack);       // the install's own: the same
  put(to / "ID1/pak1.pak", "another");  // and one that differs
  put(to / "README", "theirs");
  CHECK(cl::folder_size(from.string()).files == 5);
  cl::MoveState m;
  m.from = from.string();
  m.to = to.string();
  std::string error;
  double share = 0;
  bool forward = true;
  CHECK_MSG(cl::move_copy(m, &error,
                          [&](double s) {
                            forward = forward && s >= share;
                            share = s;
                          }),
            error);
  CHECK(forward && share == 1);
  CHECK((m.left == std::vector<std::string>{"id1/pak1.pak"}) && m.files.size() == 4);
  CHECK(cl::folder_size(from.string()).files == 5);  // the old folder is whole until the end
  CHECK(get(to / "ID1/pak1.pak") == "another" && get(to / "README") == "theirs");
  CHECK(!fs::exists(to / "id1") || fs::equivalent(to / "id1", to / "ID1"));  // no second copy
  CHECK(get(to / "ID1/settings/config.cfg") == "name one" && get(to / "ctf/maps/a.bsp") == "map");
  // Written since: brought over; the copy of it was ours to replace.
  put(from / "id1/settings/config.cfg", "name two");
  put(from / "new.dem", "new");
  CHECK_MSG(cl::move_again(m, &error), error);
  CHECK(get(to / "ID1/settings/config.cfg") == "name two" && get(to / "new.dem") == "new");
  put(from / "late.dem", "late");  // never seen by the move
  cl::move_remove(m);
  CHECK(m.removed == 5 && get(from / "id1/pak1.pak") == "ours" && get(from / "late.dem") == "late");
  CHECK(!fs::exists(from / "ctf") && !fs::exists(from / "id1/pak0.pak"));
  CHECK(get(to / "big.dem") == pack + "d");
  const std::vector<std::string> words = cl::move_words(m);
  CHECK(words.size() == 3 && words[2] == "  id1/pak1.pak");
  ge::test::clear_dir(top);
}

TEST(a_move_stopped_halfway_leaves_the_old_folder_whole_and_is_taken_up_again) {
  const fs::path top = fresh("ge_data_move_stop");
  const fs::path from = top / "old", to = top / "new";
  for (int i = 0; i < 6; i++) put(from / ("f" + std::to_string(i)), "file " + std::to_string(i));
  cl::MoveState m;
  m.from = from.string();
  m.to = to.string();
  std::string error;
  std::atomic<bool> stop{false};
  CHECK(!cl::move_copy(m, &error, [&stop](double s) { stop = s > 0.4; }, &stop));
  CHECK(error.empty() && cl::folder_size(from.string()).files == 6);
  const size_t there = cl::folder_size(to.string()).files;
  CHECK(there > 0 && there < 6);
  cl::MoveState next;
  next.from = m.from;
  next.to = m.to;
  CHECK(cl::move_copy(next, &error) && next.files.size() == 6 && next.left.empty());
  cl::move_remove(next);
  CHECK(!fs::exists(from) && cl::folder_size(to.string()).files == 6);
  ge::test::clear_dir(top);
}

TEST(the_question_is_a_page_in_the_games_look_answered_once) {
  const cl::FolderChange ch{.asked = true,
                            .game = "q1",
                            .from = "/home/someone/a/very/long/way/to/the/library/data/q1",
                            .to = "/games/Quake",
                            .own = true};
  const sm::Question q = cl::move_question(ch, {.files = 3, .bytes = 1500000});
  CHECK(q.lines.size() == 6 && q.lines[2] == "3 files, 1.5 MB" && q.back == "cancel");
  for (const std::string& line : q.lines) CHECK_MSG(line.size() <= 26, line);
  ge::console::Console con;
  sm::GameMenu menu;
  menu.add_cvars(con);
  sm::Host host{.console = &con};
  menu.ask(host, q);
  CHECK(menu.open() && menu.asking() && menu.take_answer().empty());
  menu.hide();  // left without one
  CHECK(!menu.asking() && menu.take_answer() == "cancel" && menu.take_answer().empty());
  for (const std::string answer : {"yes", "no"}) {
    menu.ask(host, q);
    ge::ui::MenuInput in;
    menu.main().focus(answer);
    in.accept = true;
    menu.update(in, false, host, 0.016);
    CHECK_MSG(menu.take_answer() == answer && !menu.open(), answer);
  }
}

TEST(a_question_in_the_quit_box_is_told_anew_and_answered_by_letters) {
  ge::console::Console con;
  sm::GameMenu menu;
  menu.add_cvars(con);
  sm::Host host{.console = &con};
  const sm::Question q{.title = "Fetch it?",
                       .lines = {"one line", "another"},
                       .answers = {{"yes", "Yes"}, {"no", "No"}},
                       .back = "no",
                       .box = true,
                       .more = "yes"};
  const auto type = [&](char letter) {
    ge::ui::MenuInput in;
    in.letter = letter;
    menu.update(in, false, host, 0.016);
  };
  menu.ask(host, q);
  CHECK(menu.main().top().id == sm::kQuestionBox);
  menu.tell_question({"45%", "another"});
  CHECK(menu.main().top().items[0].text == "45%");
  type('y');  // the next question follows: the menu stays up for it
  CHECK(menu.take_answer() == "yes" && menu.open() && !menu.asking());
  menu.ask(host, {.title = "Fetching",
                  .lines = {"0%"},
                  .answers = {{"no", "Cancel"}},
                  .back = "no",
                  .box = true,
                  .more = {}});
  type('y');  // no row says yes: nothing is answered
  CHECK(menu.asking() && menu.take_answer().empty());
  type('n');
  CHECK(menu.take_answer() == "no" && !menu.open());
}
