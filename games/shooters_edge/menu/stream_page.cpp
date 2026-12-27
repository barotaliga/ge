// OPTIONS ▸ STREAMING, built on the menu model (stream_page.hpp).
//
// ge:summary The STREAMING page's rows, the key typed as stars, the presses that start and stop
// ge:keywords stream-page streaming menu stream-key stars rows choices wrap wipe
// ge:skill ui replay
// ge:test tests/shooters_edge_stream_page_test.cpp
#include "shooters_edge/menu/stream_page.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "console/cvar.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
using ui::ItemKind;

namespace {

constexpr size_t kStars = 12;        // the most stars a row shows, whatever the key's length
constexpr size_t kKeptStars = 8;     // a key kept: no hint of how long it is
constexpr size_t kKeyMost = 512;     // longer than any service's
constexpr size_t kSaysChars = 36;    // a line of what the stream does
constexpr size_t kSaysClassic = 26;  // beside a classic menu's plaque
constexpr size_t kSaysLines = 5;
constexpr size_t kPasted = 8;  // letters come at once: a paste, taken without waiting

// A row turned left and right: its setting, and the values it turns through.
struct TurnedRow {
  std::string_view id, cvar, turns;
};
constexpr TurnedRow kTurnedRows[] = {
    {"service", "stream_service", "twitch youtube custom"},
    {"size", "stream_size", "480p 720p 1080p 1440p"},
    {"fps", "stream_fps", "30 60"},
    {"upload", "stream_bitrate", "2500 3500 4500 6000 8000 12000 20000"},
};

std::vector<std::string> turns_of(const TurnedRow& row) {
  std::istringstream words{std::string(row.turns)};
  return {std::istream_iterator<std::string>(words), {}};
}

std::string cased(std::string_view s, bool lower) {
  std::string out(s);
  for (char& c : out)
    c = static_cast<char>(lower ? std::tolower(static_cast<unsigned char>(c))
                                : std::toupper(static_cast<unsigned char>(c)));
  return out;
}

std::string value_of(const ge::console::Console& con, std::string_view name) {
  const ge::console::Cvar* v = con.cvars().find(name);
  return v != nullptr ? v->value : std::string();
}

// A value of a turned row in the words the page shows.
std::string said(const TurnedRow& row, const std::string& value) {
  if (value == "twitch") return "Twitch";
  if (value == "youtube") return "YouTube";
  if (value == "custom") return "Other";
  double kbit = 0;
  if (row.id != "upload" || !ge::console::parse_number(value, kbit)) return value;
  char b[32];
  std::snprintf(b, sizeof b, "%g Mbit/s", kbit / 1000);
  return b;
}

ui::Item turned_row(const TurnedRow& row, const ge::console::Console& con, std::string_view text,
                    std::string hint, bool lower) {
  ui::Item it{.id = std::string(row.id), .text = cased(text, lower), .kind = ItemKind::choice};
  it.hint = std::move(hint);
  std::vector<std::string> turns = turns_of(row);
  const std::string now = value_of(con, row.cvar);
  auto at = std::find(turns.begin(), turns.end(), now);
  // A value the console set is shown last, and stepped off to the others.
  if (at == turns.end()) at = turns.insert(at, now);
  it.choice = static_cast<int>(at - turns.begin());
  for (const std::string& value : turns) it.choices.push_back(said(row, value));
  return it;
}

// `text` in lines of at most `most` letters, broken between words.
std::vector<std::string> wrapped(std::string_view text, size_t most) {
  std::vector<std::string> out;
  while (!text.empty()) {
    size_t n = text.size();
    if (n > most) {
      n = text.rfind(' ', most);
      if (n == std::string_view::npos || n == 0) n = most;
    }
    out.emplace_back(text.substr(0, n));
    text.remove_prefix(n);
    while (text.starts_with(' ')) text.remove_prefix(1);
  }
  return out;
}

}  // namespace

