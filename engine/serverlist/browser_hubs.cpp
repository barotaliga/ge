// The server browser page's hubs (sb_hubs): each asked at most once a minute while the page is
// open, for the servers with somebody on. What a hub says of a server is laid in the list and the
// index as heard when the server told the hub, never over its own fresher answer, and the server
// is asked as any other (only this machine can measure its ping). The relays and streams a hub
// names stay with the server when its own answer comes.
//
// ge:summary JOIN A GAME's hubs: asked once a minute, laid in the list, relays, a map's still
// ge:keywords server-browser hub-source sb_hubs hub-listing still_url relays streams once-a-minute
// ge:skill net
// ge:test tests/serverlist_hub_servers_test.cpp

#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

constexpr int64_t kHubEveryS = 60;
constexpr size_t kHubMost = size_t{8} << 20;
constexpr std::string_view kHubAsks = "/v1/servers?has_players=1";

}  // namespace

void ServerBrowser::State::name_hubs(const std::vector<std::string>& words) {
  std::vector<HubListing> now;
  for (std::string base : words) {
    while (base.ends_with('/')) base.pop_back();
    net::HttpUrl url;
    if (!net::read_http_url(base, url)) {
      say("sb_hubs: \"" + base + "\" is not a web address.");
      continue;
    }
    now.emplace_back();
    now.back().base = std::move(base);
    // One asked already goes on, with its time: opening the page again asks it no sooner.
    for (HubListing& h : hubs)
      if (h.base == now.back().base) {
        now.back() = std::move(h);
        break;
      }
  }
  hubs = std::move(now);
}

void ServerBrowser::State::step_hubs() {
  const double now_s = static_cast<double>(now_us) / 1e6;
  for (HubListing& h : hubs) {
    if (h.reading.valid()) {
      if (h.reading.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        take_hub(h.reading.get());
      continue;
    }
    const std::string source = "hub " + h.base;
    if (!h.going) {
      const int64_t age = known.source_age(source, unix_s());
      const bool waited = h.asked_us < 0 || now_us - h.asked_us >= kHubEveryS * 1000000;
      if (!waited || (h.asked_us < 0 && age >= 0 && age < kHubEveryS)) continue;
      net::HttpOptions how;
      how.user_agent = game.name;
      how.redirects = 2;
      how.most_bytes = kHubMost;
      how.stall_s = 15;
      net::http_start(h.fetch, h.base + std::string(kHubAsks), how, now_s);
      h.going = true;
      h.asked_us = now_us;
      continue;
    }
    if (!net::http_step(h.fetch, now_s)) continue;
    h.going = false;
    if (h.fetch.state != net::HttpState::done || h.fetch.status >= 400) {
      say("The hub " + h.base + " did not answer: " +
          (h.fetch.state == net::HttpState::done ? net::http_status_text(h.fetch.status)
                                                 : h.fetch.error));
      continue;
    }
    known.source_answered(source, unix_s());
    h.reading = std::async(std::launch::async, [body = std::move(h.fetch.body)] {
      std::vector<HubServer> all;
      read_hub_servers({reinterpret_cast<const char*>(body.data()), body.size()}, all);
      return all;
    });
  }
}

void ServerBrowser::State::take_hub(const std::vector<HubServer>& servers) {
  const int64_t now_s = unix_s();
  for (const HubServer& s : servers) {
    if (!game.hub_game.empty() && s.game != game.hub_game) continue;
    hub_words[net::address_hash(s.address)] = {s.info.relays, s.streams};
    const int64_t then_s = now_s - s.age_s;
    const int had = known.find(s.address);
    const int64_t ours_s = had < 0 ? 0 : known.servers()[static_cast<size_t>(had)].heard_s;
    known.named(s.address, now_s);
    known.heard_of(s.address, s.info, then_s);
    const size_t count = list.entries.size();
    const int at = net::server_list_keep(list, s.address, net::kServerFromMaster, s.info, -1,
                                         net::KeptStand::ask, now_us);
    if (at < 0 || list.entries.size() > count || ours_s >= then_s) continue;
    net::ServerEntry& e = list.entries[static_cast<size_t>(at)];
    if (e.answered) continue;
    e.info = s.info;
    e.more.own_keys = s.info.keys.size();
    e.kept = true;
    if (static_cast<size_t>(at) < cards_of.size()) cards_of[static_cast<size_t>(at)].heard_us = -2;
  }
}

net::ServerInfo ServerBrowser::State::with_relays(const net::ServerEntry& e) const {
  net::ServerInfo info = e.info;
  if (!info.relays.empty()) return info;
  if (const auto hub = hub_words.find(net::address_hash(e.address)); hub != hub_words.end())
    info.relays = hub->second.relays;
  return info;
}

std::string ServerBrowser::still_url(int index) const {
  const State& st = *st_;
  const std::string& map = st.list.entries.at(static_cast<size_t>(index)).info.map;
  if (st.hubs.empty() || st.game.hub_game.empty() || map.empty()) return "";
  return st.hubs.front().base + "/still/" + net::url_escape(st.game.hub_game) + "/" +
         net::url_escape(map) + ".jpg";
}

}  // namespace ge::serverlist
