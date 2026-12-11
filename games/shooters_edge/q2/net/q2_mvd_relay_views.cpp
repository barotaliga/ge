// Quake II's multiview relay, the viewers' faces and views (q2_mvd_relay.hpp): the faces'
// pipes, the layouts drawn (the Waiting Room, the Channel Chooser, the lists), a viewer's view
// of a channel, chase, follow, autofollow, talk and fwd.
//
// ge:summary Quake II relay's viewers: faces, layouts, views, chase, follow, autofollow, talk
// ge:keywords waiting-room channel-chooser follow chase autofollow observe say flood_msgs fwd
// ge:keywords layout
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_mvd_relay_test.cpp
#include "shooters_edge/q2/net/q2_mvd_relay_viewers_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_mvd_relay_viewers;

namespace detail::q2_mvd_relay_viewers {

// --- the faces ---

bool pipe_send(void* ctx, const gn::Address& to, const uint8_t* data, size_t size) {
  auto* v = static_cast<Q2RelayView*>(ctx);
  return gn::transport_send(*v->relay->port, to, data, size,
                            static_cast<int64_t>(v->relay->now * 1e6));
}

int pipe_receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
  auto* v = static_cast<Q2RelayView*>(ctx);
  if (v->inbox.empty()) return -1;
  auto [addr, bytes] = std::move(v->inbox.front());
  v->inbox.pop_front();
  from = addr;
  const size_t n = std::min(capacity, bytes.size());
  std::memcpy(buffer, bytes.data(), n);
  return static_cast<int>(n);
}

std::unique_ptr<Q2RelayView> make_view(Q2Relay& r, int max_viewers) {
  auto v = std::make_unique<Q2RelayView>();
  v->relay = &r;
  gn::DatagramPipe p;
  p.send = pipe_send;
  p.receive = pipe_receive;
  p.ctx = v.get();
  gn::open_pipe_transport(v->port, p);
  Q2TvConfig fc;
  fc.name = r.cfg.hostname;
  fc.max_viewers = max_viewers;
  fc.password = r.cfg.password;
  fc.timeout = r.cfg.viewer_timeout;
  fc.attract_loop = 0;
  q2_tv_start(v->face, v->port, fc);
  Q2RelayView* raw = v.get();
  v->face.on_command = [&r, raw](Q2Viewer& q, const std::string& line) {
    command(r, *raw, q, line);
  };
  v->face.on_begin = [&r, raw](Q2Viewer& q) { begun(r, *raw, q); };
  return v;
}

// The blocks a conversion gave (each its length, then its bytes) to the face.
void to_face(Q2RelayView& v, const std::vector<uint8_t>& out) {
  size_t at = 0;
  while (at + 4 <= out.size()) {
    int32_t len = 0;
    std::memcpy(&len, out.data() + at, 4);
    at += 4;
    if (len < 0 || at + size_t(len) > out.size()) break;
    q2_tv_block(v.face, std::span<const uint8_t>(out.data() + at, size_t(len)));
    at += size_t(len);
  }
}

Q2RelayViewer* record_of(Q2Relay& r, const Q2Viewer& q) {
  const auto it = r.viewers.find(key_of(q.address, q.qport));
  return it == r.viewers.end() ? nullptr : &it->second;
}

Q2TvFace& face_of(Q2Relay& r, Q2RelayViewer& rec) {
  return rec.view ? rec.view->face : r.room->face;
}

Q2Viewer* viewer_of(Q2Relay& r, Q2RelayViewer& rec) {
  return q2_tv_find(face_of(r, rec), rec.addr, rec.qport);
}

// The level the channel's reader stands at (its players and their names).
bool level_of(const Q2Channel& c, sv::Mvd2Level& level) {
  return client::mvd2_reader_level(c.base, level);
}

std::string player_name(const sv::Mvd2Level& level, int slot) {
  const size_t cs = size_t(kCsPlayerSkins) + size_t(slot);
  if (cs >= level.config_strings.size()) return "";
  std::string s = level.config_strings[cs];
  if (const size_t bs = s.find('\\'); bs != std::string::npos) s.resize(bs);
  return s;
}

