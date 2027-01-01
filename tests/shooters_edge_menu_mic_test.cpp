// The microphone's rows on the modern menu's audio page (menu/mic_page.hpp).
//
// ge:summary The audio page's microphone rows in every game: picked, heard, its words, its meter
// ge:keywords test mic-page mic-device mic-test hear-yourself audio-page mic_meter_place
// ge:skill ui audio
#include "shooters_edge/menu/mic_page.hpp"

#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "net/net_cvars.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace {

namespace sm = shooters_edge::menu;

struct Desk : ge::ui::MicDesk {
  std::vector<std::string> all{"Built-in", "Headset"};
  std::string chosen, wrong;
  bool on = false;
  const std::vector<std::string>& devices() override { return all; }
  std::string device() const override { return chosen; }
  void choose(const std::string& name) override { chosen = name; }
  bool testing() const override { return on; }
  void test(bool t) override { on = t; }
  ge::ui::MicMeter meter() const override { return {-20, -36, true}; }
  std::string words() const override { return wrong; }
};

}  // namespace

TEST(every_games_audio_page_picks_a_microphone_and_plays_it_back) {
  for (const sm::MenuTable* game : {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()}) {
    ge::console::Console con;
    ge::net::VoiceConfig voice;
    ge::net::VoiceCvars cvars{.config = &voice};
    Desk desk;
    sm::GameMenu menu;
    sm::Host host;
    menu.add_cvars(con);
    ge::net::add_voice_cvars(con.cvars(), cvars);
    host.console = &con;
    menu.set_microphone(&desk);
    host.table = &menu.set_table(*game);
    menu.show(host, "main");
    menu.show(host, "audio");
    const auto frame = [&](const ge::ui::MenuInput& in = {}) {
      menu.update(in, false, host, 0.02);
    };
    const auto row = [&](std::string_view id) { return menu.main().page("audio")->find(id); };
    frame();
    CHECK_MSG(row("mic_device") != nullptr && row("mic_test") != nullptr, "no microphone rows");
    if (row("mic_device") == nullptr || row("mic_test") == nullptr) continue;
    CHECK(row("mic_says") == nullptr);

    CHECK(menu.main().focus("mic_device"));
    frame({.right = true});
    CHECK(desk.chosen == "Built-in");
    CHECK(menu.main().focus("mic_test"));
    const std::string hint = row("mic_test")->hint;
    frame({.accept = true});
    CHECK(desk.on);
    desk.wrong = "Use headphones.";
    frame();
    CHECK(row("mic_test")->hint == desk.wrong && !hint.empty() && hint != desk.wrong);
    menu.hide();  // the menu put away: nobody hears himself in the game
    CHECK(!desk.on);
  }
}

TEST(the_meter_never_covers_its_rows_words) {
  const ge::ui::Rect wide = sm::mic_meter_place({100, 300, 1034, 24}, 1280, 720);
  CHECK(wide.w > 100 && wide.x > 900 && wide.right() <= 1134);
  const ge::ui::Rect tight = sm::mic_meter_place({500, 300, 200, 30}, 1280, 720);
  CHECK(tight.w > 100 && tight.x > 700 && tight.right() < 1280);
  CHECK(tight.y > 300 && tight.bottom() < 330);
}
