// LAB `se-map-pack`: A MAP AND ITS FILES AS ONE ARCHIVE (engine/vfs/map_pack.hpp, docs/levels.md
// § Map packs). Three questions, each a table:
//
//   1. PACKED. A game folder with a loose map, the sound and model its entities name, its light
//      beside it, and a file the game already has in its own pack: the plan says which go in
//      (classic/content/map_pack_build.hpp), the pack is written, the loose files deleted, and the
//      folder opened afresh must give every file back byte for byte out of the pack.
//   2. EVERY ARCHIVE. The same files wrapped every way a pack may come (pack, zip, tar, tar.gz,
//      RAR, LHA, 7z, and the map alone under gzip) and opened as the map's pack.
//   3. OVER THE NETWORK. A QuakeWorld server playing the map out of its pack, joined by a client
//      of ours and by one that knows nothing of packs: what each fetched.
//
// `--root=<basedir> --game=<folder>` adds a player's own folder: every loose map there planned
// (nothing written), with what a pack of it would hold. Those numbers are the folder's and stay
// out of the digest.
//
// ge:summary Lab: a map packed with its files, opened from every archive, fetched as one download
// ge:keywords lab se-map-pack map-pack map-pak mappack plan_map_pack download stock-client
// ge:skill vfs classic labs
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooter/map_pack_slot.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_pack_build.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "vfs/lha.hpp"
#include "vfs/lzma.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"
#include "vfs/rar.hpp"
#include "vfs/tar.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gl = ge::lab;
namespace cc = ge::classic::content;
namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace fs = std::filesystem;
namespace vfs = ge::vfs;

void put(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

const char* state_name(cc::NeedState s) {
  return s == cc::NeedState::packed      ? "packed"
         : s == cc::NeedState::installed ? "installed"
                                         : "missing";
}

// The fixture halls with entities that name a sound, a model and a sound the game has already.
bool halls(std::vector<uint8_t>& out, std::string& error) {
  ge::bsp::Fixture map = ge::bsp::sample_fixture();
  const auto entity = [](std::vector<std::pair<std::string, std::string>> pairs) {
    ge::bsp::Entity e;
    for (auto& [k, v] : pairs) e.pairs.emplace_back(std::move(k), std::move(v));
    return e;
  };
  map.entities.push_back(entity({{"classname", "ambient_hum"}, {"noise", "ambience/hum.wav"}}));
  map.entities.push_back(entity({{"classname", "item_flag"}, {"mdl", "progs/flag.mdl"}}));
  map.entities.push_back(entity({{"classname", "ambient_drip"}, {"noise", "ambience/drip1.wav"}}));
  map.entities.push_back(entity({{"classname", "speaker"}, {"noise", "speech/lost.wav"}}));
  return ge::bsp::write_bsp(map, ge::bsp::Family::v29, &out, &error);
}

// What each client of the round trip fetched.
struct Fetched {
  int files = 0;
  uint64_t bytes = 0;
  std::string names;
  bool active = false;
};

// A QuakeWorld server playing `map_file` out of `pack`, joined by our client and by one that
// knows nothing of packs.
bool round_trip(const std::string& name, const std::vector<uint8_t>& pack,
                const std::vector<uint8_t>& map, Fetched out[2], std::string& error) {
  cn::ServerConfig cfg;
  const std::string map_file = "maps/arena.bsp";
  vfs::SearchPath in_pack;
  if (!vfs::open_map_pack(name, pack, map_file, &in_pack, &error)) return false;
  cfg.read_file = [&](const std::string& path, std::vector<uint8_t>* bytes) {
    if (path == name) {
      *bytes = pack;
      return true;
    }
    const vfs::FileRef* f = vfs::find(in_pack, path);
    return f != nullptr && vfs::read(in_pack, *f, bytes, nullptr);
  };
  cfg.map_pack = [&](const std::string& asked) { return asked == map_file ? name : std::string(); };
  ge::quakec::Progs progs;
  if (!sv::build_test_mod(progs, error)) return false;
  sv::QcServerOptions so;
  so.loop.max_edicts = 1024;
  const std::unique_ptr<sv::QcServer> qc = sv::make_qc_server(progs, so, error);
  if (!qc) return false;
  sv::MapSpec spec;
  spec.name = "arena";
  spec.models = sv::arena_models();
  spec.entities = sv::kArenaEntities;
  if (!sv::load_map(*qc, spec, error)) return false;
  gn::LinkConditions lan;
  gn::conditions_preset("lan", lan);
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport st, ct[2];
  gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
  const sv::RulesRunner rules = sv::qc_runner_over(*qc);
  auto server = std::make_unique<cn::QwServer>();
  if (!cn::qw_start(*server, rules, st, cfg, error)) return false;
  auto ends = std::make_unique<cn::QwClientEnd[]>(2);
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ct[i], net, gn::sim_address(uint32_t(i + 1), cn::kPortClient));
    cn::ClientConfig c;
    c.name = i == 0 ? "ours" : "other";
    c.qport = static_cast<uint16_t>(300 + i);
    c.fetch_content = true;
    c.fetch_map_pack = i == 0;
    // Each has the game's own files and lacks the map and what came with it.
    c.read_file = [](const std::string&, const std::string& path) {
      const bool lacked =
          path.starts_with("maps/") || path == "sound/ambience/hum.wav" || path == "progs/flag.mdl";
      return lacked ? std::vector<uint8_t>() : std::vector<uint8_t>(10, 1);
    };
    c.keep_file = [out, i](const std::string&, const std::string& path,
                           const std::vector<uint8_t>& bytes, const vfs::ArchiveOrigin*) {
      out[i].files++;
      out[i].bytes += bytes.size();
      out[i].names += (out[i].names.empty() ? "" : " ") + path;
    };
    cn::client_start(ends[i], ct[i], gn::sim_address(0, cn::kPortServer), c, 0);
  }
  int64_t now = 0;
  for (int f = 0; f < 4000; f++) {
    if (ends[0].stage == cn::ClientStage::active && ends[1].stage == cn::ClientStage::active) break;
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(*server, now);
    for (int i = 0; i < 2; i++) cn::client_tick(ends[i], now);
  }
  for (int i = 0; i < 2; i++) out[i].active = ends[i].stage == cn::ClientStage::active;
  const auto held = ends[0].downloaded.find(map_file);
  if (held == ends[0].downloaded.end() || held->second != map) {
    error = "our client does not hold the map out of the pack it fetched";
    return false;
  }
  return true;
}