// A player in the game: the recorder's own spectator is no one to chase.
bool playing(const sv::Mvd2Level& level, int slot) {
  return slot >= 0 && slot != level.observer && size_t(slot) < level.base.players.size() &&
         level.base.players[size_t(slot)].in;
}

int players_in(const sv::Mvd2Level& level) {
  int n = 0;
  for (int i = 0; i < static_cast<int>(level.base.players.size()); i++) n += playing(level, i);
  return n;
}

std::vector<const Q2Channel*> listed_channels(const Q2Relay& r) {
  std::vector<const Q2Channel*> out;
  for (const auto& c : r.channels)
    if (c->have_state) out.push_back(c.get());
  return out;
}

int spectators_on(const Q2Relay& r, int chan) {
  int n = 0;
  for (const auto& [key, rec] : r.viewers) n += rec.chan == chan ? 1 : 0;
  return n;
}

// The player most viewers of `chan` follow; -1 when none follows anyone.
int most_followed(const Q2Relay& r, int chan) {
  std::map<int, int> counts;
  for (const auto& [key, rec] : r.viewers)
    if (rec.chan == chan && rec.target >= 0) counts[rec.target]++;
  int best = -1, most = 0;
  for (const auto& [slot, n] : counts)
    if (n > most) {
      best = slot;
      most = n;
    }
  return best;
}

// --- layouts ---

std::string chooser(const Q2Relay& r, const Q2RelayViewer& rec) {
  std::string t =
      "xv 32 yv 8 picn inventory xv 240 yv 172 string2 \"" + r.cfg.version +
      "\" xv 0 yv 32 cstring \"[ Channel Chooser ]\" xv 64 yv 48 string2 \"Name         "
      "Map     S/P\" yv 56 string \"------------ ------- ---\" ";
  const std::vector<const Q2Channel*> list = listed_channels(r);
  if (list.empty()) {
    if (r.active)
      t += "yv 72 string \" No active channels.\" yv 80 string \" Please wait until players\" "
           "yv 88 string \" connect.\"";
    else
      t += "yv 72 string \" Traffic saving mode.\" yv 80 string \" Press any key to wake\" "
           "yv 88 string \" this server up.\"";
    return t;
  }
  int y = 64;
  for (size_t i = 0; i < list.size() && i < 13; i++, y += 8) {
    const Q2Channel& c = *list[i];
    sv::Mvd2Level level;
    const int plr = level_of(c, level) ? players_in(level) : 0;
    char row[96];
    std::snprintf(row, sizeof row, "%-12.12s %-7.7s %d/%d", c.name.c_str(), c.map.c_str(),
                  spectators_on(r, c.id), plr);
    if (static_cast<int>(i) == rec.cursor)
      t += "xv 56 yv " + std::to_string(y) + " string \"\x0d\" ";
    t += "xv 64 yv " + std::to_string(y) + (c.id == rec.chan ? " string2 \"" : " string \"") + row +
         "\" ";
  }
  return t;
}

const char* yes_no(bool b) { return b ? "Yes" : "No"; }

std::string menu(const Q2Relay& r, const Q2RelayViewer& rec) {
  const Q2Channel* c = nullptr;
  for (const auto& ch : r.channels)
    if (ch->id == rec.chan) c = ch.get();
  const int fov = (rec.uf & kUfOwnFov) ? 1 : (rec.uf & kUfPlayerFov) ? 2 : 0;
  static const char* const kFov[] = {"Default", "Yes", "No"};
  const std::vector<std::string> rows = {
      rec.target >= 0 ? "Leave in-eyes mode" : "Enter in-eyes mode",
      "Show scoreboard",
      "Show spectators (" + std::to_string(spectators_on(r, rec.chan)) + ")",
      "Show channels (" + std::to_string(listed_channels(r).size()) + ")",
      "Leave this channel",
      "Ignore spectator chat: " + hi(yes_no(rec.uf & kUfMuteObservers)),
      "Ignore connect msgs:   " + hi(yes_no(rec.uf & kUfMuteMisc)),
      "Ignore player chat:    " + hi(yes_no(rec.uf & kUfMutePlayers)),
      "Ignore player FOV: " + hi(kFov[fov]),
      " (use 'set uf " + std::to_string(rec.uf) + " u' in cfg)",
      "Exit menu",
  };
  std::string t = "xv 32 yv 8 picn inventory xv 0 yv 32 cstring \"[ Main Menu ]\" ";
  int y = 48, item = 0;
  for (size_t i = 0; i < rows.size(); i++, y += 8) {
    const bool hint = i == 9;
    if (!hint && item++ == rec.cursor) t += "xv 48 yv " + std::to_string(y) + " string \"\x0d\" ";
    t += "xv 56 yv " + std::to_string(y) + " string \"" + rows[i] + "\" ";
  }
  if (c != nullptr && c->state == Q2ChanState::wait) t += "xv 0 yv 160 cstring \"[BUFFERING]\" ";
  t += "xv 240 yv 172 string2 \"" + r.cfg.version + "\"";
  return t;
}

