// Quake III Arena's menu look, drawn (q3_look.hpp): a laid-out page painted on the 640 x 480
// screen: the banner, the frames, the rows in the game's letters with their glow and pulse, the
// sliders, the bots' heads and the hint.
//
// ge:summary Quake III Arena's menu look: a laid-out page drawn (banner, frames, rows, sliders,
// ge:summary heads)
// ge:keywords q3-menu draw-page glow pulse slider hint bot-heads
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include "shooters_edge/games/q3/menu/q3_look.hpp"

#include "core/parallel.hpp"

#include "shooters_edge/games/q3/menu/q3_look_internal.hpp"

namespace shooters_edge::menu {

using namespace detail::q3_look;

namespace detail::q3_look {

// One of SELECT BOT's rows: a bot's head with its name under it (red when it already has a
// place), the ring of the focused head and the mark of the picked one; the arrows' halves; ACCEPT.
void draw_bot_row(const Q3Pen& pen, const Q3MenuArt& art, const Q3BotsShown& shown,
                  const HeadGrid& g, const ui::Item& it, bool focus, float pulse) {
  const ui::Color lit = shade(kWhite, 1, pulse);
  if (it.id == "prev" || it.id == "next") {
    const bool prev = it.id == "prev";
    if (prev) pen.picture(art.find("gs_arrows_0"), g.arrows, it.disabled ? kGrey : kWhite);
    if (focus && !it.disabled)
      pen.picture(art.find(prev ? "gs_arrows_l" : "gs_arrows_r"), g.arrows, lit);
    return;
  }
  if (it.id == "accept") {
    pen.picture(art.find("accept_0"), kBotAccept, it.disabled ? kGrey : kWhite);
    if (focus && !it.disabled) pen.picture(art.find("accept_1"), kBotAccept, lit);
    return;
  }
  const size_t k = static_cast<size_t>(std::max(0, std::atoi(it.id.c_str() + 4) - 1));
  const size_t column = k % kBotColumns, line = k / kBotColumns;
  const float x = g.left + g.step * static_cast<float>(column);
  const float y = g.top + g.line * static_cast<float>(line);
  const ui::Rect head{x, y, kBotHead, kBotHead};
  const std::string& name = it.text;
  if (const ui::Image* pic = k < shown.heads.size() ? art.loose(shown.heads[k].first) : nullptr) {
    pen.picture(pic, head);
  } else {
    pen.dl.rect(pen.at(x, y, kBotHead, kBotHead), kBlack);
    pen.small(art.small, "?", x + (kBotHead - kSmallW) / 2, y + (kBotHead - kSmallH) / 2, kOrange);
  }
  if (name == shown.picked) pen.picture(art.find("opponents_selected"), head);
  if (focus)
    pen.picture(art.find("opponents_select"),
                {x - kBotRing, y - kBotRing, kBotHead + 2 * kBotRing, kBotHead + 2 * kBotRing},
                lit);
  if (!shown.names) return;
  const bool seated =
      std::find(shown.seated.begin(), shown.seated.end(), name) != shown.seated.end();
  const std::string_view words = std::string_view(name).substr(0, 15);
  pen.small(art.small, words, x + (kBotHead - small_width(words)) / 2, y + kBotHead,
            seated ? kRed : kOrange);
}

}  // namespace detail::q3_look

void draw_q3(ui::DrawList& list, const ui::Menu& menu, const Q3MenuArt& art, const Q3Layout& layout,
             const OwnLookFrame& frame) {
  using Kind = Q3Layout::Kind;
  const Q3Pen pen{list, layout};
  const ui::Page& page = menu.top();
  const float pulse =
      0.5f + 0.5f * static_cast<float>(ge::core::libm::sin(frame.t * 1000.0 / 75.0));
  const bool blink = static_cast<int>(frame.t * 1000.0 / 200.0) % 2 == 0;

  // What lies behind: the arena itself under its own page, those its rows open and a question
  // asked in it; else black, the emblem on the root.
  const bool floats =
      frame.in_level && (layout.confirm || page.id == "team" || page.id == "addbots" ||
                         page.id == "removebots" || page.id == "orders");
  if (layout.kind != Kind::arena && !floats)
    list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)}, kBlack);
  if (layout.kind == Kind::root && !art.logo.empty())
    pen.picture(&art.logo, {0, 0, kScreenW, kScreenH});
  // The arena's own page stands in the round frame (the bots' frame), not the flatter cut one:
  // its column of words fits inside the circle.
  if (layout.kind == Kind::arena) pen.picture(art.find("addbotframe"), kArenaFrame);
  if (layout.confirm) {  // the question in the cut frame, the slash, the warning under it
    pen.picture(art.find("cut_frame"), kAskFrame);
    const float x = kMiddle - art.words.width("YES/NO") / 2 + art.words.width("YES");
    pen.words(art.words, page.title, kMiddle - art.words.width(page.title) / 2, kAskQuestionTop, 1,
              kRed);
    pen.words(art.words, "/", x, kAskAnswersTop, 1, shade(kRed, 0.7f));
    float y = kAskWarningTop;
    for (const ui::Item& it : page.items) {
      if (it.kind != ui::ItemKind::label) continue;
      const float w = art.words.width(it.text) * kAskWarningSize;
      pen.words(art.words, it.text, kMiddle - w / 2, y, kAskWarningSize, kYellow);
      y += kAskLine;
    }
  } else if (page.id == "skill") {  // DIFFICULTY's words stand in the cut frame
    pen.picture(art.find("cut_frame"), kSkillFrame);
  } else if (layout.save_config) {
    pen.picture(art.find("cut_frame"), kSaveFrame);
    const float size = 0.75f;  // the game's small proportional letters
    const std::string_view said = "Enter filename:";
    pen.words(art.words, said, kMiddle - art.words.width(said) * size / 2, kSaveWordsY, size,
              kOrange);
  } else if (page.id == "playermodel") {  // the ports' picture behind the heads
    pen.picture(art.find("frame1_l"), kFrameLeft);
    pen.picture(art.find("frame1_r"), kFrameRight);
    pen.picture(art.find("player_models_ports"), kModelPorts);
  } else if (layout.kind == Kind::doors ||
             (layout.kind == Kind::rows && !layout.host_rules && !layout.levels)) {
    pen.picture(art.find("frame2_l"), q3_side_frame(layout, kFrameLeft));
    pen.picture(art.find("frame1_r"), q3_side_frame(layout, kFrameRight));
  }
  if (layout.configs) {
    pen.picture(art.find("arrows_horz_0"), kFilesArrows);
    pen.picture(art.find("load_0"), kSkillFight);
  }

  // The top: the flaming banner on the root, the page's title on the others.
  if (layout.kind == Kind::root && art.flames.ready()) {
    const ui::Rect to = pen.at(kFlames.x, kFlames.y, kFlames.w, kFlames.h);
    // Drawn a few times the game's own size at most and thirty times a second: the CPU fills it, a
    // band of rows a thread, and the flames move no faster than that shows.
    const int fine = ge::core::default_workers() >= kFlamesCrew ? kFlamesFinest : kFlamesFine;
    const int w = std::clamp(static_cast<int>(to.w), 320, static_cast<int>(kFlames.w) * fine);
    const int h = static_cast<int>(static_cast<float>(w) * kFlames.h / kFlames.w);
    const double moment = std::floor(frame.t * kFlamesRate) / kFlamesRate;
    if (art.flames_t != moment || art.flames_shot.width != w) {
      ui::Image shot = draw_q3_banner(art.flames, w, h, moment);
      art.flames_shot.width = shot.width;
      art.flames_shot.height = shot.height;
      art.flames_shot.rgba = std::move(shot.rgba);
      ++art.flames_shot.revision;
      art.flames_t = moment;
    }
    pen.cut(art.flames_shot, {0, 0, static_cast<float>(w), static_cast<float>(h)}, to, kWhite);
  } else if (layout.kind != Kind::arena && !layout.confirm) {
    const std::string_view title =
        page.title.empty() ? std::string_view("QUAKE III ARENA") : std::string_view(page.title);
    const bool plate = art.banner.ready() && art.banner.spells(title);
    const Q3Letters& head = plate ? art.banner : art.words;
    const float size = std::min(1.0f, (kScreenW - 40) / std::max(1.0f, head.width(title)));
    pen.words(head, title, kMiddle - head.width(title) * size / 2, kBannerTop, size,
              plate ? kWhite : kRed);
  }

  if (layout.levels) {  // CHOOSE LEVEL draws all its own
    draw_q3_levels(pen, page, art, pulse);
    return;
  }
  if (layout.host_maps) {  // and GAME SERVER's two steps their own
    draw_q3_host_maps(pen, page, art, pulse);
    return;
  }
  if (layout.host_rules) {
    draw_q3_host_rules(pen, page, art, pulse, blink);
    return;
  }
  if (layout.player_settings) {
    draw_q3_player(pen, page, art, pulse, blink);
    if (layout.back >= 0) {
      const bool focus = page.focus == layout.back;
      pen.picture(art.find("back_0"), kBack);
      if (focus) pen.picture(art.find("back_1"), kBack, shade(kWhite, 1, pulse));
    }
    return;
  }

  const auto screen_x = [&layout](const ui::Rect& r) { return (r.x - layout.x) / layout.scale; };
  const auto screen_y = [&layout](const ui::Rect& r) { return (r.y - layout.y) / layout.scale; };
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Rect& box = layout.items[i];
    if (box.w <= 0) continue;
    const ui::Item& it = page.items[i];
    const bool focus = static_cast<int>(i) == page.focus && it.stop();
    const float x = screen_x(box), y = screen_y(box);
    if (static_cast<int>(i) == layout.back) {
      const ui::Rect corner = q3_foot_box(layout, kBack);
      pen.picture(art.find("back_0"), corner);
      if (focus) pen.picture(art.find("back_1"), corner, shade(kWhite, 1, pulse));
      continue;
    }
    if (static_cast<int>(i) == layout.fight) {  // DIFFICULTY: FIGHT as the packs' picture
      pen.picture(art.find("fight_0"), kSkillFight, it.disabled ? kGrey : kWhite);
      if (focus && !it.disabled)
        pen.picture(art.find("fight_1"), kSkillFight, shade(kWhite, 1, pulse));
      continue;
    }
    if (layout.bots) {  // SELECT BOT
      draw_bot_row(pen, art, page.id == "playermodel" ? q3_models_shown() : q3_bots_shown(),
                   grid_of(page.id), it, focus, pulse);
      continue;
    }
    if (layout.configs) {  // LOAD CONFIG: a file's name as the game lists it, in capitals
      std::string name = it.text;
      if (it.kind != ui::ItemKind::label && name.size() > 4 &&
          ascii_upper(name.substr(name.size() - 4)) == ".CFG")
        name.resize(name.size() - 4);
      name = ascii_upper(name).substr(0, size_t(kFilesWide));
      if (focus) list.rect(pen.at(x - 2, y, kFilesWide * kSmallW, kSmallH + 2), kListBar);
      pen.small(art.small, name, x, y, focus ? shade(kYellow, 0.8f + 0.2f * pulse) : kOrange);
      continue;
    }
    if (layout.save_config) {  // SAVE CONFIG: the name typed on black, SAVE as its picture
      if (it.id == "file") {
        list.rect(box, kBlack);
        const std::string_view typed = std::string_view(it.entry).substr(
            it.entry.size() - std::min(it.entry.size(), size_t(kSaveField.w / kSmallW) - 1));
        const ui::Color ink = focus ? shade(kYellow, 0.8f + 0.2f * pulse) : kOrange;
        pen.small(art.small, typed, x, y, ink);
        if (focus && blink) pen.small(art.small, "_", x + small_width(typed), y, ink);
      } else if (it.id == "save") {
        pen.picture(art.find("save_0"), kSkillFight);
        if (focus) pen.picture(art.find("save_1"), kSkillFight, shade(kWhite, 1, pulse));
      }
      continue;
    }
    if (layout.kind != Kind::rows || it.id.starts_with(kTabPrefix)) {
      const float size = layout.kind == Kind::rows ? 1.0f : layout.size;
      pen.words(art.words, it.text, x + 2, y + 2, size, kBlack);
      if (it.disabled) {
        pen.words(art.words, it.text, x, y, size, kGrey);
      } else if (it.on) {  // DIFFICULTY's skill picked
        pen.words(art.words, it.text, x, y, size, kWhite);
        if (focus && art.glow.ready())
          pen.words(art.glow, it.text, x, y, size, shade(kRed, 1, pulse));
      } else if (focus) {
        pen.words(art.words, it.text, x, y, size, kRed);
        if (art.glow.ready()) pen.words(art.glow, it.text, x, y, size, shade(kRed, 1, pulse));
      } else {
        pen.words(art.words, it.text, x, y, size, shade(kRed, 0.7f));
      }
      continue;
    }
    const ui::Color ink = it.kind == ui::ItemKind::label ? kWhite
                          : it.disabled                  ? kGrey
                          : focus                        ? kYellow
                                                         : kOrange;
    if (focus) list.rect(box, shade(kOrange, 1, 0.3f));
    const std::string value = value_of(it);
    if (lone(it) && value.empty()) {
      pen.small(art.small, it.text, x, y, ink);
      if (focus && blink) pen.sign(art.small, 13, x - 2 * kSmallW, y, ink);
      continue;
    }
    pen.small(art.small, it.text, x, y, ink);
    if (focus && blink) pen.sign(art.small, 13, layout.middle - kSmallW / 2, y, ink);
    float vx = layout.middle + kSmallW;
    if (it.kind == ui::ItemKind::slider && it.why.empty()) {
      const double span = it.max - it.min;
      const float share =
          span > 0 ? static_cast<float>(std::clamp((it.value - it.min) / span, 0.0, 1.0)) : 0;
      const ui::Image* track = art.find("slider2");
      const ui::Image* knob = art.find(focus ? "sliderbutt_1" : "sliderbutt_0");
      if (track != nullptr && knob != nullptr) {
        // The track's picture is wider than what it shows, the knob's taller.
        pen.cut(*track, {0, 0, kTrack, kSmallH}, pen.at(vx, y, kTrack, kSmallH), ink);
        pen.cut(*knob, {0, 0, 12, 20}, pen.at(vx + kSmallW + kTravel * share - 2, y - 2, 12, 20),
                kWhite);
      } else {
        list.rect(pen.at(vx, y + 6, kTrack, 4), shade(ink, 0.45f));
        list.rect(pen.at(vx + share * (kTrack - 6), y + 1, 6, 14), ink);
      }
      vx += kTrack + kSmallW;
    }
    if (it.kind == ui::ItemKind::toggle) {
      if (const ui::Image* lamp = art.find(it.on ? "switch_on" : "switch_off")) {
        pen.picture(lamp, {vx, y + 2, kLamp, kLamp});
        vx += kLamp;
      }
    }
    pen.small(art.small, value, vx, y, ink);
    if (it.kind == ui::ItemKind::text && focus && blink)
      pen.sign(art.small, '_', vx + small_width(value), y, ink);
  }

  // DIFFICULTY: the mark of the skill picked under the column.
  if (page.id == "skill")
    for (int k = 1; k <= kSkills; ++k)
      if (const ui::Item* it = page.find("skill" + std::to_string(k)); it != nullptr && it->on)
        pen.picture(art.find("level_complete" + std::to_string(k)), kSkillMark);
  // PLAYER MODEL: the worn figure stands right of the grid (the menu draws it, or its head
  // picture when it cannot be built); its name over it, its skin under it, the player's name
  // along the bottom, all in the orange capitals.
  if (page.id == "playermodel") {
    const Q3BotsShown& shown = q3_models_shown();
    const size_t slash = shown.picked.find('/');
    const std::string figure = ascii_upper(shown.picked.substr(0, slash));
    const std::string skin =
        ascii_upper(slash == std::string::npos ? "default" : shown.picked.substr(slash + 1));
    const auto centred = [&](const std::string& text, float x, float y) {
      if (art.words.spells(text))
        pen.words(art.words, text, x - art.words.width(text) / 2, y, 1, kOrange);
      else
        pen.small(art.small, text, x - small_width(text) / 2, y, kOrange);
    };
    centred(figure, kModelNameX, kModelNameY);
    centred(skin, kModelNameX, kSkinNameY);
    centred(ascii_upper(shown.player), kMiddle, kPlayerNameY);
  }
  // The controls: the player's name under the rows in the orange capitals, as on PLAYER MODEL.
  if (layout.controls) {
    const std::string name = ascii_upper(q3_models_shown().player);
    if (art.words.spells(name))
      pen.words(art.words, name, kMiddle - art.words.width(name) / 2,
                kControlsNameTop + layout.more_down, 1, kOrange);
  }
  if (layout.kind == Kind::root) {
    pen.small(art.small, kRights, kMiddle - small_width(kRights) / 2, kRightsTop, kDarkRed);
    return;
  }
  // The focused row's hint, centred between the way back and the screen's right edge, on two
  // lines when one does not hold it.
  if (layout.kind == Kind::rows && !layout.bots && !layout.configs && !layout.save_config &&
      page.focus >= 0 && static_cast<size_t>(page.focus) < page.items.size()) {
    std::string_view hint = page.items[static_cast<size_t>(page.focus)].hint;
    const size_t fit = static_cast<size_t>((kScreenW + layout.more_across - 2 * kBack.w) / kSmallW);
    float y = (layout.controls ? kControlsHintTop : kHintTop) + layout.more_down;
    for (int line = 0; line < 2 && !hint.empty(); ++line, y += kSmallH) {
      size_t take = hint.size();
      if (take > fit) {
        take = hint.rfind(' ', fit);
        if (take == std::string_view::npos || line == 1) take = fit;
      }
      const std::string_view words = hint.substr(0, take);
      pen.small(art.small, words, kMiddle - small_width(words) / 2, y, kWhite);
      hint.remove_prefix(std::min(hint.size(), take + (take < hint.size() && hint[take] == ' ')));
    }
  }
}

}  // namespace shooters_edge::menu
