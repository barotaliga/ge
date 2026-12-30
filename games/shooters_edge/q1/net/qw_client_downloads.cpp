// The scripted QuakeWorld client, its downloads (qw_client.hpp): the skins fetched or begun
// without, the map's pack and repository over the web, a download in pieces in both forms, and
// the picture uploaded.
//
// ge:summary The scripted QuakeWorld client's downloads: skins, map packs, the web, chunks, uploads
// ge:keywords qw-client download skins map-pack map-repo upload web-download
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/q1/net/qw_client_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_client;

namespace detail::qw_client {

bool has_file(const QwClientEnd& c, const std::string& path) {
  for (const std::string& f : c.cfg.files)
    if (f == path) return true;
  if (c.downloaded.count(path) != 0) return true;
  return c.cfg.read_file && !c.cfg.read_file(c.gamedir, path).empty();
}

// A name a player chose that may stand in a path: not empty, no climbing, no drive or backslash;
// a folder's (`model`) no '/' either, a skin's may hold one.
bool plain_name(const std::string& n, bool slash) {
  return !n.empty() && n[0] != '.' && n.find("..") == std::string::npos &&
         n.find_first_of(slash ? "\\:" : "/\\:") == std::string::npos;
}

// The game's settings for the web downloads: Quake's kinds of file, its base folder, its scheme;
// our own server is never told `download http`.
wd::WebConfig web_config(const QwClientEnd& c) {
  wd::WebConfig w = c.cfg.web;
  w.gamedir = c.gamedir == "qw" ? std::string() : c.gamedir;
  w.base_folder = "qw";
  w.referer_scheme = "quake";
  w.kinds = wd::quake_web_kinds();
  return w;
}

void next_skin_or_begin(QwClientEnd& c) {
  if (c.web.on) {  // from the web first: `begin` held until it is done
    const wd::WebConfig w = web_config(c);
    for (const std::string& path : std::exchange(c.wanted_skins, {}))
      if (!has_file(c, path)) wd::web_queue(c.web, w, path);
    if (wd::web_busy(c.web)) return;
  }
  while (!c.wanted_skins.empty()) {
    const std::string path = c.wanted_skins.front();
    c.wanted_skins.erase(c.wanted_skins.begin());
    if (has_file(c, path)) continue;
    // A Quake figure asked for only when the server had no second-game one.
    if (path.ends_with("/tris.mdl") && has_file(c, path.substr(0, path.size() - 4) + ".md2"))
      continue;
    c.dl = ClientDownload{};
    c.dl.name = path;
    c.dl.active = true;
    c.dl.chunked = c.ext.has(ExtFamily::x, kXChunkedDl);
    c.dl.number = ++c.downloads_started;
    client_command(c, "download " + path);
    return;
  }
  if (!c.begun) {
    c.begun = true;
    client_command(c, "begin " + std::to_string(c.spawncount));
    // Voice heard from here on, sent to the target asked for (q1/net/qw_talk.hpp).
    if (c.cfg.voice && c.ext.has(ExtFamily::x2, kX2Voice)) {
      client_command(c, "unmuteall");
      const std::string want = c.voice_to.empty() ? c.cfg.voice_to : c.voice_to;
      c.voice_to.clear();
      if (!want.empty()) qw_voice_target(c, want);
    }
  }
}

void start_skins(QwClientEnd& c) {
  c.wanted_skins.clear();
  const auto want = [&c](const std::string& path) {
    for (const std::string& w : c.wanted_skins)
      if (w == path) return;
    if (!has_file(c, path)) c.wanted_skins.push_back(path);
  };
  for (const std::string& u : c.userinfos) {
    if (u.empty() || !c.cfg.fetch_looks) continue;
    std::string skin = info_get(u, "skin"), model = info_get(u, "model");
    for (std::string* n : {&skin, &model})
      for (char& ch : *n) ch = ch >= 'A' && ch <= 'Z' ? char(ch - 'A' + 'a') : ch;
    if (skin.size() > 4 && skin.ends_with(".pcx")) skin.resize(skin.size() - 4);
    if (plain_name(skin, true)) want("skins/" + skin + ".pcx");
    if (!plain_name(model)) continue;
    const std::string folder = "players/" + model + "/";
    want(folder + "tris.md2");
    want(folder + "tris.mdl");
    if (plain_name(skin)) want(folder + skin + ".pcx");
  }
  // The map's extras: its name from the model list's first map ("maps/dm4.bsp").
  const std::string& world = c.models.size() >= 2 ? c.models[1] : std::string();
  if (world.starts_with("maps/") && world.ends_with(".bsp")) {
    const std::string map = world.substr(5, world.size() - 9);
    if (plain_name(map)) {
      if (c.cfg.fetch_lit && !has_file(c, "maps/" + map + ".lit") &&
          !has_file(c, "maps/lits/" + map + ".lit"))
        want("lits/" + map + ".lit");
      if (c.cfg.fetch_locs) want("locs/" + map + ".loc");
    }
  }
  next_skin_or_begin(c);
}

// The web downloads moved on: each file fetched kept as one over the channel; once none is left
// (or the web gave its files back), the channel's turn.

// A map pack fetched: every file of it held as fetched this join, the map's checksum taken from
// the map inside. A pack that does not read, or holds no such map, gives nothing: the files are
// then asked for one by one.
void take_map_pack(QwClientEnd& c, const std::vector<uint8_t>& bytes) {
  if (c.models.size() < 2) return;
  const std::string& world = c.models[1];
  ge::vfs::SearchPath pack;
  std::string why;
  if (!ge::vfs::open_map_pack(c.map_pack, bytes, world, &pack, &why)) return;
  for (const ge::vfs::Listed& l : ge::vfs::list(pack)) {
    std::vector<uint8_t> file;
    if (ge::vfs::read(pack, l.ref, &file, &why))
      c.downloaded[std::string(l.name)] = std::move(file);
  }
  if (const auto map = c.downloaded.find(world); map != c.downloaded.end())
    c.map_sum = version_sum(world, map->second);
}

// The map come from a map repository (or not): its one file kept, a pack's files held as fetched
// this join, a map's own and what is appended to it likewise. With nothing come, the server's turn.
void take_map_repo(QwClientEnd& c) {
  const ge::shooter::MapRepoFetch done = std::exchange(c.repo, {});
  for (const std::string& line : done.said) c.repo_said.push_back(line);
  std::string name, why;
  std::vector<uint8_t> bytes;
  if (c.models.size() < 2 || !ge::shooter::map_repo_file(done, &name, &bytes, &why)) return;
  const std::string& world = c.models[1];
  c.repo_took = true;
  c.repo_said.push_back(world + " came from " + ge::shooter::map_repo_page(done));
  if (c.cfg.keep_file) c.cfg.keep_file(c.gamedir, name, bytes, nullptr);
  if (done.shape != ge::shooter::MapRepoShape::map) {
    c.map_pack = name;
    take_map_pack(c, bytes);
    c.downloaded[name] = std::move(bytes);
    return;
  }
  c.map_sum = version_sum(world, bytes);
  ge::vfs::SearchPath with;
  if (ge::vfs::open_appended_map_pack(name, bytes, &with))
    for (const ge::vfs::Listed& l : ge::vfs::list(with)) {
      std::vector<uint8_t> file;
      if (ge::vfs::read(with, l.ref, &file, &why))
        c.downloaded[std::string(l.name)] = std::move(file);
    }
  c.downloaded[world] = std::move(bytes);
}

void step_web(QwClientEnd& c) {
  wd::WebDone done;
  wd::web_step(
      c.web, web_config(c), c.now,
      [&c](const std::string& path, bool) { return !has_file(c, path); }, done);
  const std::string& world = c.models.size() >= 2 ? c.models[1] : std::string();
  for (auto& [path, bytes] : done.files) {
    if (c.web_version && path == world) {  // the server's version of a map the player has
      c.web_version = false;
      const uint32_t sum = version_sum(path, bytes);
      const std::string kept =
          c.cfg.keep_version ? c.cfg.keep_version(path, sum, bytes) : std::string();
      c.downloaded[kept.empty() ? path + "#" + std::to_string(sum) : kept] = std::move(bytes);
      c.map_version = kept;
      c.map_sum = sum;
      continue;
    }
    if (c.prespawn_held && path == world) c.map_sum = version_sum(path, bytes);  // one it lacked
    if (c.cfg.keep_file) c.cfg.keep_file(c.gamedir, path, bytes, nullptr);
    if (path == c.map_pack) take_map_pack(c, bytes);
    c.downloaded[path] = std::move(bytes);
  }
  // What the web gave back goes over the channel: the map's version asked there again.
  for (const std::string& path : done.back) {
    if (c.web_version && path == world) {
      c.web_version = false;
      c.fetch_version = true;
    } else if (path == c.map_pack) {
      // The channel is asked next (next_content_or_prespawn).
    } else if (c.prespawn_held) {
      c.wanted_content.push_back(path);
    } else {
      c.wanted_skins.insert(c.wanted_skins.begin(), path);
    }
  }
  if (wd::web_busy(c.web) || c.dl.active) return;
  if (c.prespawn_held)
    next_content_or_prespawn(c);
  else
    next_skin_or_begin(c);
}

void finish_download(QwClientEnd& c, bool ok) {
  if (c.fetch_version && c.dl.name == c.models[1]) {  // the server's version of the map
    c.fetch_version = false;
    if (ok) {
      c.dl.bytes.resize(static_cast<size_t>(c.dl.size));
      const uint32_t sum = version_sum(c.dl.name, c.dl.bytes);
      const std::string path =
          c.cfg.keep_version ? c.cfg.keep_version(c.dl.name, sum, c.dl.bytes) : std::string();
      const std::string kept = path.empty() ? c.dl.name + "#" + std::to_string(sum) : path;
      c.downloaded[kept] = c.dl.bytes;
      if (c.dl.chunked) client_command(c, "nextdl -1 100 " + std::to_string(c.dl.number));
      c.map_version = path;
      c.map_sum = sum;
    } else {
      c.version_unfetched = true;
    }
    c.dl = ClientDownload{};
    next_content_or_prespawn(c);
    return;
  }
  const bool the_map = ok && c.prespawn_held && c.models.size() >= 2 && c.dl.name == c.models[1];
  if (ok) {
    c.dl.bytes.resize(static_cast<size_t>(c.dl.size));
    if (the_map) c.map_sum = version_sum(c.dl.name, c.dl.bytes);  // a map the player lacked
    c.downloaded[c.dl.name] = c.dl.bytes;
    if (c.cfg.keep_file)
      c.cfg.keep_file(c.gamedir, c.dl.name, c.dl.bytes, c.dl.has_origin ? &c.dl.origin : nullptr);
    if (c.dl.name == c.map_pack) take_map_pack(c, c.dl.bytes);
    if (c.dl.chunked) client_command(c, "nextdl -1 100 " + std::to_string(c.dl.number));
  }
  c.dl = ClientDownload{};
  if (c.prespawn_held)
    next_content_or_prespawn(c);
  else
    next_skin_or_begin(c);
}

void download_chunk(QwClientEnd& c, int chunk, const uint8_t* data) {
  if (!c.dl.active || !c.dl.chunked || c.dl.size < 0) return;
  const size_t n = c.dl.have.size();
  if (chunk < 0 || static_cast<size_t>(chunk) >= n || c.dl.have[static_cast<size_t>(chunk)]) return;
  std::memcpy(c.dl.bytes.data() + static_cast<size_t>(chunk) * kChunkBytes, data, kChunkBytes);
  c.dl.have[static_cast<size_t>(chunk)] = true;
  for (bool h : c.dl.have)
    if (!h) return;
  finish_download(c, true);
}

void on_download(QwClientEnd& c, const SvcMsg& m) {
  if (!c.dl.active) return;
  if (c.dl.chunked) {
    if (m.ints[0] == -1) {
      c.dl.size = m.ints.size() > 1 ? m.ints[1] : -1;
      if (c.dl.size < 0) {
        finish_download(c, false);
        return;
      }
      const size_t chunks = (static_cast<size_t>(c.dl.size) + kChunkBytes - 1) / kChunkBytes;
      c.dl.bytes.assign(chunks * kChunkBytes, 0);
      c.dl.have.assign(chunks, false);
      c.dl.asked.assign(chunks, -1);
      if (chunks == 0) finish_download(c, true);
    } else if (m.data.size() == static_cast<size_t>(kChunkBytes)) {
      download_chunk(c, m.ints[0], m.data.data());
    }
    return;
  }
  const int size = m.ints[0];
  if (size < 0) {
    finish_download(c, false);
    return;
  }
  c.dl.bytes.insert(c.dl.bytes.end(), m.data.begin(), m.data.end());
  c.dl.percent = m.ints[1];
  if (m.ints[1] >= 100) {
    c.dl.size = static_cast<int>(c.dl.bytes.size());
    finish_download(c, true);
  } else {
    client_command(c, "nextdl");
  }
}

// The next block of the screenshot the server asked for, with the share done.
void send_upload_block(QwClientEnd& c) {
  ClientUpload& u = c.up;
  if (!u.sending) return;
  const size_t n = std::min(kUploadBlock, u.data.size() - u.at);
  ClcMsg m;
  m.id = clc::upload;
  m.size = static_cast<int>(n);
  m.data.assign(u.data.begin() + static_cast<std::ptrdiff_t>(u.at),
                u.data.begin() + static_cast<std::ptrdiff_t>(u.at + n));
  u.at += n;
  m.percent = static_cast<int>(u.at * 100 / u.data.size());
  uint8_t buf[kUploadBlock + 16];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  write_clc(w, m);
  channel_reliable(c.ch, buf, w.size);
  if (u.at < u.data.size()) return;
  u.said.emplace_back("Upload completed");
  u.sending = false;
  u.data.clear();
}

}  // namespace detail::qw_client

}  // namespace shooters_edge::net
