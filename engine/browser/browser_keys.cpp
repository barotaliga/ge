// The server browser page's keys: the letters each is typed by, a game's own in their place, and
// the words told at the foot of each view.
//
// ge:summary The server browser page's keys: letters read off typed text, a game's own, the foot
// ge:keywords server-browser page-keys own-keys key-names foot-keys letter-keys
// ge:skill net ui
// ge:test tests/browser_views_test.cpp
#include <algorithm>
#include <array>

#include "browser/browser_state.hpp"

namespace ge::browser {
namespace {

struct Key {
  Press press;
  std::string_view letters;  // that it is typed by; "" for a key with a name
  std::string_view name;
  std::string_view does;                          // on the list; "": not told
  bool (ServerBrowser::*told)() const = nullptr;  // null: always
};
constexpr Key kKeys[] = {
    {Press::join, "", "ENTER", "JOIN"},
    {Press::watch, "w", "W", "WATCH", &ServerBrowser::can_watch},
    {Press::preview, " ", "SPACE", "LOOK"},
    {Press::quick, "j", "J", "JOIN THE BEST"},
    {Press::find, "f/", "F", "FIND"},
    {Press::panel, "", "TAB", "FILTERS"},
    {Press::columns, "c", "C", "COLUMNS"},
    {Press::sort, "", "LEFT/RIGHT/O", "SORT"},
    {Press::favourite, "b", "B", "FAVOURITE"},
    {Press::wait, "a", "A", "WAIT FOR A PLACE"},
    {Press::refresh, "r", "R", "REFRESH"},
    {Press::routes, "x", "X", "ROUTES", &ServerBrowser::knows_routes},
    {Press::save, "s", "S", ""},
    {Press::flip, "o", "O", ""},
    {Press::empty, "e", "E", ""},
    {Press::mode, "m", "M", ""},
    {Press::ping, "p", "P", ""},
};

char small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

const std::string* own_key(const BrowserGame& game, Press press) {
  for (const auto& [which, name] : game.keys)
    if (which == press) return &name;
  return nullptr;
}

}  // namespace

std::string ServerBrowser::key_words(Press press) const {
  if (const std::string* own = own_key(st_->game, press)) return *own;
  for (const Key& k : kKeys)
    if (k.press == press) return std::string(k.name);
  return {};
}

std::vector<std::string> ServerBrowser::keys() const {
  const auto told = [this](Press p, const char* does) { return key_words(p) + " " + does; };
  const State& st = *st_;
  std::vector<std::string> out;
  if (st.view == BrowserView::columns)
    return {"LEFT/RIGHT MOVE", "ENTER SHOW OR HIDE", told(Press::columns, "DONE")};
  if (st.view == BrowserView::filters)
    return {"LEFT/RIGHT CHANGE", "1-9 SAVED SEARCHES", "ESC BACK"};
  if (st.view == BrowserView::preview) {
    out = {told(Press::join, "JOIN")};
    if (can_watch()) out.push_back(told(Press::watch, "WATCH"));
    out.insert(out.end(),
               {"UP/DOWN SERVER", "LEFT/RIGHT PLAYER", key_words(Press::ping) + " FRIEND",
                told(Press::wait, "WAIT FOR A PLACE"), "ESC BACK"});
    return out;
  }
  if (st.searching) return {"ENTER BACK TO THE LIST", "DELETE CLEARS", "ESC BACK"};
  for (const Key& k : kKeys)
    if (!k.does.empty() && (k.told == nullptr || (this->*k.told)()))
      out.push_back(key_words(k.press) + " " + std::string(k.does));
  if (!st.typed.empty()) out.push_back(told(Press::save, "SAVE THE SEARCH"));
  out.emplace_back("ESC BACK");
  return out;
}

// The keys with a letter, off the text typed: the first one alone, a frame has time for no more.
void ServerBrowser::State::read_letters(BrowserInput& in) {
  if (in.typed.empty()) return;
  const char typed_one = small(in.typed.front());
  in.typed.clear();
  if (typed_one >= '1' && typed_one <= '9') in.saved = typed_one - '1';
  const auto means = [&](Press press) {
    if (press == Press::ping && view == BrowserView::preview) press = Press::friended;
    if (bool BrowserInput::*field = button_key(press)) in.*field = true;
  };
  for (const auto& [press, name] : game.keys)
    if (name.size() == 1 && small(name[0]) == typed_one) return means(press);
  for (const Key& key : kKeys)
    if (key.letters.find(typed_one) != std::string_view::npos &&
        own_key(game, key.press) == nullptr)
      return means(key.press);
}

}  // namespace ge::browser
