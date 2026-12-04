// LAB `se-map-repo`: A SERVER'S MAPS KEPT IN A MAP REPOSITORY (genres/shooter/map_repo.hpp,
// docs/levels.md § Map repositories), the repository a file server on loopback. Two questions, each
// a table:
//
//   1. THE SHAPES. One map and the sound and model it names, held three ways (the map's pack, the
//      map with its files on its end as a zip, a package folder that is listed): each fetched, kept
//      in an empty game folder and read back out of it byte for byte.
//   2. THE SERVER AND ITS PLAYERS. A QuakeWorld server with `sv_map_repo` and no such map is voted
//      to it by a client of ours and one that knows nothing of repositories: what the server and
//      each client asked of the repository, and what each client was sent by the server.
//
// `--repo=<address> --map=<name> [--game=<folder>] [--keep=<dir>]` fetches a real map from a real
// repository too (a GitHub repository or a web address), and keeps it with `--keep`; `--list` and
// `--list-tail` say where a mirror on a plain address answers a folder's listing. Those numbers are
// the network's and stay out of the digest.
//
// ge:summary Lab: a map fetched from a map repository in each shape, by a server and its client
// ge:keywords lab se-map-repo map-repo map-repository sv_map_repo cl_map_repo maprepo package
// ge:keywords appended-zip loopback vote-map
// ge:skill shooter net labs
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "brush/write.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "net/sim_network.hpp"
#include "server/config.hpp"
#include "server/server.hpp"
#include "shooter/map_repo.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/q1/net/qw_client.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gl = ge::lab;
namespace cc = ge::classic::content;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sh = ge::shooter;
namespace se = shooters_edge::net;
namespace vfs = ge::vfs;
namespace fs = std::filesystem;

struct Served {
  gn::FileServer server;
  std::map<std::string, std::vector<uint8_t>> files;
};

bool open(Served& s, std::string& error) {
  return gn::file_server_open(
      s.server, gn::loopback_v4(0), {},
      [&s](const std::string& path, std::vector<uint8_t>& out) {
        const auto f = s.files.find(path);
        if (f == s.files.end()) return false;
        out = f->second;
        return true;
      },
      error);
}

std::string host(const Served& s) {
  return "http://127.0.0.1:" + std::to_string(s.server.listener.local.port) + "/";
}

// The repository under the served folder `under`, its listings under `lists/`.
sh::MapRepo repo_at(const Served& s, const std::string& under) {
  sh::MapRepo r;
  r.named = under;
  r.files = host(s) + under + "/";
  r.list_head = host(s) + "lists/" + under + "/";
  r.list_tail = ".json";
  r.page = "the " + under + " repository";
  return r;
}

// The fixture halls with entities that name a sound and a model.
bool halls(std::vector<uint8_t>& out, std::string& error) {
  ge::brush::Fixture map = ge::brush::sample_fixture();
  const auto entity = [](std::vector<std::pair<std::string, std::string>> pairs) {
    ge::brush::Entity e;
    for (auto& [k, v] : pairs) e.pairs.emplace_back(std::move(k), std::move(v));
    return e;
  };
  map.entities.push_back(entity({{"classname", "ambient_hum"}, {"noise", "ambience/hum.wav"}}));
  map.entities.push_back(entity({{"classname", "item_flag"}, {"mdl", "progs/flag.mdl"}}));
  return ge::brush::write_bsp(map, ge::brush::Family::v29, &out, &error);
}

