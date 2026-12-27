// The server browser page's keys and pointer: the letters a player types read as the page's keys,
// or as words on the search line; the list, the preview of one server and the filters each with
// their own; a click on a look's boxes; a join.
//
// ge:summary The server browser page's input: letters, the search line, preview, filters, clicks
// ge:keywords server-browser browser-input browser-view search-line preview filters-panel letters
// ge:keywords type-to-search page-keys pointer join-picked saved-filter
// ge:skill net ui
// ge:test tests/browser_views_test.cpp

#include <algorithm>
#include <array>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "browser/browser_state.hpp"

namespace ge::browser {
namespace {

constexpr size_t kMostWords = 96;

// What a click on a look's button stands for, as the key it presses.
bool BrowserInput::*button_key(Press p) {
  switch (p) {
    case Press::leave:
      return &BrowserInput::back;
    case Press::refresh:
      return &BrowserInput::refresh;
    case Press::join:
      return &BrowserInput::join;
    case Press::sort:
      return &BrowserInput::right;
    case Press::up:
      return &BrowserInput::up;
    case Press::down:
      return &BrowserInput::down;
    case Press::full:
      return &BrowserInput::full;
    case Press::empty:
      return &BrowserInput::empty;
    case Press::mode:
      return &BrowserInput::mode;
    case Press::ping:
      return &BrowserInput::ping;
    case Press::watch:
      return &BrowserInput::watch;
    case Press::favourite:
      return &BrowserInput::favourite;
    case Press::wait:
      return &BrowserInput::wait;
    case Press::find:
      return &BrowserInput::find;
    case Press::panel:
      return &BrowserInput::panel;
    case Press::preview:
      return &BrowserInput::preview;
    case Press::friended:
      return &BrowserInput::friended;
    case Press::save:
      return &BrowserInput::save;
    case Press::quick:
      return &BrowserInput::quick;
    case Press::routes:
      return &BrowserInput::routes;
    case Press::door:
    case Press::filter:
    case Press::saved:
      return nullptr;
  }
  return nullptr;
}

// A click on a button becomes its key; a door answers at once (true).
bool press_buttons(ServerBrowser::State& st, BrowserInput& in) {
  if (!in.click) return false;
  for (const LookButton& b : st.buttons) {
    if (!b.box.contains(in.pointer.x, in.pointer.y)) continue;
    in.click = false;
    if (b.press == Press::door) {
      st.door = b.door;
      return true;
    }
    if (b.press == Press::filter)
      in.filter = b.filter;
    else if (b.press == Press::saved)
      in.saved = b.filter;
    else
      in.*button_key(b.press) = true;
  }
  return false;
}

// The filter and sort keys; true when one acted (the rows are built again round the server).
bool press_list_keys(ServerBrowser::State& st, const BrowserInput& in) {
  const bool filters = in.full || in.empty || in.mode || in.ping || in.filter >= 0;
  const bool order_keys = in.left || in.right || in.flip;
  if (!filters && !order_keys) return false;
  if (in.full) st.put("sb_hidefull", st.k.hide.full ? "0" : "1");
  if (in.empty) st.put("sb_hideempty", st.k.hide.empty ? "0" : "1");
  if (in.mode) st.next_mode();
  if (in.ping) st.next_ping();
  st.marks.step(in.filter, st.con);
  if (in.flip) st.flip_sort();
  if (!in.flip && (in.left || in.right)) st.step_sort(in.right ? 1 : -1);
  st.rank_round_pick();
  return true;
}

// The row under the pointer, -1 for none.
int row_under(const ServerBrowser::State& st, ui::Vec2 at, int first) {
  for (size_t r = 0; r < st.row_boxes.size(); ++r)
    if (st.row_boxes[r].contains(at.x, at.y)) return first + static_cast<int>(r);
  return -1;
}

void join_picked(ServerBrowser::State& st) {
  const net::ServerEntry& e = st.list.entries[static_cast<size_t>(st.pick_entry())];
  st.address = net::to_string(e.address);
  st.known.joined(e.address, st.unix_s());
  const bool behind_router = (e.from & net::kServerFromRendezvous) != 0 && !e.answered;
  st.reach = behind_router ? reach_words(e, st.address) : std::string();
  if (st.other("cl_reach") != nullptr) st.put("cl_reach", st.reach);
}

// Only a full server is waited for; pressed on the one waited for, no longer.
void press_wait(ServerBrowser& page, const ServerBrowser::State& st, int index) {
  const net::ServerEntry& e = st.list.entries[static_cast<size_t>(index)];
  const std::optional<WaitingFor> now = page.waiting();
  if (now && now->address == e.address)
    page.stop_waiting();
  else if (e.info.max_players > 0 && net::people(e.info) >= e.info.max_players)
    page.wait_for(index);
}

int page_of(const ServerBrowser::State& st) {
  return std::max(1, static_cast<int>(st.row_boxes.size()) - 1);
}

// `at` moved by the keys that step through `count` rows.
int stepped(int at, int count, int page, const BrowserInput& in) {
  at += (in.down ? 1 : 0) - (in.up ? 1 : 0) + (in.page_down ? page : 0) - (in.page_up ? page : 0) +
        in.wheel;
  if (in.home) at = 0;
  if (in.end) at = count - 1;
  return std::clamp(at, 0, std::max(0, count - 1));
}

bool steps(const BrowserInput& in) {
  return in.up || in.down || in.page_up || in.page_down || in.home || in.end || in.wheel != 0;
}

// A key or a click; the pointer moving is neither.
bool acts(const BrowserInput& in) {
  constexpr bool BrowserInput::*kKeys[] = {
      &BrowserInput::back,    &BrowserInput::refresh,  &BrowserInput::join,
      &BrowserInput::left,    &BrowserInput::right,    &BrowserInput::flip,
      &BrowserInput::full,    &BrowserInput::empty,    &BrowserInput::mode,
      &BrowserInput::ping,    &BrowserInput::watch,    &BrowserInput::favourite,
      &BrowserInput::wait,    &BrowserInput::find,     &BrowserInput::panel,
      &BrowserInput::preview, &BrowserInput::friended, &BrowserInput::save,
      &BrowserInput::erase,   &BrowserInput::remove,   &BrowserInput::click,
      &BrowserInput::quick,   &BrowserInput::routes};
  return steps(in) || in.saved >= 0 || in.filter >= 0 || !in.typed.empty() ||
         std::any_of(std::begin(kKeys), std::end(kKeys), [&](auto key) { return in.*key; });
}

}  // namespace

void ServerBrowser::State::show(BrowserView v) {
  view = v;
  searching = false;
  player = filter_at = filter_top = 0;
  row_boxes.clear();
  buttons.clear();
}

// The keys with a letter, off the text typed: the first one alone, a frame has time for no more.
void ServerBrowser::State::read_letters(BrowserInput& in) {
  if (in.typed.empty()) return;
  struct Letters {
    std::string_view any;
    bool BrowserInput::*key;
  };
  constexpr Letters kLetters[] = {
      {"/fF", &BrowserInput::find},     {" ", &BrowserInput::preview},
      {"wW", &BrowserInput::watch},     {"aA", &BrowserInput::wait},
      {"bB", &BrowserInput::favourite}, {"sS", &BrowserInput::save},
      {"rR", &BrowserInput::refresh},   {"oO", &BrowserInput::flip},
      {"eE", &BrowserInput::empty},     {"mM", &BrowserInput::mode},
      {"jJ", &BrowserInput::quick},     {"xX", &BrowserInput::routes},
  };
  const char first = in.typed.front();
  in.typed.clear();
  if (const size_t number = std::string_view("123456789").find(first);
      number != std::string_view::npos)
    in.saved = static_cast<int>(number);
  for (const Letters& l : kLetters)
    if (l.any.find(first) != std::string_view::npos) in.*l.key = true;
  if (first == 'p' || first == 'P') (view == BrowserView::preview ? in.friended : in.ping) = true;
}

namespace {
std::string edited(std::string now, std::string_view words, bool erase) {
  if (erase && !now.empty()) {
    while (now.size() > 1 && (static_cast<unsigned char>(now.back()) & 0xc0) == 0x80)
      now.pop_back();
    now.pop_back();
  }
  for (const char c : words)
    if (static_cast<unsigned char>(c) >= ' ' && now.size() < kMostWords) now += c;
  return now;
}

// Under the first free number; a number that has the words already is freed.
void save_words(ServerBrowser& page, std::string& note) {
  const std::string words = page.search();
  if (words.empty()) return;
  const std::array<SavedFilter, 9> saved = page.saved_filters();
  const auto free_or_same = [&](std::string_view of) {
    return static_cast<int>(std::find_if(saved.begin(), saved.end(),
                                         [&](const SavedFilter& f) { return f.words == of; }) -
                            saved.begin());
  };
  int slot = free_or_same(words);
  const bool had = slot < 9;
  if (!had) slot = free_or_same("");
  if (slot >= 9) {
    note = "All nine numbers are taken. Search for one's words and save them again to free it.";
    return;
  }
  const std::string number = std::to_string(slot + 1);
  page.save_filter(slot, capitals(words.substr(0, 16)), had ? "" : words);
  note =
      had ? "Number " + number + " is free again." : "Saved: " + number + " turns it on and off.";
}
}  // namespace

void ServerBrowser::State::press_filters(ServerBrowser& page, const BrowserInput& in) {
  const auto count = static_cast<int>(page.filter_rows().size());
  if (in.back || in.panel) return show(BrowserView::list);
  filter_at = stepped(filter_at, count, page_of(*this), in);
  bool step = in.join || in.left || in.right;
  if (in.moved || in.click) {
    const int under = row_under(*this, in.pointer, filter_top);
    if (under >= 0 && under < count) filter_at = under;
    step = step || (in.click && under >= 0 && under < count);
  }
  if (step) page.step_filter(filter_at, in.left ? -1 : 1);
}

BrowserResult ServerBrowser::input(const BrowserInput& given) {
  State& st = *st_;
  BrowserInput in = given;
  if (std::exchange(st.quick.joined, false)) return BrowserResult::join;
  if (acts(in)) {
    st.after_key.clear();
    st.quick.looking = false;
  }
  if (press_buttons(st, in)) return BrowserResult::door;
  if (st.rows.empty() && st.view == BrowserView::preview) st.show(BrowserView::list);
  if (st.searching && !in.typed.empty()) {  // a letter is a letter here, whatever else it means
    BrowserInput only;
    only.typed = in.typed;
    only.pointer = in.pointer;
    in = only;
  } else if (!st.searching) {
    st.read_letters(in);
  }
  if (in.saved >= 0) toggle_saved(in.saved);
  if (in.refresh && st.opened) {
    refresh();
    return BrowserResult::none;
  }
  if (in.quick) {
    quick_join();
    return std::exchange(st.quick.joined, false) ? BrowserResult::join : BrowserResult::none;
  }
  if (in.routes) {
    st.turn_routes();
    return BrowserResult::none;
  }
  if (st.view == BrowserView::filters) {
    st.press_filters(*this, in);
    return BrowserResult::none;
  }
  if (in.panel) {
    st.show(BrowserView::filters);
    return BrowserResult::none;
  }

  if (st.view == BrowserView::list) {
    if (in.back) {
      if (st.typed.empty() && !st.searching) return BrowserResult::leave;
      set_search("");
      st.searching = false;
      return BrowserResult::none;
    }
    if (in.save) save_words(*this, st.after_key);
    if (in.erase || in.remove || !in.typed.empty()) {
      st.searching = st.searching || (in.erase && !st.typed.empty());
      set_search(edited(in.remove ? "" : st.typed, in.typed, in.erase));
      return BrowserResult::none;
    }
    const bool line_drawn = std::any_of(st.buttons.begin(), st.buttons.end(),
                                        [](const LookButton& b) { return b.press == Press::find; });
    if (in.find || (in.up && st.pick == 0 && line_drawn)) {
      st.searching = true;
      return BrowserResult::none;
    }
    if (st.searching && (in.join || in.down)) {
      st.searching = false;
      return BrowserResult::none;
    }
    if (steps(in) || in.click) st.searching = false;
    if (press_list_keys(st, in)) return BrowserResult::none;
    if (in.preview && st.pick_entry() >= 0) {
      st.show(BrowserView::preview);
      return BrowserResult::none;
    }
  } else {
    if (in.back || in.preview) {
      st.show(BrowserView::list);
      return BrowserResult::none;
    }
    if (in.left || in.right)
      st.player = std::clamp(st.player + (in.right ? 1 : -1), 0,
                             std::max(0, static_cast<int>(preview_order().size()) - 1));
    if (const int who = preview_player(); in.friended && who >= 0)
      toggle_friend(st.list.entries[static_cast<size_t>(st.pick_entry())]
                        .info.roster[static_cast<size_t>(who)]
                        .name);
  }

  if (steps(in)) {
    st.pick = stepped(st.pick, static_cast<int>(st.rows.size()), page_of(st), in);
    st.player = 0;
    return BrowserResult::none;
  }
  if (const int at = st.pick_entry(); at >= 0) {
    if (in.favourite) toggle_favourite(at);
    if (in.wait) press_wait(*this, st, at);
    if (in.favourite || in.wait) return BrowserResult::none;
    const net::ServerEntry& e = st.list.entries[static_cast<size_t>(at)];
    if (in.watch) {
      const std::string how = st.watch_words(e);
      if (how.empty()) {
        st.after_key =
            can_watch() ? "This server can't be watched." : "This game can't watch a match.";
        return BrowserResult::none;
      }
      st.address = net::to_string(e.address);
      if (st.con != nullptr) st.con->append(how);
      return BrowserResult::join;
    }
  }
  bool wants = in.join;
  if (st.view == BrowserView::list && (in.moved || in.click)) {
    const int under = row_under(st, in.pointer, st.top);
    const bool on = under >= 0 && under < static_cast<int>(st.rows.size());
    if (on) st.pick = under;
    wants = on ? wants || in.click : wants && !in.click;
  }
  if (!wants || st.pick_entry() < 0) return BrowserResult::none;
  return st.start_join(*this);
}

BrowserResult ServerBrowser::State::start_join(ServerBrowser& page) {
  join_picked(*this);
  if (k.hops.find)
    page.route_join(address, false);
  else if (con != nullptr)
    con->append("connect " + address);
  return BrowserResult::join;
}

void ServerBrowser::State::turn_routes() {
  if (game.routes.ask == nullptr) {
    after_key = "This game knows no other way to a server.";
    return;
  }
  const bool on = !k.hops.find;
  put("sb_findroutes", on ? "1" : "0");
  routes.finding = routes.ready = routes.started = false;
  routes.table = {};
  routes.told = !on;
  after_key = on ? "Looking for faster ways to the servers." : "Straight to the servers again.";
}

BrowserView ServerBrowser::view() const { return st_->view; }
bool ServerBrowser::searching() const { return st_->searching; }
int ServerBrowser::filter_selected() const { return st_->filter_at; }

std::vector<int> ServerBrowser::preview_order() const {
  const int at = st_->pick_entry();
  if (at < 0) return {};
  const auto& roster = st_->list.entries[static_cast<size_t>(at)].info.roster;
  std::vector<int> order(roster.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
    const net::ServerPlayer& p = roster[static_cast<size_t>(a)];
    const net::ServerPlayer& q = roster[static_cast<size_t>(b)];
    return p.spectator != q.spectator ? q.spectator : p.frags > q.frags;
  });
  return order;
}

int ServerBrowser::preview_player() const {
  const std::vector<int> order = preview_order();
  if (order.empty()) return -1;
  return order[std::min(static_cast<size_t>(std::max(0, st_->player)), order.size() - 1)];
}

int ServerBrowser::first_row(int fits) {
  State& st = *st_;
  fits = std::max(1, fits);
  const auto held = [&](int& top, int pick, int count) {
    if (pick < top) top = pick;
    if (pick >= top + fits) top = pick - fits + 1;
    top = std::clamp(top, 0, std::max(0, count - fits));
    return top;
  };
  if (st.view == BrowserView::filters)
    return held(st.filter_top, st.filter_at, static_cast<int>(filter_rows().size()));
  return held(st.top, st.pick, static_cast<int>(st.rows.size()));
}

void ServerBrowser::take_layout(std::vector<ui::Rect> rows, std::vector<LookButton> buttons) {
  st_->row_boxes = std::move(rows);
  st_->buttons = std::move(buttons);
  st_->faults.clear();
}

}  // namespace ge::browser
