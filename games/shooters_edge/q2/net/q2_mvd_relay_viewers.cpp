// Quake II's multiview relay, the viewers' half (q2_mvd_relay.hpp): the menu, the viewers'
// words, the Waiting Room's stream, and the relay's calls on its viewers. Faces, layouts and
// views are in q2_mvd_relay_views.cpp.
//
// ge:summary Quake II relay's viewers: the menu, the viewers' words and the Waiting Room's stream
// ge:keywords inven invnext invuse mvdadmin tv_partfilter set-uf relay-chat
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_mvd_relay_test.cpp
#include "shooters_edge/q2/net/q2_mvd_relay_viewers_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_mvd_relay_viewers;

namespace detail::q2_mvd_relay_viewers {

struct MenuRow {
  Q2Layout opens;
  bool from_top;
  int flips;
};
constexpr MenuRow kMenuRows[] = {
    {Q2Layout::none, false, 0},           {Q2Layout::score, false, 0},
    {Q2Layout::clients, true, 0},         {Q2Layout::chooser, true, 0},
    {Q2Layout::menu, false, 0},           {Q2Layout::menu, false, kUfMuteObservers},
    {Q2Layout::menu, false, kUfMuteMisc}, {Q2Layout::menu, false, kUfMutePlayers},
    {Q2Layout::menu, false, 0},
};
constexpr size_t kRowWatch = 0, kRowLeave = 4, kRowFov = 8;

// Whose field of view a viewer sees with, stepped on: the default, the viewer's own, the
// player's, and round again.
void step_fov(Q2RelayViewer& rec) {
  constexpr int kChoices[] = {0, kUfOwnFov, kUfPlayerFov};
  const size_t held = (rec.uf & kUfOwnFov) ? 1 : (rec.uf & kUfPlayerFov) ? 2 : 0;
  rec.uf = (rec.uf & ~(kUfOwnFov | kUfPlayerFov)) | kChoices[(held + 1) % std::size(kChoices)];
}

void use(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q) {
  if (rec.layout == Q2Layout::chooser) {
    const std::vector<const Q2Channel*> list = listed_channels(r);
    if (rec.cursor < static_cast<int>(list.size())) join(r, rec, q, list[size_t(rec.cursor)]->id);
    return;
  }
  if (rec.layout != Q2Layout::menu) return;
  const size_t row = static_cast<size_t>(rec.cursor);  // a line past the rows closes the menu
  if (row == kRowLeave) return join(r, rec, q, -1);
  if (row >= std::size(kMenuRows)) {
    rec.layout = Q2Layout::none;
    return draw(r, rec);
  }
  const MenuRow& chosen = kMenuRows[row];
  rec.layout = chosen.opens;
  if (chosen.from_top) rec.cursor = 0;
  rec.uf ^= chosen.flips;
  if (row == kRowFov) step_fov(rec);
  if (chosen.flips != 0 || row == kRowFov) set_uf(rec, q);
  if (row == kRowWatch) follow(r, rec, q, {"observe"});
  draw(r, rec);
}

void command(Q2Relay& r, Q2RelayView& view, Q2Viewer& q, const std::string& line) {
  (void)view;
  r.activity = r.now;
  Q2RelayViewer* rp = record_of(r, q);
  if (rp == nullptr) return;
  Q2RelayViewer& rec = *rp;
  const std::vector<std::string> w = q2_words(line);
  if (w.empty()) return;
  const std::string& c = w[0];
  if (c == "say" || c == "say_team") {
    const size_t sp = line.find(' ');
    talk(r, rec, q, sp == std::string::npos ? "" : line.substr(sp + 1));
  } else if (c == "!mvdadmin") {
    if (rec.admin) {
      rec.admin = false;
      return mvd(q, "Lost admin status.");
    }
    if (w.size() < 2) return print(q, kPrintHigh, "Usage: !mvdadmin <password>\n");
    if (r.cfg.admin_password.empty() || w[1] != r.cfg.admin_password)
      return mvd(q, "Invalid password.");
    rec.admin = true;
    mvd(q, "Granted admin status.");
  } else if (c == "fwd") {
    fwd(r, rec, q, line);
  } else if (c == "follow" || c == "chase") {
    if (rec.chan < 0) return mvd(q, "Please enter a channel first.");
    follow(r, rec, q, w);
  } else if (c == "autofollow" || c == "autochase") {
    autofollow(r, rec, q, w);
  } else if (c == "observe" || c == "spectate" || c == "observer" || c == "spectator" ||
             c == "obs" || c == "spec") {
    if (rec.chan < 0) return mvd(q, "Please enter a channel first.");
    follow(r, rec, q, {"observe"});
  } else if (c == "inven" || c == "menu") {
    rec.layout = rec.layout == Q2Layout::menu ? Q2Layout::none : Q2Layout::menu;
    rec.cursor = 0;
    draw(r, rec);
  } else if (c == "invnext" || c == "invprev") {
    const int dir = c == "invnext" ? 1 : -1;
    if (rec.layout == Q2Layout::menu || rec.layout == Q2Layout::chooser ||
        rec.layout == Q2Layout::clients)
      return cursor(r, rec, dir);
    Q2Channel* ch = relay::channel(r, rec.chan);
    sv::Mvd2Level level;
    if (ch == nullptr || !level_of(*ch, level) || ch->intermission) return;
    rec.powerup = 0;
    const int s = step_player(level, rec.target, dir, rec.autochase ? &rec.marks : nullptr);
    if (s >= 0 && s != rec.target) chase(r, rec, q, s, level);
  } else if (c == "invuse") {
    use(r, rec, q);
  } else if (c == "help" || c == "score") {
    rec.layout = rec.layout == Q2Layout::score ? Q2Layout::none : Q2Layout::score;
    draw(r, rec);
  } else if (c == "oldscore" || c == "oldscores" || c == "lastscore" || c == "lastscores") {
    rec.layout = rec.layout == Q2Layout::oldscore ? Q2Layout::none : Q2Layout::oldscore;
    draw(r, rec);
  } else if (c == "putaway") {
    rec.layout = rec.chan < 0 ? Q2Layout::chooser : Q2Layout::none;
    draw(r, rec);
  } else if (c == "channels") {
    std::string t =
        "id name         map      spc plr who is playing\n"
        "-- ------------ -------- --- --- --------------\n";
    for (const Q2Channel* ch : listed_channels(r)) {
      sv::Mvd2Level level;
      std::string names;
      int plr = 0;
      if (level_of(*ch, level))
        for (size_t i = 0; i < level.base.players.size(); i++)
          if (playing(level, static_cast<int>(i))) {
            names += (names.empty() ? "" : ", ") + player_name(level, static_cast<int>(i));
            plr++;
          }
      char row[128];
      std::snprintf(row, sizeof row, "%2d %-12.12s %-8.8s %3d %3d ", ch->id, ch->name.c_str(),
                    ch->map.c_str(), spectators_on(r, ch->id), plr);
      t += row + names + "\n";
    }
    print(q, kPrintHigh, t);
  } else if (c == "clients" || c == "players") {
    rec.layout = Q2Layout::clients;
    rec.cursor = 0;
    draw(r, rec);
  } else if (c == "commands") {
    print(q, kPrintHigh,
          "chase [player_id]      toggle chasecam mode\n"
          "autochase <...>        control automatic chasecam\n"
          "observe                toggle observer mode\n"
          "menu                   show main menu\n"
          "score                  show scoreboard\n"
          "oldscore               show previous scoreboard\n"
          "channels               list active channels\n"
          "join [channel_id]      join specified channel\n"
          "leave                  go to the Waiting Room\n");
  } else if (c == "join") {
    const std::vector<const Q2Channel*> list = listed_channels(r);
    const Q2Channel* pick = nullptr;
    if (list.empty()) return print(q, kPrintHigh, "No active channels.\n");
    if (w.size() < 2) {
      if (list.size() != 1) return print(q, kPrintHigh, "Please specify an exact channel ID.\n");
      pick = list[0];
    } else {
      const bool number = w[1].find_first_not_of("0123456789") == std::string::npos;
      for (const Q2Channel* ch : list)
        if ((number && ch->id == std::atoi(w[1].c_str())) || (!number && ch->name == w[1]))
          pick = ch;
      if (pick == nullptr) return print(q, kPrintHigh, "No such channel ID: " + w[1] + "\n");
    }
    join(r, rec, q, pick->id);
  } else if (c == "leave") {
    join(r, rec, q, -1);
  } else {
    talk(r, rec, q, line);  // a word it does not know is chat
  }
}

void begun(Q2Relay& r, Q2RelayView& view, Q2Viewer& q) {
  r.activity = r.now;
  const uint64_t key = key_of(q.address, q.qport);
  auto it = r.viewers.find(key);
  const bool fresh = it == r.viewers.end();
  if (fresh) {
    Q2RelayViewer rec;
    rec.addr = q.address;
    rec.qport = q.qport;
    rec.name = q.name;
    rec.layout = Q2Layout::chooser;
    rec.said.fill(-1e18);
    it = r.viewers.emplace(key, std::move(rec)).first;
  }
  Q2RelayViewer& rec = it->second;
  rec.said.fill(-1e18);
  rec.said_at = 0;
  if (&view == r.room.get()) {
    rec.chan = -1;
    rec.layout = Q2Layout::chooser;
    draw(r, rec);
    const std::vector<const Q2Channel*> list = listed_channels(r);
    // A viewer just come to the relay goes straight to the only channel.
    if (fresh && list.size() == 1)
      ask_move(r, key, list[0]->id, most_followed(r, list[0]->id), false);
    return;
  }
  announce(r, rec, rec.chan, rec.name + " entered the channel");
  if (Q2Channel* c = relay::channel(r, rec.chan); c != nullptr && c->state == Q2ChanState::wait)
    mvd(q, "Buffering data, please wait...");
  draw(r, rec);
}

// --- the Waiting Room's stream ---

void room_start(Q2Relay& r) {
  r.room_frame = 0;
  std::vector<uint8_t> b;
  const auto u8 = [&b](uint32_t v) { b.push_back(static_cast<uint8_t>(v)); };
  const auto i16 = [&](int32_t v) {
    u8(uint32_t(v) & 0xFF);
    u8((uint32_t(v) >> 8) & 0xFF);
  };
  const auto i32 = [&](int32_t v) {
    i16(v & 0xFFFF);
    i16(static_cast<int32_t>(uint32_t(v) >> 16));
  };
  const auto str = [&b](const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    b.push_back(0);
  };
  u8(kSvcServerData);
  i32(34);
  i32(1);
  u8(0);
  str("");
  i16(0);
  str("Waiting Room");
  const std::pair<int, std::string> strings[] = {{0, "Waiting Room"},
                                                 {2, "unit1_"},
                                                 {30, "8"},
                                                 {31, std::to_string(r.room_checksum)},
                                                 {33, "maps/" + r.room_map + ".bsp"}};
  for (const auto& [i, s] : strings) {
    u8(kSvcConfigString);
    i16(i);
    str(s);
  }
  q2_tv_block(r.room->face, b);
}

void room_tick(Q2Relay& r) {
  if (r.now < r.room_next) return;
  r.room_next = std::max(r.room_next + 0.1, r.now - 0.1);
  std::vector<uint8_t> b = {kSvcFrame};
  const int32_t n = ++r.room_frame;
  for (int k = 0; k < 4; k++) b.push_back(static_cast<uint8_t>(uint32_t(n) >> (8 * k)));
  for (int k = 0; k < 4; k++) b.push_back(0xFF);  // whole: from no frame
  b.push_back(0);
  b.push_back(32);
  for (int k = 0; k < 32; k++) b.push_back(0xFF);
  sv::Q2PlayerState p;
  p.type = kPmFreeze;
  p.flags = kPmfNoPrediction;
  for (int k = 0; k < 3; k++) {
    p.origin[k] = static_cast<int16_t>(r.room_origin[k] * 8);
    p.view_angles[k] = static_cast<int16_t>(static_cast<int32_t>(r.room_angles[k] * 65536 / 360));
  }
  p.fov = 90;
  p.stats[kStatLayouts] = 1;
  sv::q2_write_player(b, sv::Q2PlayerState{}, p);
  b.push_back(kSvcPacketEntities);
  b.push_back(0);
  b.push_back(0);
  q2_tv_block(r.room->face, b);
}

}  // namespace detail::q2_mvd_relay_viewers

