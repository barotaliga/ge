// The microphone's rows on an audio page (engine/ui/mic_rows.hpp) over an invented desk.
//
// ge:summary Test: the microphone rows list the devices, keep one pulled out, and end the test
// ge:keywords test mic-rows microphone-choice hear-yourself unplugged meter
// ge:skill ui audio testing
#include "ui/mic_rows.hpp"

#include "check.hpp"
#include "ui/draw.hpp"

using namespace ge::ui;

namespace {

struct Desk : MicDesk {
  std::vector<std::string> all{"Built-in", "Headset"};
  std::string chosen, wrong;
  bool on = false;
  const std::vector<std::string>& devices() override { return all; }
  std::string device() const override { return chosen; }
  void choose(const std::string& name) override { chosen = name; }
  bool testing() const override { return on; }
  void test(bool t) override { on = t; }
  MicMeter meter() const override { return {-20, -36, true}; }
  std::string words() const override { return wrong; }
};

struct Audio {
  Menu menu;
  Desk desk;
  MicRows rows{menu, desk};
  Audio() {
    menu.add_page("root");
    menu.add_page("audio", "AUDIO")
        .items.push_back(
            {.id = "voice_threshold", .text = "Sensitivity", .kind = ItemKind::slider});
    CHECK(rows.add("audio"));
    menu.open("audio");
  }
  const Item& row(std::string_view id) { return *menu.page("audio")->find(id); }
  void right(std::string_view id) {
    rows.refresh();
    menu.focus(id);
    rows.handle(menu.input({.right = true}));
    rows.refresh();
  }
};

}  // namespace

TEST(the_microphones_are_a_list_and_one_pulled_out_stays_chosen) {
  Audio a;
  CHECK(item_value(a.row("mic_device")) == "System Default");
  a.right("mic_device");
  a.right("mic_device");
  CHECK(a.desk.chosen == "Headset");
  a.desk.all.pop_back();
  a.rows.refresh();
  CHECK(item_value(a.row("mic_device")) == "Headset (not connected)");
  a.right("mic_device");  // past the last: the default
  CHECK(a.desk.chosen.empty());
}

TEST(the_test_is_heard_only_on_its_page) {
  Audio a;
  a.right("mic_test");
  CHECK(a.desk.on);
  a.desk.wrong = "Use headphones.";
  a.rows.refresh();
  CHECK(a.row("mic_says").text == "Use headphones.");
  DrawList dl;
  dl.begin(200, 40);
  a.row("voice_threshold").paints(dl, {0, 0, 200, 16}, 1);
  CHECK(dl.size() > 0);
  a.rows.handle(a.menu.input({.back = true}));
  CHECK(!a.desk.on);
}
