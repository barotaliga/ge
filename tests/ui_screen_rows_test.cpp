// The screen's rows on a video page (engine/ui/screen_rows.hpp) and the lists behind them
// (screen_modes.hpp), over an invented desk: what each display offers, a pick moved, and a choice
// asked about before it is kept.
//
// ge:summary Tests the lists of a display's modes and the rows that pick, try and keep one
// ge:keywords test screen-rows screen-modes resolution aspect-ratio refresh-rate keep go-back
// ge:skill ui testing
#include "ui/screen_rows.hpp"

#include "check.hpp"

using namespace ge::ui;

namespace {

ScreenFacts desk_monitor() {
  return {.name = "Desk",
          .own = {2560, 1440, 60},
          .modes = {{2560, 1440, 144},
                    {2560, 1440, 60},
                    {1920, 1080, 240},
                    {1920, 1080, 60},
                    {1920, 1200, 60},
                    {1280, 1024, 75},
                    {1024, 768, 60}}};
}
ScreenFacts laptop() {
  return {.name = "Laptop", .own = {1920, 1200, 60}, .modes = {{1920, 1200, 60}, {1280, 800, 60}}};
}

struct Desk : ScreenDesk {
  std::vector<ScreenFacts> all{desk_monitor()};
  ScreenChoice set{.mode = {1280, 720, 0}};
  ScreenChoice tried;
  double left = 0;
  int kept = 0, undone = 0;
  const std::vector<ScreenFacts>& screens() const override { return all; }
  int screen_under() const override { return 1; }
  ScreenChoice now() const override { return set; }
  void try_out(const ScreenChoice& c) override { tried = c, left = 15; }
  double trial_left() const override { return left; }
  void keep() override { set = tried, left = 0, kept++; }
  void go_back() override { left = 0, undone++; }
};

struct Video {
  Menu menu;
  Desk desk;
  ScreenRows rows{menu, desk};
  Video() {
    menu.add_page("root");
    menu.add_page("video", "VIDEO");
    rows.add("video");
    menu.open("video");
  }
  const Item& row(std::string_view id) { return *menu.page("video")->find(id); }
  void press(std::string_view id, const MenuInput& in) {
    rows.refresh();
    if (!id.empty()) menu.focus(id);
    rows.handle(menu.input(in));
    rows.refresh();
  }
  void right(std::string_view id) { press(id, {.right = true}); }
  void enter(std::string_view id) { press(id, {.accept = true}); }
  std::string shown(std::string_view id) { return item_value(row(id)); }
};

}  // namespace

TEST(a_size_has_the_aspect_ratio_it_is_sold_as) {
  const struct {
    int w, h;
    const char* name;
  } sizes[] = {{1366, 768, "16:9"},   {1360, 768, "16:9"},  {3840, 2160, "16:9"},
               {2560, 1600, "16:10"}, {1280, 1024, "5:4"},  {1152, 864, "4:3"},
               {3440, 1440, "21:9"},  {2560, 1080, "21:9"}, {3840, 1600, "21:9"},
               {5120, 1440, "32:9"},  {2256, 1504, "3:2"},  {1080, 1920, "Portrait"},
               {1728, 1117, "Other"}, {0, 0, "Other"}};
  for (const auto& s : sizes) CHECK_MSG(aspect_of(s.w, s.h) == s.name, s.name);
}

TEST(a_mode_is_read_as_it_is_written) {
  ScreenMode m;
  CHECK(mode_of("1920x1080@144", m) && m == (ScreenMode{1920, 1080, 144}));
  CHECK(mode_text(m) == "1920x1080@144");
  CHECK(mode_of("640x480", m) && m.hz == 0 && mode_text(m) == "640x480");
  for (const char* bad : {"", "x480", "640x", "640", "640x480@", "640x480@60:32", "0x0", "-1x2"})
    CHECK_MSG(!mode_of(bad, m), bad);
}

TEST(the_lists_hold_what_the_display_can_do_and_no_more) {
  const auto modes = offered(desk_monitor(), ScreenCover::full, {});
  CHECK(aspects_in(modes) == (std::vector<std::string_view>{"5:4", "4:3", "16:10", "16:9"}));
  CHECK(sizes_in(modes, "16:9") == (std::vector<ScreenMode>{{2560, 1440, 0}, {1920, 1080, 0}}));
  CHECK(rates_in(modes, 2560, 1440) == (std::vector<int>{144, 60}));
  // A mode typed by hand stays in the list; a window is no larger than the desktop.
  CHECK(rates_in(offered(desk_monitor(), ScreenCover::full, {2560, 1440, 100}), 2560, 1440) ==
        (std::vector<int>{144, 100, 60}));
  for (const ScreenMode& m : offered(laptop(), ScreenCover::window, {}))
    CHECK(m.width <= 1920 && m.height <= 1200 && m.hz == 0);
  ScreenFacts dense = laptop();  // two pixels a point: a window counts points
  dense.desk_width = 960, dense.desk_height = 600;
  for (const ScreenMode& m : offered(dense, ScreenCover::window, {})) CHECK(m.width <= 960);
}

