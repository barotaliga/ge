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

}  // namespace

TEST(the_settings_are_registered_and_bound) {
  ge::console::Console con;
  gu::RecordingsPage page;
  page.add_settings(con.cvars());
  CHECK(page.order_setting() == -2);
  CHECK(con.cvars().find("menu_demo_dir") != nullptr);
  con.execute("menu_demo_sort 3");
  CHECK(page.order_setting() == 3);
  con.execute("menu_demo_sort 9");
  CHECK(page.order_setting() == 3);
}

TEST(packs_stand_after_the_game_places_and_it_opens_on_the_first_that_opens) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  CHECK(page.place_names() == (std::vector<std::string>{"GAME", "PACKS", "MINE", "BARE", "GONE"}));
  CHECK(page.lit_place() == 0);
  CHECK(!page.in_packs());
  gu::RecordingsInput right;
  right.keys.right = true;
  page.input(right);
  CHECK(page.in_packs());
  CHECK(page.where() == "inside the game's own files");
  page.input(right);
  CHECK(page.lit_place() == 2);
  page.input(right);  // BARE
  page.input(right);  // GONE does not open: wraps to GAME
  CHECK(page.lit_place() == 0);
  gu::RecordingsInput left;
  left.keys.left = true;
  page.input(left);  // back over GONE to BARE
  CHECK(page.lit_place() == 3);
}

TEST(a_packed_recording_plays_from_the_games_files) {
  const Disk d;
  gu::RecordingsPage page;
  page.open(d.setup(true));
  gu::RecordingsInput right;
  right.keys.right = true;
  page.input(right);
  gu::RecordingsInput enter;
  enter.keys.accept = true;
  CHECK(page.input(enter) == gu::RecordingsResult::play);
  CHECK(page.chosen() == "pak0.pak/demos/demo1.mvd");
  CHECK(page.facts() == "from the game's own files");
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