void StreamPage::fill(ui::Menu& menu, const ge::console::Console& con, bool lower, bool classic) {
  using State = StreamView::State;
  ui::Page* p = menu.page(kStreamPage);
  if (p == nullptr) p = &menu.add_page(std::string(kStreamPage), cased("Streaming", lower));
  const std::string focus = p->focus >= 0 && p->focus < static_cast<int>(p->items.size())
                                ? p->items[static_cast<size_t>(p->focus)].id
                                : std::string();
  const StreamView now = desk_.view ? desk_.view() : StreamView{};
  const bool on = now.state != State::off;
  const std::string service = value_of(con, "stream_service");
  std::vector<ui::Item> rows;
  rows.push_back(turned_row(kTurnedRows[0], con, "Service",
                            "Where your viewers watch. Other is a server of your own.", lower));
  if (service == "custom") {
    ui::Item it{.id = "address", .text = cased("Address", lower), .kind = ItemKind::text};
    it.hint = "The server's address, as rtmps://server/app. ENTER sets it.";
    it.most = 200;
    it.entry = address_typed_ ? address_ : value_of(con, "stream_server");
    rows.push_back(std::move(it));
  }
  {
    ui::Item it{.id = "key", .text = cased("Stream key", lower), .kind = ItemKind::text};
    it.hint = now.key_kept ? "Kept on this computer. Paste another to replace it."
                           : "Paste the key from your service's page. It is never shown.";
    it.entry.assign(!key_.empty()  ? std::min(key_.size(), kStars)
                    : now.key_kept ? kKeptStars
                                   : 0,
                    '*');
    rows.push_back(std::move(it));
  }
  rows.push_back(
      turned_row(kTurnedRows[1], con, "Picture size", "How large a picture viewers get.", lower));
  rows.push_back(turned_row(kTurnedRows[2], con, "Pictures a second",
                            "60 moves smoother and needs more upload.", lower));
  rows.push_back(turned_row(kTurnedRows[3], con, "Upload",
                            "The most of your upload the picture takes. Twitch takes 6 at most.",
                            lower));
  for (ui::Item& it : rows) it.disabled = on;  // a stream keeps what it started with
  rows.push_back({.id = "gap", .kind = ItemKind::label});
  rows.push_back({.id = "go",
                  .text = cased(on ? "Stop streaming" : "Start streaming", lower),
                  .hint = on ? "Ends the stream. The service is told."
                             : "Viewers see this window and hear what you hear, not your "
                               "microphone.",
                  .disabled = now.state == State::ending,
                  .prominent = true});
  if (now.key_kept && !on)
    rows.push_back({.id = "forget",
                    .text = cased("Forget the key", lower),
                    .hint = "Takes the key kept for this service off this computer."});
  const std::string& says = !note_.empty() ? note_ : now.says;
  std::vector<std::string> lines = wrapped(says, classic ? kSaysClassic : kSaysChars);
  if (lines.size() > kSaysLines) lines.resize(kSaysLines);
  if (!lines.empty()) rows.push_back({.id = "gap2", .kind = ItemKind::label});
  for (size_t i = 0; i < lines.size(); i++)
    rows.push_back(
        {.id = "says" + std::to_string(i), .text = std::move(lines[i]), .kind = ItemKind::label});
  rows.push_back({.id = "back", .text = cased("Back", lower), .kind = ItemKind::back});
  rows.back().disabled = classic;
  p->items = std::move(rows);
  p->focus = -1;
  for (size_t i = 0; i < p->items.size(); i++)
    if (p->items[i].id == focus && p->items[i].stop()) p->focus = static_cast<int>(i);
  if (p->focus >= 0 || focus.empty()) return;
  // Its row went or cannot be used now: START or STOP, else the first that can.
  for (size_t i = p->items.size(); i-- > 0;)
    if (p->items[i].stop() && (p->focus < 0 || p->items[i].id == "go" ||
                               p->items[static_cast<size_t>(p->focus)].id != "go"))
      p->focus = static_cast<int>(i);
}

