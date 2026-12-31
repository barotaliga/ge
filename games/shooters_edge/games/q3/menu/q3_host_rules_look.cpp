// GAME SERVER's rules step in Quake III Arena's own layout (q3_look.hpp): the bots' skill and the
// places down the left (the player's first, then each place's kind, name and side), the picked
// map's picture top right in its glowing frame with its name and game type under it, the rules'
// rows under that, BACK and FIGHT along the bottom.
//
// ge:summary Quake III Arena's GAME SERVER rules step laid out and drawn as the game's own
// ge:keywords q3-menu game-server host skirmish server-options bot-slots bot-skill map-picture
// ge:keywords fight layout draw
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/menu/q3_look.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 640;
constexpr float kSmallW = 8, kSmallH = 16;
constexpr float kButtonW = 128, kButtonH = 64, kButtonsY = 480 - kButtonH;
// The picked map's picture, a quarter of the screen each way, its left edge where the screen's
// right half begins plus a fifth of the picture; the frame round it twice its width.
constexpr float kShotW = kScreenW / 4, kShotH = kShotW * 3 / 4, kShotTop = kShotH * 2 / 3;
constexpr ui::Rect kShot{kScreenW / 2 + kShotW / 5, kShotTop, kShotW, kShotH};
constexpr ui::Rect kShotFrame{kShot.x - 38, kShot.y - 40, 2 * kShotW, 2 * kShotW};
constexpr float kShotMiddle = kShot.x + kShot.w / 2, kUnder = 40;  // the black under it
// The left: the bots' skill, then the player's place and the others 20 apart, each its kind, its
// name and its side in columns.
constexpr float kLeft = 32, kNameX = 96, kSideX = 240, kSkillY = 80, kPlayerY = 112,
                kPlaceStep = 20;
constexpr float kSkillValueX = kLeft + 14 * kSmallW;
// The rules' rows: labels end left of the column, values start right of it; 18 apart from under
// the picture's words, closer when there are more, and what still does not fit under the places.
constexpr float kRulesX = 456, kRulesTop = 272, kRulesTopMany = 252, kRulesFloor = 412;
constexpr float kRulesStep = 18, kRulesStepLeast = 16;
constexpr float kMoreX = 152, kMoreTop = 360;
constexpr float kLamp = 16;
constexpr float kHintTop = 424, kHintRoom = kScreenW - 2 * kButtonW - 2 * kSmallW;

constexpr ui::Color kOrange = ui::hex(0xff6e00), kYellow = ui::hex(0xffff00);
constexpr ui::Color kGrey = ui::hex(0x808080), kWhite = ui::hex(0xffffff);
constexpr ui::Color kBlack = ui::hex(0x000000);

ui::Color pulsed(float alpha) { return {1, 1, 1, alpha}; }
ui::Color dim(ui::Color c, float alpha) { return {c.r, c.g, c.b, alpha}; }

float wide(std::string_view s) { return kSmallW * static_cast<float>(s.size()); }

std::string capitals(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

// Words in the game's own case: each word's first letter a capital ("Free For All").
std::string words_case(std::string_view s) {
  std::string out(s);
  bool first = true;
  for (char& c : out) {
    const auto u = static_cast<unsigned char>(c);
    c = static_cast<char>(first ? std::toupper(u) : std::tolower(u));
    first = c == ' ';
  }
  return out;
}

std::string picked(const ui::Item* it) {
  return it == nullptr || it->choices.empty()
             ? std::string()
             : it->choices[static_cast<size_t>(std::max(0, it->choice)) % it->choices.size()];
}

enum class Spot { none, back, fight, skill, place, rule };

struct Placed {
  Spot spot = Spot::none;
  float x = 0, y = 0;  // a rule: the column its label ends at and its value starts at
};

// Where each of the page's items stands (above).
std::vector<Placed> places(const ui::Page& page) {
  std::vector<Placed> out(page.items.size());
  std::vector<size_t> rules;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    if (it.kind == ui::ItemKind::back) {
      out[i] = {Spot::back, 0, kButtonsY};
    } else if (it.id == "start") {
      out[i] = {Spot::fight, kScreenW - kButtonW, kButtonsY};
    } else if (it.disabled || it.kind == ui::ItemKind::label) {
      continue;  // set aside for this match: not shown
    } else if (it.id == "botskill") {
      out[i] = {Spot::skill, kLeft, kSkillY};
    } else if (it.id.starts_with("slot")) {
      const int n = std::atoi(it.id.c_str() + 4);
      out[i] = {Spot::place, kLeft, kPlayerY + kPlaceStep * static_cast<float>(n)};
    } else {
      rules.push_back(i);
    }
  }
  const auto n = static_cast<float>(rules.size());
  const bool many = n * kRulesStep > kRulesFloor - kRulesTop;
  const float top = many ? kRulesTopMany : kRulesTop;
  const float step = many ? std::max(kRulesStepLeast, (kRulesFloor - top) / n) : kRulesStep;
  const auto fit = static_cast<size_t>((kRulesFloor - top) / step);
  for (size_t k = 0; k < rules.size(); ++k) {
    if (k < fit)
      out[rules[k]] = {Spot::rule, kRulesX, top + step * static_cast<float>(k)};
    else
      out[rules[k]] = {Spot::rule, kMoreX, kMoreTop + kRulesStep * static_cast<float>(k - fit)};
  }
  return out;
}

