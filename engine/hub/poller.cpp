// The hub's poller, defined: the list round, the status asks and their cookie round, the index.
//
// ge:summary The hub's poller defined: the list round, status asks with their cookies, drops
// ge:keywords hub poller list status cookie retry drop index
// ge:skill net
// ge:test tests/hub_poller_test.cpp
#include "hub/poller.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "hops/forward/forward.hpp"
#include "hub/browse.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

uint64_t draw64(uint64_t& state) {
  uint64_t x = (state += 0x9e3779b97f4a7c15ull);
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
  x ^= x >> 31;
  return x ? x : 1;
}

}  // namespace

uint64_t record_hash(const gn::Status& s) {
  uint8_t buf[gn::kMaxDatagram];
  const size_t n = gn::status_write(s, buf, sizeof buf);
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < n; i++) h = (h ^ buf[i]) * 1099511628211ull;
  return h;
}

namespace {

int64_t period(const Poller& p, const HubNode& n) {
  // A server named by hand that has not answered yet (a match not hosted yet) is looked for often.
  if (n.pinned && n.heard_us < 0) return p.config.busy_us;
  // A browsed server that never gave the engine's record is not one of ours: asked now and then.
  if (n.browsed && n.own_us < 0) return 10 * p.config.status_us;
  return n.have && humans(n.status) > 0 ? p.config.busy_us : p.config.status_us;
}

void send_ask(Poller& p, gn::Transport& t, HubNode& n, int64_t now_us) {
  uint8_t ask[gn::kStatusAskSize];
  // A forwarder answers on the forward's own protocol, whatever game it serves.
  const uint32_t protocol =
      n.kind == gn::NodeKind::forward ? ge::forward::forward_protocol() : p.config.protocol;
  gn::status_ask(protocol, n.nonce, n.cookie, ask);
  gn::transport_send(t, n.address, ask, sizeof ask, now_us);
  n.asked_us = now_us;
  p.stats.asks++;
}

HubNode* find(Poller& p, const gn::Address& a) {
  for (HubNode& n : p.nodes) {
    if (n.address == a) return &n;
  }
  return nullptr;
}

// The finished list read into the index: listed flags, new nodes added at once.
void take_list(Poller& p, int64_t now_us) {
  for (HubNode& n : p.nodes) n.listed = n.pinned;
  for (const gn::MasterEntry& e : p.query.found) {
    if ((gn::kind_bit(e.kind) & p.config.kinds) == 0 || e.protocol != p.config.protocol) continue;
    p.stats.list_entries++;
    HubNode* n = find(p, e.address);
    if (!n) {
      if (static_cast<int>(p.nodes.size()) >= p.config.max_nodes) continue;
      p.nodes.push_back({});
      n = &p.nodes.back();
      n->address = e.address;
      n->first_us = now_us;
      n->due_us = now_us;
      n->nonce = draw64(p.rng);
      p.stats.added++;
      p.serial++;
    } else if (n->browsed) {  // the engine's master lists it now: its own record from here on
      n->browsed = false;
      n->due_us = now_us;
      n->nonce = draw64(p.rng);
      p.serial++;
    }
    n->kind = e.kind;
    n->version = e.version;
    n->listed = true;
  }
  p.stats.lists++;
  p.listed_us = now_us;
  p.querying = false;
  p.next_list_us = now_us + p.config.list_us;
}

}  // namespace

int humans(const gn::Status& s) {
  int n = 0;
  for (const gn::StatusPlayer& pl : s.players) {
    if ((pl.flags & (gn::kPlayerBot | gn::kPlayerSpectator | gn::kPlayerViewer)) == 0) n++;
  }
  return n;
}

