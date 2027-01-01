// engine/hub/controls.hpp and pick_window.hpp: the controls' script on the pages that have a
// control and on no other, a row another turns off, and the window to pick by pictures: whose
// pictures, drawn once on the worker, 202 until they are made, kept without loss.
//
// ge:summary Test: the hub's own controls linked where needed, dimmed rows, the picture picker
// ge:keywords test hub controls slider dropdown window pick-window setting_pictures off_by
// ge:skill net testing
#include "hub/controls.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/pick_window.hpp"
#include "hub/picture_buttons.hpp"
#include "hub/settings_page.hpp"
#include "lab/png.hpp"

using namespace ge::hub;

namespace {

bool has(const std::string& s, std::string_view part) { return s.find(part) != std::string::npos; }

// Two games, and pictures of the second alone.
HubSpec spec(int* drawn) {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.games = {"one", "two"};
  s.plays.resize(2);
  s.plays[0].id = "one", s.plays[0].name = "Game One";
  s.plays[1].id = "two", s.plays[1].name = "Game Two";
  HubSetting classic;
  classic.name = "classic", classic.label = "Classic look", classic.value = "0";
  classic.kind = HubSetting::Kind::toggle;
  HubSetting quality;
  quality.name = "quality", quality.label = "Quality", quality.value = "9";
  quality.off_by = "classic";
  HubSetting hud;
  hud.name = "hud", hud.label = "HUD", hud.kind = HubSetting::Kind::choice, hud.value = "a";
  hud.choices = {{"a", "Plain"}, {"b.2", "Modern"}, {"c", "Undrawn"}};
  hud.pictures = true;
  s.page_settings = {classic, quality, hud};
  s.setting_pictures.key = [](std::string_view, std::string_view game, std::string_view setting,
                              std::string_view value, int, int) {
    return game == "two" && setting == "hud" && value != "c" ? "k1" : "";
  };
  s.setting_pictures.draw = [drawn](std::string_view, std::string_view, std::string_view,
                                    std::string_view value, int w, int h, std::vector<uint8_t>& out,
                                    std::string&) {
    ++*drawn;
    out.assign(size_t(w) * size_t(h) * 4, value == "b.2" ? 200 : 10);
    return true;
  };
  return s;
}

struct Folder {
  std::filesystem::path path = std::filesystem::temp_directory_path() / "ge_hub_controls_test";
  Folder() { std::filesystem::remove_all(path); }
  ~Folder() { std::filesystem::remove_all(path); }
};

}  // namespace

TEST(only_a_page_with_a_control_links_the_script) {
  const std::string head = "<html><head></head><body>";
  CHECK(has(html(200, head + "<select name=\"x\"></select>", 0).body, controls_tag()));
  CHECK(has(html(200, head + "<input type=\"range\">", 0).body, controls_tag()));
  CHECK(!has(html(200, head + "<p>a list</p>", 0).body, "<script"));
  const Poller p;
  const Answer js = hub_answer(p, HubSpec{}, "/controls.js", 0);
  CHECK(js.code == 200 && js.type == "text/javascript" && js.body == controls_script());
  CHECK(has(hub_stylesheet(), controls_css()));
}

TEST(a_row_says_what_turns_it_off_and_a_picture_row_opens_its_window) {
  int drawn = 0;
  Answer a;
  CHECK(settings_answer(spec(&drawn), "/settings", a));
  CHECK(has(a.body, "data-offby=\"classic\""));
  CHECK(has(a.body, "Off while Classic look is on."));
  CHECK(has(a.body, "data-window=\"pick-hud\"") &&
        has(a.body, "<dialog class=\"window\" id=\"pick-hud\""));
  CHECK(has(a.body, "name=\"pick-hud\" value=\"b.2\""));
  CHECK(!has(a.body, "data-ask=\"/"));  // a hub that draws none shows the names
}

TEST(the_window_shows_the_game_the_visitor_came_from_or_the_first_that_has_pictures) {
  int drawn = 0;
  const Folder dir;
  const HubSpec s = spec(&drawn);
  StillsConfig c = pick_config(dir.path.string(), "", nullptr);
  c.thread = false;
  Stills picks(pick_hooks(s.setting_pictures), c);
  CHECK(pick_game(s, s.page_settings[2], "", &picks) == "two");
  CHECK(pick_game(s, s.page_settings[2], "one", &picks) == "two");  // none of that one's
  Answer page;
  Site site;
  site.picks = &picks;
  CHECK(settings_answer(s, "/settings?game=two", page, site));
  CHECK(has(page.body, "HUD in Game Two"));
  CHECK(has(page.body, "data-ask=\"/pick/two/hud/b.2.png\""));
  CHECK(!has(page.body, "/pick/two/hud/c.png"));

  Answer a;
  CHECK(pick_answer(&picks, "/pick/two/hud/b.2.png", a) && a.code == 202 && drawn == 0);
  CHECK(picks.make_waiting() == 1);
  CHECK(pick_answer(&picks, "/pick/two/hud/b.2.png", a) && a.code == 200 && a.type == "image/png");
  const auto picture = ge::lab::decode_png(std::vector<uint8_t>(a.body.begin(), a.body.end()));
  CHECK(picture && picture->width == kPickWidth && picture->height == kPickHeight);
  CHECK(!pick_answer(&picks, "/pick/two/hud/c.png", a));
  CHECK(!pick_answer(&picks, "/pick/one/hud/a.png", a));
  CHECK(!pick_answer(&picks, "/pick/two/../x.png", a) &&
        !pick_answer(nullptr, "/pick/a/b/c.png", a));

  Stills again(pick_hooks(s.setting_pictures), c);  // kept: another start draws nothing
  CHECK(pick_answer(&again, "/pick/two/hud/b.2.png", a) && a.code == 200 && drawn == 1);
}

TEST(a_picture_links_the_settings_of_its_own_game) {
  int drawn = 0;
  CHECK(has(picture_tools(spec(&drawn), "", false, "", "two"), "href=\"/settings?game=two\""));
  CHECK(has(picture_tools(spec(&drawn), ""), "href=\"/settings\""));
}
