// The server browser page's keys: the letters each is typed by, a game's own in their place, and
// the words told at the foot of each view.
//
// ge:summary The server browser page's keys: letters read off typed text, a game's own, the foot
// ge:keywords server-browser page-keys own-keys key-names foot-keys letter-keys
// ge:skill net ui
// ge:test tests/serverlist_views_test.cpp
#include <algorithm>
#include <array>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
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
    {Press::watch, "t", "T", "SPECTATE", &ServerBrowser::can_watch},
    {Press::preview, " ", "SPACE", "LOOK"},
    {Press::find, "f/", "F", "SEARCH"},
    {Press::save, "k", "K", "KEEP", &ServerBrowser::searched},
    {Press::panel, "v", "V", "FILTERS"},
    {Press::favourite, "l", "L", "FAVOURITE"},
    {Press::wait, "q", "Q", "WAIT", &ServerBrowser::can_wait},
    {Press::quick, "j", "J", "QUICK JOIN"},
    {Press::sort, "", "LEFT/RIGHT", "SORT"},
    {Press::flip, "o", "O", "ORDER"},
    {Press::routes, "x", "X", "ROUTES", &ServerBrowser::knows_routes},
    {Press::columns, "c", "C", "COLUMNS"},
    {Press::refresh, "r", "R", "REFRESH"},
    {Press::friended, "", "N", ""},
    {Press::empty, "e", "E", ""},
    {Press::mode, "m", "M", ""},
    {Press::ping, "p", "P", ""},
};
constexpr char kFriendLetter = 'n';  // in the look at one server alone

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

bool ServerBrowser::searched() const { return !st_->typed.empty(); }

bool ServerBrowser::can_wait() const {
  const int at = st_->pick_entry();
  return at >= 0 && full_house(st_->list.entries[static_cast<size_t>(at)]);
}

std::vector<std::string> ServerBrowser::keys() const {
  const auto told = [this](Press p, const char* does) { return key_words(p) + " " + does; };
  const State& st = *st_;
  if (st.view == BrowserView::columns)
    return {"LEFT/RIGHT MOVE", "ENTER HIDE", told(Press::columns, "DONE")};
  if (st.view == BrowserView::filters) return {"LEFT/RIGHT CHANGE", told(Press::panel, "DONE")};
  std::vector<std::string> out;
  if (st.view == BrowserView::preview) {
    out = {told(Press::join, "JOIN")};
    if (can_watch()) out.push_back(told(Press::watch, "SPECTATE"));
    if (can_wait()) out.push_back(told(Press::wait, "WAIT"));
    const bool rows = st.game.players_by_rows;
    out.insert(out.end(), {rows ? "UP/DOWN PLAYER" : "LEFT/RIGHT PLAYER",
                           rows ? "LEFT/RIGHT SERVER" : "UP/DOWN SERVER",
                           told(Press::friended, "FRIEND"), told(Press::preview, "BACK")});
    return out;
  }
  if (st.searching) return {"ENTER LIST", "ESC CLEAR"};
  for (const Key& k : kKeys)
    if (!k.does.empty() && (k.told == nullptr || (this->*k.told)()))
      out.push_back(key_words(k.press) + " " + std::string(k.does));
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
    if (bool BrowserInput::*field = button_key(press)) in.*field = true;
  };
  for (const auto& [press, name] : game.keys)
    if (name.size() == 1 && small(name[0]) == typed_one) return means(press);
  if (typed_one == kFriendLetter && view == BrowserView::preview &&
      own_key(game, Press::friended) == nullptr)
    return means(Press::friended);
  for (const Key& key : kKeys)
    if (key.letters.find(typed_one) != std::string_view::npos &&
        own_key(game, key.press) == nullptr)
      return means(key.press);
}

}  // namespace ge::serverlist
