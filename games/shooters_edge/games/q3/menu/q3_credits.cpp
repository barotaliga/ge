// Quake III Arena's credits on the way out, and the hook that opens the game's own screens.
//
// ge:summary Quake III Arena's credits screen: the names laid out, any key quits, the screens' hook
// ge:keywords q3 credits exit-game quit menu_own own-screen
// ge:skill ui
// ge:test tests/shooters_edge_q3_credits_test.cpp
#include "shooters_edge/games/q3/menu/q3_credits.hpp"

#include <memory>
#include <utility>

#include "shooters_edge/games/q3/menu/q3_error_box.hpp"
#include "shooters_edge/games/q3/menu/q3_postgame.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kFirstTop = 12;
constexpr float kRow = 27.0f * 0.75f;  // the capitals at three quarters' size
constexpr float kHeadingGap = 1.42f, kFooterGap = 1.35f;
constexpr float kMiddle = 320;
constexpr ui::Color kWhite = ui::hex(0xffffff), kRed = ui::hex(0xff0000);

}  // namespace

std::span<const Q3CreditsTrade> q3_credits() {
  static const Q3CreditsTrade kTrades[] = {
      {"id Software is:", {}},
      {"Programming", {"John Carmack, Robert A. Duffy, Jim Dose'"}},
      {"Art", {"Adrian Carmack, Kevin Cloud,", "Kenneth Scott, Seneca Menard, Fred Nilsson"}},
      {"Game Designer", {"Graeme Devine"}},
      {"Level Design", {"Tim Willits, Christian Antkow, Paul Jaquays"}},
      {"CEO", {"Todd Hollenshead"}},
      {"Director of Business Development", {"Marty Stratton"}},
      {"Biz Assist and id Mom", {"Donna Jackson"}},
      {"Development Assistance", {"Eric Webb"}},
  };
  return kTrades;
}

std::span<const std::string_view> q3_credits_footer() {
  static constexpr std::string_view kFooter[] = {
      "To order: 1-800-idgames     www.quake3arena.com     www.idsoftware.com",
      "Quake III Arena(c) 1999-2000, Id Software, Inc.  All Rights Reserved",
  };
  return kFooter;
}

std::vector<Q3CreditsLine> q3_credits_lines() {
  // Each step down is cut to whole px, as the lines are set on the screen's pixel rows.
  const auto step = [](float rows) { return static_cast<float>(static_cast<int>(rows * kRow)); };
  std::vector<Q3CreditsLine> out;
  float top = kFirstTop;
  for (const Q3CreditsTrade& trade : q3_credits()) {
    if (!out.empty()) top += step(kHeadingGap);
    out.push_back({trade.heading, top, false});
    for (const std::string_view name : trade.names) {
      top += step(1);
      out.push_back({name, top, false});
    }
  }
  top += step(kFooterGap);
  for (const std::string_view line : q3_credits_footer()) {
    out.push_back({line, top, true});
    top += kQ3SmallH;
  }
  return out;
}

bool q3_credits_step(Q3CreditsScreen& s, const ui::MenuInput& in) {
  const bool key =
      in.up || in.down || in.left || in.right || in.accept || in.back || in.click || in.letter != 0;
  if (!key) return true;
  s.lines.emplace_back("quit");
  return false;
}

void q3_credits_draw(const Q3MenuArt& look, ui::DrawList& list, const OwnLookFrame& frame) {
  list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
            ui::hex(0x000000));
  const Q3Layout layout = q3_screen(frame);
  const Q3Pen pen{list, layout};
  const float size = kRow / look.words.height;
  for (const Q3CreditsLine& line : q3_credits_lines()) {
    if (line.small) {
      const float wide = kQ3SmallW * static_cast<float>(line.text.size());
      pen.small(look.small, line.text, kMiddle - wide / 2, line.top, kRed);
    } else {
      const float wide = look.words.width(line.text) * size;
      pen.words(look.words, line.text, kMiddle - wide / 2, line.top, size, kWhite);
    }
  }
}

namespace {

// What `menu_own` opened: the credits, the reason a game was left, or one of the single-player
// screen's.
struct Opened {
  bool credits = false;
  std::string error;            // the reason shown; "" when not the reason's box
  std::shared_ptr<void> other;  // the single-player screen's, when not the credits
  Q3CreditsScreen screen;
  std::shared_ptr<const Q3MenuArt> art;
  ge::console::Console* console = nullptr;
};

std::shared_ptr<void> open_screen(const OwnScreenOpen& o) {
  const OwnScreen& sp = q3_postgame_screen();
  auto up = std::make_shared<Opened>();
  if (o.words == "error") {
    if (o.console == nullptr) return nullptr;
    up->error = q3_error_kept(*o.console);
    if (up->error.empty()) return nullptr;  // nothing kept: the root stays as it is
  } else if (o.words != "credits") {
    up->other = sp.open(o);
    return up->other ? up : nullptr;
  }
  up->credits = up->error.empty();
  up->console = o.console;
  const ge::classic::content::SearchPath* files = o.files;
  up->art = load_q3_menu_art(
      [files](std::string_view path, std::vector<uint8_t>& store) {
        store.clear();
        if (files != nullptr)
          if (const ge::vfs::FileRef* f = ge::vfs::find(files->vfs, path))
            if (!ge::vfs::read(files->vfs, *f, &store, nullptr)) store.clear();
        return std::span<const uint8_t>(store);
      },
      o.upgrade);
  return up;
}

bool update_screen(void* screen, const ui::MenuInput& in, double dt) {
  Opened& up = *static_cast<Opened*>(screen);
  if (!up.error.empty()) return q3_error_step(up.console, in);
  if (!up.credits) return q3_postgame_screen().update(up.other.get(), in, dt);
  const bool open = q3_credits_step(up.screen, in);
  for (const std::string& line : std::exchange(up.screen.lines, {}))
    if (up.console != nullptr) up.console->insert(line + "\n");
  return open;
}

void draw_screen(void* screen, ui::DrawList& list, int width, int height, double t) {
  Opened& up = *static_cast<Opened*>(screen);
  if (up.other) {
    q3_postgame_screen().draw(up.other.get(), list, width, height, t);
    return;
  }
  const OwnLookFrame frame{.width = width, .height = height, .t = t};
  if (up.art && !up.error.empty()) {
    q3_error_draw(*up.art, up.error, list, frame);
  } else if (up.art) {
    q3_credits_draw(*up.art, list, frame);
  } else {
    list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)}, ui::hex(0x000000));
  }
}

void take_screen_sounds(void* screen, std::vector<std::string>& names) {
  Opened& up = *static_cast<Opened*>(screen);
  if (up.other) q3_postgame_screen().take_sounds(up.other.get(), names);
}

}  // namespace

const OwnScreen& q3_own_screens() {
  static const OwnScreen hooks{.open = &open_screen,
                               .update = &update_screen,
                               .draw = &draw_screen,
                               .take_sounds = &take_screen_sounds};
  return hooks;
}

}  // namespace shooters_edge::menu