void run(gl::Lab& lab) {
  std::string error;
  const cc::Profile& q1 = cc::q1_profile();
  const fs::path root = fs::temp_directory_path() / "ge_lab_se_map_pack";
  fs::remove_all(root);
  const fs::path base = root / std::string(q1.base_dir);
  std::vector<uint8_t> map;
  if (!halls(map, error)) {
    lab.fail("se-map-pack: the fixture halls: " + error, "next: run tests/bsp_write_test.cpp");
    return;
  }
  const std::vector<uint8_t> hum(4000, 3), flag(2500, 4), light(1200, 5), drip(900, 6);
  std::vector<uint8_t> pak0;
  if (!vfs::write_pak({{"sound/ambience/drip1.wav", drip}}, &pak0, &error)) {
    lab.fail("se-map-pack: the game's own pack: " + error, "next: run tests/vfs_pak_test.cpp");
    return;
  }
  put(base / "pak0.pak", pak0);
  put(base / "maps" / "halls.bsp", map);
  put(base / "maps" / "halls.lit", light);
  put(base / "sound" / "ambience" / "hum.wav", hum);
  put(base / "progs" / "flag.mdl", flag);

  // 1. Packed.
  cc::SearchPath files;
  cc::MapPackPlan plan;
  if (!cc::open_game_dir(root.string(), std::string(q1.base_dir), files, error) ||
      !cc::plan_map_pack(files, q1, "halls", plan, error)) {
    lab.fail("se-map-pack: the plan: " + error,
             "next: run tests/classic_content_map_pack_build_test.cpp");
    return;
  }
  gl::LabTable needs{"What the map needs, and what came of it",
                     {"file", "kind", "named by", "state", "bytes"},
                     {}};
  for (const cc::MapPackLine& l : plan.lines)
    needs.rows.push_back({l.path, l.kind, l.from, state_name(l.state),
                          l.state == cc::NeedState::packed ? std::to_string(l.size) : "-"});
  lab.table(needs);
  vfs::MapPackWritten written;
  if (!vfs::write_map_pack(plan.folder, plan.files, plan.map_file, &written, &error)) {
    lab.fail("se-map-pack: the pack: " + error, "next: run tests/vfs_map_pack_test.cpp");
    return;
  }
  for (const std::string& loose : plan.loose) fs::remove(loose);
  cc::SearchPath again;
  bool same = cc::open_game_dir(root.string(), std::string(q1.base_dir), again, error);
  std::vector<uint8_t> store;
  const auto is = [&](const char* name, const std::vector<uint8_t>& want) {
    const auto got = cc::find_file(again, name, store);
    return std::vector<uint8_t>(got.begin(), got.end()) == want;
  };
  same = same && is("maps/halls.bsp", map) && is("sound/ambience/hum.wav", hum) &&
         is("progs/flag.mdl", flag) && is("maps/halls.lit", light) &&
         is("sound/ambience/drip1.wav", drip);
  lab.metric("pack.files", static_cast<double>(written.files), "count");
  lab.metric("pack.bytes", static_cast<double>(written.bytes), "bytes");
  lab.metric("pack.files-bytes", static_cast<double>(plan.bytes), "bytes");
  lab.metric("pack.installed", plan.installed, "count");
  lab.metric("pack.missing", plan.missing, "count");
  lab.metric("pack.reads-back", same ? 1 : 0, "bool");
  if (!same)
    lab.fail("se-map-pack: the folder opened afresh does not give the packed files back",
             "next: run tests/classic_content_map_pack_test.cpp");

  // 2. Every archive.
  const vfs::NamedFiles& held = plan.files;
  std::vector<uint8_t> pak;
  vfs::write_pak(held, &pak, &error);
  const std::vector<uint8_t> tar = vfs::write_tar(held);
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> kinds = {
      {"halls.pak", pak},
      {"halls.pk3", vfs::write_stored_zip(held)},
      {"halls.tar", tar},
      {"halls.tar.gz", vfs::write_gzip(tar)},
      {"halls.rar", vfs::write_rar(held)},
      {"halls.lzh", vfs::write_lha(held)},
      {"halls.7z", vfs::write_7z("maps/halls.bsp", map)},
      {"halls.gz", vfs::write_gzip(map, "halls.bsp")},
  };
  gl::LabTable opened{"The pack in every archive", {"pack", "bytes", "opens", "files", "map"}, {}};
  int ok = 0;
  for (const auto& [name, bytes] : kinds) {
    vfs::SearchPath sp;
    std::string why;
    const bool opens = vfs::open_map_pack("maps/" + name, bytes, "maps/halls.bsp", &sp, &why);
    std::vector<uint8_t> got;
    const vfs::FileRef* f = opens ? vfs::find(sp, "maps/halls.bsp") : nullptr;
    const bool right = f != nullptr && vfs::read(sp, *f, &got, &why) && got == map;
    ok += right ? 1 : 0;
    opened.rows.push_back({name, std::to_string(bytes.size()), opens ? "yes" : "no: " + why,
                           std::to_string(vfs::list(sp).size()), right ? "the same" : "differs"});
  }
  lab.table(opened);
  lab.metric("archives.opened", ok, "count");
  if (ok != static_cast<int>(kinds.size()))
    lab.fail("se-map-pack: " + std::to_string(kinds.size() - static_cast<size_t>(ok)) +
                 " archive kinds did not open as the map's pack",
             "next: run tests/vfs_map_pack_test.cpp");

  // The pack inside another archive, and archives inside archives.
  {
    const auto packed = [&](const vfs::NamedFiles& in) {
      std::vector<uint8_t> out;
      vfs::write_pak(in, &out, &error);
      return out;
    };
    const std::vector<uint8_t> in_maps = packed({{"maps/halls.pak", pak}});
    const std::vector<uint8_t> in_top = packed({{"halls.pak", pak}});
    const std::vector<std::pair<std::string, std::vector<uint8_t>>> carriers = {
        {"maps.pak/maps/halls.pak", in_maps},
        {"maps.pak/halls.pak", in_top},
        {"all.pak/pak0.pak + all.pak/maps.pak/halls.pak",
         packed({{"pak0.pak", pak0}, {"maps.pak", in_top}})},
    };
    gl::LabTable nested{"The pack inside another archive",
                        {"lies at", "sources", "pack found as", "files", "map", "the game's drip"},
                        {}};
    int found_in = 0;
    for (const auto& [where, bytes] : carriers) {
      vfs::SearchPath mounted;
      std::string why;
      vfs::add_archive(&mounted, where.substr(0, where.find('/')), bytes, "id1", &why);
      ge::shooter::FoundMapPack found;
      const bool any = ge::shooter::find_map_pack({&mounted, "", ".bsp"}, "maps/halls.bsp", &found);
      std::vector<uint8_t> got;
      const vfs::FileRef* f = any ? vfs::find(found.vfs, "maps/halls.bsp") : nullptr;
      const bool right = f != nullptr && vfs::read(found.vfs, *f, &got, &why) && got == map;
      found_in += right ? 1 : 0;
      nested.rows.push_back(
          {where, std::to_string(mounted.sources.size()), any ? found.name : "not found",
           std::to_string(found.vfs.files), right ? "the same" : "differs",
           vfs::find(mounted, "sound/ambience/drip1.wav") != nullptr ? "found" : "-"});
    }
    lab.table(nested);
    lab.metric("nested.found", found_in, "count");
    if (found_in != static_cast<int>(carriers.size()))
      lab.fail("se-map-pack: a pack inside another archive was not found",
               "next: run tests/shooter_map_pack_slot_test.cpp");
  }

  // 3. Over the network.
  std::vector<uint8_t> arena_pack;
  bool zip = false;
  const std::vector<uint8_t> arena(60000, 0x5a);
  Fetched got[2];
  if (!vfs::build_map_pack(
          {{"maps/arena.bsp", arena}, {"sound/ambience/hum.wav", hum}, {"progs/flag.mdl", flag}},
          "maps/arena.bsp", &arena_pack, &zip, &error) ||
      !round_trip("maps/arena.pak", arena_pack, arena, got, error)) {
    lab.fail("se-map-pack: the round trip: " + error,
             "next: run tests/shooters_edge_map_pack_offer_test.cpp");
  } else {
    gl::LabTable net{"What each client fetched from a server playing the map out of its pack",
                     {"client", "joined", "downloads", "bytes", "files"},
                     {}};
    const char* who[2] = {"ours (told the pack)", "any other (told nothing)"};
    for (int i = 0; i < 2; i++)
      net.rows.push_back({who[i], got[i].active ? "yes" : "no", std::to_string(got[i].files),
                          std::to_string(got[i].bytes), got[i].names});
    lab.table(net);
    lab.metric("net.ours-downloads", got[0].files, "count");
    lab.metric("net.other-downloads", got[1].files, "count");
    if (!got[0].active || !got[1].active || got[0].files != 1 || got[1].files < 1)
      lab.fail("se-map-pack: a client did not join, or ours fetched more than the pack",
               "next: run tests/shooters_edge_map_pack_offer_test.cpp");
  }
  fs::remove_all(root);

  // A player's own folder: every loose map planned, nothing written.
  if (const std::string& own = lab.arg("root"); !own.empty()) {
    cc::SearchPath theirs;
    if (!cc::open_game_dir(own, lab.arg("game"), theirs, error)) {
      lab.fail("se-map-pack: " + error, "next: pass --root=<the folder holding id1> --game=<mod>");
      return;
    }
    gl::LabTable maps{"Loose maps in " + lab.arg("game") + ", as packs",
                      {"map", "files", "bytes", "installed", "missing"},
                      {}};
    uint64_t total = 0;
    int planned = 0;
    for (const std::string& name : cc::loose_maps(theirs, q1)) {
      cc::MapPackPlan p;
      if (!cc::plan_map_pack(theirs, q1, name, p, error)) {
        maps.rows.push_back({name, "-", "-", "-", error});
        continue;
      }
      planned++;
      total += p.bytes;
      maps.rows.push_back({name, std::to_string(p.files.size()), std::to_string(p.bytes),
                           std::to_string(p.installed), std::to_string(p.missing)});
    }
    lab.table(maps, gl::Det::measured);
    lab.metric("own.maps", planned, "count", gl::Det::measured);
    lab.metric("own.bytes", static_cast<double>(total), "bytes", gl::Det::measured);
  }
}

const gl::LabSpec kSpec{
    "se-map-pack",
    gl::LabKind::sim,
    "game:shooters_edge",
    "engine/vfs/map_pack.hpp, classic/content/map_pack_build.hpp and the servers' pack offer: a "
    "map and its files as one archive beside it",
    "vfs",
    "Does a map packed with the files it names read back whole out of its pack, in every archive "
    "a pack may be, and does a server playing it hand our client one download while any other "
    "client still gets its files one by one?",
    {
        {"root", "",
         "a player's own install to plan too (the folder holding id1); nothing written"},
        {"game", "id1", "the game folder under --root whose loose maps are planned"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