std::string clients(Q2Relay& r, const Q2RelayViewer& rec) {
  std::string t = "xv 0 yv 0 string \"    Name            RTT Status\" ";
  const Q2Channel* c = relay::channel(r, rec.chan);
  sv::Mvd2Level level;
  const bool have = c != nullptr && level_of(*c, level);
  int y = 16, n = 0;
  for (const auto& [key, other] : r.viewers) {
    if (other.chan != rec.chan) continue;
    if (n >= rec.cursor * 16 && n < rec.cursor * 16 + 16) {
      std::string status = "observing";
      if (other.target >= 0 && have) status = "-> " + player_name(level, other.target);
      char row[96];
      std::snprintf(row, sizeof row, "%3d %-15.15s %3d %s", n, other.name.c_str(), 0,
                    status.c_str());
      t += "yv " + std::to_string(y) + " string \"" + row + "\" ";
      y += 8;
    }
    n++;
  }
  return t;
}

// The channel's players by their frags, as a scoreboard.
std::string scoreboard(const Q2Channel& c) {
  sv::Mvd2Level level;
  if (!level_of(c, level)) return "xv 0 yv 32 cstring \"<no scoreboard>\"";
  std::vector<std::pair<int, std::string>> rows;
  for (size_t i = 0; i < level.base.players.size(); i++)
    if (level.base.players[i].in)
      rows.emplace_back(level.base.players[i].s.stats[kStatFrags],
                        player_name(level, static_cast<int>(i)));
  if (rows.empty()) return "xv 0 yv 32 cstring \"<no scoreboard>\"";
  std::stable_sort(rows.begin(), rows.end(),
                   [](const auto& a, const auto& b) { return a.first > b.first; });
  std::string t = "xv 32 yv 16 string2 \"Frags Name\" ";
  int y = 32;
  for (const auto& [frags, name] : rows) {
    char row[64];
    std::snprintf(row, sizeof row, "%5d %s", frags, name.c_str());
    t += "yv " + std::to_string(y) + " string \"" + row + "\" ";
    y += 8;
  }
  return t;
}

void draw(Q2Relay& r, Q2RelayViewer& rec) {
  Q2Viewer* q = viewer_of(r, rec);
  if (q == nullptr) return;
  std::string t;
  switch (rec.layout) {
    case Q2Layout::none:
      break;
    case Q2Layout::chooser:
      t = chooser(r, rec);
      break;
    case Q2Layout::menu:
      t = menu(r, rec);
      break;
    case Q2Layout::clients:
      t = clients(r, rec);
      break;
    case Q2Layout::score:
      if (const Q2Channel* c = relay::channel(r, rec.chan)) t = scoreboard(*c);
      break;
    case Q2Layout::oldscore:
      if (const Q2Channel* c = relay::channel(r, rec.chan))
        t = c->oldscore.empty() ? "xv 0 yv 32 cstring \"<no scoreboard>\"" : c->oldscore;
      break;
  }
  if (rec.layout == Q2Layout::none && rec.chan >= 0 && rec.target >= 0) {
    const Q2Channel* c = relay::channel(r, rec.chan);
    sv::Mvd2Level level;
    if (c != nullptr && level_of(*c, level))
      t = r.cfg.chase_prefix + " string \"[" + c->name + "] Chasing " +
          (playing(level, rec.target) ? player_name(level, rec.target) : "<no target>") + "\"";
  }
  send_layout(*q, t);
}

