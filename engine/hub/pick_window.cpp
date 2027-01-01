// A setting's choices picked by their pictures, defined (pick_window.hpp).
//
// ge:summary The pick window's cards, whose pictures they are, the pictures' store and route
// ge:keywords hub pick-window cards pick_game pick_answer setting_pictures
// ge:skill net
// ge:test tests/hub_controls_test.cpp
#include "hub/pick_window.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "hub/controls.hpp"
#include "hub/pages.hpp"

namespace ge::hub {
namespace {

// A picture's name in the store: a setting's name holds no point, a value may.
std::string picture_name(std::string_view setting, std::string_view value) {
  return std::string(setting) + "." + std::string(value);
}

std::pair<std::string_view, std::string_view> split(std::string_view name) {
  const size_t at = std::min(name.find('.'), name.size());
  return {name.substr(0, at), name.substr(std::min(at + 1, name.size()))};
}

}  // namespace

HubStills pick_hooks(const HubSettingPictures& pictures) {
  HubStills h;
  if (!pictures.key || !pictures.draw) return h;
  h.key = [key = pictures.key](std::string_view content, std::string_view game,
                               std::string_view name, int w, int ht) {
    const auto [setting, value] = split(name);
    return key(content, game, setting, value, w, ht);
  };
  h.render = [draw = pictures.draw](std::string_view content, std::string_view game,
                                    std::string_view name, int w, int ht, CardPicture& out,
                                    std::string& error) {
    const auto [setting, value] = split(name);
    out.width = w;
    out.height = ht;
    return draw(content, game, setting, value, w, ht, out.rgba, error);
  };
  return h;
}

StillsConfig pick_config(const std::string& cache, const std::string& content,
                         std::shared_ptr<std::mutex> turn) {
  StillsConfig c;
  c.cache = cache;
  c.content = content;
  c.width = kPickWidth;
  c.height = kPickHeight;
  c.png = true;  // a crosshair is a few pixels: JPEG would smear it
  c.turn = std::move(turn);
  return c;
}

std::string pick_game(const HubSpec& spec, const HubSetting& setting, std::string_view asked,
                      const Stills* picks) {
  if (picks == nullptr) return "";
  std::vector<std::string> games = setting.games.empty() ? spec.games : setting.games;
  if (games.empty()) games.push_back(spec.id);
  const auto first = std::find(games.begin(), games.end(), asked);
  if (first != games.end()) std::rotate(games.begin(), first, first + 1);
  for (const std::string& g : games)
    for (const auto& [value, label] : setting.choices)
      if (picks->holds(g, picture_name(setting.name, value))) return g;
  return "";
}

std::string pick_window_id(const HubSetting& setting) { return "pick-" + setting.name; }

std::string pick_window(const HubSpec& spec, const HubSetting& setting, std::string_view asked,
                        const Stills* picks) {
  if (setting.kind != HubSetting::Kind::choice || !setting.pictures) return "";
  const std::string game = pick_game(spec, setting, asked, picks);
  std::string title = setting.label;
  for (const HubGame& g : spec.plays)
    if (g.id == game) title += " in " + g.name;
  std::string h = "<div class=\"choices\">";
  for (const auto& [value, label] : setting.choices) {
    const bool drawn = !game.empty() && picks->holds(game, picture_name(setting.name, value));
    h += std::string("<label class=\"choice") + (drawn ? "" : " none") +
         "\"><input type=\"radio\" name=\"" + pick_window_id(setting) + "\" value=\"" +
         html_escape(value) + "\">";
    if (drawn)
      h += "<span class=\"look\"><img alt=\"\" data-ask=\"/pick/" + game + "/" + setting.name +
           "/" + html_escape(value) + ".png\"></span>";
    h += "<b>" + html_escape(label) + "</b></label>";
  }
  return window_html(pick_window_id(setting), title, h + "</div>");
}

std::string_view pick_script() {
  return R"js(<script>[].forEach.call(document.querySelectorAll("img[data-ask]"),function(i){
var u=i.dataset.ask;(function ask(){fetch(u).then(function(r){if(r.status==200)i.src=u;
else if(r.status==202)setTimeout(ask,1500);else i.closest(".choice").classList.add("none");})
.catch(function(){setTimeout(ask,5000);});})();});</script>)js";
}

bool pick_answer(const Stills* picks, std::string_view path, Answer& out) {
  constexpr std::string_view kPick = "/pick/", kPng = ".png";
  if (picks == nullptr || !path.starts_with(kPick) || !path.ends_with(kPng)) return false;
  path.remove_prefix(kPick.size());
  path.remove_suffix(std::min(kPng.size(), path.size()));
  const size_t a = path.find('/');
  const size_t b = a == path.npos ? path.npos : path.find('/', a + 1);
  if (b == path.npos) return false;
  const std::string_view game = path.substr(0, a);
  const std::string name = picture_name(path.substr(a + 1, b - a - 1), path.substr(b + 1));
  const StillState state = picks->ask(game, name);
  if (state == StillState::lacking) return false;
  out = Answer{};
  out.type = "image/png";
  if (state == StillState::waiting) {
    out.code = 202;
    return true;
  }
  const std::vector<uint8_t> file = picks->still_file(game, name);
  out.body.assign(file.begin(), file.end());
  out.max_age_s = 600;
  return true;
}

}  // namespace ge::hub
