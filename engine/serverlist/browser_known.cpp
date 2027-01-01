// The server browser page's kept side and its search: the game's index opened, its servers laid
// into the list as the page opens (each to be asked, holding or long silent), the masters and web
// lists due now, what the network says fed back into the index, which servers are asked first, and
// the typed words held against every server.
//
// ge:summary JOIN A GAME's kept servers laid in and fed back, who is asked first, and the search
// ge:keywords server-browser server-index kept-servers stale gentle source-due ask-first search
// ge:keywords server-card typed-words unix-clock
// ge:skill net ui
// ge:test tests/serverlist_known_test.cpp

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

constexpr size_t kCardsAFrame = 64;  // read ahead of a search, so its first letter waits for few

}  // namespace

ServerBrowser::State::Told ServerBrowser::State::told_of(const net::ServerEntry& e) {
  return {e.heard_us, e.info.keys.size(), e.silent};
}

std::string own_master_source(const net::Address& a) { return "nodes " + net::to_string(a); }

int64_t ServerBrowser::State::unix_s() const {
  if (game.unix_now) return game.unix_now();
  using std::chrono::system_clock;
  return std::chrono::duration_cast<std::chrono::seconds>(system_clock::now().time_since_epoch())
      .count();
}

void ServerBrowser::State::open_known() {
  const std::filesystem::path folder = servers_folder();
  const std::string whose = folder.string() + '\n' + game.id;
  if (known_for == whose) return;
  known_for = whose;
  known.open(folder.empty() || game.id.empty() ? std::filesystem::path()
                                               : folder / (game.id + ".servers"));
}

bool ServerBrowser::State::source_asked(std::string_view source, bool pressed) const {
  return words_given || known.source_due(source, unix_s(), pressed);
}

void ServerBrowser::State::choose_sources(bool pressed) {
  list.config.masters = masters;
  std::erase_if(list.config.masters,
                [&](const net::Address& a) { return !source_asked(net::to_string(a), pressed); });
  list.config.own_masters = own_masters;
  std::erase_if(list.config.own_masters, [&](const net::Address& a) {
    return !source_asked(own_master_source(a), pressed);
  });
  // A named server that is known comes in with its last answer (`lay_known`).
  list.config.servers.clear();
  for (const Named& n : named)
    if (known.find(n.address) < 0) list.config.servers.push_back(n.address);
  for (const net::Address& a : game.also)
    if (known.find(a) < 0) list.config.servers.push_back(a);
}

// With every source switched off the page says how to name one, whatever was met before.
bool ServerBrowser::State::has_sources() const {
  return dir_on || !masters.empty() || !own_masters.empty() || !web.empty() || !hubs.empty() ||
         !named.empty() || !game.also.empty() || !list.config.lan.empty();
}

void ServerBrowser::State::lay_known() {
  const int64_t now_s = unix_s();
  const auto lay = [&](const KeptServer& s, uint8_t from, bool always = false) {
    const bool due = always || ask_due(s, now_s);
    if (s.heard_s == 0 && due) {  // nothing to show yet
      net::server_list_add(list, s.address, from, now_us);
      return;
    }
    const net::KeptStand stand = due            ? net::KeptStand::ask
                                 : s.misses > 0 ? net::KeptStand::quiet
                                                : net::KeptStand::holds;
    net::server_list_keep(list, s.address, from, s.info, s.ping_ms, stand, now_us);
  };
  for (const net::Address& a : game.also)
    if (const int at = known.find(a); at >= 0)
      lay(known.servers()[static_cast<size_t>(at)], net::kServerFromNamed, true);
  for (const Named& n : named)
    if (const int at = known.find(n.address); at >= 0)
      lay(known.servers()[static_cast<size_t>(at)], net::kServerFromNamed);
  if (!words_given && has_sources())
    for (const KeptServer& s : known.servers()) lay(s, net::kServerFromCache);
  told.clear();
  masters_told.assign(list.config.masters.size(), 0);
  own_told = 0;
  own_answered.assign(list.config.own_masters.size(), false);
  cards.clear();
  cards_of.clear();
  matches.clear();
  groups.clear();
  find_recent();
  // What was laid in is already in the index.
  for (const net::ServerEntry& e : list.entries) told.push_back(told_of(e));
}

// An open with sources of its own is a look aside: it brings news of the servers known, and what
// else it finds is not kept, or the player's own page would show it from then on.
bool ServerBrowser::State::learns(const net::Address& a) const {
  return !words_given || known.find(a) >= 0;
}