// --- views ---

void touch(const Q2Relay& r, uint64_t key, int chan, uint8_t& type, uint16_t& flags,
           int16_t* stats) {
  type = kPmFreeze;  // the view is the player's: the viewer's client must not move it
  flags |= kPmfNoPrediction;
  const auto it = r.viewers.find(key);
  if (it == r.viewers.end()) return;
  const Q2RelayViewer& rec = it->second;
  if (rec.layout != Q2Layout::none || rec.target >= 0) stats[kStatLayouts] |= 1;
  // tv_statsscore: the frags shown are none, the channel's number, or the followed player's own.
  if (r.cfg.stats_score == 0)
    stats[kStatFrags] = 0;
  else if (r.cfg.stats_score == 1)
    stats[kStatFrags] = static_cast<int16_t>(chan);
}

// tv_statshack: the stats whose bits are set seen from the spectator's, by a chaser.
void stats_hack(const Q2Relay& r, int pov, int observer, const sv::Q2PlayerState& seen,
                sv::Q2PlayerState& p) {
  if (pov == observer || r.cfg.stats_hack == 0) return;
  for (int k = 0; k < 32; k++)
    if ((r.cfg.stats_hack >> k) & 1u) p.stats[k] = seen.stats[k];
}

// tv_filterversion: each `!version` in a chat line from the recorded server made `!versi0n`.
void filter_version(const Q2Relay& r, int level, std::string& text) {
  if (!r.cfg.filter_version || level != kPrintChat) return;
  for (size_t at = text.find("!version"); at != std::string::npos;
       at = text.find("!version", at + 8))
    text[at + 6] = '0';
}

// A view of `c` for the viewer `key`, following `target` (-1: the view's own choice).
std::unique_ptr<Q2RelayView> view_of(Q2Relay& r, Q2Channel& c, uint64_t key, int target) {
  auto v = make_view(r, 1);
  v->pov = target;
  client::convert_fork(c.base, v->conv);
  v->conv.options.touch_player = [&r, key, id = c.id](int, uint8_t& type, uint16_t& flags,
                                                      int16_t* stats) {
    touch(r, key, id, type, flags, stats);
  };
  v->conv.options.touch_print = [&r](int level, std::string& text) {
    filter_version(r, level, text);
  };
  v->conv.options.touch_observer = [&r](int pov, int observer, const sv::Q2PlayerState& seen,
                                        sv::Q2PlayerState& p) {
    stats_hack(r, pov, observer, seen, p);
  };
  client::convert_set_pov(v->conv, target);
  return v;
}

void announce(Q2Relay& r, const Q2RelayViewer& who, int chan, const std::string& text) {
  if (r.cfg.part_filter < 0) return;
  if (r.cfg.part_filter > 0 && !who.admin && r.now - who.talked > r.cfg.part_filter) return;
  for (auto& [key, rec] : r.viewers) {
    if (rec.chan != chan || &rec == &who || (rec.uf & kUfMuteMisc)) continue;
    if (Q2Viewer* q = viewer_of(r, rec)) mvd(*q, text);
  }
}

// The viewer moved: into channel `chan` following `target`, or to the Waiting Room.
void enter(Q2Relay& r, uint64_t key, int chan, int target) {
  const auto it = r.viewers.find(key);
  if (it == r.viewers.end()) return;
  Q2RelayViewer& rec = it->second;
  Q2Viewer* q = viewer_of(r, rec);
  if (q == nullptr) return;
  Q2TvFace& from = face_of(r, rec);
  std::unique_ptr<Q2RelayView> old = std::move(rec.view);
  if (rec.chan != chan) announce(r, rec, rec.chan, rec.name + " left the channel");
  if (chan < 0) {
    if (!q2_tv_move(from, r.room->face, *q)) {
      rec.view = std::move(old);
      return;
    }
    rec.chan = -1;
    rec.target = -1;
    rec.layout = Q2Layout::chooser;
  } else {
    Q2Channel* c = relay::channel(r, chan);
    if (c == nullptr) {
      rec.view = std::move(old);
      return;
    }
    if (rec.chan != chan) {
      rec.marks.clear();
      rec.autochase = false;
      rec.powerup = 0;
      rec.layout = Q2Layout::none;
    }
    rec.chan = chan;
    rec.target = target;
    rec.view = view_of(r, *c, key, target);
    q2_tv_move(from, rec.view->face, *q);
  }
  rec.cursor = 0;
  rec.entered = r.now;
}