void put(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

const char* shape_name(sh::MapRepoShape s) {
  return s == sh::MapRepoShape::pack      ? "the map's pack"
         : s == sh::MapRepoShape::map     ? "the map"
         : s == sh::MapRepoShape::package ? "a package folder"
                                          : "none";
}

// 1. One repository a shape; each fetched, kept and read back.
bool shapes(gl::Lab& lab, Served& s, const vfs::NamedFiles& files, const fs::path& root) {
  std::string error;
  const std::string map_file = files[0].first;
  std::vector<uint8_t> pack, with = files[0].second;
  bool zip = false;
  if (!vfs::build_map_pack(files, map_file, &pack, &zip, &error)) {
    lab.fail("se-map-repo: the pack: " + error, "next: run tests/vfs_map_pack_test.cpp");
    return false;
  }
  const std::vector<uint8_t> rest =
      vfs::write_stored_zip(vfs::NamedFiles(files.begin() + 1, files.end()));
  with.insert(with.end(), rest.begin(), rest.end());
  s.files["packs/id1/maps/halls.pak"] = pack;
  s.files["maps/id1/maps/halls.bsp"] = with;
  std::string listing = R"({"tree":[{"path":"maps","type":"tree"})";
  for (const auto& [name, bytes] : files) {
    s.files["folders/id1/package/halls/" + name] = bytes;
    listing += R"(,{"path":")" + name + R"(","type":"blob"})";
  }
  s.files["lists/folders/id1/package/halls.json"] = {listing.begin(), listing.end()};
  s.files["lists/folders/id1/package/halls.json"].push_back(']');
  s.files["lists/folders/id1/package/halls.json"].push_back('}');

  gl::LabTable t{
      "One map in a repository's three shapes, fetched and kept",
      {"repository holds", "requests", "bytes fetched", "kept as", "bytes kept", "files read back"},
      {}};
  int whole = 0;
  double now = 0;
  for (const char* under : {"packs", "maps", "folders"}) {
    const uint64_t before = s.server.stats.served + s.server.stats.not_found;
    sh::MapRepoFetch f;
    sh::map_repo_start(f, {repo_at(s, under)}, "id1", "halls", {}, now);
    for (int i = 0; i < 400000 && !sh::map_repo_step(f, now); i++) {
      now += 0.001;
      gn::file_server_step(s.server, now);
    }
    const fs::path dir = root / under / "id1";
    std::string kept;
    if (f.state != sh::MapRepoState::done || !sh::map_repo_keep(f, dir.string(), &kept, &error)) {
      lab.fail("se-map-repo: " + std::string(under) + ": " + f.error + error,
               "next: run tests/shooter_map_repo_test.cpp");
      return false;
    }
    // Read back as a game reads: the folder opened, the map first, then each of its files.
    cc::SearchPath game;
    int same = 0;
    if (cc::open_game_dir((root / under).string(), "id1", game, error))
      for (const auto& [name, bytes] : files) {
        std::vector<uint8_t> store;
        std::span<const uint8_t> got = cc::find_file(game, name, store);
        // A zip on a map's end is not the map.
        if (name == map_file) got = got.first(std::min(got.size(), bytes.size()));
        same += got.size() == bytes.size() && std::equal(got.begin(), got.end(), bytes.begin());
      }
    whole += same == static_cast<int>(files.size());
    t.rows.push_back({shape_name(f.shape),
                      std::to_string(s.server.stats.served + s.server.stats.not_found - before),
                      std::to_string(sh::map_repo_received(f)), kept,
                      std::to_string(fs::file_size(dir / kept)),
                      std::to_string(same) + " of " + std::to_string(files.size())});
  }
  lab.table(t);
  lab.metric("shapes.whole", whole, "count");
  if (whole != 3) {
    lab.fail("se-map-repo: a shape did not give every file back out of what was kept",
             "next: run tests/shooter_map_repo_test.cpp");
    return false;
  }
  return true;
}

// 2. A server with the repository and two clients voted onto a map none of them has.
bool round_trip(gl::Lab& lab, Served& s, const fs::path& root) {
  std::string error;
  std::vector<uint8_t> own;
  vfs::write_pak({{"readme.txt", std::vector<uint8_t>(4, 'x')}}, &own, &error);
  put(root / "server" / se::kGameFolder / "pak0.pak", own);
  gs::ServerConfig c;
  c.hostname = "Repo Night";
  c.map = "arena";
  c.maxclients = 8;
  c.root = (root / "server").string();
  c.rules["sv_map_repo"] = host(s) + "packs";
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport sp, cp[2];
  gn::open_sim_transport(sp, net, gn::sim_address(0, 27500));
  gs::Server server;
  if (!gs::server_open(server, se::qw_game(), c, &sp, nullptr, error)) {
    lab.fail("se-map-repo: the server: " + error, "next: run tests/shooters_edge_qw_game_test.cpp");
    return false;
  }
  struct Got {
    int files = 0;
    uint64_t bytes = 0;
    std::string names;
  } got[2];
  se::QwClientEnd ends[2];
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(cp[i], net, gn::sim_address(uint32_t(i + 1), 27001));
    se::ClientConfig cc;
    cc.name = i == 0 ? "ours" : "other";
    cc.qport = static_cast<uint16_t>(300 + i);
    cc.fetch_content = true;
    cc.fetch_map_repo = cc.fetch_map_pack = i == 0;
    cc.read_file = [](const std::string&, const std::string& path) {
      const bool lacked =
          path.starts_with("maps/") || path == "sound/ambience/hum.wav" || path == "progs/flag.mdl";
      return lacked ? std::vector<uint8_t>() : std::vector<uint8_t>(10, 1);
    };
    cc.keep_file = [&got, i](const std::string&, const std::string& path,
                             const std::vector<uint8_t>& bytes, const vfs::ArchiveOrigin*) {
      got[i].files++;
      got[i].bytes += bytes.size();
      got[i].names += (got[i].names.empty() ? "" : " ") + path;
    };
    se::client_start(ends[i], cp[i], gn::sim_address(0, 27500), cc, 0);
  }
  const auto frames = [&](int most, const auto& until) {
    for (int f = 0; f < most && !until(); f++) {
      const int64_t now = server.now_us;
      gn::sim_advance(net, now);
      gn::file_server_step(s.server, static_cast<double>(now) / 1e6);
      for (se::QwClientEnd& e : ends) se::client_tick(e, now);
      gs::server_frame(server);
    }
    return until();
  };
  const auto both = [&](int spawn) {
    for (const se::QwClientEnd& e : ends)
      if (e.stage != se::ClientStage::active || e.spawncount != spawn) return false;
    return true;
  };
  const uint64_t before = s.server.stats.served;
  bool ok = frames(2000, [&] { return both(1); });
  se::client_command(ends[0], "vote map halls");
  ok = ok && frames(200, [&] { return false; }) == false;
  se::client_command(ends[1], "vote yes");
  ok = ok && frames(60000, [&] { return both(2); });
  const uint64_t asked = s.server.stats.served - before;  // the pack, each time it went
  std::string told;
  for (const std::string& p : ends[1].prints)
    if (p.find("halls is here") != std::string::npos) told = p;
  while (!told.empty() && told.back() == '\n') told.pop_back();
  // The port is the machine's: named plainly, so the digest holds.
  if (const size_t at = told.find(host(s)); at != std::string::npos)
    told.replace(at, host(s).size(), "http://<the repository>/");
  const bool on_disk = fs::exists(root / "server" / se::kGameFolder / "maps" / "halls.pak");
  gs::server_close(server);
  if (!ok) {
    lab.fail("se-map-repo: the server did not reach the map with both clients on it",
             "next: run tests/shooters_edge_qw_map_repo_test.cpp");
    return false;
  }
  gl::LabTable t{"A vote for a map nobody has, on a server with a map repository",
                 {"who", "asked the repository", "files it kept", "bytes", "which"},
                 {}};
  t.rows.push_back({"the server", "once", on_disk ? "1" : "0",
                    on_disk ? std::to_string(fs::file_size(root / "server" / se::kGameFolder /
                                                           "maps" / "halls.pak"))
                            : "0",
                    "maps/halls.pak"});
  t.rows.push_back({"our client", asked >= 2 ? "once" : "never", std::to_string(got[0].files),
                    std::to_string(got[0].bytes), got[0].names});
  t.rows.push_back({"a client that knows no repository", "never (the server sent each file)",
                    std::to_string(got[1].files), std::to_string(got[1].bytes), got[1].names});
  lab.table(t);
  lab.note("The players were told: " + told);
  lab.metric("net.repo-requests", static_cast<double>(asked), "count");
  lab.metric("net.ours-files", got[0].files, "count");
  lab.metric("net.other-files", got[1].files, "count");
  lab.metric("net.server-kept", on_disk ? 1 : 0, "bool");
  if (asked != 2 || got[0].files != 1 || got[1].files < 1 || !on_disk) {
    lab.fail(
        "se-map-repo: our client did not fetch the one file from the repository, or the "
        "other client was not served the map's files",
        "next: run tests/shooters_edge_qw_map_repo_test.cpp");
    return false;
  }
  return true;
}

