// ge:summary Return to Castle Wolfenstein's pages over the window: told, their keys, their drawing
// ge:keywords rtcw window-pages notebook briefing keys pointer mouse wheel typed-letter
// ge:skill ui shooter
// ge:test tests/rtcw_window_pages_test.cpp
#include "shooters_edge/rtcw/client/rtcw_window_pages.hpp"

#include <utility>
#include <vector>

#include "console/binds.hpp"
#include "gen3/keys.hpp"
#include "gen3/menu_show.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
namespace in = ge::input;

constexpr std::string_view kPointer = "ui/assets/3_cursor3";
constexpr float kPointerSize = 32;
constexpr std::string_view kSoundFolder = "sound/";
constexpr std::string_view kBookWord = "notebook";
constexpr std::string_view kBook = "hbook", kBriefing = "pregame";
constexpr size_t kSystemText = 1;
constexpr const char* kOutsideList = "ui/outside.txt";
// Ours: the two pages, whatever lists them, after the file that sets every page's fonts and fades.
constexpr const char* kOutside = R"({ loadMenu { "ui/main.menu" }
  loadMenu { "ui/briefing.menu" } loadMenu { "ui/credit.menu" } })";

g3::ScreenField field_of(int width, int height) {
  g3::ScreenField field;
  field.wide = float(width);
  field.high = float(height);
  field.split_tall = false;
  return field;
}

std::string lowered(std::string_view name) {
  std::string out(name);
  for (char& c : out) c = char(g3::lower_letter(c));
  return out;
}

// A bind's name for a key as the pages number it; -1: none of theirs.
int32_t page_key(std::string_view name) {
  struct Arrow {
    std::string_view name;
    int32_t key;
  };
  constexpr Arrow kArrows[] = {{"up", g3::kKeyyUp},
                               {"down", g3::kKeyyDown},
                               {"left", g3::kKeyyLeft},
                               {"right", g3::kKeyyRight}};
  for (const Arrow& arrow : kArrows)
    if (arrow.name == name) return arrow.key;
  return name.empty() ? -1 : g3::key_number(name);
}

int32_t mouse_key(uint16_t button) {
  constexpr int32_t kKeys[in::kMouseButtons] = {g3::kKeyyMouse1, g3::kKeyyMouse3, g3::kKeyyMouse2,
                                                g3::kKeyyMouse3 + 1, g3::kKeyyMouse3 + 2};
  return button < in::kMouseButtons ? kKeys[button] : -1;
}

}  // namespace

RtcwWindowPages::RtcwWindowPages(g3::PictureBook& art,
                                 const std::map<std::string, std::string>* binds,
                                 ge::console::Console* console)
    : pages(host()), outside(host()), art_(art), binds_(binds), console_(console) {}

menu::RtcwPagesHost RtcwWindowPages::host() {
  menu::RtcwPagesHost h;
  h.menus.set = [this](std::string_view name, const std::string& value) {
    set_[lowered(name)] = value;
  };
  h.menus.command = [this](const std::string& line) {
    if (console_ != nullptr) console_->execute(line);
  };
  h.menus.play = [this](const std::string& sound) {
    if (console_ == nullptr) return;
    const bool in_folder =
        g3::same_text(std::string_view(sound).substr(0, kSoundFolder.size()), kSoundFolder);
    console_->execute("play \"" + sound.substr(in_folder ? kSoundFolder.size() : 0) + "\"");
  };
  h.frame.setting = [this](std::string_view name) { return setting(name); };
  h.frame.returns_are_spaces = true;
  h.begin = [] { rtcw_play_starts(); };
  h.has_picture = [this](const std::string& name) {
    return g3::named_picture(art_, name) != nullptr;
  };
  return h;
}

std::string RtcwWindowPages::setting(std::string_view name) const {
  if (const auto own = set_.find(lowered(name)); own != set_.end()) return own->second;
  if (g3::same_text(name, "mapname")) return coming_.empty() ? map_ : coming_;
  if (std::string told = g3::packet_info_value(system_, name); !told.empty()) return told;
  if (console_ == nullptr) return {};
  const ge::console::Cvar* cvar = std::as_const(*console_).cvars().find(name);
  return cvar != nullptr ? cvar->value : std::string();
}

void RtcwWindowPages::read(const g3::ScriptOpen& open) {
  set_.clear();
  levels_ = -1;
  pages.read(open, menu::kRtcwIngamePages, nullptr);  // what is lacking is not opened
  outside.read(
      [&open](const std::string& path, std::string& out) {
        if (path != kOutsideList) return open(path, out);
        out = kOutside;
        return true;
      },
      kOutsideList, nullptr);
}

void RtcwWindowPages::close() {
  pages.close();
  outside.close();
  playing_ = rolling_ = false;
}

void RtcwWindowPages::roll_credits() {
  if (!playing_) return;
  pages.close();
  rolling_ = true;
  if (!outside.open_menu("credit")) leave();
}

void RtcwWindowPages::leave() {
  rolling_ = false;
  if (console_ != nullptr) console_->execute("disconnect");
}

void RtcwWindowPages::open_notebook() {
  if (playing_ && !pages.up()) pages.open_notebook();
}

