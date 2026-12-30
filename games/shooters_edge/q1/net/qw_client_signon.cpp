// The scripted QuakeWorld client, its signon (qw_client.hpp): the server's stuffed lines, the
// map's checksum and version, the content checked and fetched, prespawn, the model and sound
// lists, and the entities.
//
// ge:summary The scripted QuakeWorld client's signon: stufftext, checksums, content, lists,
// ge:summary entities
// ge:keywords qw-client stufftext signon prespawn map-checksum modellist soundlist entities
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/q1/net/qw_client_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_client;

namespace detail::qw_client {

void on_stufftext(QwClientEnd& c, const std::string& text) {
  c.stufftexts++;
  c.stuff_held += text;
  run_stuffed(c);
}

void end_stufftext(QwClientEnd& c) {
  if (c.stuff_held.empty()) return;
  c.stuff_held += '\n';
  run_stuffed(c);
}

void run_stuffed(QwClientEnd& c) {
  for (const std::string& line : ge::classic::take_stuff_lines(c.stuff_held)) {
    if (c.stuffed.size() < kStuffedKept) c.stuffed.push_back(line);
    pg::Words w;
    pg::tokenize_words(line.c_str(), w);
    const std::string cmd = pg::word(w, 0);
    if (cmd == "cmd") {
      const std::string rest = line.substr(line.find("cmd") + 4);
      if (rest == "snap") {
        // A screenshot asked for: nothing while one is on its way; scr_allowsnap 0 says no.
        if (!c.up.asked && !c.up.sending) {
          if (c.cfg.allow_snap)
            c.up.asked = true;
          else
            client_command(c, "snap");
        }
      } else if (rest == "pext") {
        std::string ans = "pext";
        if (c.cfg.mode == ClientExtMode::pext)
          for (ExtFamily f : {ExtFamily::x, ExtFamily::x2, ExtFamily::mvd})
            if (c.cfg.ask[f]) ans += " " + hex32(family_magic(f)) + " " + hex32(c.cfg.ask[f]);
        client_command(c, ans);
      } else {
        client_command(c, rest);
      }
    } else if (cmd == "nextul") {
      send_upload_block(c);
    } else if (cmd == "stopul") {
      c.up.sending = false;
      c.up.data.clear();
    } else if (cmd == "packet" && w.count >= 3) {
      // A connectionless line the server asks to have sent back (a check of the address it
      // reaches us from): sent to the address named, or to the server when the name does not read.
      gn::Address to = c.server;
      if (!gn::parse_address(pg::word(w, 1), to)) to = c.server;
      std::vector<uint8_t> b = {0xff, 0xff, 0xff, 0xff};
      const std::string line_out = pg::word(w, 2);
      b.insert(b.end(), line_out.begin(), line_out.end());
      gn::transport_send(*c.transport, to, b.data(), b.size(), static_cast<int64_t>(c.now * 1e6));
      c.bytes_out += static_cast<int64_t>(b.size());
    } else if (cmd == "fullserverinfo") {
      c.serverinfo = pg::word(w, 1);
      read_told_move(c);
      // The web address files are fetched from: the server's, else the player's own.
      // A server that names its address the other engines' way (`sv_dlURL`) is read too.
      std::string dl = info_get(c.serverinfo, "*dlserver");
      if (dl.empty()) dl = info_get(c.serverinfo, "sv_dlURL");
      wd::web_connect(c.web, web_config(c), dl, c.cfg.fetch_looks ? 1 : 0, gn::to_string(c.server),
                      info_get(c.serverinfo, "*dlpin"));
      const std::string z = info_get(c.serverinfo, "*z_ext");
      c.ext[ExtFamily::z] = c.cfg.ask[ExtFamily::z] & static_cast<uint32_t>(std::atoi(z.c_str()));
      const std::string ge = info_get(c.serverinfo, "*ge_ext");
      // The clock is honoured unasked (kGeClock): only a server writing our recording offers it.
      const auto offered_ge = static_cast<uint32_t>(std::atoi(ge.c_str()));
      c.ext[ExtFamily::ge] = (c.cfg.ask[ExtFamily::ge] & offered_ge) |
                             (c.cfg.ask[ExtFamily::ge] != 0 ? offered_ge & kGeClock : 0u);
    } else if (cmd == "skins") {
      start_skins(c);
    } else if (cmd == "color" && w.count >= 2) {
      // The player's colours, as a mod sets them (a team's): the user info and the server told.
      c.cfg.topcolor = std::atoi(pg::word(w, 1));
      c.cfg.bottomcolor = w.count >= 3 ? std::atoi(pg::word(w, 2)) : c.cfg.topcolor;
      client_command(c, "setinfo topcolor " + std::to_string(c.cfg.topcolor));
      client_command(c, "setinfo bottomcolor " + std::to_string(c.cfg.bottomcolor));
    } else if ((cmd == "team" || cmd == "skin" || cmd == "name" || cmd == "topcolor" ||
                cmd == "bottomcolor") &&
               w.count >= 2) {
      const std::string value = pg::word(w, 1);
      if (cmd == "team") c.cfg.team = value;
      if (cmd == "skin") c.cfg.skin = value;
      if (cmd == "name") c.cfg.name = value;
      if (cmd == "topcolor") c.cfg.topcolor = std::atoi(value.c_str());
      if (cmd == "bottomcolor") c.cfg.bottomcolor = std::atoi(value.c_str());
      std::string ask = "setinfo ";
      ask += cmd;
      ask += " \"";
      ask += value;
      ask += '"';
      client_command(c, ask);
    } else if (cmd == "setinfo" && w.count >= 3) {
      std::string ask = "setinfo ";
      ask += pg::word(w, 1);
      ask += " \"";
      ask += pg::word(w, 2);
      ask += '"';
      client_command(c, ask);
    } else if (cmd == "connect" && w.count >= 2) {  // sent elsewhere (sv_redirect)
      c.sent_on = pg::word(w, 1);
    } else if (cmd == "reconnect" || cmd == "changing") {
      // The server changed the map: the signon again, to `begin` on the new one.
      if (cmd == "reconnect") {
        c.begun = false;
        if (c.stage == ClientStage::active) c.stage = ClientStage::signon;
        client_command(c, "new");
      }
    } else if (!cmd.empty() && cmd != "bf" && !line.starts_with("//") &&
               c.to_run.size() < kStuffedKept) {
      c.to_run.push_back(line);  // the rest runs in the window's console, as the server's
    }
  }
}

// The map's second checksum as the first prespawn sends it (signed, as the server prints it).
int32_t map_checksum(const QwClientEnd& c) {
  if (c.models.size() < 2) return 0;
  return static_cast<int32_t>(c.map_sum);
}

// The checksum a version of the map sends (0: not a map that reads).
uint32_t version_sum(const std::string& map, const std::vector<uint8_t>& bsp) {
  const MapChecksums sums = map_checksums(bsp);
  return sums.ok ? sent_checksum(map, sums) : 0;
}

// A server's reason for a drop in a player's words: a map whose checksum the server refused (its
// copy and the player's are other versions of it, as a later release's maps are) said plainly. It
// is the last word only when no other version was left to join with (map_versions.hpp).
std::string refusal_words(const std::string& why) {
  const size_t at = why.find("does not match (maps/");
  if (at == std::string::npos) return why;
  const size_t from = at + 21, end = why.find(".bsp", from);
  const std::string map = why.substr(from, end == std::string::npos ? 0 : end - from);
  return "the server plays another version of " + (map.empty() ? std::string("its map") : map) +
         " than yours and does not hand its version out, so it would not let you in";
}

// A file of the game's, read from its files or fetched this join (empty: neither).
std::vector<uint8_t> game_file(const QwClientEnd& c, const std::string& path) {
  if (const auto it = c.downloaded.find(path); it != c.downloaded.end()) return it->second;
  return c.cfg.read_file ? c.cfg.read_file(c.gamedir, path) : std::vector<uint8_t>{};
}

// The model checks (the player's and the eyes' whole files, CRC-16), then the map's checksum on
// the first `prespawn`.
void send_prespawn(QwClientEnd& c) {
  c.lists_done = true;
  if (c.cfg.use_map && c.models.size() >= 2) c.cfg.use_map(c.models[1], c.map_version);
  for (const auto& [key, path] :
       {std::pair{"pmodel", "progs/player.mdl"}, std::pair{"emodel", "progs/eyes.mdl"}}) {
    const std::vector<uint8_t> mdl = game_file(c, path);
    if (!mdl.empty())
      client_command(
          c, std::string("setinfo ") + key + " " + std::to_string(crc16(mdl.data(), mdl.size())));
  }
  client_command(
      c, "prespawn " + std::to_string(c.spawncount) + " 0 " + std::to_string(map_checksum(c)));
}

// The next of the content lacked asked for, or, with none left, `prespawn`.
void next_content_or_prespawn(QwClientEnd& c) {
  // The map's pack before anything else: from the web address, then the channel; once it is
  // held (or neither gave it) the rest, which a pack held leaves nothing of.
  if (c.repo.state == ge::shooter::MapRepoState::running) return;  // the repository's turn first
  if (!c.map_pack.empty() && !c.dl.active) {
    if (c.downloaded.count(c.map_pack) == 0) {
      if (c.web.on && !c.web.asked.contains(c.map_pack))
        wd::web_queue(c.web, web_config(c), c.map_pack);
      if (c.web.on && wd::web_busy(c.web)) return;
      if (!c.map_pack_asked) {
        c.map_pack_asked = true;
        c.dl = ClientDownload{};
        c.dl.name = c.map_pack;
        c.dl.active = true;
        c.dl.chunked = c.ext.has(ExtFamily::x, kXChunkedDl);
        c.dl.number = ++c.downloads_started;
        client_command(c, "download " + c.dl.name);
        return;
      }
    }
    c.map_pack.clear();
  }
  // From the server's web address first, the map and the rest at once: the channel waits until
  // the web is done and takes what it gave back.
  if (c.web.on && !c.dl.active) {
    const wd::WebConfig w = web_config(c);
    if (c.fetch_version && !c.web.asked.contains(c.models[1])) {
      c.fetch_version = false;
      c.web_version = true;
      wd::web_queue(c.web, w, c.models[1]);
    }
    // A path the web was asked for already came back from it: the channel's now.
    std::vector<std::string> channel;
    for (const std::string& path : c.wanted_content) {
      if (has_file(c, path)) continue;
      if (c.web.asked.contains(path))
        channel.push_back(path);
      else
        wd::web_queue(c.web, w, path);
    }
    c.wanted_content = std::move(channel);
    if (wd::web_busy(c.web)) return;
  }
  if (c.fetch_version && !c.dl.active) {  // the server's version of the map, before the rest
    c.dl = ClientDownload{};
    c.dl.name = c.models[1];
    c.dl.active = true;
    c.dl.chunked = c.ext.has(ExtFamily::x, kXChunkedDl);
    c.dl.number = ++c.downloads_started;
    client_command(c, "download " + c.dl.name);
    return;
  }
  while (!c.wanted_content.empty()) {
    const std::string path = c.wanted_content.front();
    c.wanted_content.erase(c.wanted_content.begin());
    if (has_file(c, path)) continue;
    c.dl = ClientDownload{};
    c.dl.name = path;
    c.dl.active = true;
    c.dl.chunked = c.ext.has(ExtFamily::x, kXChunkedDl);
    c.dl.number = ++c.downloads_started;
    client_command(c, "download " + path);
    return;
  }
  c.prespawn_held = false;
  send_prespawn(c);
}

// The version of the map the first `prespawn` sends (ClientConfig::map_versions): the one this
// server took last, else the player's own copy, else the next kept one, none whose checksum the
// server refused; with none left, the server's own is wanted first (`fetch_version`).
void choose_map_version(QwClientEnd& c) {
  c.map_version.clear();
  c.map_sum = 0;
  c.fetch_version = false;
  if (c.models.size() < 2 || c.models[1].empty()) return;
  const std::string& map = c.models[1];
  const auto refused = [&c](uint32_t sum) {
    return std::find(c.cfg.refused.begin(), c.cfg.refused.end(), sum) != c.cfg.refused.end();
  };
  std::vector<std::pair<std::string, uint32_t>> have;  // path ("" own), checksum
  if (const std::vector<uint8_t> own = game_file(c, map); !own.empty())
    have.emplace_back("", version_sum(map, own));
  if (c.cfg.map_versions)
    for (const auto& [path, bytes] : c.cfg.map_versions(map))
      have.emplace_back(path, version_sum(map, bytes));
  const std::pair<std::string, uint32_t>* pick = nullptr;
  const std::optional<uint32_t> last =
      c.cfg.remembered ? c.cfg.remembered(map) : std::optional<uint32_t>();
  for (const auto& h : have)
    if (last && h.second == *last && !refused(h.second)) pick = &h;
  for (const auto& h : have)
    if (pick == nullptr && !refused(h.second)) pick = &h;
  if (pick != nullptr) {
    c.map_version = pick->first;
    c.map_sum = pick->second;
    return;
  }
  // None the server takes (or none at all): its own fetched, kept as a version when the player
  // has a copy of his own.
  c.fetch_version = !have.empty();
  if (!have.empty()) c.map_sum = have.front().second;
}

// The lists complete: the map first, then every model and sound the game lacks, then `prespawn`.
void start_content(QwClientEnd& c) {
  c.wanted_content.clear();
  c.prespawn_held = true;
  if (c.cfg.map_begins && c.models.size() >= 2) c.cfg.map_begins(c.models[1]);
  choose_map_version(c);
  // A map the game lacks whose server names its pack: the pack is fetched first.
  c.map_pack.clear();
  c.map_pack_asked = false;
  if (c.cfg.fetch_map_pack && c.cfg.fetch_content && c.cfg.read_file && c.models.size() >= 2 &&
      !c.fetch_version && !has_file(c, c.models[1])) {
    const std::string pack = info_get(c.serverinfo, "*mappack");
    const std::string_view stem = ge::vfs::map_pack_stem(pack);
    if (plain_name(pack, true) && !stem.empty() && std::string(stem) + ".bsp" == c.models[1])
      c.map_pack = pack;
  }
  // A map the game lacks whose server names its map repositories: asked of them before the server.
  ge::shooter::map_repo_cancel(c.repo);
  c.repo = {};
  c.repo_took = false;
  if (c.cfg.fetch_map_repo && c.cfg.fetch_content && c.cfg.read_file && c.models.size() >= 2 &&
      !c.fetch_version && !has_file(c, c.models[1]) && c.models[1].starts_with("maps/") &&
      c.models[1].ends_with(".bsp")) {
    std::string game;
    std::vector<ge::shooter::MapRepo> repos;
    bool named = ge::shooter::read_map_repo_told(info_get(c.serverinfo, "*maprepo"), &game, &repos);
    if (!named && !c.cfg.map_repos.empty()) {
      repos = ge::shooter::read_map_repos(c.cfg.map_repos);
      game = ".";
      named = !repos.empty();
    }
    if (named) {
      ge::shooter::MapRepoOptions o;
      o.http.user_agent = c.cfg.web.user_agent;
      ge::shooter::map_repo_start(c.repo, std::move(repos), std::move(game),
                                  c.models[1].substr(5, c.models[1].size() - 9), o, c.now);
    }
  }
  if (c.cfg.fetch_content && c.cfg.read_file) {  // a client with no files cannot tell
    const auto want = [&c](const std::string& path) {
      if (!plain_name(path, true) || has_file(c, path)) return;
      for (const std::string& w : c.wanted_content)
        if (w == path) return;
      c.wanted_content.push_back(path);
    };
    const size_t models =
        c.cfg.fetch_map_only ? std::min<size_t>(c.models.size(), 2) : c.models.size();
    for (size_t i = 1; i < models; i++)
      if (!c.models[i].empty() && c.models[i][0] != '*') want(c.models[i]);
    for (size_t i = 1; !c.cfg.fetch_map_only && i < c.sounds.size(); i++)
      if (!c.sounds[i].empty()) want("sound/" + c.sounds[i]);
  }
  next_content_or_prespawn(c);
}

void on_list(QwClientEnd& c, const SvcMsg& m, bool models) {
  std::vector<std::string>& list = models ? c.models : c.sounds;
  int& last = models ? c.model_last : c.sound_last;
  const int start = m.ints[0];
  if (list.empty()) list.push_back("");
  for (size_t i = 0; i < m.strings.size(); i++) {
    const size_t slot = static_cast<size_t>(start) + 1 + i;
    if (list.size() <= slot) list.resize(slot + 1);
    list[slot] = m.strings[i];
  }
  last = start + static_cast<int>(m.strings.size());
  const int next = m.ints[1];
  const std::string sc = std::to_string(c.spawncount);
  if (next != 0) {
    client_command(c, std::string(models ? "modellist " : "soundlist ") + sc + " " +
                          std::to_string((last & 0xff00) + next));
  } else if (!models) {
    client_command(c, "modellist " + sc + " 0");
  } else {
    start_content(c);
  }
}

void on_entities(QwClientEnd& c, gn::Reader& r, bool delta) {
  const uint32_t seq = c.ch.incoming_sequence;
  const std::vector<EntityState>* from = nullptr;
  bool ok = true;
  if (delta) {
    const auto b = static_cast<uint32_t>(read_byte(r));
    const uint32_t full = seq - ((seq - b) & 0xffu);
    const ClientFrame& f = c.ring[full & 63];
    if (f.valid && f.sequence == full)
      from = &f.ents;
    else
      ok = false;
  }
  std::vector<EntityState> out;
  const std::vector<EntityState> none;
  if (!read_packet_entities(r, from, c.baselines, c.ext, out)) {
    c.error = "a damaged entity list";
    return;
  }
  ClientFrame& f = c.ring[seq & 63];
  f.sequence = seq;
  f.valid = ok;
  f.ents = std::move(out);
  if (ok) {
    c.valid_frame = static_cast<int>(seq);
    c.entities_last = static_cast<int64_t>(f.ents.size());
    (delta ? c.delta_frames : c.full_frames)++;
  } else {
    c.delta_misses++;
    c.valid_frame = -1;
  }
}

// A packet's frame through the node: its entities the newest snapshot's (qw_native_ents.hpp), in
// the list the classic frame fills; counted with the delta frames, as each snapshot is a delta
// against the one acked.
bool native_frame(QwClientEnd& c) {
  const uint32_t seq = c.ch.incoming_sequence;
  ClientFrame& f = c.ring[seq & 63];
  NativeEntsClient& e = c.native_ents;
  if (!native_ents_read(e, f.ents, &e.players)) return false;
  // The other players came on it too: each as his playerinfo would have set him, his time the
  // snapshot's arrival (once, so the prediction of him counts from it).
  const bool fresh = e.rep.newest != e.players_tick;
  e.players_tick = e.rep.newest;
  for (const PlayerState& p : e.players) {
    if (p.slot < 0 || p.slot >= 32 || p.slot == c.playernum) continue;
    c.players[p.slot] = p;
    c.player_seen[p.slot] = true;
    if (fresh) c.player_at[p.slot] = c.now;
  }
  f.sequence = seq;
  f.valid = true;
  c.valid_frame = static_cast<int>(seq);
  c.entities_last = static_cast<int64_t>(f.ents.size());
  c.delta_frames++;
  return true;
}

sh::MoveType move_type_of(const PlayerState& p) {
  switch (p.pm) {
    case PmType::spectator:
      return sh::MoveType::spectator;
    case PmType::old_spectator:
      return sh::MoveType::old_spectator;
    case PmType::fly:
      return sh::MoveType::fly;
    case PmType::none:
      return sh::MoveType::none;
    case PmType::lock:
      return sh::MoveType::lock;
    default:
      return p.dead ? sh::MoveType::dead : sh::MoveType::normal;
  }
}

}  // namespace detail::qw_client

}  // namespace shooters_edge::net