// A real repository, by the wall clock.
void live(gl::Lab& lab) {
  std::vector<sh::MapRepo> repos = sh::read_map_repos(lab.arg("repo"));
  if (repos.empty()) {
    lab.fail("se-map-repo: --repo=" + lab.arg("repo") + " is no repository address",
             "next: pass github:<owner>/<repo>[@<ref>][/<folder>] or an http(s) address");
    return;
  }
  // A mirror of a GitHub repository on a plain address: where its folders' listings are asked.
  if (!lab.arg("list").empty())
    for (sh::MapRepo& r : repos) {
      r.list_head = lab.arg("list");
      r.list_tail = lab.arg("list-tail");
    }
  const auto t0 = std::chrono::steady_clock::now();
  const auto now = [&t0] {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  };
  sh::MapRepoFetch f;
  sh::map_repo_start(f, repos, lab.arg("game"), lab.arg("map"), {}, now());
  while (!sh::map_repo_step(f, now()) && now() < 300) {
  }
  gl::LabTable t{
      "The map " + lab.arg("map") + " of " + lab.arg("game") + " from " + lab.arg("repo"),
      {"came as", "files", "bytes", "seconds", "kept as"},
      {}};
  std::string kept = "(not kept: pass --keep=<game folder>)", error;
  if (f.state == sh::MapRepoState::done && !lab.arg("keep").empty() &&
      !sh::map_repo_keep(f, lab.arg("keep"), &kept, &error))
    kept = error;
  t.rows.push_back({f.state == sh::MapRepoState::done ? shape_name(f.shape) : f.error,
                    std::to_string(f.files.size()), std::to_string(sh::map_repo_received(f)),
                    std::to_string(now()), kept});
  lab.table(t, gl::Det::measured);
  for (const std::string& line : f.said) lab.note(line);
  lab.metric("live.done", f.state == sh::MapRepoState::done ? 1 : 0, "bool", gl::Det::measured);
}

