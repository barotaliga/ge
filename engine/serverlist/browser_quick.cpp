// Quick join: the best server the page's search and filters leave, picked and joined by one key or
// the console's quickjoin, the list asked for first when it is old. Those that can't be joined as
// the player is (full, a password, a map he lacks) are counted, and the note says so when nothing
// is left.
//
// ge:summary JOIN A GAME's quick join: which server is best, the wait for answers, why none fits
// ge:keywords server-browser quick-join quickjoin best-server join-now matchmaking nearest
// ge:skill net ui
// ge:test tests/serverlist_quick_test.cpp

#include <functional>
#include <string>
#include <utility>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

constexpr int64_t kOldUs = 120'000'000;   // a list this old is asked for again
constexpr int64_t kEnoughUs = 4'000'000;  // looked this long, the best so far does
constexpr int kKnownMs = 20;              // a favourite or a friend's counts as this much nearer

struct Turned {
  int full{0}, locked{0}, no_map{0}, other{0};
};

// Whether the player can join it as he is; what stops him is counted.
bool fits(const ServerBrowser& page, int index, Turned& no) {
  const net::ServerInfo& s = page.list().entries[static_cast<size_t>(index)].info;
  const ServerFacts f = page.facts(index);
  int* why = nullptr;
  if (s.max_players > 0 && net::people(s) >= s.max_players)
    why = &no.full;
  else if (f.locked)
    why = &no.locked;
  else if (f.map_missing)
    why = &no.no_map;
  else if (!f.needs.empty())
    why = &no.other;
  if (why != nullptr) ++*why;
  return why == nullptr;
}

int ping_of(const ServerBrowser& page, int index) {
  const auto way = page.route_to(index);
  return way && !way->forwarders.empty() ? way->ping_ms
                                         : page.list().entries[static_cast<size_t>(index)].ping_ms;
}

// The less, the better: people first, then how near.
std::pair<bool, int> worth(const ServerBrowser& page, int index) {
  const net::ServerInfo& s = page.list().entries[static_cast<size_t>(index)].info;
  const bool known = page.is_favourite(index) || !page.friends_on(index).empty();
  return {net::people(s) == 0, ping_of(page, index) - (known ? kKnownMs : 0)};
}

std::string why_none(const ServerBrowser& page, const Turned& no) {
  if (page.rows().empty())
    return page.hidden() > 0 ? "No server passes your search and filters." : "No server answered.";
  std::string all;
  const auto add = [&](int n, const char* what) {
    if (n > 0) all += (all.empty() ? "" : ", ") + std::to_string(n) + what;
  };
  add(no.full, " full");
  add(no.locked, " with a password");
  add(no.no_map, " on a map you don't have");
  add(no.other, " asking for something you don't have");
  return all.empty() ? "No server answered." : "No server to join: " + all + ".";
}

}  // namespace

void ServerBrowser::offer(std::function<BrowserGame()> game) { st_->offered = std::move(game); }

bool ServerBrowser::quick_joining() const { return st_->quick.looking; }

void ServerBrowser::quick_join() {
  State& st = *st_;
  if (!st.opened) {
    if (!st.offered || !open(st.offered())) {
      st.after_key = st.note.empty() ? "There is no list of servers to join from." : st.note;
      st.say(st.after_key);
      return;
    }
  }
  if (st.listed_us < 0 || st.now_us - st.listed_us > kOldUs) refresh();
  st.quick = {.looking = true, .since_us = st.now_us};
  st.after_key = "Looking for the best server.";
  st.step_quick(*this);
}

void ServerBrowser::State::step_quick(ServerBrowser& page) {
  if (!quick.looking) return;
  const bool heard = net::server_list_done(list, now_us) && !routes.finding;
  if (!heard && now_us - quick.since_us < kEnoughUs) return;
  rank_shown();
  Turned no;
  int best = -1;
  for (size_t r = 0; r < rows.size(); r++) {
    const int at = rows[r];
    if (!list.entries[static_cast<size_t>(at)].answered || !fits(page, at, no)) continue;
    if (best < 0 || worth(page, at) < worth(page, rows[static_cast<size_t>(best)]))
      best = static_cast<int>(r);
  }
  if (best < 0 && !heard) return;  // somebody may yet answer
  quick.looking = false;
  if (best < 0) {
    after_key = why_none(page, no);
    say(after_key);
    return;
  }
  pick = best;
  const int at = pick_entry();
  const net::ServerInfo& s = list.entries[static_cast<size_t>(at)].info;
  const int on = net::people(s);
  after_key = "Joining " + plain_name(s.name) + ": " +
              (on == 0 ? "nobody on yet" : std::to_string(on) + " playing") + ", " +
              std::to_string(ping_of(page, at)) + " ms.";
  say(after_key);
  start_join(page);
  quick.joined = true;
}

}  // namespace ge::serverlist
