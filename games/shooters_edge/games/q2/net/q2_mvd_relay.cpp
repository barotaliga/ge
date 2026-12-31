// Quake II's multiview relay (q2_mvd_relay.hpp): the operator's words (mvdconnect, mvdplay,
// mvdseek, mvdrecord and the rest), recordings of a channel, and the relay's frame. The
// upstream connections, played files and channels are in q2_mvd_relay_upstream.cpp.
//
// ge:summary Quake II's relay: the operator's words, seeks, recordings and the frame
// ge:keywords mvdconnect mvdplay mvdchannels mvdservers mvdkill mvdspawn mvdseek mvdskip
// ge:keywords mvdpause mvdcontrol mvdisconnect mvdrecord
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_mvd_relay_test.cpp
#include "shooters_edge/games/q2/net/q2_mvd_relay.hpp"

#include "shooters_edge/games/q2/net/q2_mvd_relay_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_mvd_relay;

namespace detail::q2_mvd_relay {

// Short and long options (`-n x`, `--name x`, `--name=x`); `takes` the short letters that take a
// value, `longs` each long name's letter.
Opts parse_opts(const std::vector<std::string>& w, const std::string& takes,
                const std::map<std::string, char>& longs) {
  Opts o;
  for (size_t i = 1; i < w.size(); i++) {
    const std::string& a = w[i];
    if (a.size() < 2 || a[0] != '-') {
      o.rest.push_back(a);
      continue;
    }
    char letter = 0;
    std::string value;
    bool has_value = false;
    if (a[1] == '-') {
      std::string name = a.substr(2);
      if (const size_t eq = name.find('='); eq != std::string::npos) {
        value = name.substr(eq + 1);
        has_value = true;
        name.resize(eq);
      }
      const auto it = longs.find(name);
      if (it == longs.end()) {
        o.bad = a;
        return o;
      }
      letter = it->second;
    } else {
      letter = a[1];
      if (a.size() > 2) {
        value = a.substr(2);
        has_value = true;
      }
    }
    if (letter == 'h') {
      o.help = true;
      continue;
    }
    if (takes.find(letter) == std::string::npos) {
      if (letter == 'a' || letter == 'z' || letter == 'r') {
        o.given[letter] = "";
        continue;
      }
      o.bad = a;
      return o;
    }
    if (!has_value) {
      if (i + 1 >= w.size()) {
        o.bad = a;
        return o;
      }
      value = w[++i];
    }
    o.given[letter] = value;
  }
  return o;
}

// The channel `[chanid]` names (empty: the only one); null with the reason in `out`.
Q2Channel* pick_channel(Q2Relay& r, const std::string& arg, std::string& out) {
  std::vector<Q2Channel*> listed;
  for (auto& c : r.channels)
    if (c->have_state) listed.push_back(c.get());
  if (listed.empty()) {
    out += "No active channels.\n";
    return nullptr;
  }
  if (arg.empty()) {
    if (listed.size() == 1) return listed[0];
    out += "Please specify an exact channel ID.\n";
    return nullptr;
  }
  const bool number = arg.find_first_not_of("0123456789") == std::string::npos;
  for (Q2Channel* c : listed)
    if ((number && c->id == std::atoi(arg.c_str())) || (!number && c->name == arg)) return c;
  out += "No such channel ID: " + arg + "\n";
  return nullptr;
}

Q2GtvConn* pick_conn(Q2Relay& r, const std::string& arg, std::string& out) {
  if (r.conns.empty()) {
    out += "No GTV connections.\n";
    return nullptr;
  }
  if (arg.empty()) {
    if (r.conns.size() == 1) return &r.conns[0];
    out += "Please specify an exact connection ID.\n";
    return nullptr;
  }
  const bool number = arg.find_first_not_of("0123456789") == std::string::npos;
  for (Q2GtvConn& g : r.conns)
    if ((number && g.id == std::atoi(arg.c_str())) || (!number && g.name == arg)) return &g;
  out += "No such connection ID: " + arg + "\n";
  return nullptr;
}

const char* state_word(Q2GtvState s) {
  static const char* const kWords[] = {"disconnected", "connecting", "preparing", "connected",
                                       "resuming",     "waiting",    "reading",   "suspending"};
  return kWords[int(s)];
}

std::string demos_dir(const Q2Relay& r) { return r.cfg.demos.empty() ? "demos" : r.cfg.demos; }

void cmd_connect(Q2Relay& r, const std::vector<std::string>& w, gn::Transport* port,
                 std::string& out) {
  const Opts o = parse_opts(w, "nup", {{"help", 'h'}, {"name", 'n'}, {"user", 'u'}, {"pass", 'p'}});
  const std::string hint = "Try 'mvdconnect --help' for more information.\n";
  if (!o.bad.empty()) {
    out += "Unknown option: " + o.bad + "\n" + hint;
    return;
  }
  if (o.help) {
    out +=
        "Usage: mvdconnect [-hn:u:p:] <address[:port]>\n"
        "Connect to the specified MVD/GTV server.\n"
        "  -h | --help             display this message\n"
        "  -n | --name=<string>    specify channel name as <string>\n"
        "  -u | --user=<string>    specify username as <string>\n"
        "  -p | --pass=<string>    specify password as <string>\n";
    return;
  }
  if (o.rest.empty()) {
    out += "Missing address argument.\n" + hint;
    return;
  }
  const std::string& typed = o.rest[0];
  gn::Address a;
  const bool ported = typed.find(':') != std::string::npos;
  if (!gn::parse_address(ported ? typed : typed + ":27910", a)) {
    out += "Bad server address: " + typed + "\n";
    return;
  }
  for (const Q2GtvConn& g : r.conns)
    if (g.addr == a) {
      out += "[" + g.name + "] <warn> Connection to " + addr_text(a) + " already exists.\n";
      return;
    }
  Q2GtvConn g;
  g.id = r.next_id++;
  g.name = o.given.count('n') ? o.given.at('n') : "net" + std::to_string(g.id);
  if (g.name.size() > 15) g.name.resize(15);
  g.typed = typed;
  g.addr = a;
  if (o.given.count('u')) g.user = o.given.at('u');
  if (o.given.count('p')) g.pass = o.given.at('p');
  if (port != nullptr) r.port = port;
  if (!dial(r, g)) {
    out += "Unable to connect to " + addr_text(a) + "\n";
    return;
  }
  out += "[" + g.name + "] -=- Connecting to " + addr_text(a) + "...\n";
  r.conns.push_back(std::move(g));
}

void cmd_play(Q2Relay& r, const std::vector<std::string>& w, gn::Transport* port, double now,
              std::string& out) {
  const Opts o =
      parse_opts(w, "lnr", {{"help", 'h'}, {"loop", 'l'}, {"name", 'n'}, {"replace", 'r'}});
  const std::string hint = "Try 'mvdplay --help' for more information.\n";
  if (!o.bad.empty()) {
    out += "Unknown option: " + o.bad + "\n" + hint;
    return;
  }
  if (o.help || o.rest.empty()) {
    if (!o.help) out += "Missing filename argument.\n" + hint;
    if (o.help)
      out +=
          "Usage: mvdplay [-hl:n:r:] [/]<filename> [...]\n"
          "Create new MVD channel and begin demo playback.\n"
          "  -h | --help             display this message\n"
          "  -l | --loop=<number>    replay <number> of times (0 means forever)\n"
          "  -n | --name=<string>    specify channel name as <string>\n"
          "  -r | --replace=<chanid> replace <chanid> playlist with new entries\n"
          "Final path is formatted as demos/<filename>.mvd2.\n"
          "Prepend slash to specify raw path.\n";
    return;
  }
  int loops = 1;
  if (o.given.count('l')) {
    loops = std::atoi(o.given.at('l').c_str());
    if (loops < 0) {
      out += "Invalid value for l option.\n" + hint;
      return;
    }
  }
  std::vector<std::string> files;
  for (const std::string& name : o.rest) {
    std::vector<std::string> tries;
    if (name[0] == '/') {
      tries.push_back(name.substr(1));
    } else {
      tries.push_back(demos_dir(r) + "/" + name);
      tries.push_back(demos_dir(r) + "/" + name + ".mvd2");
      tries.push_back(demos_dir(r) + "/" + name + ".mvd2.gz");
    }
    bool found = false;
    for (const std::string& t : tries)
      if (std::FILE* f = std::fopen(t.c_str(), "rb")) {
        std::fclose(f);
        files.push_back(t);
        found = true;
        break;
      }
    if (!found) out += "Couldn't open " + name + ": No such file or directory\n";
  }
  if (files.empty()) return;
  if (o.given.count('r')) {
    std::string why;
    Q2Channel* c = pick_channel(r, o.given.at('r'), why);
    if (c == nullptr || c->conn != -1) {
      out += c == nullptr ? why : "[" + c->name + "] Only demo channels can be replaced.\n";
      return;
    }
    c->files = std::move(files);
    c->file_at = 0;
    c->loops = loops;
    c->looped = 0;
    open_file(r, *c, c->files[0]);
    return;
  }
  if (port != nullptr) r.port = port;
  if (!r.spawned && r.port != nullptr) q2_relay_spawn(r, *r.port, now);
  const int id = r.next_id++;
  std::string name = o.given.count('n') ? o.given.at('n') : "dem" + std::to_string(id);
  if (name.size() > 15) name.resize(15);
  Q2Channel& c = make_channel(r, id, name, -1);
  c.files = std::move(files);
  c.loops = loops;
  c.next = now;
  open_file(r, c, c.files[0]);
}

// `[+-]<timespec|percent>[%]`: S, S.F, M:S or M:S.F (F tenths, as frames).
bool parse_time(const std::string& t, int64_t& frames) {
  int64_t mins = 0, secs = 0, tenths = 0;
  std::string s = t;
  if (const size_t colon = s.find(':'); colon != std::string::npos) {
    mins = std::atoll(s.substr(0, colon).c_str());
    s = s.substr(colon + 1);
  }
  if (const size_t dot = s.find('.'); dot != std::string::npos) {
    tenths = std::atoll(s.substr(dot + 1).c_str());
    s.resize(dot);
  }
  if (s.empty() || s.find_first_not_of("0123456789") != std::string::npos) return false;
  secs = std::atoll(s.c_str());
  frames = (mins * 60 + secs) * 10 + tenths;
  return true;
}

void seek_to(Q2Relay& r, Q2Channel& c, int64_t target, std::string& out) {
  if (target < c.level_frame) target = c.level_frame;
  if (target == c.frame) return;
  if (target < c.frame) {
    const Q2Snap* best = nullptr;
    for (const Q2Snap& s : c.snaps)
      if (s.frame <= target && s.frame >= c.level_frame &&
          (best == nullptr || s.frame > best->frame))
        best = &s;
    if (best == nullptr) {
      out += "[" + c.name + "] Couldn't seek backwards without snapshots!\n";
      return;
    }
    client::convert_fork(best->base, c.base);
    c.pos = best->pos;
    c.frame = best->frame;
  }
  std::vector<uint8_t> block;
  while (c.frame < target) {
    const size_t at = c.pos;
    if (!next_block(c, block)) break;
    if (is_gamestate(block)) {
      c.pos = at;  // a new map stops the seek
      break;
    }
    client::convert_feed(c.base, framed(block));
    std::vector<uint8_t> none;
    std::string error;
    client::convert_take(c.base, none, error);
    c.frame++;
  }
  relay::refork(r, c);
}

void cmd_seek(Q2Relay& r, const std::vector<std::string>& w, std::string& out) {
  if (w.size() < 2) {
    out += "Usage: mvdseek [+-]<timespec|percent>[%] [chanid]\n";
    return;
  }
  Q2Channel* c = pick_channel(r, w.size() > 2 ? w[2] : "", out);
  if (c == nullptr) return;
  if (c->conn != -1) {
    out += "[" + c->name + "] Seeking is only supported on demo channels.\n";
    return;
  }
  if (c->rec != nullptr) {
    out += "[" + c->name + "] Seeking is not yet supported during demo recording, sorry.\n";
    return;
  }
  std::string t = w[1];
  if (!t.empty() && t.back() == '%') {
    const double pct = std::atof(t.substr(0, t.size() - 1).c_str());
    if (pct < 0 || pct > 100) {
      out += "[" + c->name + "] Invalid percentage.\n";
      return;
    }
    if (c->data.empty()) {
      out += "[" + c->name + "] Unknown file size, can't seek.\n";
      return;
    }
    const auto want = static_cast<size_t>(double(c->data.size()) * pct / 100);
    // By position: forward from where it is, or back from the level's start.
    int64_t frames = c->frame;
    size_t pos = c->pos;
    std::vector<uint8_t> block;
    while (pos < want && block_at(c->data, pos, block) && !is_gamestate(block)) frames++;
    seek_to(r, *c, want < c->pos ? c->level_frame : frames, out);
    return;
  }
  const char sign = t[0] == '+' || t[0] == '-' ? t[0] : 0;
  int64_t frames = 0;
  if (!parse_time(sign != 0 ? t.substr(1) : t, frames)) {
    out += sign != 0 ? "Invalid relative timespec.\n" : "Invalid absolute timespec.\n";
    return;
  }
  const int64_t target = sign == '+'   ? c->frame + frames
                         : sign == '-' ? c->frame - frames
                                       : c->level_frame + frames;
  seek_to(r, *c, target, out);
}

void cmd_record(Q2Relay& r, const std::vector<std::string>& w, std::string& out) {
  const Opts o = parse_opts(w, "", {{"help", 'h'}, {"compress", 'z'}});
  if (o.help || o.rest.empty()) {
    out +=
        "Usage: mvdrecord [-hz] <filename> [chanid]\n"
        "Begin MVD recording on the specified channel.\n"
        "  -h | --help             display this message\n"
        "  -z | --compress         compress file with gzip\n";
    return;
  }
  Q2Channel* c = pick_channel(r, o.rest.size() > 1 ? o.rest[1] : "", out);
  if (c == nullptr) return;
  if (c->rec != nullptr) {
    out += "[" + c->name + "] Already recording into " + c->rec_path + ".\n";
    return;
  }
  const bool gz = o.given.count('z') != 0;
  std::string path = demos_dir(r) + "/" + o.rest[0];
  if (path.size() < 5 || path.substr(path.size() - 5) != ".mvd2") path += ".mvd2";
  if (gz) path += ".gz";
  sv::Mvd2Level level;
  if (!client::mvd2_reader_level(c->base, level)) {
    out += "[" + c->name + "] This channel is not ready yet.\n";
    return;
  }
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (f == nullptr) {
    out += "[" + c->name + "] Couldn't write demo: No such file or directory\n";
    return;
  }
  c->rec = f;
  c->rec_path = path;
  c->rec_gz = gz;
  c->gz = ge::core::DeflateStream{};
  c->gz.wrap = ge::core::DeflateWrap::gzip;
  std::vector<uint8_t> start;
  sv::mvd2_write_magic(start);
  sv::mvd2_write_level(start, level);
  rec_write(*c, start);
  out += "[" + c->name + "] Recording into " + path + "\n";
}

}  // namespace detail::q2_mvd_relay

