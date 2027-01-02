// The scripted Quake II client's way in (q2_client.hpp): the protocol chosen, the connect and
// the connectionless steps, and the files it lacks fetched by the server or over HTTP.
//
// ge:summary The scripted Quake II client: connect, the connectionless steps, downloads
// ge:keywords q2-client connect challenge download http-download map-pack
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_browse.hpp"
#include "shooters_edge/games/q2/net/q2_client_internal.hpp"
#include "shooters_edge/net/map_sites.hpp"

namespace shooters_edge::net {

using namespace detail::q2_client;

namespace detail::q2_client {

std::string userinfo_of(const Q2ClientEnd& c) {
  std::string u;
  info_set(u, "name", c.cfg.name);
  info_set(u, "skin", c.cfg.skin);
  info_set(u, "rate", std::to_string(c.cfg.rate));
  info_set(u, "msg", std::to_string(c.cfg.msg));
  info_set(u, "hand", std::to_string(c.cfg.hand));
  info_set(u, "fov", std::to_string(c.cfg.fov));
  if (!c.cfg.gender.empty()) info_set(u, "gender", c.cfg.gender);
  info_set(u, "version", kProgramVersion);  // what the server's players and admins see us as
  if (c.cfg.bot) info_set(u, sp::kInfoBotKey, "1");
  if (c.cfg.speedjump) info_set(u, "cl_speedjump", "1");
  if (!c.cfg.ruleset.empty() && c.cfg.ruleset != "default")
    info_set(u, std::string(ge::classic::ruleset_info_key(true)), c.cfg.ruleset);
  if (c.cfg.spectator)
    info_set(u, "spectator", c.cfg.spectator_password.empty() ? "1" : c.cfg.spectator_password);
  if (!c.cfg.password.empty()) info_set(u, "password", c.cfg.password);
  const uint32_t ext =
      (c.cfg.fetch && c.cfg.ask_origins ? kGeDownloadOrigin : 0u) |
      (c.cfg.ask_moves ? kGeOtherMoves : 0u) | (c.cfg.speedjump ? kGeSpeedJumpShare : 0u) |
      (c.cfg.ask_login ? kGeAccountKey : 0u) | (c.cfg.ask_feel ? kGeMoveFeel : 0u) |
      (c.cfg.voice ? kGeVoice : 0u) | (c.cfg.ask_frames ? kGeEveryFrame : 0u) |
      (c.cfg.ask_back ? kGeItemBack : 0u) | (c.cfg.ask_hits ? kGeHitReports : 0u) |
      (c.cfg.ask_sheet ? kGeSettings : 0u) | (c.cfg.ask_arsenal ? kGeArsenal : 0u) |
      (c.cfg.ask_looks ? kGeNamedEffects : 0u) | (c.cfg.ask_match ? kGeMatchPhase : 0u) |
      (c.cfg.ask_watched ? kGeWatchedCommands : 0u) | (c.cfg.ask_scores ? kGeScores : 0u) |
      (c.cfg.fetch && c.cfg.ask_map_pack ? kGeMapPack : 0u);
  if (ext != 0) info_set(u, "*ge_ext", std::to_string(ext));
  return u;
}

// The later protocols' qport: its low byte alone.
uint16_t qport_of(const Q2ClientEnd& c) {
  return c.protocol == kQ2NetProtocol ? c.cfg.qport : static_cast<uint16_t>(c.cfg.qport & 0xFFu);
}

// The protocol taken from the challenge's `p=` lists (`w` after the challenge number): the asked
// one when offered, else the next one down; 34 when nothing later is offered or asked.
int choose_protocol(int asked, const std::vector<std::string>& w) {
  bool has35 = false, has36 = false;
  for (size_t k = 2; k < w.size(); k++) {
    if (w[k].rfind("p=", 0) != 0) continue;
    const std::string list = w[k].substr(2);
    for (size_t at = 0; at <= list.size();) {
      const size_t comma = std::min(list.find(',', at), list.size());
      const int v = std::atoi(list.substr(at, comma - at).c_str());
      has35 = has35 || v == kQ2Protocol35;
      has36 = has36 || v == kQ2Protocol36;
      at = comma + 1;
    }
  }
  if (asked == 0) asked = kQ2Protocol36;
  if (asked == kQ2Protocol36) {
    if (has36) return kQ2Protocol36;
    asked = kQ2Protocol35;
  }
  if (asked == kQ2Protocol35 && has35) return kQ2Protocol35;
  return kQ2NetProtocol;
}

// The largest packet asked of the server: `net_maxmsglen`, 0 sent as it is.
int msglen_of(const Q2ClientConfig& cfg) {
  return cfg.msglen == 0 ? 0 : std::clamp(cfg.msglen, kQ2MsgLenLeast, kQ2MsgLenMost);
}

void send_connect(Q2ClientEnd& c) {
  std::string tail;
  if (c.protocol == kQ2Protocol35)
    tail = " " + std::to_string(msglen_of(c.cfg)) + " " + std::to_string(kQ2MinorLast35);
  else if (c.protocol == kQ2Protocol36)
    tail = " " + std::to_string(msglen_of(c.cfg)) + " " + std::to_string(c.cfg.chantype) + " 1 " +
           std::to_string(kQ2MinorLast36);
  send_oob(c, "connect " + std::to_string(c.protocol) + " " + std::to_string(qport_of(c)) + " " +
                  std::to_string(c.challenge) + " \"" + userinfo_of(c) + "\"" + tail + "\n");
}

// A client setting (clc 5) on the reliable channel: the later protocols' only.
void send_setting(Q2ClientEnd& c, int index, int value) {
  const uint8_t b[5] = {
      kClcSetting, static_cast<uint8_t>(index & 0xFF), static_cast<uint8_t>((index >> 8) & 0xFF),
      static_cast<uint8_t>(value & 0xFF), static_cast<uint8_t>((value >> 8) & 0xFF)};
  channel_reliable(c.ch, b, sizeof b);
}

void connected(Q2ClientEnd& c, int chan) {
  c.stage = ClientStage::signon;
  c.connected_at = c.now;
  c.ch.trace = c.cfg.trace;
  channel_setup(c.ch, true, qport_of(c), c.now);
  if (c.protocol != kQ2NetProtocol) {  // a byte of qport (none when 0), the newer channel on 36
    c.ch.qport_bytes = qport_of(c) != 0 ? 1 : 0;
    c.ch.fragments = chan == 1;
    q2_demo(c).wide_blocks = true;
  }
  c.ch.carried = c.tunnel != nullptr && !c.tunnel->failed;  // the compact header
  channel_set_rate(c.ch, 0);
  q2_client_command(c, "new");
  // The server is told the client records whatever it does, so it leaves out nothing the client
  // could work out itself: every recording of a later protocol's server is whole.
  if (c.protocol != kQ2NetProtocol) send_setting(c, kQ2SetRecording, 1);
}

void read_oob(Q2ClientEnd& c, const uint8_t* data, size_t size) {
  const std::string text = q2_oob_text(data, size);
  if (text.rfind("print\n", 0) == 0) {
    if (ge::net::ServerInfo info; c.cfg.status_every > 0 && q2_read_status(data, size, info)) {
      c.told_status = std::move(info);
      c.told_statuses++;
      return;
    }
    const std::string said = text.substr(6);
    if (c.stage == ClientStage::challenge || c.stage == ClientStage::connect) {
      c.refused = said;
      c.stage = ClientStage::dropped;
    } else if (c.prints.size() < kKept) {
      c.prints.push_back(said);
    }
    return;
  }
  const std::vector<std::string> w = q2_words(text);
  if (w.empty()) return;
  if (w[0] == "challenge" && w.size() >= 2 && c.stage == ClientStage::challenge) {
    bool offered = false, sealed = false;
    for (size_t k = 2; k < w.size(); k++) {
      if (w[k] == "native") offered = true;
      if (w[k].rfind("native=", 0) == 0 && w[k].size() == 7 + 16 + 1 + 16) {  // id:tag
        offered = sealed = true;
        c.join = NativeJoin{};
        c.join.host_id = std::strtoull(w[k].substr(7, 16).c_str(), nullptr, 16);
        c.join.tag = w[k].substr(24);
      }
    }
    if (c.cfg.native && c.cfg.via.empty() && !c.tunnel && sealed) {
      // A sealed node: the window's account asks for a token first, then the node.
      c.challenge = static_cast<int32_t>(std::strtol(w[1].c_str(), nullptr, 10));
      c.protocol = choose_protocol(c.cfg.protocol, w);
      c.join.waiting = true;
      c.join.since = c.now;
      return;
    }
    c.join = NativeJoin{};
    if (c.cfg.native && c.cfg.via.empty() && !c.tunnel && offered) {
      // Our server: the handshake again through its node, which carries everything from now on.
      c.tunnel = std::make_unique<gn::Tunnel>();
      if (gn::tunnel_connect(*c.tunnel, *c.outer, c.server,
                             native_config(static_cast<uint64_t>(c.cfg.seed) * 2654435761u + 11u),
                             static_cast<int64_t>(c.now * 1e6))) {
        c.transport = &c.tunnel->inner;
        c.last_ask = -1;
        return;
      }
      c.tunnel.reset();
    }
    c.challenge = static_cast<int32_t>(std::strtol(w[1].c_str(), nullptr, 10));
    c.protocol = choose_protocol(c.cfg.protocol, w);
    c.stage = ClientStage::connect;
    c.last_ask = c.now;
    send_connect(c);
  } else if (w[0] == "client_connect" && c.stage == ClientStage::connect) {
    // The channel: the server's ` nc=` answer, else the newer one on 36.
    int chan = c.protocol == kQ2Protocol36 ? 1 : 0;
    int anticheat = 0;  // the server's ` ac=` ask: 2 and up insists on it
    for (size_t k = 1; k < w.size(); k++) {
      if (w[k].rfind("nc=", 0) == 0) chan = std::atoi(w[k].c_str() + 3);
      if (w[k].rfind("ac=", 0) == 0) anticheat = std::atoi(w[k].c_str() + 3);
    }
    if (anticheat >= 2 && c.prints.size() < kKept)  // none here: said, and the game goes on
      c.prints.emplace_back(
          "The server asks for anticheat, which this game does not have; joining without it.\n");
    if (chan != 0 && chan != 1) {
      c.refused = "Server returned invalid netchan type";
      c.stage = ClientStage::dropped;
      return;
    }
    wd::web_connect(c.http, c.cfg.http, wd::web_dlserver(w), c.cfg.allow.all,
                    gn::to_string(c.server), wd::web_dlpin(w));
    connected(c, chan);
  }
}

// The player's copy of the level's map is another version than the server's, which is being
// fetched: it is as good as lacked, and a part of a file kept from a download cut short may be of
// any.
static bool version_hunted(Q2ClientEnd& c, const std::string& path) {
  return c.version_wanted && path == level_map(c);
}

bool lacks(Q2ClientEnd& c, const std::string& path) {
  return c.downloaded.count(path) == 0 &&
         (version_hunted(c, path) || !c.cfg.read_file || c.cfg.read_file(path).empty());
}

// Lacked, never asked for on this connection, and let through by the player's download switches.
bool wanted(Q2ClientEnd& c, const std::string& path) {
  return c.asked.count(path) == 0 && q2_download_allowed(c.cfg.allow, path) && lacks(c, path);
}

void queue_fetch(Q2ClientEnd& c, const std::string& path) {
  if (!wanted(c, path)) return;
  c.asked.insert(path);
  c.fetch_queue.push_back(path);
}

// A file as held now: fetched on this connection, else the player's own.
std::vector<uint8_t> held_file(const Q2ClientEnd& c, const std::string& path) {
  if (const auto it = c.downloaded.find(path); it != c.downloaded.end()) return it->second;
  return c.cfg.read_file ? c.cfg.read_file(path) : std::vector<uint8_t>{};
}

// The level's next stage queued (games/q2/net/q2_fetch.hpp), once the one before has come: what the
// models and the level name, then the map's wall textures.
void queue_next_stage(Q2ClientEnd& c) {
  while (c.fetch_queue.empty() && c.cfg.fetch_level && c.fetch_stage >= 1 && c.fetch_stage < 3) {
    const cl::DemoState& st = q2_demo(c).state;
    const Q2FetchRead read = [&c](const std::string& path) { return held_file(c, path); };
    if (++c.fetch_stage == 2) {
      for (const std::string& path : q2_fetch_level(st, read, c.cfg.vweps)) queue_fetch(c, path);
    } else if (st.models.size() > 1) {
      for (const std::string& path : q2_fetch_textures(held_file(c, q2_fetch_path(st.models[1]))))
        queue_fetch(c, path);
    }
  }
}

// The level's first files queued: the map and its models with `fetch_level`, else the map alone;
// then what the caller wants.
void queue_level(Q2ClientEnd& c) {
  c.fetch_stage = 1;
  const std::vector<std::string>& models = q2_demo(c).state.models;
  if (c.cfg.fetch_level) {
    for (const std::string& path : q2_fetch_models(q2_demo(c).state)) queue_fetch(c, path);
  } else if (models.size() > 1 && models[1].rfind("maps/", 0) == 0) {
    queue_fetch(c, models[1]);
  }
  for (const std::string& w : c.cfg.want) queue_fetch(c, w);
}

void take_map_repo(Q2ClientEnd& c) {
  const ge::shooter::MapRepoFetch done = std::exchange(c.repo, {});
  const bool from_sites = std::exchange(c.from_sites, false);
  for (const std::string& line : done.said) c.http.said.push_back("[REPO] " + line);
  const std::vector<std::string>& models = q2_demo(c).state.models;
  std::string name, why;
  std::vector<uint8_t> bytes;
  if (c.version_wanted) {
    if (ge::shooter::map_repo_map(done, &bytes, &why) && take_version(c, level_map(c), bytes) &&
        !c.version_wanted)
      c.http.said.push_back(
          map_came_words(map_word(level_map(c)), ge::shooter::map_repo_page(done)));
  } else if (models.size() > 1 && ge::shooter::map_repo_file(done, &name, &bytes, &why)) {
    const std::string& world = models[1];
    c.http.said.push_back("[REPO] " + world + " came from " + ge::shooter::map_repo_page(done));
    if (c.cfg.keep_file) c.cfg.keep_file(name, bytes, nullptr);
    if (done.shape != ge::shooter::MapRepoShape::map) {
      take_map_pack(c, name, bytes);
      c.downloaded[name] = std::move(bytes);
    } else {
      ge::vfs::SearchPath with;
      if (ge::vfs::open_appended_map_pack(name, bytes, &with))
        for (const ge::vfs::Listed& l : ge::vfs::list(with)) {
          std::vector<uint8_t> file;
          if (ge::vfs::read(with, l.ref, &file, &why))
            c.downloaded[std::string(l.name)] = std::move(file);
        }
      c.downloaded[world] = std::move(bytes);
    }
  } else if (!done.error.empty() && !from_sites) {
    c.http.said.push_back("[REPO] " + done.error + ": the server's own files instead");
  }
  if (from_sites) {  // the level's files the map names, once it is in
    c.fetch_stage = std::min(c.fetch_stage, 1);
    next_fetch(c);
  } else if (!c.held_begin.empty()) {
    fetch_level(c);
  }
}

// A map pack fetched: every file of it held as fetched on this connection, so none of them is
// asked for. A pack that does not read or holds no such map gives nothing.
void take_map_pack(Q2ClientEnd& c, const std::string& name, const std::vector<uint8_t>& bytes) {
  const std::vector<std::string>& models = q2_demo(c).state.models;
  if (models.size() < 2) return;
  ge::vfs::SearchPath pack;
  std::string why;
  if (!ge::vfs::open_map_pack(name, bytes, models[1], &pack, &why)) return;
  for (const ge::vfs::Listed& l : ge::vfs::list(pack)) {
    std::vector<uint8_t> file;
    if (ge::vfs::read(pack, l.ref, &file, &why))
      c.downloaded[std::string(l.name)] = std::move(file);
  }
}

// THE DOWNLOADS: the next file asked for, or the held `begin` sent once none is left.
void next_fetch(Q2ClientEnd& c) {
  c.fetching.clear();
  c.fetched_bytes.clear();
  c.fetched_percent = 0;
  c.fetched_from = 0;
  c.fetched_origin = false;
  for (;;) {
    if (c.http.on) {                               // over HTTP first: `begin` held until it is done
      c.cfg.http.gamedir = q2_demo(c).state.game;  // the server's game folder ("": baseq2)
      for (const std::string& path : std::exchange(c.fetch_queue, {}))
        if (wd::web_queue(c.http, c.cfg.http, path)) q2_client_command(c, "download http");
      if (wd::web_busy(c.http)) return;
    }
    if (!c.fetch_queue.empty()) break;
    if (!c.map_pack_fetch.empty()) {  // the pack came or did not: the level's files it lacks still
      c.map_pack_fetch.clear();
      queue_level(c);
      continue;
    }
    if (c.fetch_stage < 1 || c.fetch_stage >= 3 || !c.cfg.fetch_level) {
      if (!c.held_begin.empty() && map_still_lacked(c)) return;  // his map sites, or the end
      if (!c.held_begin.empty()) q2_client_command(c, c.held_begin);
      c.held_begin.clear();
      return;
    }
    queue_next_stage(c);
  }
  c.fetching = c.fetch_queue.front();
  c.fetch_queue.erase(c.fetch_queue.begin());
  // A download cut short before: the rest asked for from what is held.
  if (c.cfg.held.read && !version_hunted(c, c.fetching))
    c.fetched_bytes = c.cfg.held.read(c.fetching);
  c.fetched_from = c.fetched_bytes.size();
  q2_client_command(
      c,
      "download " + c.fetching +
          (c.fetched_bytes.empty() ? std::string() : " " + std::to_string(c.fetched_bytes.size())));
}

// `precache`: the files lacked queued, `begin` held until they are fetched; with `fetch_level`
// the level's stages after the map and its models follow (games/q2/net/q2_fetch.hpp).
void start_fetch(Q2ClientEnd& c, const std::string& begin) {
  c.fetch_queue.clear();
  c.fetch_stage = 0;
  c.map_pack_fetch.clear();
  c.held_begin = begin;
  const std::vector<std::string>& models = q2_demo(c).state.models;
  if (c.cfg.map_begins && models.size() > 1) c.cfg.map_begins(models[1]);
  choose_map_version(c);
  // A map the game lacks whose server named its map repositories: asked of them first, the level's
  // own fetch once they answer (take_map_repo).
  ge::shooter::map_repo_cancel(c.repo);
  c.repo = {};
  std::string game;
  std::vector<ge::shooter::MapRepo> repos;
  const std::string told = std::exchange(c.map_repo, {});
  if (c.cfg.fetch_map_repo && models.size() > 1 && models[1].starts_with("maps/") &&
      models[1].ends_with(".bsp") && wanted(c, models[1]) &&
      ge::shooter::read_map_repo_told(told, &game, &repos)) {
    ge::shooter::MapRepoOptions o;
    o.http.user_agent = c.cfg.http.user_agent;
    if (c.version_wanted)
      o.accept = [&c](std::span<const uint8_t> bsp) { return version_right(c, bsp); };
    ge::shooter::map_repo_start(c.repo, std::move(repos), std::move(game),
                                models[1].substr(5, models[1].size() - 9), o, c.now);
    if (c.repo.state == ge::shooter::MapRepoState::running) return;
    c.repo = {};
  }
  fetch_level(c);
}

// The level's own fetch: the map's pack when the server named one, else the files lacked.
void fetch_level(Q2ClientEnd& c) {
  const std::vector<std::string>& models = q2_demo(c).state.models;
  // A map the game lacks whose server named its pack: the pack first, the rest after it.
  const std::string pack = std::exchange(c.map_pack, {});
  const std::string_view stem = ge::vfs::map_pack_stem(pack);
  if (!stem.empty() && !c.version_wanted && models.size() > 1 &&
      std::string(stem) + ".bsp" == models[1] && wanted(c, models[1]) && wanted(c, pack)) {
    c.asked.insert(pack);
    c.fetch_queue.push_back(pack);
    c.map_pack_fetch = pack;
  } else {
    queue_level(c);
  }
  next_fetch(c);
}

// "[3 remaining files]": the files still to ask for over the channel.
std::string files_left(const Q2ClientEnd& c) {
  return wd::web_files_left(static_cast<int>(c.fetch_queue.size()));
}

// The download pieces and archives the reader took off this payload.
void take_downloads(Q2ClientEnd& c) {
  for (auto& [path, origin] : q2_demo(c).download_origins)
    if (path == c.fetching) {
      c.fetched_origin = true;
      c.fetching_origin = std::move(origin);
    }
  q2_demo(c).download_origins.clear();
  for (cl::Demo::DownloadPiece& p : q2_demo(c).download_pieces) {
    if (c.fetching.empty()) continue;
    if (p.size < 0) {
      c.downloads_refused++;
      c.http.said.push_back("[UDP] " + c.fetching +
                            (c.fetched_percent > 0 ? " [STOP] " : " [FAIL] ") + files_left(c));
      next_fetch(c);
      continue;
    }
    if (c.cfg.held.add && !version_hunted(c, c.fetching) && !p.bytes.empty())
      c.cfg.held.add(c.fetching, p.bytes, c.fetched_bytes.empty());
    c.fetched_bytes.insert(c.fetched_bytes.end(), p.bytes.begin(), p.bytes.end());
    if (p.percent == 100 && c.in.download_ready) {  // 36's compressed download, inflated whole
      c.fetched_bytes.resize(c.fetched_from);       // the rest after what was held
      c.fetched_bytes.insert(c.fetched_bytes.end(), c.in.download.begin(), c.in.download.end());
      c.in.download.clear();
      c.in.download_ready = false;
    }
    c.fetched_percent = p.percent;
    if (p.percent < 100) {
      q2_client_command(c, "nextdl");
      continue;
    }
    const bool version = take_version(c, c.fetching, c.fetched_bytes);
    if (!version) c.downloaded[c.fetching] = c.fetched_bytes;
    if (c.cfg.held.drop && !version) c.cfg.held.drop(c.fetching);
    c.http.said.push_back("[UDP] " + c.fetching + " [DONE] " + files_left(c));
    if (c.cfg.keep_file && !version)
      c.cfg.keep_file(c.fetching, c.fetched_bytes, c.fetched_origin ? &c.fetching_origin : nullptr);
    if (c.fetching == c.map_pack_fetch) take_map_pack(c, c.fetching, c.fetched_bytes);
    next_fetch(c);
  }
  q2_demo(c).download_pieces.clear();
}

// The HTTP downloads moved on: each file fetched kept as one over the channel; once none is left
// (or HTTP gave its files back), the channel's turn.
void step_http(Q2ClientEnd& c) {
  wd::WebDone done;
  wd::web_step(
      c.http, c.cfg.http, c.now,
      [&c](const std::string& path, bool) {
        return q2_download_allowed(c.cfg.allow, path) && lacks(c, path);
      },
      done);
  for (auto& [path, bytes] : done.files) {
    if (take_version(c, path, bytes)) continue;
    if (c.cfg.keep_file) c.cfg.keep_file(path, bytes, nullptr);
    if (path == c.map_pack_fetch) take_map_pack(c, path, bytes);
    c.downloaded[path] = std::move(bytes);
  }
  c.fetch_queue.insert(c.fetch_queue.begin(), done.back.begin(), done.back.end());
  if (!wd::web_busy(c.http) && c.fetching.empty()) next_fetch(c);
}

// `line` with each `$<name>` outside quotes made the setting's value, as a console expands it.
std::string expand_settings(const Q2ClientEnd& c, const std::string& line) {
  std::string out;
  bool quoted = false;
  for (size_t i = 0; i < line.size(); i++) {
    const char ch = line[i];
    if (ch == '"') quoted = !quoted;
    if (ch != '$' || quoted) {
      out += ch;
      continue;
    }
    size_t end = i + 1;
    while (end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != '"') end++;
    const std::string name = line.substr(i + 1, end - i - 1);
    std::string value;
    if (const auto it = c.stuffed_set.find(name); it != c.stuffed_set.end())
      value = it->second;
    else if (c.cfg.setting)
      value = c.cfg.setting(name);
    // `version` is the window's command, not a setting: a server asking `$version` (its version
    // check) is told the one the userinfo carries.
    if (value.empty() && name == "version") value = kProgramVersion;
    out += value;
    i = end - 1;
  }
  return out;
}

// The lines the server stuffed: the signon's prompts answered, the rest kept.

}  // namespace detail::q2_client

}  // namespace shooters_edge::net