void poller_init(Poller& p, const PollerConfig& config, int64_t now_us) {
  p.config = config;
  p.query = {};
  p.querying = false;
  p.started_us = now_us;
  p.next_list_us = now_us;
  p.listed_us = -1;
  p.nodes.clear();
  p.stats = {};
  p.serial = 0;
  p.rng = config.seed * 0x2545f4914f6cdd1dull + 11;
  for (const gn::Address& a : config.servers) {
    if (static_cast<int>(p.nodes.size()) >= config.max_nodes) break;
    HubNode n;
    n.address = a;
    n.first_us = now_us;
    n.due_us = now_us;
    n.nonce = draw64(p.rng);
    n.pinned = true;
    n.listed = true;
    p.nodes.push_back(std::move(n));
  }
}

bool poller_pin(Poller& p, const gn::Address& address, int64_t now_us) {
  for (HubNode& n : p.nodes) {
    if (!(n.address == address)) continue;
    n.pinned = true;
    n.started = true;
    n.listed = true;
    return true;
  }
  if (static_cast<int>(p.nodes.size()) >= p.config.max_nodes) return false;
  HubNode n;
  n.address = address;
  n.first_us = now_us;
  n.due_us = now_us;
  n.nonce = draw64(p.rng);
  n.pinned = true;
  n.started = true;
  n.listed = true;
  p.nodes.push_back(std::move(n));
  p.serial++;
  return true;
}

void poller_unpin(Poller& p, const gn::Address& address) {
  const size_t before = p.nodes.size();
  std::erase_if(p.nodes, [&](const HubNode& n) { return n.pinned && n.address == address; });
  if (p.nodes.size() != before) p.serial++;
}

bool record_shown(const Poller& p, const gn::Status& s) {
  // A forward carries any game and its record names none: visitors play
  // through it whatever is shown.
  return s.kind == gn::NodeKind::forward || !p.config.shown || p.config.shown(s);
}

bool node_carried(const HubNode& n) {
  if (n.kind == gn::NodeKind::game) return !n.status.streams.empty();
  if (n.kind != gn::NodeKind::tv) return false;
  return std::any_of(n.status.keys.begin(), n.status.keys.end(),
                     [](const auto& kv) { return kv.first == kSourceKey && !kv.second.empty(); });
}

namespace {
// How good a broadcast is to open from a server's card: a browser's picture first, then a choice
// of whom to follow.
int worth_watching(const gn::Status& s) {
  int worth = 0;
  for (const auto& [k, v] : s.keys) {
    if (k == "web" && !v.empty()) worth += 2;
    if (k == kViewsKey && v == "all") worth += 1;
  }
  return worth;
}
}  // namespace

void poller_attach_broadcasts(Poller& p) {
  for (HubNode& n : p.nodes) {
    std::erase_if(n.status.streams,
                  [](const gn::StatusStream& st) { return (st.flags & kStreamNamedByNode) != 0; });
  }
  std::vector<const HubNode*> nodes;
  for (const HubNode& n : p.nodes)
    if (n.have && n.kind == gn::NodeKind::tv) nodes.push_back(&n);
  std::stable_sort(nodes.begin(), nodes.end(), [](const HubNode* a, const HubNode* b) {
    return worth_watching(a->status) > worth_watching(b->status);
  });
  for (const HubNode* node : nodes) {
    const HubNode& tv = *node;
    std::string source, viewers, delay;
    for (const auto& [k, v] : tv.status.keys) {
      if (k == kSourceKey) source = v;
      if (k == "viewers") viewers = v;
      if (k == "delay_s") delay = v;
    }
    gn::Address server;
    if (source.empty() || !gn::parse_address(source, server)) continue;
    const bool here = server.family == gn::Family::ipv4 &&
                      (server.bytes[0] == 127 || (server.bytes[0] | server.bytes[1] |
                                                  server.bytes[2] | server.bytes[3]) == 0);
    if (here) {
      const uint16_t port = server.port;
      server = tv.address;
      server.port = port;
    }
    for (HubNode& n : p.nodes) {
      if (n.kind != gn::NodeKind::game || !(n.address == server)) continue;
      if (n.status.streams.size() >= static_cast<size_t>(gn::kStatusMaxRows)) break;
      gn::StatusStream st;
      st.node = tv.address;
      st.stream = 1;
      st.viewers = static_cast<uint16_t>(std::clamp(std::atoi(viewers.c_str()), 0, 65535));
      st.delay_s = static_cast<uint16_t>(std::clamp(std::atoi(delay.c_str()), 0, 65535));
      st.flags = kStreamNamedByNode;
      n.status.streams.push_back(st);
      break;
    }
  }
}

