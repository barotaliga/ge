// engine/hub/settings_page.hpp: the Settings page made of the game's own rows, absent for a game
// that names none; the script that hands the config to a game in the page; the play buttons, each
// shown only when the game gives its line and bots only in the visitor's own match.
//
// ge:summary Test: the hub's Settings page, the config handed to the game, the play buttons
// ge:keywords test hub settings-page config play-buttons add-bot ready break
// ge:skill net testing
#include "hub/settings_page.hpp"

#include <string>

#include "check.hpp"
#include "hub/page_config.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"

using namespace ge::hub;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  HubSetting sens;
  sens.name = "sensitivity", sens.label = "Mouse <speed>", sens.value = "3";
  sens.min = 0.5, sens.max = 20, sens.step = 0.1;
  HubSetting invert;
  invert.name = "m_pitch", invert.label = "Invert mouse", invert.kind = HubSetting::Kind::toggle;
  invert.value = invert.off = "0.022", invert.on = "-0.022";
  HubSetting hud;
  hud.name = "hud", hud.label = "HUD", hud.kind = HubSetting::Kind::choice, hud.value = "a";
  hud.choices = {{"a", "Classic"}, {"b", "Modern"}};
  s.page_settings = {sens, invert, hud};
  return s;
}

}  // namespace

TEST(the_settings_page_has_a_row_for_each_setting_the_game_names) {
  Answer a;
  CHECK(settings_answer(spec(), "/settings/?x=1", a) && a.code == 200);
  CHECK(has(a.body, "Mouse &lt;speed&gt;"));
  CHECK(has(a.body, "type=\"range\" data-name=\"sensitivity\" data-def=\"3\""));
  CHECK(has(a.body, "min=\"0.5\" max=\"20\" step=\"0.1\""));
  CHECK(has(a.body, "data-off=\"0.022\" data-on=\"-0.022\""));
  CHECK(has(a.body, "<option value=\"b\">Modern</option>"));
  CHECK(has(a.body, "data-file=\"test_game.cfg\"") && has(a.body, "id=\"up\""));
  CHECK(has(nav(spec(), "Settings"), "href=\"/settings\" class=\"on\""));
  CHECK(!settings_answer(spec(), "/settingsx", a));
}

TEST(a_game_that_names_no_settings_has_no_settings_page) {
  HubSpec s;
  Answer a;
  CHECK(!settings_answer(s, "/settings", a));
  CHECK(!has(nav(s, ""), "/settings"));
  CHECK(play_buttons(s, true).empty());
}

TEST(the_play_buttons_send_the_games_own_lines) {
  HubSpec s;
  s.page_add_bot = "bot add";
  s.page_ready = "ready", s.page_break = "break";
  const std::string own = play_buttons(s, true), join = play_buttons(s, false);
  CHECK(has(own, "id=\"add-bot\"") && has(own, "data-send=\"bot add\""));
  CHECK(has(own, "data-send=\"ready\" data-back=\"break\""));
  CHECK(!has(join, "id=\"add-bot\"") && has(join, "id=\"ready\""));  // another's server: no bots
  CHECK(has(page_settings_script(s), "Module.geConfig=gePrefs.read()"));
}

TEST(a_row_can_take_a_pasted_line_and_can_move_another) {
  HubSpec s = spec();
  HubSetting code;
  code.name = "look_code", code.label = "Look code", code.kind = HubSetting::Kind::text;
  HubSetting classic;
  classic.name = "classic", classic.label = "Classic", classic.kind = HubSetting::Kind::toggle;
  classic.value = "0";
  classic.along = {{.when = "1", .name = "quality", .value = "0", .was = ""},
                   {.when = "0", .name = "quality", .value = "9", .was = "0"}};
  HubSetting quality;
  quality.name = "quality", quality.label = "Quality </script>", quality.value = "9";
  quality.along = {{.when = "0", .other = true, .name = "classic", .value = "0", .was = ""}};
  s.page_settings.insert(s.page_settings.end(), {code, classic, quality});
  Answer a;
  CHECK(settings_answer(s, "/settings", a));
  CHECK(has(a.body, "<input type=\"text\" data-name=\"look_code\" data-def=\"\""));
  const std::string script = config_script(s);
  CHECK(has(a.body, script) && has(page_settings_script(s), script));
  CHECK(has(script, "\"name\":\"look_code\",\"def\":\"\",\"text\":true"));
  CHECK(has(script,
            "{\"when\":\"0\",\"other\":false,\"name\":\"quality\",\"value\":\"9\",\"was\":\"0\"}"));
  CHECK(has(script,
            "{\"when\":\"0\",\"other\":true,\"name\":\"classic\",\"value\":\"0\",\"was\":\"\"}"));
}