void RtcwWindowPages::follow(const RtcwDemoView& view, std::string_view map, int levels) {
  playing_ = true;
  const RtcwPagesTold& told = view.pages;
  if (levels != levels_ || map != map_ || told.opened < opened_) {
    levels_ = levels;
    map_ = map;
    pages.close();
    menu::rtcw_notebook_begin(pages.notebook);
    pages.notebook.news = 0;
    opened_ = closed_ = told_ = 0;
  }
  if (view.texts && view.texts->size() > kSystemText && (*view.texts)[kSystemText] != system_)
    system_ = (*view.texts)[kSystemText];
  pages.notebook.held |= told.held;
  if (std::exchange(told_, told.told) < told.told) pages.notebook.news = told.news;
  if (std::exchange(closed_, told.closed) < told.closed) pages.close();
  if (std::exchange(opened_, told.opened) >= told.opened) return;
  const std::string& name = told.page;
  if (name == kBriefing) {
    if (view.waits && !pages.open_briefing()) rtcw_play_starts();
  } else if (g3::same_text(std::string_view(name).substr(0, kBook.size()), kBook)) {
    pages.open_book(g3::read_int(std::string_view(name).substr(kBook.size())));
  } else {
    pages.open_paper(name);
  }
}

PageAsk RtcwWindowPages::ask() const {
  const menu::RtcwPages& shown = rolling_ ? outside : pages;
  return {.up = shown.up(), .stands = shown.holds_the_world(), .own_pointer = true};
}

void RtcwWindowPages::key(int32_t key, bool down, bool book_key) {
  if (rolling_) {
    if (key >= 0) outside.key(key, down);
    if (!outside.up()) leave();
    return;
  }
  if (!pages.up()) return;
  // A paper goes away at any key, also one the pages have no number for.
  if (key < 0 && pages.showing() == menu::RtcwPage::paper) key = g3::kKeyyEscape;
  if (key >= 0) pages.key(key, down, book_key);
}

bool RtcwWindowPages::input(const PageInput& ask) {
  if (!front().up() || ask.queue == nullptr) return false;
  if (ask.pointer && ask.width > 0 && ask.height > 0) {
    const g3::FieldFit fit =
        field_of(ask.width, ask.height).fit({0, 0, g3::kFieldWide, g3::kFieldHigh});
    pointer_x_ = (ask.pointer_x - fit.x) / fit.sx;
    pointer_y_ = (ask.pointer_y - fit.y) / fit.sy;
    front().pointer(pointer_x_, pointer_y_);
  }
  bool escape = false;
  for (const in::Event& e : ask.queue->events) {
    const bool down = e.v[0] != 0;
    if (e.type == in::EventType::key) {
      const std::string name(ge::console::usage_key(e.code));
      const int32_t number = page_key(name);
      const auto bound = binds_ != nullptr ? binds_->find(name) : decltype(binds_->end()){};
      const bool book = binds_ != nullptr && bound != binds_->end() && bound->second == kBookWord;
      escape = escape || (number == g3::kKeyyEscape && down && front().up());
      key(number, down, book);
    } else if (e.type == in::EventType::text) {
      constexpr float kFirst = 32, kLast = 126;
      if (e.v[0] >= kFirst && e.v[0] <= kLast) key(int32_t(e.v[0]) | g3::kCharFlag, true, false);
    } else if (e.type == in::EventType::mouse_button) {
      key(mouse_key(e.code), down, false);
    } else if (e.type == in::EventType::mouse_wheel && e.v[1] != 0) {
      const int32_t turn = e.v[1] > 0 ? g3::kKeyyWheelUp : g3::kKeyyWheelDown;
      key(turn, true, false);
      key(turn, false, false);
    }
  }
  return escape;
}

bool RtcwWindowPages::draw_loading(ge::ui::DrawList& dl, std::string_view map, int width,
                                   int height) {
  map.remove_prefix(map.find_last_of('/') + 1);  // no folder: from the start
  coming_ = lowered(map.substr(0, map.find('.')));
  std::vector<g3::MenuPiece> pieces;
  const bool drawn = outside.draw_loading(pieces);
  if (drawn) g3::draw_menu_pieces(dl, art_, outside.fonts(), pieces, field_of(width, height));
  coming_.clear();
  return drawn;
}

void RtcwWindowPages::draw(ge::ui::DrawList& dl, double t, int width, int height) {
  menu::RtcwPages& shown = front();
  if (!shown.up()) return;
  shown.advance(int32_t(int64_t(t * 1000)));
  std::vector<g3::MenuPiece> pieces;
  shown.draw(pieces);
  const g3::ScreenField field = field_of(width, height);
  g3::draw_menu_pieces(dl, art_, shown.fonts(), pieces, field);
  if (const g3::NamedPicture* pic = g3::named_picture(art_, kPointer)) {
    const g3::FieldFit fit = field.fit({0, 0, g3::kFieldWide, g3::kFieldHigh});
    g3::draw_named_picture(dl, art_, *pic,
                           fit({pointer_x_ - kPointerSize / 2, pointer_y_ - kPointerSize / 2,
                                kPointerSize, kPointerSize}),
                           0, 0, 1, 1, {1, 1, 1, 1});
  }
}

}  // namespace shooters_edge::client