void run(gl::Lab& lab) {
  std::string error;
  Served s;
  if (!open(s, error)) {
    lab.fail("se-map-repo: no file server on loopback: " + error,
             "next: run where a loopback TCP socket can be opened");
    return;
  }
  std::vector<uint8_t> map;
  if (!halls(map, error)) {
    lab.fail("se-map-repo: the fixture halls: " + error, "next: run tests/brush_write_test.cpp");
    return;
  }
  const fs::path root = fs::temp_directory_path() / "ge_lab_se_map_repo";
  fs::remove_all(root);
  const vfs::NamedFiles files = {{"maps/halls.bsp", map},
                                 {"progs/flag.mdl", std::vector<uint8_t>(2500, 4)},
                                 {"sound/ambience/hum.wav", std::vector<uint8_t>(4000, 3)}};
  if (shapes(lab, s, files, root)) round_trip(lab, s, root);
  gn::file_server_close(s.server);
  fs::remove_all(root);
  if (!lab.arg("repo").empty()) live(lab);
}

const gl::LabSpec kSpec{
    "se-map-repo",
    gl::LabKind::sim,
    "game:shooters_edge",
    "genres/shooter/map_repo.hpp and the QuakeWorld server's sv_map_repo: a server's maps kept in "
    "a map repository, fetched when asked for",
    "shooter",
    "Is a map fetched whole from a repository in each shape it may be held in, and does a server "
    "that lacks a voted map fetch it once while our client fetches its one file from the "
    "repository itself and any other client is still served by the server?",
    {
        {"repo", "", "a real repository to fetch --map from too (github:<owner>/<repo> or a URL)"},
        {"game", "id1", "the game folder the repository files the map under"},
        {"map", "", "the map to fetch from --repo"},
        {"keep", "", "a game folder on disk to keep that map in"},
        {"list", "",
         "for a mirror on a plain address: the address a folder's listing is asked under "
         "(<list><game>/package/<map><list-tail>, a GitHub tree's JSON)"},
        {"list-tail", "", "what follows the folder in a listing's address"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
