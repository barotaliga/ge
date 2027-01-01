// The video page's screen rows and the question that keeps a choice (screen_rows.hpp).
//
// ge:summary The screen rows filled from a display's lists, a pick moved, tried, kept or taken back
// ge:keywords screen-rows refresh handle apply keep go-back countdown
// ge:skill ui platform
// ge:test tests/ui_screen_rows_test.cpp
#include "ui/screen_rows.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace ge::ui {

namespace {

constexpr std::string_view kLeft = "screen_left", kKeep = "screen_keep_it",
                           kBack = "screen_go_back";

template <class T>
int index_of(const std::vector<T>& list, const T& value) {
  const auto it = std::find(list.begin(), list.end(), value);
  return it == list.end() ? 0 : static_cast<int>(it - list.begin());
}

Item choice_row(std::string_view id, const std::string& text) {
  Item it;
  it.id = id;
  it.text = text;
  it.kind = ItemKind::choice;
  return it;
}

std::string size_words(const ScreenMode& m) {
  return std::to_string(m.width) + " x " + std::to_string(m.height);
}

}  // namespace

ScreenRows::ScreenRows(Menu& menu, ScreenDesk& desk, ScreenWords words)
    : menu_(menu), desk_(desk), words_(std::move(words)) {}

bool ScreenRows::add(std::string_view page, std::string_view after) {
  Page* p = menu_.page(page);
  if (p == nullptr) return false;
  page_ = page;
  std::vector<Item> rows{choice_row(kCover, words_.cover), choice_row(kAspect, words_.aspect),
                         choice_row(kSize, words_.size), choice_row(kRate, words_.rate)};
  rows[0].words = "vid_fullscreen fullscreen full screen window windowed borderless";
  rows[1].words = "vid_resolution aspect widescreen ultrawide";
  rows[2].words = "vid_resolution vid_geometry vid_modelist resolution size pixels video mode";
  rows[3].words = "vid_resolution refresh hz hertz rate";
  Item apply;
  apply.id = kApply;
  apply.text = words_.apply;
  rows.push_back(std::move(apply));
  auto at = p->items.end();
  if (const Item* row = after.empty() ? nullptr : p->find(after); row != nullptr)
    at = p->items.begin() + (row - p->items.data()) + 1;
  p->items.insert(at, std::make_move_iterator(rows.begin()), std::make_move_iterator(rows.end()));
  if (menu_.page(kKeepPage) == nullptr) {
    Page& ask = menu_.add_page(std::string(kKeepPage), words_.keep_title);
    ask.searched = false;
    Item left, keep, back;
    left.id = kLeft;
    left.kind = ItemKind::label;
    keep.id = kKeep;
    keep.text = words_.keep;
    back.id = kBack;
    back.text = words_.back;
    ask.items = {left, keep, back};
  }
  refresh();
  return true;
}

const ScreenFacts& ScreenRows::facts() const {
  static const ScreenFacts none;
  const std::vector<ScreenFacts>& all = desk_.screens();
  if (all.empty()) return none;
  // A window stands where the player drags it.
  const int n = pick_.display > 0 && pick_.cover != ScreenCover::window ? pick_.display
                                                                        : desk_.screen_under();
  return all[static_cast<size_t>(std::clamp(n, 1, static_cast<int>(all.size())) - 1)];
}

// The settings' own mode while the pick is on the same display and covers it the same way: kept in
// the lists though the display may not name it.
ScreenMode ScreenRows::typed_mode() const {
  return seen_.cover == pick_.cover && seen_.display == pick_.display ? seen_.mode : ScreenMode{};
}

// The Display row is there only while there is a choice of displays.
void ScreenRows::show_display(Page& page, bool several) {
  const Item* row = page.find(kDisplay);
  if ((row != nullptr) == several) return;
  const Item* focus = page.focus >= 0 && page.focus < static_cast<int>(page.items.size())
                          ? &page.items[static_cast<size_t>(page.focus)]
                          : nullptr;
  const std::string focused = focus != nullptr ? focus->id : "";
  if (several) {
    const Item* cover = page.find(kCover);
    if (cover == nullptr) return;
    Item display = choice_row(kDisplay, words_.display);
    display.words = "vid_display monitor screen";
    page.items.insert(page.items.begin() + (cover - page.items.data()) + 1, std::move(display));
  } else {
    page.items.erase(page.items.begin() + (row - page.items.data()));
  }
  if (const Item* same = page.find(focused); same != nullptr)
    page.focus = static_cast<int>(same - page.items.data());
}