bool loopback(const gn::Address& a) {
  if (a.family == gn::Family::ipv4) return a.bytes[0] == 127;
  if (a.family != gn::Family::ipv6) return false;
  for (int i = 0; i < 15; i++) {
    if (a.bytes[i] != 0) return false;
  }
  return a.bytes[15] == 1;
}

gn::Address asking_from(const gn::Address& served) {
  return loopback(served) ? gn::ipv4(0, 0, 0, 0, served.port) : served;
}

std::vector<std::string> poller_silent(Poller& p) {
  std::vector<std::string> lines;
  for (HubNode& n : p.nodes) {
    if (!n.silent || n.silence_told || !n.pinned || loopback(n.address)) continue;
    n.silence_told = true;
    lines.push_back(gn::to_string(n.address) +
                    ", a server named by hand, does not answer, so no page shows it; next: check "
                    "its address and that its UDP port is open");
  }
  return lines;
}

void poller_update(Poller& p, gn::Transport& t, int64_t now_us) {
  if (!p.querying && now_us >= p.next_list_us && !p.config.masters.empty()) {
    gn::MasterQueryConfig qc;
    qc.masters = p.config.masters;
    qc.protocol = p.config.protocol;
    qc.kinds = p.config.kinds;
    qc.seed = draw64(p.rng);
    gn::master_query_start(p.query, qc, now_us);
    p.querying = true;
  }
  if (p.querying) {
    gn::master_query_update(p.query, t, now_us);
    if (p.query.done) take_list(p, now_us);
  }

  // A server named by hand gone silent too long is shown no more, and looked for often again.
  for (HubNode& n : p.nodes) {
    if (!n.pinned || n.heard_us < 0 || now_us - n.heard_us <= p.config.drop_us) continue;
    n.have = n.hidden = false;
    n.heard_us = -1;
    n.status = {};
    p.serial++;
  }
  // Drop what no master lists and has been silent too long.
  const size_t before = p.nodes.size();
  p.nodes.erase(std::remove_if(p.nodes.begin(), p.nodes.end(),
                               [&](const HubNode& n) {
                                 if (n.browsed || n.pinned) return false;  // kept elsewhere
                                 const int64_t last = n.heard_us >= 0 ? n.heard_us : n.first_us;
                                 return !n.listed && now_us - last > p.config.drop_us;
                               }),
                p.nodes.end());
  if (p.nodes.size() != before) {
    p.stats.dropped += before - p.nodes.size();
    p.serial++;
  }

  for (HubNode& n : p.nodes) {
    if (n.browsed && !n.both) continue;
    if (n.asked_us >= 0) {
      if (now_us - n.asked_us < p.config.retry_us) continue;
      if (n.tries >= p.config.tries) {  // no answer: its next turn
        n.asked_us = -1;
        n.tries = 0;
        n.cookie = 0;
        n.silent = n.heard_us < 0;
        n.due_us = now_us + period(p, n);
        continue;
      }
      n.tries++;
      send_ask(p, t, n, now_us);
    } else if (now_us >= n.due_us) {
      if (n.nonce == 0) n.nonce = draw64(p.rng);  // a browsed node's first
      n.tries = 1;
      send_ask(p, t, n, now_us);
    }
  }
  poller_attach_broadcasts(p);
  // A match on a broadcast is asked at the busy pace whoever plays it: its Watch page is open, or
  // may be. Said here, since a record just read has no broadcast laid on it yet.
  for (HubNode& n : p.nodes)
    if (node_carried(n)) n.due_us = std::min(n.due_us, now_us + p.config.busy_us);
}