std::string value_of(const ui::Item& it) { return ui::item_value(it, "on", "off"); }

// A place's kind as the game writes it, and the bot in it.
std::pair<std::string, std::string> place_of(const ui::Item& it) {
  if (it.choice == 0) return {"Open", ""};
  if (it.choice == 1 || it.choices.empty()) return {"----", ""};
  return {"Bot", picked(&it)};
}

std::string side_of(const ui::Item& it) {
  if (it.text.starts_with("BLUE")) return "Blue";
  if (it.text.starts_with("RED")) return "Red";
  return "";
}

}  // namespace

void layout_q3_host_rules(const ui::Page& page, Q3Layout& l) {
  l.kind = Q3Layout::Kind::rows;
  l.host_rules = true;
  const auto at = [&l](float x, float y, float w, float h) {
    return ui::Rect{l.x + x * l.scale, l.y + y * l.scale, w * l.scale, h * l.scale};
  };
  const std::vector<Placed> placed = places(page);
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    const Placed& p = placed[i];
    switch (p.spot) {
      case Spot::none:
        break;
      case Spot::back:
        l.back = static_cast<int>(i);
        l.items[i] = at(p.x, p.y, kButtonW, kButtonH);
        break;
      case Spot::fight:
        l.items[i] = at(p.x, p.y, kButtonW, kButtonH);
        break;
      case Spot::skill:
        l.items[i] = at(p.x, p.y, kSkillValueX - p.x + wide(value_of(it)), kSmallH);
        break;
      case Spot::place:
        l.items[i] = at(p.x - 4, p.y, kSideX + 5 * kSmallW - p.x, kSmallH);
        break;
      case Spot::rule: {
        float right = p.x + kSmallW + wide(value_of(it));
        if (it.kind == ui::ItemKind::toggle) right += kLamp;
        const float left = p.x - kSmallW - wide(it.text);
        l.items[i] = at(left, p.y, right - left, kSmallH);
        break;
      }
    }
  }
}