// The viewer's view follows `target` now (the same channel): its conversion starts the view
// again, and the face sends the signon.
void retarget(Q2RelayViewer& rec, int target) {
  if (!rec.view || rec.chan < 0) return;
  rec.prev = rec.target;
  rec.target = target;
  rec.view->pov = target;
  client::convert_set_pov(rec.view->conv, target);
}

void ask_move(Q2Relay& r, uint64_t key, int chan, int target, bool same) {
  Q2Relay::Move m;
  m.key = key;
  m.chan = chan;
  m.target = target;
  m.same = same;
  r.moves.push_back(m);
}

void chase(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, int slot, const sv::Mvd2Level& level) {
  ask_move(r, key_of(rec.addr, rec.qport), rec.chan, slot, true);
  mvd(q, "Chasing " + player_name(level, slot) + ".", kPrintLow);
}

// The next or previous player in the game after the one followed.
int step_player(const sv::Mvd2Level& level, int from, int dir, const std::vector<int>* only) {
  const int n = static_cast<int>(level.base.players.size());
  for (int k = 1; k <= n; k++) {
    const int s = ((from < 0 ? (dir > 0 ? -1 : 0) : from) + dir * k + n * 2) % n;
    if (!playing(level, s)) continue;
    if (only != nullptr && std::find(only->begin(), only->end(), s) == only->end()) continue;
    return s;
  }
  return -1;
}

// `follow`'s argument as a player: a slot, a name, a powerup target.
void follow(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, const std::vector<std::string>& w) {
  if (rec.chan < 0) return mvd(q, "Please enter a channel first.");
  Q2Channel* c = relay::channel(r, rec.chan);
  sv::Mvd2Level level;
  if (c == nullptr || !level_of(*c, level) || c->intermission) return;
  if (w.size() < 2) {
    // As `observe`.
    rec.powerup = 0;
    rec.autochase = false;
    if (rec.target >= 0) return ask_move(r, key_of(rec.addr, rec.qport), rec.chan, -1, true);
    const int s = playing(level, rec.prev) ? rec.prev : step_player(level, -1, 1, nullptr);
    if (s < 0) return mvd(q, "No players to chase.", kPrintMedium);
    return chase(r, rec, q, s, level);
  }
  const std::string& a = w[1];
  if (!a.empty() && a.find_first_not_of("0123456789") == std::string::npos) {
    const int s = std::atoi(a.c_str());
    if (s >= static_cast<int>(level.base.players.size()))
      return mvd(q, "Player slot number " + a + " is invalid.");
    if (!playing(level, s)) return mvd(q, "Player slot number " + a + " is not active.");
    return chase(r, rec, q, s, level);
  }
  std::string name = a;
  if (a.size() >= 2 && a[0] == '!' && a[1] == '!') {
    name = a.substr(1);
  } else if (a[0] == '!') {
    const char k =
        a.size() > 1 ? static_cast<char>(std::tolower(static_cast<unsigned char>(a[1]))) : 0;
    if (k == 'q' || k == 'i' || k == 'r' || k == 'b') {
      rec.powerup = k;
      rec.autochase = false;
      return mvd(q, "Chasing players with '" + a.substr(1) + "' powerup.", kPrintMedium);
    }
    if (k == 'p') {
      if (rec.prev < 0) return mvd(q, "You have no previous chase target.");
      if (!playing(level, rec.prev)) return mvd(q, "Previous chase target is not active.");
      return chase(r, rec, q, rec.prev, level);
    }
    return mvd(q, "Unknown chase target '" + a.substr(1) +
                      "'. Valid targets are: q[uad]/i[nvulner]/r[ed_flag]/b[lue_flag]/"
                      "p[revious_target].");
  }
  const auto lower = [](std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
  };
  const std::string want = lower(name);
  int exact = -1, found = -1, matches = 0;
  for (size_t i = 0; i < level.base.players.size(); i++) {
    if (!level.base.players[i].in) continue;
    const std::string n = lower(player_name(level, static_cast<int>(i)));
    if (n == want) exact = static_cast<int>(i);
    if (n.find(want) != std::string::npos) {
      found = static_cast<int>(i);
      matches++;
    }
  }
  if (exact >= 0) return chase(r, rec, q, exact, level);
  if (matches == 0) return mvd(q, "No players matching '" + name + "' found.");
  if (matches > 1) return mvd(q, "'" + name + "' matches multiple players.");
  chase(r, rec, q, found, level);
}