bool poller_looking(const Poller& p, int64_t now_us) {
  if (now_us - p.started_us >= kPollerLookUs) return false;
  if (!p.config.masters.empty() && p.stats.lists < 2) return true;
  return std::any_of(p.nodes.begin(), p.nodes.end(), [](const HubNode& n) {
    return n.kind == gn::NodeKind::forward && n.heard_us < 0 && !n.silent;
  });
}

bool poller_read(Poller& p, gn::Transport& t, const uint8_t* data, size_t size,
                 const gn::Address& from, int64_t now_us) {
  if (p.querying && gn::master_query_read(p.query, data, size, from, now_us)) {
    if (p.query.done) take_list(p, now_us);
    return true;
  }
  HubNode* n = find(p, from);
  if (!n || n->asked_us < 0) {
    p.stats.stray++;
    return false;
  }
  uint64_t cookie = n->cookie;
  gn::Status s;
  switch (gn::status_read_reply(data, size, n->nonce, cookie, s)) {
    case gn::StatusReply::none:
      p.stats.stray++;
      return false;
    case gn::StatusReply::cookie:
      p.stats.cookies++;
      n->cookie = cookie;
      send_ask(p, t, *n, now_us);  // the record's ask, at once
      return true;
    case gn::StatusReply::status:
      break;
  }
  p.stats.records++;
  if (n->browsed) {  // the browse's node: laid over its record at the next `browse_update`
    n->own = std::move(s);
    n->own_us = now_us;
    n->own_new = true;
    n->asked_us = -1;
    n->tries = 0;
    n->nonce = draw64(p.rng);
    n->due_us = now_us + period(p, *n);
    return true;
  }
  const uint64_t h = record_hash(s);
  if (!n->have || h != n->record_hash) {
    n->changes++;
    p.stats.changes++;
    p.serial++;
  }
  n->record_hash = h;
  if (!n->have || s.phase != n->status.phase) n->phase_us = now_us;
  // A team named without its colour would be drawn black.
  for (size_t i = 0; i < s.teams.size(); i++)
    if (s.teams[i].colour == 0) s.teams[i].colour = team_rgb(s.teams[i].name, i);
  n->status = std::move(s);
  // A node pinned by hand has no master's list to say its kind: its record says it.
  if (n->pinned) n->kind = n->status.kind;
  n->hidden = !n->started && !record_shown(p, n->status);
  n->have = !n->hidden;
  poller_attach_broadcasts(p);
  n->heard_us = now_us;
  n->asked_us = -1;
  n->tries = 0;
  n->nonce = draw64(p.rng);
  n->due_us = now_us + period(p, *n);
  return true;
}

void poller_pump(Poller& p, gn::Transport& t, int64_t now_us) {
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  int n = 0;
  while ((n = gn::transport_receive(t, buf, sizeof buf, from, now_us)) >= 0) {
    poller_read(p, t, buf, static_cast<size_t>(n), from, now_us);
  }
  poller_update(p, t, now_us);
}

const HubNode* poller_find(const Poller& p, const gn::Address& address) {
  for (const HubNode& n : p.nodes) {
    if (n.address == address) return &n;
  }
  return nullptr;
}

int poller_count(const Poller& p, uint8_t kinds) {
  int c = 0;
  for (const HubNode& n : p.nodes) c += n.have && (gn::kind_bit(n.kind) & kinds) ? 1 : 0;
  return c;
}

const HubNode* poller_page_forward(const Poller& p, const gn::Address& server) {
  const HubNode* best = nullptr;
  for (const HubNode& n : p.nodes) {
    if (!n.have || n.kind != gn::NodeKind::forward) continue;
    bool transport = false, socket = false;
    for (const auto& [k, v] : n.status.keys) {
      transport = transport || (k == ge::forward::kWebTransportKey && !v.empty());
      socket = socket || (k == ge::forward::kWebSocketKey && !v.empty());
    }
    transport = transport && !ge::forward::status_cert(n.status).empty();
    if (!(transport || socket) || !ge::forward::status_reaches(n.status, server)) continue;
    if (best == nullptr || n.status.players.size() < best->status.players.size()) best = &n;
  }
  return best;
}

}  // namespace ge::hub