void ServerBrowser::State::feed_known() {
  const int64_t now_s = unix_s();
  for (size_t m = 0; m < list.masters.size() && m < masters_told.size(); m++) {
    const net::ServerList::Master& asked = list.masters[m];
    if (asked.answered && masters_told[m] == 0 && !words_given)
      known.source_answered(net::to_string(list.config.masters[m]), now_s);
    for (size_t& n = masters_told[m]; n < asked.got.size(); n++)
      if (learns(asked.got[n])) known.named(asked.got[n], now_s);
  }
  for (; own_told < list.own.found.size(); own_told++)
    if (list.own.found[own_told].kind == net::NodeKind::game &&
        learns(list.own.found[own_told].address))
      known.named(list.own.found[own_told].address, now_s);
  for (size_t m = 0; m < list.own.masters.size() && m < own_answered.size(); m++)
    if (!own_answered[m] && list.own.masters[m].done && list.own.masters[m].total >= 0) {
      own_answered[m] = true;
      if (!words_given) known.source_answered(own_master_source(list.config.own_masters[m]), now_s);
    }

  told.resize(list.entries.size());
  for (size_t i = 0; i < told.size(); i++) {
    const net::ServerEntry& e = list.entries[i];
    const Told now = told_of(e);
    if (e.heard_us >= 0 && !told[i].same_answer(now) && learns(e.address))
      known.heard(e.address, e.info, e.ping_ms, now_s);
    if (e.silent && !told[i].silent) known.missed(e.address, now_s);
    told[i] = now;
  }
  known.keep_up(now_s);
}

void ServerBrowser::State::ask_first() {
  for (net::ServerEntry& e : list.entries) e.want = net::people(e.info) > 0 ? 1 : 0;
  const size_t from = static_cast<size_t>(std::max(0, top));
  const size_t to = std::min(rows.size(), from + std::max<size_t>(row_boxes.size(), 24));
  for (size_t r = from; r < to; r++) list.entries[static_cast<size_t>(rows[r])].want = 2;
  if (const int at = pick_entry(); at >= 0) list.entries[static_cast<size_t>(at)].want = 3;
}

void ServerBrowser::State::read_cards(size_t most) {
  cards.resize(list.entries.size());
  cards_of.resize(list.entries.size(), Told{-2, 0, false});
  for (size_t i = 0; i < cards.size() && most > 0; i++) {
    const net::ServerEntry& e = list.entries[i];
    if (cards_of[i].same_answer(told_of(e))) continue;
    cards[i] = read_server_card(e.info, e.address, e.ping_ms, game.words);
    cards_of[i] = told_of(e);
    most--;
  }
}

uint32_t ServerBrowser::State::marks_of(int index) const {
  const net::ServerEntry& e = list.entries[static_cast<size_t>(index)];
  uint32_t held = is_named(e.address) ? kMarkFavourite : 0u;
  if ((marks_asked & kMarkRecent) != 0)
    if (const int at = known.find(e.address); at >= 0)
      held |= known.servers()[static_cast<size_t>(at)].joins > 0 ? kMarkRecent : 0u;
  if ((marks_asked & kMarkWatchable) != 0 && !watch_words(e).empty()) held |= kMarkWatchable;
  if ((marks_asked & kMarkDownloads) != 0 && lacks_map(e.info.map)) held |= kMarkDownloads;
  return held;
}

void ServerBrowser::State::apply_search() {
  read_saved();
  std::vector<const ServerQuestion*> asked;
  if (!question.empty()) asked.push_back(&question);
  for (const ServerQuestion& q : saved_asks)
    if (!q.empty()) asked.push_back(&q);
  matches.clear();
  strangers.clear();
  if (asked.empty()) return read_cards(kCardsAFrame);
  read_cards(list.entries.size());
  matches.resize(list.entries.size());
  marks_asked = 0;
  for (const ServerQuestion* q : asked) marks_asked |= marks_in(*q);
  std::erase_if(rows, [&](int i) {
    const ServerCard& card = cards[static_cast<size_t>(i)];
    const uint32_t held = marks_asked == 0 ? 0 : marks_of(i);
    // The typed words come first: a look says where they were found, not where a saved one was.
    for (const ServerQuestion* q : asked) {
      const ServerMatch m = match_server(*q, card, held, friends);
      if (!m.found) return true;
      if (q == &question) matches[static_cast<size_t>(i)] = m;
    }
    return false;
  });
  if (!rows.empty()) return;
  std::vector<const ServerCard*> all;
  all.reserve(cards.size());
  for (const ServerCard& c : cards) all.push_back(&c);
  for (const ServerQuestion* q : asked)
    for (std::string& name : unknown_settings(*q, all)) strangers.push_back(std::move(name));
}

void ServerBrowser::set_search(std::string_view typed) {
  State& st = *st_;
  if (st.typed == typed) return;
  st.typed = typed;
  st.question = read_server_question(typed);
  st.pick = 0;
  st.top = 0;
  if (st.opened) st.rank_shown();
}
const std::string& ServerBrowser::search() const { return st_->typed; }

ServerMatch ServerBrowser::match(int index) const {
  const auto i = static_cast<size_t>(index);
  return index >= 0 && i < st_->matches.size() ? st_->matches[i] : ServerMatch{};
}

bool ServerBrowser::stale(int index) const {
  const net::ServerEntry& e = st_->list.entries[static_cast<size_t>(index)];
  return e.kept && !e.answered;
}

const ServerIndex& ServerBrowser::known() const { return st_->known; }

}  // namespace ge::serverlist