TEST(a_pick_moves_to_the_nearest_the_display_has) {
  Video v;
  CHECK(v.shown(ScreenRows::kCover) == "Window");
  CHECK(v.row(ScreenRows::kRate).disabled && v.row(ScreenRows::kApply).disabled);
  CHECK(v.menu.page("video")->find(ScreenRows::kDisplay) == nullptr);  // one display: no question
  v.right(ScreenRows::kCover);
  CHECK(v.shown(ScreenRows::kCover) == "Borderless" && v.shown(ScreenRows::kSize) == "2560 x 1440");
  CHECK(v.row(ScreenRows::kSize).disabled);  // the display's own mode, whatever it is
  v.right(ScreenRows::kCover);
  CHECK(v.rows.picked().mode == (ScreenMode{2560, 1440, 60}));
  v.right(ScreenRows::kRate);  // 60, and round to the fastest
  CHECK(v.shown(ScreenRows::kRate) == "144 Hz");
  v.right(ScreenRows::kSize);
  CHECK(v.rows.picked().mode ==
        (ScreenMode{1920, 1080, 240}));  // 144 is not there: the next faster
  v.right(ScreenRows::kAspect);          // round to 5:4
  CHECK(v.rows.picked().mode == (ScreenMode{1280, 1024, 75}));
  CHECK(v.row(ScreenRows::kSize).choices.size() == 1);
  CHECK(!v.row(ScreenRows::kApply).disabled && v.desk.left == 0);  // nothing shown yet
}

TEST(a_choice_is_asked_about_and_goes_back_by_itself) {
  Video v;
  v.right(ScreenRows::kCover);
  v.enter(ScreenRows::kApply);
  CHECK(v.desk.tried.cover == ScreenCover::borderless);
  CHECK(v.menu.top().id == ScreenRows::kKeepPage);
  CHECK(v.menu.top().items[0].text == "Going back in 15");
  v.desk.left = 0.4;
  v.rows.refresh();
  CHECK(v.menu.top().items[0].text == "Going back in 1");
  v.desk.left = 0;  // nobody answered
  v.rows.refresh();
  CHECK(v.menu.top().id == "video" && v.desk.kept == 0);
  CHECK(v.shown(ScreenRows::kCover) == "Window" && v.row(ScreenRows::kApply).disabled);

  v.right(ScreenRows::kCover);
  v.enter(ScreenRows::kApply);
  v.enter("");  // a second press at once: going back is what has the focus
  CHECK(v.desk.undone == 1 && v.menu.top().id == "video");
  v.right(ScreenRows::kCover);
  v.enter(ScreenRows::kApply);
  v.press("", {.back = true});
  CHECK(v.desk.undone == 2 && v.desk.kept == 0 && v.menu.top().id == "video");

  v.right(ScreenRows::kCover);
  v.enter(ScreenRows::kApply);
  v.press("", {.up = true});
  v.enter("");
  CHECK(v.desk.kept == 1 && v.desk.undone == 2 && v.menu.top().id == "video");
  CHECK(v.shown(ScreenRows::kCover) == "Borderless");
}

TEST(a_second_display_has_a_row_and_lists_its_own_modes) {
  Video v;
  v.desk.set = {ScreenCover::full, 0, {2560, 1440, 144}};
  v.menu.focus(ScreenRows::kSize);
  v.desk.all.push_back(laptop());
  v.rows.refresh();
  CHECK(v.menu.focused()->id == ScreenRows::kSize);  // the focus stays on its row
  CHECK(v.shown(ScreenRows::kDisplay) == "1 Desk");
  for (const auto id : {ScreenRows::kCover, ScreenRows::kDisplay, ScreenRows::kAspect,
                        ScreenRows::kSize, ScreenRows::kRate})
    CHECK_MSG(v.row(id).words.find("vid_") != std::string::npos,
              std::string(id));  // the menu's search
  v.right(ScreenRows::kDisplay);
  CHECK(v.shown(ScreenRows::kDisplay) == "2 Laptop");
  CHECK(v.rows.picked() == (ScreenChoice{ScreenCover::full, 2, {1920, 1200, 60}}));
  v.desk.all.pop_back();  // pulled out while its modes are up
  v.rows.refresh();
  CHECK(v.menu.page("video")->find(ScreenRows::kDisplay) == nullptr);
  CHECK(v.rows.picked().display == 0);
  CHECK(lists_mode(v.desk.all[0], v.rows.picked().mode));
}
