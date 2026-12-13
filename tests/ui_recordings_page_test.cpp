// Tests the recordings page: its settings, the places with PACKS, where it opens, stepping places,
// a packed recording played, the check refusing and accepting, the scroll, the buttons of a look,
// and the engine's look drawn (title, chips, rows, an empty folder, the problems).
//
// ge:summary Tests the recordings page: settings, places, PACKS, check, scroll, buttons, the look
// ge:keywords test recordings-page demos-page places packs menu_demo_dir menu_demo_sort
// ge:skill ui vfs testing

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "temp_dir.hpp"
#include "ui/recordings_page.hpp"

namespace fs = std::filesystem;
namespace gu = ge::ui;
namespace vfs = ge::vfs;

namespace {

void file(const fs::path& p, size_t bytes) {
  std::ofstream(p, std::ios::binary) << std::string(bytes, 'x');
}

struct Disk {
  fs::path root = fs::temp_directory_path() / "ge_ui_recordings_page_test";
  Disk() {
    ge::test::clear_dir(root);
    fs::create_directories(root / "game" / "sub");
    fs::create_directories(root / "mine");
    fs::create_directories(root / "bare");
    file(root / "game" / "duel.mvd", 100);
    file(root / "game" / "final.mvd", 300);
    file(root / "game" / "notes.txt", 10);
    file(root / "mine" / "clip.mvd", 50);
  }
  gu::RecordingsSetup setup(bool packed) const {
    gu::RecordingsSetup s;
    s.extensions = {".mvd"};
    s.game_places = {{"GAME", (root / "game").string()}};
    s.player_places = {{"MINE", (root / "mine").string()},
                       {"BARE", (root / "bare").string()},
                       {"GONE", (root / "missing").string()}};
    if (packed) {
      vfs::FolderEntry e;
      e.name = "demo1.mvd";
      e.path = "pak0.pak/demos/demo1.mvd";
      e.bytes = 1234;
      s.packed = {e};
    }
    return s;
  }
};

bool said(const gu::DrawList& out, std::string_view words) {
  for (const gu::Cmd& c : out.cmds())
    if (c.kind == gu::CmdKind::text && c.text.text == words) return true;
  return false;
}

// One key, pressed alone for one frame.
gu::RecordingsResult tap(gu::RecordingsPage& page, bool vfs::BrowseInput::*key) {
  gu::RecordingsInput frame;
  frame.keys.*key = true;
  return page.input(frame);
}

}  // namespace

TEST(recordings_list_newest_first_until_told_otherwise) {
  gu::RecordingsPage page;
  ge::console::Console con;
  page.add_settings(con.cvars());
  CHECK(page.order_setting() == -2);
}

TEST(menu_demo_dir_is_a_console_setting) {
  gu::RecordingsPage page;
  ge::console::Console con;
  page.add_settings(con.cvars());
  con.execute("menu_demo_dir \"/tmp/kept\"");
  CHECK(page.folder_setting() == "/tmp/kept");
}

TEST(a_sort_past_largest_first_is_refused) {
  gu::RecordingsPage page;
  ge::console::Console con;
  page.add_settings(con.cvars());
  con.execute("menu_demo_sort -3");
  con.execute("menu_demo_sort -7");
  CHECK(page.order_setting() == -3);
}

TEST(the_chips_read_game_places_then_packs_then_the_players) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  const std::vector<std::string> want = {"GAME", "PACKS", "MINE", "BARE", "GONE"};
  CHECK(page.place_labels() == want);
}

TEST(without_packed_recordings_there_is_no_packs_chip) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(false));
  CHECK(page.place_labels().size() == 4);
  CHECK(page.place_labels()[1] == "MINE");
}

TEST(one_step_right_of_the_game_lands_in_packs) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  gu::RecordingsInput step;
  step.keys.right = true;
  CHECK(page.lit_place() == 0);
  page.input(step);
  CHECK(page.in_packs() && page.where() == "inside the game's own files");
}

TEST(a_place_that_will_not_open_is_stepped_over) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(false));  // GAME, MINE, BARE, GONE
  const int seen[] = {(tap(page, &vfs::BrowseInput::left), page.lit_place()),
                      (tap(page, &vfs::BrowseInput::right), page.lit_place())};
  CHECK(seen[0] == 2);  // left from GAME skips the missing GONE
  CHECK(seen[1] == 0);  // and right from BARE skips it on the way round
}

TEST(a_packed_recording_plays_from_the_games_files) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  tap(page, &vfs::BrowseInput::right);
  const gu::RecordingsResult got = tap(page, &vfs::BrowseInput::accept);
  CHECK(page.facts() == "from the game's own files");
  CHECK(page.chosen() == "pak0.pak/demos/demo1.mvd");
  CHECK(got == gu::RecordingsResult::play);
}

TEST(the_check_refuses_with_a_note_and_accepts_with_facts) {
  const Disk d;
  gu::RecordingsSetup s = d.setup(false);
  bool accept = false;
  s.check = [&](const std::string& path, std::string& words) {
    words = accept ? "duel on dm2" : "not a recording: " + fs::path(path).filename().string();
    return accept;
  };
  gu::RecordingsPage page;
  page.open(s);
  gu::RecordingsInput enter;
  enter.keys.accept = true;
  while (page.selection() && page.selection()->folder) {
    gu::RecordingsInput down;
    down.keys.down = true;
    page.input(down);
  }
  CHECK(page.input(enter) == gu::RecordingsResult::none);
  CHECK(page.note().starts_with("not a recording: "));
  accept = true;
  CHECK(page.input(enter) == gu::RecordingsResult::play);
  CHECK(page.facts() == "duel on dm2");
  CHECK(page.folder_setting() == (d.root / "game").string());
}

TEST(the_scroll_keeps_the_selection_in_view) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(false));
  CHECK(page.first_row(1) == page.selected());
  gu::RecordingsInput end;
  end.keys.end = true;
  page.input(end);
  const int last = static_cast<int>(page.rows().size()) - 1;
  CHECK(page.first_row(2) == last - 1);
  CHECK(page.first_row(100) == 0);
}

TEST(a_looks_button_presses_for_its_key) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  page.take_layout(
      {}, {{gu::LookPress::next_place, {0, 0, 10, 10}}, {gu::LookPress::leave, {20, 0, 10, 10}}},
      {});
  gu::RecordingsInput click;
  click.click = true;
  click.pointer = {5, 5};
  page.input(click);
  CHECK(page.in_packs());
  click.pointer = {25, 5};
  CHECK(page.input(click) == gu::RecordingsResult::leave);
}

TEST(the_look_draws_title_chips_rows_and_an_empty_folder) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  gu::DrawList out;
  out.begin(1280, 720);
  page.draw(out, gu::MenuStyle{});
  CHECK(said(out, "DEMOS"));
  CHECK(said(out, "PACKS"));
  CHECK(said(out, "sub/"));
  CHECK(said(out, "FOLDER"));
  CHECK(page.problems().empty());
  gu::RecordingsInput right;
  right.keys.right = true;
  page.input(right);
  page.input(right);
  page.input(right);  // BARE: empty
  gu::DrawList again;
  again.begin(1280, 720);
  page.draw(again, gu::MenuStyle{});
  CHECK(said(again, "NO DEMOS HERE"));
  gu::DrawList tiny;
  tiny.begin(320, 200);
  page.draw(tiny, gu::MenuStyle{});
  CHECK(!page.problems().empty());
}