bool wildcard(const std::string& pat, const std::string& s, size_t p, size_t i) {
  while (p < pat.size()) {
    if (pat[p] == '*') {
      for (size_t k = i; k <= s.size(); k++)
        if (wildcard(pat, s, p + 1, k)) return true;
      return false;
    }
    if (i >= s.size()) return false;
    const auto a = std::tolower(static_cast<unsigned char>(pat[p]));
    const auto b = std::tolower(static_cast<unsigned char>(s[i]));
    if (pat[p] != '?' && a != b) return false;
    p++;
    i++;
  }
  return i == s.size();
}

void autofollow(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, const std::vector<std::string>& w) {
  if (rec.chan < 0) return mvd(q, "Please enter a channel first.");
  Q2Channel* c = relay::channel(r, rec.chan);
  sv::Mvd2Level level;
  if (c == nullptr || !level_of(*c, level) || c->intermission) return;
  const auto count = [&rec]() {
    return std::to_string(rec.marks.size()) + (rec.marks.size() == 1 ? " target" : " targets");
  };
  if (w.size() < 2)
    return mvd(q, std::string("Auto chasing is ") + (rec.autochase ? "ON" : "OFF") + " (" +
                      count() + ").");
  const std::string& sub = w[1];
  if (sub == "add" || sub == "rm" || sub == "del") {
    if (w.size() < 3)
      return print(q, kPrintHigh, "Usage: " + w[0] + " " + sub + " <wildcard> [...]\n");
    for (size_t i = 2; i < w.size(); i++)
      for (size_t s = 0; s < level.base.players.size(); s++) {
        if (!wildcard(w[i], player_name(level, static_cast<int>(s)))) continue;
        const auto at = std::find(rec.marks.begin(), rec.marks.end(), static_cast<int>(s));
        if (sub == "add" && at == rec.marks.end()) rec.marks.push_back(static_cast<int>(s));
        if (sub != "add" && at != rec.marks.end()) rec.marks.erase(at);
      }
    if (rec.marks.empty()) rec.autochase = false;
    if (sub == "add" && rec.autochase) {
      const int s = step_player(level, rec.target, 1, &rec.marks);
      if (s >= 0 && s != rec.target) chase(r, rec, q, s, level);
    }
  } else if (sub == "set") {
    rec.marks.clear();
    for (size_t i = 2; i < w.size(); i++) rec.marks.push_back(std::atoi(w[i].c_str()));
  } else if (sub == "list") {
    if (rec.marks.empty()) return mvd(q, "Auto chase list is empty.");
    std::string names;
    for (const int s : rec.marks) names += (names.empty() ? "" : ", ") + player_name(level, s);
    mvd(q, "Auto chasing " + names);
  } else if (sub == "on") {
    if (rec.marks.empty()) return mvd(q, "Please add auto chase targets first.");
    rec.autochase = true;
    rec.powerup = 0;
  } else if (sub == "off") {
    rec.autochase = false;
  } else {
    mvd(q, "Usage: " + w[0] + " <add|rm|set|list|on|off> [...]");
  }
}