namespace relay {

Q2Channel* channel(Q2Relay& r, int id) {
  for (auto& c : r.channels)
    if (c->id == id) return c.get();
  return nullptr;
}

void say(Q2Relay& r, const std::string& line) {
  if (r.log) r.log(line);
}

void feed(Q2Relay& r, Q2Channel& c, const std::vector<uint8_t>& block) {
  const std::vector<uint8_t> bytes = framed(block);
  rec_write(c, bytes);
  std::vector<uint8_t> none;
  std::string error;
  client::convert_feed(c.base, bytes);
  if (!client::convert_take(c.base, none, error)) {
    chan_say(r, c, "=X= " + error);
    return;
  }
  sv::Mvd2Level level;
  if (client::mvd2_reader_level(c.base, level) && level.config_strings.size() > 33) {
    std::string m = level.config_strings[33];
    if (m.rfind("maps/", 0) == 0) m = m.substr(5);
    if (m.size() > 4) m.resize(m.size() - 4);
    c.map = m;
  }
  feed_views(r, c, bytes);
}

}  // namespace relay

void q2_relay_frame(Q2Relay& r, int64_t now_us) {
  r.now = static_cast<double>(now_us) / 1e6;
  r.active = r.cfg.suspend_min <= 0 || r.now - r.activity < r.cfg.suspend_min * 60.0;
  for (Q2GtvConn& g : r.conns) run_conn(r, g);
  for (const Q2GtvConn& g : r.conns)
    if (g.retry_at < 0)
      if (Q2Channel* c = relay::channel(r, g.id)) c->conn = -2;  // no connection: it plays out
  r.conns.erase(std::remove_if(r.conns.begin(), r.conns.end(),
                               [](const Q2GtvConn& g) { return g.retry_at < 0; }),
                r.conns.end());
  for (size_t i = 0; i < r.channels.size();) {
    const int id = r.channels[i]->id;
    Q2Channel& c = *r.channels[i];
    if (c.conn == -1)
      play_file(r, c);
    else
      play_stream(r, c);
    if (i < r.channels.size() && r.channels[i]->id == id) i++;
  }
  if (r.spawned) relay::viewers_frame(r, now_us);
}