void ScreenRows::fill(Page& page) {
  const std::vector<ScreenFacts>& all = desk_.screens();
  const auto set = [&](std::string_view id, std::vector<std::string> choices, int choice) {
    Item* it = page.find(id);
    if (it == nullptr) return;
    it->disabled = choices.size() < 2;  // one answer is no question: shown, not a stop
    it->choices = std::move(choices);
    it->choice = choice;
  };
  show_display(page, all.size() > 1);
  modes_ = offered(facts(), pick_.cover, typed_mode());
  aspects_ = aspects_in(modes_);
  const std::string_view aspect = aspect_of(pick_.mode.width, pick_.mode.height);
  sizes_ = sizes_in(modes_, aspect);
  rates_ = rates_in(modes_, pick_.mode.width, pick_.mode.height);

  set(kCover, {words_.window, words_.borderless, words_.full}, static_cast<int>(pick_.cover));
  std::vector<std::string> names;
  for (size_t i = 0; i < all.size(); ++i)
    names.push_back(std::to_string(i + 1) + (all[i].name.empty() ? "" : " " + all[i].name));
  const int shown = pick_.display > 0 ? pick_.display : desk_.screen_under();
  set(kDisplay, std::move(names),
      std::clamp(shown, 1, std::max(1, static_cast<int>(all.size()))) - 1);
  if (Item* it = page.find(kDisplay); it != nullptr && pick_.cover == ScreenCover::window)
    it->disabled = true;
  set(kAspect, {aspects_.begin(), aspects_.end()}, index_of(aspects_, aspect));
  std::vector<std::string> sizes, rates;
  for (const ScreenMode& m : sizes_) sizes.push_back(size_words(m));
  set(kSize, std::move(sizes), index_of(sizes_, {pick_.mode.width, pick_.mode.height, 0}));
  for (const int hz : rates_)
    rates.push_back(hz > 0 ? std::to_string(hz) + words_.hz : words_.any_rate);
  set(kRate, std::move(rates), index_of(rates_, pick_.mode.hz));
  if (Item* apply = page.find(kApply)) apply->disabled = !edited_;
}

void ScreenRows::refresh() {
  Page* page = menu_.page(page_);
  if (page == nullptr) return;
  const double left = desk_.trial_left();
  if (menu_.top().id == kKeepPage) {
    if (left <= 0) {
      menu_.close();
      edited_ = false;
    } else if (Item* it = menu_.top().find(kLeft)) {
      it->text = words_.back_in + std::to_string(static_cast<int>(std::ceil(left)));
    }
  }
  const ScreenChoice now = desk_.now();
  // The settings moved under the rows (the console, ALT+ENTER, a choice kept): shown as they are.
  if (!edited_ || now != seen_) pick_ = seen_ = now, edited_ = false;
  // A display pulled out while its modes were being looked through.
  if (pick_.display > static_cast<int>(desk_.screens().size()) && !desk_.screens().empty()) {
    pick_.display = 0;
    pick_.mode = nearest_mode(offered(facts(), pick_.cover, {}), pick_.mode);
  }
  fill(*page);
}

void ScreenRows::step(std::string_view row, int choice) {
  const auto at = static_cast<size_t>(std::max(choice, 0));
  const auto settle = [&] {  // a new display or cover: the nearest it offers to what was shown
    const std::vector<ScreenMode> modes = offered(facts(), pick_.cover, typed_mode());
    const ScreenMode& own = facts().own;
    const bool from_own = pick_.cover == ScreenCover::full && own.width > 0;
    pick_.mode = nearest_mode(modes, from_own ? own : pick_.mode);
  };
  if (row == kCover) {
    pick_.cover = static_cast<ScreenCover>(std::min<size_t>(at, 2));
    if (pick_.cover == seen_.cover && pick_.display == seen_.display) {
      pick_.mode = seen_.mode;
    } else if (pick_.cover == ScreenCover::window) {  // one that leaves the desktop in sight
      const ScreenMode desk = facts().desk();
      pick_.mode = {desk.width * 2 / 3, desk.height * 2 / 3, 0};
      settle();
    } else {
      settle();
    }
  } else if (row == kDisplay) {
    pick_.display = static_cast<int>(at) + 1;
    settle();
  } else if (row == kAspect && at < aspects_.size()) {
    pick_.mode = nearest_mode(modes_, pick_.mode, aspects_[at]);
  } else if (row == kSize && at < sizes_.size()) {
    pick_.mode = nearest_mode(modes_, {sizes_[at].width, sizes_[at].height, pick_.mode.hz});
  } else if (row == kRate && at < rates_.size()) {
    pick_.mode.hz = rates_[at];
  }
  edited_ = pick_ != seen_;
}

void ScreenRows::handle(const std::vector<MenuEvent>& events) {
  Page* page = menu_.page(page_);
  if (page == nullptr) return;
  for (const MenuEvent& e : events) {
    if (e.page == page_ && e.kind == EventKind::changed) {
      if (const Item* it = page->find(e.item); it != nullptr && e.item.starts_with("screen_")) {
        step(e.item, it->choice);
        fill(*page);
      }
    } else if (e.page == page_ && e.kind == EventKind::activated && e.item == kApply) {
      if (!edited_) continue;
      desk_.try_out(pick_);
      if (desk_.trial_left() > 0) {
        menu_.open(kKeepPage);
        menu_.focus(kBack);  // an impatient second press does not keep a picture nobody saw
      }
    } else if (e.page == kKeepPage && e.kind == EventKind::activated) {
      if (e.item == kKeep) desk_.keep();
      if (e.item == kBack) desk_.go_back();
      menu_.close();
      edited_ = false;
    } else if (e.page == kKeepPage && e.kind == EventKind::closed) {
      desk_.go_back();
      edited_ = false;
    }
  }
}

}  // namespace ge::ui