// The viewer's line as chat: the mute, the ignore mode, the flood rule, then to the channel.
void talk(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, std::string text) {
  if (r.cfg.flood_mute && !rec.admin) return mvd(q, "Spectators may not talk on this server.");
  if (rec.uf & kUfMuteObservers) return mvd(q, "Please turn off ignore mode first.");
  if (r.now < rec.mute_until)
    return mvd(q, "You can't talk for " + std::to_string(static_cast<int>(rec.mute_until - r.now)) +
                      " more seconds.");
  const int msgs = std::clamp(r.cfg.flood_msgs, 0, 15);
  const double back = rec.said[size_t((rec.said_at - msgs - 1 + 32) & 15)];
  if (r.now - back < r.cfg.flood_persecond) {
    rec.mute_until = r.now + r.cfg.flood_waitdelay;
    return mvd(q, "You can't talk for " + std::to_string(static_cast<int>(r.cfg.flood_waitdelay)) +
                      " seconds.");
  }
  rec.said[size_t(rec.said_at & 15)] = r.now;
  rec.said_at++;
  rec.talked = r.now;
  if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
    text = text.substr(1, text.size() - 2);
  std::string line = "[MVD] " + rec.name + ": " + text;
  if (line.size() > 149) line.resize(149);
  for (auto& [key, other] : r.viewers) {
    if (other.chan != rec.chan || ((other.uf & kUfMuteObservers) && !rec.admin)) continue;
    if (Q2Viewer* o = viewer_of(r, other); o != nullptr && o->stage == Q2ViewerStage::active)
      print(*o, kPrintHigh, hi(line) + "\n");
  }
}

void fwd(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, const std::string& line) {
  if (!rec.admin) return mvd(q, "You don't have admin status.");
  Q2Channel* c = relay::channel(r, rec.chan);
  if (c == nullptr || c->conn == -1)
    return mvd(q, "This channel does not support command forwarding.");
  Q2GtvConn* g = nullptr;
  for (Q2GtvConn& x : r.conns)
    if (x.id == c->conn) g = &x;
  if (g == nullptr || !g->hello) return mvd(q, "Not connected to the game server.");
  if ((g->flags & kGtfStringCmds) == 0)
    return mvd(q, "Game server does not allow command forwarding.");
  if (g->stream.out.size() > g->stream.out_head)
    return mvd(q, "Send buffer not empty, please wait.");
  std::string rest = line.size() > 4 ? line.substr(4) : "";
  if (rest.size() > 150) rest.resize(150);
  std::vector<uint8_t> m;
  m.push_back(static_cast<uint8_t>(rest.size() + 2));
  m.push_back(static_cast<uint8_t>((rest.size() + 2) >> 8));
  m.push_back(kGtvCmd);
  m.insert(m.end(), rest.begin(), rest.end());
  m.push_back(0);
  gn::tcp_send_bytes(g->stream, m.data(), m.size());
  g->sent = r.now;
}

void set_uf(Q2RelayViewer& rec, Q2Viewer& q) {
  stuff(q, "set uf " + std::to_string(rec.uf) + " u\n");
}

void cursor(Q2Relay& r, Q2RelayViewer& rec, int dir) {
  int rows = 0;
  if (rec.layout == Q2Layout::menu) rows = 10;
  if (rec.layout == Q2Layout::chooser) rows = static_cast<int>(listed_channels(r).size());
  if (rec.layout == Q2Layout::clients) rows = (spectators_on(r, rec.chan) + 15) / 16;
  if (rows <= 0) return;
  rec.cursor = (rec.cursor + dir + rows) % rows;
  draw(r, rec);
}

void join(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, int chan) {
  const uint64_t key = key_of(rec.addr, rec.qport);
  if (chan == rec.chan)
    return mvd(
        q, chan < 0 ? "You are already in the Waiting Room." : "You are already on this channel.");
  if (r.now - rec.entered < 2) return mvd(q, "You may not switch channels too soon.");
  int target = -1;
  if (chan >= 0) target = most_followed(r, chan);
  ask_move(r, key, chan, target, false);
}

// A row of the viewer's menu: the page it opens (the menu itself when it stays), whether that page
// starts at its first line, and the viewer flag it turns over.

}  // namespace detail::q2_mvd_relay_viewers

}  // namespace shooters_edge::net
