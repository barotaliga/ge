// ge:summary Return to Castle Wolfenstein's pages over the window: told, their keys, their drawing
// ge:keywords rtcw window-pages notebook briefing keys pointer mouse wheel typed-letter
// ge:skill ui shooter
// ge:test tests/rtcw_window_pages_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_window_pages.hpp"

#include <utility>
#include <vector>

#include "gen3/keys.hpp"
#include "gen3/menu_show.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_page_keys.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;

constexpr std::string_view kSoundFolder = "sound/";
constexpr std::string_view kBookWord = "notebook";
constexpr std::string_view kBook = "hbook", kBriefing = "pregame";
constexpr size_t kSystemText = 1;
constexpr const char* kOutsideList = "ui/outside.txt";
// Ours: the two pages, whatever lists them, after the file that sets every page's fonts and fades.
constexpr const char* kOutside = R"({ loadMenu { "ui/main.menu" }
  loadMenu { "ui/briefing.menu" } loadMenu { "ui/credit.menu" } })";

std::string lowered(std::string_view name) {
  std::string out(name);
  for (char& c : out) c = char(g3::lower_letter(c));
  return out;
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
  playing_ = rolling_ = scene_ = false;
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
  scene_ = view.camera;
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
  // Begun by something other than its own button: the page has nothing left to wait for.
  if (pages.showing() == menu::RtcwPage::briefing && started_ != rtcw_play_started()) pages.close();
  if (std::exchange(opened_, told.opened) >= told.opened) return;
  const std::string& name = told.page;
  if (name == kBriefing) {
    started_ = rtcw_play_started();
    if (view.waits && !pages.open_briefing()) rtcw_play_starts();
  } else if (g3::same_text(std::string_view(name).substr(0, kBook.size()), kBook)) {
    pages.open_book(g3::read_int(std::string_view(name).substr(kBook.size())));
  } else {
    pages.open_paper(name);
  }
}

PageAsk RtcwWindowPages::ask() const {
  const menu::RtcwPages& shown = rolling_ ? outside : pages;
  return {.up = shown.up() || (scene_ && playing_),
          .stands = shown.holds_the_world(),
          .own_pointer = true};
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

bool RtcwWindowPages::skips_scene(const PageInput& ask) {
  bool asked = false, escape = false;
  rtcw_page_keys(ask, [&](int32_t number, bool down, std::string_view /*name*/) {
    const bool left = number == g3::kKeyyEscape;
    if (!down || (!left && number != g3::kKeyySpace && number != g3::kKeyyEnter)) return;
    asked = true;
    escape = escape || left;
  });
  if (asked && console_ != nullptr) console_->execute("cmd cameraInterrupt");
  return escape;
}

bool RtcwWindowPages::input(const PageInput& ask) {
  if (ask.queue == nullptr) return false;
  if (!front().up()) return scene_ && skips_scene(ask);
  if (rtcw_page_pointer(ask, pointer_x_, pointer_y_)) front().pointer(pointer_x_, pointer_y_);
  bool escape = false;
  rtcw_page_keys(ask, [&](int32_t number, bool down, std::string_view name) {
    const auto bound =
        binds_ != nullptr ? binds_->find(std::string(name)) : decltype(binds_->end()){};
    const bool book = binds_ != nullptr && bound != binds_->end() && bound->second == kBookWord;
    escape = escape || (number == g3::kKeyyEscape && down && front().up());
    key(number, down, book);
  });
  return escape;
}

bool RtcwWindowPages::draw_loading(ge::ui::DrawList& dl, std::string_view map, int width,
                                   int height) {
  map.remove_prefix(map.find_last_of('/') + 1);  // no folder: from the start
  coming_ = lowered(map.substr(0, map.find('.')));
  std::vector<g3::MenuPiece> pieces;
  const bool drawn = outside.draw_loading(pieces);
  if (drawn)
    g3::draw_menu_pieces(dl, art_, outside.fonts(), pieces, rtcw_page_field(width, height));
  coming_.clear();
  return drawn;
}

void RtcwWindowPages::draw(ge::ui::DrawList& dl, double t, int width, int height) {
  menu::RtcwPages& shown = front();
  if (!shown.up()) return;
  shown.advance(int32_t(int64_t(t * 1000)));
  std::vector<g3::MenuPiece> pieces;
  shown.draw(pieces);
  const g3::ScreenField field = rtcw_page_field(width, height);
  g3::draw_menu_pieces(dl, art_, shown.fonts(), pieces, field);
  if (pointed) draw_rtcw_page_pointer(dl, art_, field, pointer_x_, pointer_y_);
}

}  // namespace shooters_edge::client