namespace relay {

void tell(Q2Relay& r, int chan, const std::string& text, int level) {
  for (auto& [key, rec] : r.viewers)
    if (rec.chan == chan)
      if (Q2Viewer* q = viewer_of(r, rec)) print(*q, level, "[MVD] " + text + "\n");
}

// tv_freezehack: the intermission begun or ended by the spectator's move (the header).
void intermission(Q2Relay& r, Q2Channel& c, bool new_level) {
  sv::Mvd2Level now;
  const bool have = level_of(c, now);
  const int o = have ? now.observer : -1;
  const bool frozen = r.cfg.freeze_hack && !new_level && o >= 0 &&
                      size_t(o) < now.base.players.size() && now.base.players[size_t(o)].in &&
                      now.base.players[size_t(o)].s.type == kPmFreeze;
  if (!frozen && !c.intermission) return;
  const bool ended = c.intermission && !frozen;
  c.intermission = frozen;
  for (auto& [key, rec] : r.viewers) {
    if (rec.chan != c.id || !rec.view) continue;
    if (ended) {
      if (rec.layout == Q2Layout::score) rec.layout = Q2Layout::none;
      retarget(rec, playing(now, rec.saved) ? rec.saved : -1);
      draw(r, rec);
    } else if (rec.target != o) {  // a newcomer too
      rec.saved = rec.target;
      retarget(rec, o);
      if (rec.layout == Q2Layout::none) rec.layout = Q2Layout::score;
      draw(r, rec);
    }
  }
}

void feed_views(Q2Relay& r, Q2Channel& c, const std::vector<uint8_t>& bytes) {
  const bool level = bytes.size() > 2 && (bytes[2] & 0x1F) == sv::kMv2ServerData;
  if (level) {
    // The last level's scoreboard kept for `oldscore`, before the reader moves on.
    c.oldscore = scoreboard(c);
  }
  intermission(r, c, level);
  for (auto& [key, rec] : r.viewers) {
    if (rec.chan != c.id || !rec.view) continue;
    Q2RelayView& v = *rec.view;
    client::convert_feed(v.conv, bytes);
    std::vector<uint8_t> out;
    std::string error;
    if (!client::convert_take(v.conv, out, error)) continue;
    to_face(v, out);
  }
}

void refork(Q2Relay& r, Q2Channel& c) {
  for (auto& [key, rec] : r.viewers) {
    if (rec.chan != c.id || !rec.view) continue;
    auto opts = rec.view->conv.options.touch_player;
    auto prints = rec.view->conv.options.touch_print;
    auto seen = rec.view->conv.options.touch_observer;
    client::convert_fork(c.base, rec.view->conv);
    rec.view->conv.options.touch_player = opts;
    rec.view->conv.options.touch_print = prints;
    rec.view->conv.options.touch_observer = seen;
    client::convert_set_pov(rec.view->conv, rec.target);
  }
}

void evict(Q2Relay& r, Q2Channel& c) {
  for (auto& [key, rec] : r.viewers)
    if (rec.chan == c.id) {
      Q2Viewer* q = viewer_of(r, rec);
      if (q != nullptr && rec.view) q2_tv_move(rec.view->face, r.room->face, *q);
      rec.view.reset();
      rec.chan = -1;
      rec.target = -1;
      rec.layout = Q2Layout::chooser;
      rec.cursor = 0;
    }
}

void listed(Q2Relay& r) {
  for (auto& [key, rec] : r.viewers)
    if (rec.layout == Q2Layout::chooser || rec.layout == Q2Layout::menu) draw(r, rec);
}

void open_room(Q2Relay& r) {
  r.room = make_view(r, std::min(64, std::max(1, r.cfg.max_viewers)));
  std::string error;
  r.room_map = r.cfg.default_map;
  bool ok = r.spot && r.spot(r.room_map, r.room_origin, r.room_angles, r.room_checksum, error);
  if (!ok) {
    if (r.spot) say(r, "Couldn't load maps/" + r.room_map + ".bsp for the Waiting Room: " + error);
    r.cfg.default_map = r.room_map = "q2dm1";
    if (r.spot) r.spot(r.room_map, r.room_origin, r.room_angles, r.room_checksum, error);
  }
  r.room_next = r.now;
  room_start(r);
  room_tick(r);
}

void viewers_frame(Q2Relay& r, int64_t now_us) {
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  for (;;) {
    const int n = gn::transport_receive(*r.port, buf, sizeof buf, from, now_us);
    if (n <= 0) break;
    const auto size = static_cast<size_t>(n);
    std::vector<uint8_t> bytes(buf, buf + size);
    if (is_out_of_band(buf, size)) {
      const std::vector<std::string> w = q2_words(q2_oob_text(buf, size));
      if (!w.empty() && (w[0] == "info" || w[0] == "status")) {
        std::string info;
        info_set(info, "hostname", r.cfg.hostname);
        info_set(info, "gamename", "gtv");
        info_set(info, "protocol", "34");
        info_set(info, "mapname", r.room_map);
        info_set(info, "maxclients", std::to_string(r.cfg.max_viewers));
        info_set(info, "mvd_channels", std::to_string(listed_channels(r).size()));
        int players = 0;
        for (const Q2Channel* c : listed_channels(r)) {
          sv::Mvd2Level level;
          if (level_of(*c, level)) players += players_in(level);
        }
        info_set(info, "mvd_players", std::to_string(players));
        std::string text;
        if (w[0] == "status") {
          text = "print\n" + info + "\n";
          for (const auto& [key, rec] : r.viewers) text += "0 0 \"" + rec.name + "\"\n";
        } else {
          char line[96];
          std::snprintf(line, sizeof line, "%16s %8s %2d/%2d\n", r.cfg.hostname.c_str(),
                        r.room_map.c_str(), q2_relay_viewers(r), r.cfg.max_viewers);
          text = std::string("info\n") + line;
        }
        const std::vector<uint8_t> b = q2_oob(text);
        gn::transport_send(*r.port, from, b.data(), b.size(), now_us);
        continue;
      }
      r.room->inbox.emplace_back(from, std::move(bytes));
      continue;
    }
    uint16_t qport = 0;
    if (!peek_qport(buf, size, qport)) continue;
    Q2RelayView* to = r.room.get();
    const auto it = r.viewers.find(key_of(from, qport));
    if (it != r.viewers.end() && it->second.view) to = it->second.view.get();
    to->inbox.emplace_back(from, std::move(bytes));
  }
  // The faces read and answer; the moves their words asked are made after.
  q2_tv_frame(r.room->face, now_us);
  for (auto& [key, rec] : r.viewers)
    if (rec.view) q2_tv_frame(rec.view->face, now_us);
  std::vector<Q2Relay::Move> moves = std::move(r.moves);
  r.moves.clear();
  for (const Q2Relay::Move& m : moves) {
    const auto it = r.viewers.find(m.key);
    if (it == r.viewers.end()) continue;
    if (m.same && it->second.chan == m.chan)
      retarget(it->second, m.target);
    else if (!m.same)
      enter(r, m.key, m.chan, m.target);
  }
  // Powerup chasing and autofollow: the view moves to a player who has it, or the next marked.
  for (auto& [key, rec] : r.viewers) {
    if (rec.chan < 0 || (rec.powerup == 0 && !rec.autochase)) continue;
    Q2Channel* c = relay::channel(r, rec.chan);
    sv::Mvd2Level level;
    if (c == nullptr || !level_of(*c, level)) continue;
    if (rec.powerup != 0) {
      const uint32_t bit = rec.powerup == 'q'   ? kEfQuad
                           : rec.powerup == 'i' ? kEfPent
                           : rec.powerup == 'r' ? kEfFlag1
                                                : kEfFlag2;
      const auto has = [&](int s) {
        return playing(level, s) && size_t(s) + 1 < level.base.entities.size() &&
               (level.base.entities[size_t(s) + 1].effects & bit) != 0;
      };
      if (!has(rec.target))
        for (int s = 0; s < static_cast<int>(level.base.players.size()); s++)
          if (has(s)) {
            retarget(rec, s);
            break;
          }
    } else if (!playing(level, rec.target)) {
      const int s = step_player(level, rec.target, 1, &rec.marks);
      if (s >= 0) retarget(rec, s);
    }
  }
  // Viewers gone from their faces are forgotten, their channel told; a new name is told too.
  for (auto it = r.viewers.begin(); it != r.viewers.end();) {
    Q2RelayViewer& rec = it->second;
    const Q2Viewer* q = viewer_of(r, rec);
    if (q == nullptr) {
      if (rec.chan >= 0) announce(r, rec, rec.chan, rec.name + " disconnected");
      it = r.viewers.erase(it);
      continue;
    }
    if (q->name != rec.name) {
      if (!rec.name.empty() && rec.chan >= 0)
        announce(r, rec, rec.chan, rec.name + " changed name to " + q->name);
      rec.name = q->name;
    }
    ++it;
  }
  room_tick(r);
}

void close_viewers(Q2Relay& r) {
  for (auto& [key, rec] : r.viewers)
    if (rec.view) q2_tv_stop(rec.view->face);
  r.viewers.clear();
  if (r.room) q2_tv_stop(r.room->face);
  r.room.reset();
}

}  // namespace relay

void q2_relay_spawn(Q2Relay& r, gn::Transport& port, double now) {
  r.port = &port;
  r.now = std::max(r.now, now);
  r.spawned = true;
  if (r.cfg.suspend_min <= 0) r.activity = r.now;
  relay::open_room(r);
}

}  // namespace shooters_edge::net