void q2_relay_farewell(Q2Relay& r, const std::string& text, bool reconnect) {
  for (auto& [key, rec] : r.viewers)
    if (rec.view) q2_tv_farewell(rec.view->face, text, reconnect);
  if (r.room) q2_tv_farewell(r.room->face, text, reconnect);
  q2_relay_stop(r);
}

void q2_relay_stop(Q2Relay& r) {
  for (Q2GtvConn& g : r.conns) gn::tcp_close(g.stream);
  r.conns.clear();
  for (auto& c : r.channels) close_rec(*c);
  relay::close_viewers(r);
  r.channels.clear();
  r.spawned = false;
}

int q2_relay_viewers(const Q2Relay& r) { return static_cast<int>(r.viewers.size()); }

bool q2_relay_command(Q2Relay& r, const std::vector<std::string>& w, const std::string& line,
                      gn::Transport* port, double now, std::string& out) {
  (void)line;
  if (w.empty()) return false;
  const std::string& v = w[0];
  r.now = std::max(r.now, now);
  if (v == "mvdconnect") {
    cmd_connect(r, w, port, out);
  } else if (v == "mvdplay") {
    cmd_play(r, w, port, now, out);
  } else if (v == "mvdspawn") {
    if (port != nullptr) r.port = port;
    if (r.port != nullptr && !r.spawned) q2_relay_spawn(r, *r.port, now);
  } else if (v == "mvdisconnect") {
    const Opts o = parse_opts(w, "", {{"help", 'h'}, {"all", 'a'}});
    if (o.help) {
      out +=
          "Usage: mvdisconnect [-ah] [conn_id]\n"
          "Destroy specified MVD/GTV server connection.\n"
          "  -a | --all       destroy all connections\n"
          "  -h | --help      display this message\n";
    } else if (o.given.count('a')) {
      if (r.conns.empty()) {
        out += "No GTV connections.\n";
      } else {
        for (Q2GtvConn& g : r.conns) {
          gn::tcp_close(g.stream);
          if (Q2Channel* c = relay::channel(r, g.id)) c->conn = -2;
        }
        r.conns.clear();
        out += "Destroyed all GTV connections.\n";
      }
    } else if (Q2GtvConn* g = pick_conn(r, o.rest.empty() ? "" : o.rest[0], out)) {
      out += "[" + g->name + "] =X= Connection destroyed.\n";
      gn::tcp_close(g->stream);
      if (Q2Channel* c = relay::channel(r, g->id)) c->conn = -2;
      const int id = g->id;
      r.conns.erase(std::remove_if(r.conns.begin(), r.conns.end(),
                                   [id](const Q2GtvConn& x) { return x.id == id; }),
                    r.conns.end());
    }
  } else if (v == "mvdkill") {
    if (Q2Channel* c = pick_channel(r, w.size() > 1 ? w[1] : "", out)) {
      const int id = c->id;
      r.conns.erase(std::remove_if(r.conns.begin(), r.conns.end(),
                                   [id](const Q2GtvConn& x) { return x.id == id; }),
                    r.conns.end());
      destroy_channel(r, id, "Channel was killed.");
    }
  } else if (v == "mvdchannels") {
    if (r.channels.empty()) {
      out += "No MVD channels.\n";
      return true;
    }
    const bool recs = w.size() > 1 && !w[1].empty() && w[1][0] == 'r';
    out +=
        recs ? "id name         map      size name\n-- ------------ -------- ---- --------------\n"
             : "id name         map      spc plr stat buf pckt address       \n"
               "-- ------------ -------- --- --- ---- --- ---- --------------\n";
    for (const auto& cp : r.channels) {
      const Q2Channel& c = *cp;
      char row[256];
      if (recs) {
        std::string size = "-";
        if (c.rec != nullptr) size = std::to_string(std::ftell(c.rec) / 1024) + "K";
        std::snprintf(row, sizeof row, "%2d %-12.12s %-8.8s %4s %s\n", c.id, c.name.c_str(),
                      c.map.c_str(), size.c_str(), c.rec != nullptr ? c.rec_path.c_str() : "-");
        out += row;
        continue;
      }
      int spc = 0;
      for (const auto& [key, viewer] : r.viewers) spc += viewer.chan == c.id ? 1 : 0;
      sv::Mvd2Level level;
      int plr = 0;
      if (client::mvd2_reader_level(c.base, level))
        for (size_t i = 0; i < level.base.players.size(); i++)  // the recorder's spectator: none
          plr += level.base.players[i].in && static_cast<int>(i) != level.observer ? 1 : 0;
      const char* st = c.state == Q2ChanState::dead   ? "DEAD"
                       : c.state == Q2ChanState::wait ? "WAIT"
                                                      : "READ";
      int buf = 0;
      std::string where = "<disconnected>";
      if (c.conn == -1) {
        buf = c.data.empty() ? 0 : static_cast<int>(c.pos * 100 / c.data.size());
        if (c.file_at < c.files.size()) where = c.files[c.file_at];
      } else {
        buf = c.most == 0 ? 0 : static_cast<int>(c.buffered * 100 / c.most);
        for (const Q2GtvConn& g : r.conns)
          if (g.id == c.conn) where = g.typed;
      }
      std::snprintf(row, sizeof row, "%2d %-12.12s %-8.8s %3d %3d %-4s %3d %4d %s\n", c.id,
                    c.name.c_str(), c.map.c_str(), spc, plr, st, buf,
                    static_cast<int>(c.buffer.size()), where.c_str());
      out += row;
    }
  } else if (v == "mvdservers") {
    if (r.conns.empty()) {
      out += "No GTV connections.\n";
      return true;
    }
    out +=
        "id name         state        ratio lastmsg address       \n"
        "-- ------------ ------------ ----- ------- --------------\n";
    for (const Q2GtvConn& g : r.conns) {
      char row[256];
      std::snprintf(row, sizeof row, "%2d %-12.12s %-12.12s %4d%% %7d %s\n", g.id, g.name.c_str(),
                    state_word(g.state), 100, static_cast<int>((r.now - g.heard) * 1000),
                    g.typed.c_str());
      out += row;
    }
  } else if (v == "mvdcontrol") {
    const Opts o = parse_opts(w, "ln", {{"help", 'h'}, {"loop", 'l'}, {"name", 'n'}});
    const std::string hint = "Try 'mvdcontrol --help' for more information.\n";
    if (o.help) {
      out +=
          "Usage: mvdcontrol [-hl:n:] [chanid]\n"
          "Change attributes of existing MVD channel.\n"
          "  -h | --help             display this message\n"
          "  -l | --loop=<number>    replay <number> of times (0 means forever)\n"
          "  -n | --name=<string>    specify channel name as <string>\n";
      return true;
    }
    if (!o.bad.empty() || o.given.empty()) {
      out += (o.bad.empty() ? "At least one option needed.\n" : "Unknown option: " + o.bad + "\n") +
             hint;
      return true;
    }
    if (o.given.count('l') && std::atoi(o.given.at('l').c_str()) < 0) {
      out += "Invalid value for l option.\n" + hint;
      return true;
    }
    Q2Channel* c = pick_channel(r, o.rest.empty() ? "" : o.rest[0], out);
    if (c != nullptr && o.given.count('n')) {
      std::string name = o.given.at('n').substr(0, 15);
      out += "[" + c->name + "] Channel renamed to " + name + ".\n";
      c->name = std::move(name);
      relay::listed(r);
    }
  } else if (v == "mvdpause") {
    if (Q2Channel* c = pick_channel(r, w.size() > 1 ? w[1] : "", out)) {
      if (c->conn != -1)
        out += "[" + c->name + "] Only demo channels can be paused.\n";
      else
        c->paused = !c->paused;
    }
  } else if (v == "mvdskip") {
    std::string why;
    Q2Channel* c = pick_channel(r, w.size() > 1 ? w[1] : "", why);
    if (c == nullptr) {
      out += "Usage: mvdskip [chan_id] [count]\n";
      return true;
    }
    const int count = std::max(1, w.size() > 2 ? std::atoi(w[2].c_str()) : 1);
    if (c->conn != -1) {
      out += "[" + c->name + "] Maps can be skipped only on demo channels.\n";
      return true;
    }
    out += "[" + c->name + "] -=- Skipping map" + (count == 1 ? "...\n" : "s...\n");
    c->skip = count;
  } else if (v == "mvdseek") {
    cmd_seek(r, w, out);
  } else if (v == "mvdrecord" && r.spawned) {
    cmd_record(r, w, out);
  } else if (v == "mvdstop" && r.spawned) {
    std::string why;
    Q2Channel* c = pick_channel(r, w.size() > 1 ? w[1] : "", why);
    if (c == nullptr) {
      out += "Usage: mvdstop [chanid]\n";
    } else if (c->rec == nullptr) {
      out += "[" + c->name + "] Not recording a demo.\n";
    } else {
      close_rec(*c);
      out += "[" + c->name + "] Stopped recording.\n";
    }
  } else {
    return false;
  }
  return true;
}

}  // namespace shooters_edge::net