void draw_q3_host_rules(const Q3Pen& pen, const ui::Page& page, const Q3MenuArt& art, float pulse,
                        bool blink) {
  const std::vector<Placed> placed = places(page);
  const int focus = page.focus;
  const auto focused = [&](size_t i) {
    return static_cast<int>(i) == focus && page.items[i].stop();
  };

  // The picked map: its picture in the glowing frame, its name and game type on black under it.
  const std::string map = picked(page.find("map"));
  const ui::Image* shot = map.empty() ? nullptr : art.shot(map);
  pen.picture(shot != nullptr ? shot : art.find("unknownmap"), kShot);
  pen.dl.rect(pen.at(kShot.x, kShot.y + kShot.h, kShot.w, kUnder), kBlack);
  pen.picture(art.find("maps_select"), kShotFrame, pulsed(0.75f + 0.25f * pulse));
  const std::string name = capitals(map).substr(0, 20);
  pen.small(art.small, name, kShotMiddle - wide(name) / 2, kShot.y + kShot.h + 4, kOrange);
  const std::string type = words_case(picked(page.find("g_gametype"))).substr(0, 20);
  pen.small(art.small, type, kShotMiddle - wide(type) / 2, kShot.y + kShot.h + 4 + kSmallH,
            kOrange);

  // The player's own place over the others, a team game's on the player's side.
  const Q3HostMapsShown& shown = q3_host_maps_shown();
  bool any_place = false;
  bool teams = false;
  for (const ui::Item& it : page.items)
    if (it.id.starts_with("slot") && !it.disabled) {
      any_place = true;
      teams = teams || !side_of(it).empty();
    }
  if (any_place) {
    pen.small(art.small, "Human", kLeft, kPlayerY, kOrange);
    pen.small(art.small, shown.player.substr(0, 16), kNameX, kPlayerY, kOrange);
    if (teams) pen.small(art.small, "Blue", kSideX, kPlayerY, kOrange);
  }

  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Item& it = page.items[i];
    const Placed& p = placed[i];
    const bool on = focused(i);
    const ui::Color ink = it.disabled ? kGrey : on ? kYellow : kOrange;
    switch (p.spot) {
      case Spot::none:
        break;
      case Spot::back:
      case Spot::fight: {
        const std::string base = p.spot == Spot::back ? "back" : "fight";
        const ui::Rect to{p.x, p.y, kButtonW, kButtonH};
        pen.picture(art.find(base + "_0"), to, it.disabled ? kGrey : kWhite);
        if (on && !it.disabled) pen.picture(art.find(base + "_1"), to, pulsed(pulse));
        break;
      }
      case Spot::skill:
        if (on)
          pen.dl.rect(pen.at(p.x, p.y, kSkillValueX - p.x + wide(value_of(it)), kSmallH),
                      dim(kOrange, 0.3f));
        // The label and its colon apart: the player-text check reads a word then a colon as a
        // prompt for an agent.
        pen.small(art.small, std::string("Bot Skill") + ':', p.x, p.y, ink);
        pen.small(art.small, words_case(value_of(it)), kSkillValueX, p.y, ink);
        break;
      case Spot::place: {
        const auto [kind, bot] = place_of(it);
        if (on)
          pen.dl.rect(pen.at(p.x - 4, p.y, kSideX + 5 * kSmallW - p.x, kSmallH),
                      dim(kOrange, 0.3f));
        pen.small(art.small, kind, p.x, p.y, ink);
        pen.small(art.small, bot.substr(0, 16), kNameX, p.y, ink);
        pen.small(art.small, side_of(it), kSideX, p.y, ink);
        break;
      }
      case Spot::rule: {
        const std::string value = value_of(it);
        const float left = p.x - kSmallW - wide(it.text);
        float vx = p.x + kSmallW;
        if (on) {
          float right = vx + wide(value) + (it.kind == ui::ItemKind::toggle ? kLamp : 0);
          pen.dl.rect(pen.at(left, p.y, right - left, kSmallH), dim(kOrange, 0.3f));
        }
        pen.small(art.small, it.text, left, p.y, ink);
        if (on && blink) pen.sign(art.small, 13, p.x - kSmallW / 2, p.y, ink);
        if (it.kind == ui::ItemKind::toggle)
          if (const ui::Image* lamp = art.find(it.on ? "switch_on" : "switch_off")) {
            pen.picture(lamp, {vx, p.y + 2, kLamp, kLamp});
            vx += kLamp;
          }
        pen.small(art.small, value, vx, p.y, ink);
        if (it.kind == ui::ItemKind::text && on && blink)
          pen.sign(art.small, '_', vx + wide(value), p.y, ink);
        break;
      }
    }
  }

  // The focused row's hint between BACK and FIGHT, on as many as three lines.
  if (focus < 0 || static_cast<size_t>(focus) >= page.items.size()) return;
  std::string_view hint = page.items[static_cast<size_t>(focus)].hint;
  const auto room = static_cast<size_t>(kHintRoom / kSmallW);
  for (float y = kHintTop; !hint.empty() && y + kSmallH <= 480; y += kSmallH) {
    size_t cut = hint.size();
    if (cut > room) {
      cut = hint.rfind(' ', room);
      if (cut == std::string_view::npos) cut = room;
    }
    const std::string_view line = hint.substr(0, cut);
    pen.small(art.small, line, kScreenW / 2 - wide(line) / 2, y, kWhite);
    hint.remove_prefix(cut < hint.size() && hint[cut] == ' ' ? cut + 1 : cut);
  }
}

}  // namespace shooters_edge::menu