void StreamPage::take_typed(const ui::Menu& menu, ui::MenuInput& in) {
  const ui::Item* row = menu.focused();
  if (!owns(menu.top().id) || row == nullptr || row->id != "key" || row->disabled) return;
  for (; in.erase > 0; in.erase--)
    if (!key_.empty()) key_.pop_back();
  if (in.typed.empty()) return;
  key_.reserve(kKeyMost);  // never moved, so no copy of it stays behind
  for (const char c : in.typed)
    if (static_cast<unsigned char>(c) > ' ' && key_.size() < kKeyMost) key_ += c;
  std::fill(in.typed.begin(), in.typed.end(), '\0');
  in.typed.clear();
  note_.clear();
}

void StreamPage::event(const ui::MenuEvent& e, ui::Menu& menu, ge::console::Console& con) {
  if (e.kind == ui::EventKind::opened) {
    note_.clear();
    if (desk_.look) desk_.look();
    // The key is kept already: one more press starts it.
    if (desk_.view && desk_.view().key_kept) menu.focus("go");
    return;
  }
  if (e.kind == ui::EventKind::closed) {
    leave();
    return;
  }
  const ui::Page* page = menu.page(kStreamPage);
  const ui::Item* it = page != nullptr ? page->find(e.item) : nullptr;
  if (it == nullptr) return;
  if (e.kind == ui::EventKind::changed) {
    if (e.item == "address") {
      const size_t before =
          address_typed_ ? address_.size() : value_of(con, "stream_server").size();
      const bool pasted = it->entry.size() >= before + kPasted;
      address_ = it->entry;
      address_typed_ = true;
      if (pasted) take_address(menu, con);  // a key may have come with it: off the screen
      return;
    }
    for (const TurnedRow& c : kTurnedRows) {
      if (c.id != e.item || it->choice < 0) continue;
      const std::vector<std::string> turns = turns_of(c);
      const size_t turned = static_cast<size_t>(it->choice);
      if (turned >= turns.size()) continue;
      con.cvars().set(c.cvar, turns[turned], ge::console::Source::local);
      note_.clear();
      if (c.id == "service") {
        wipe();  // a key half typed was for the other service
        if (desk_.look) desk_.look();
      }
    }
    return;
  }
  if (e.kind != ui::EventKind::activated) return;
  if (e.item == "key") {
    take_key();
  } else if (e.item == "address") {
    take_address(menu, con);
  } else if (e.item == "forget") {
    wipe();
    if (desk_.forget) note_ = desk_.forget();
  } else if (e.item == "go") {
    if (desk_.view && desk_.view().state != StreamView::State::off) {
      if (desk_.stop) desk_.stop();
      return;
    }
    if (address_typed_) take_address(menu, con);
    take_key();
    note_.clear();
    if (desk_.start) desk_.start();
  }
}

void StreamPage::after(ui::Menu& menu, std::string_view page_before, std::string_view item_before,
                       ge::console::Console& con) {
  if (page_before != kStreamPage || !owns(menu.top().id)) return;
  const ui::Item* now = menu.focused();
  if (now != nullptr && now->id == item_before) return;
  if (item_before == "key") take_key();
  if (item_before == "address") take_address(menu, con);
}

void StreamPage::take_key() {
  if (key_.empty()) return;
  if (desk_.keep) note_ = desk_.keep(key_);
  wipe();
}

void StreamPage::take_address(ui::Menu& menu, ge::console::Console& con) {
  if (!address_typed_) return;
  const bool some = !address_.empty();
  con.cvars().set("stream_server", address_, ge::console::Source::local);
  address_typed_ = false;
  address_.clear();
  if (some && value_of(con, "stream_server").empty())
    note_ = "That is no address to stream to. One looks like rtmps://server/app.";
  if (ui::Page* p = menu.page(kStreamPage); p != nullptr)
    if (ui::Item* it = p->find("address"); it != nullptr)
      it->entry = value_of(con, "stream_server");
  if (desk_.look) desk_.look();
}

void StreamPage::leave() {
  wipe();
  address_typed_ = false;
  address_.clear();
  note_.clear();
}

void StreamPage::wipe() {
  volatile char* at = key_.data();
  for (size_t i = 0; i < key_.size(); i++) at[i] = 0;
  key_.clear();
}

}  // namespace shooters_edge::menu
