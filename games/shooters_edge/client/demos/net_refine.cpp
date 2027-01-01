// sv_botnets: a server's finished recordings refine its bots' where head (net_refine.hpp).
//
// ge:summary The where head's rows off a recording, the rows store, refine_net, the server's worker
// ge:keywords sv_botnets where-rows rows-store refine held-back worker
// ge:skill shooterbots
// ge:test tests/shooters_edge_net_refine_test.cpp
#include "shooters_edge/client/demos/net_refine.hpp"

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

#include "bsp/read.hpp"
#include "shooterbots/roles.hpp"
#include "shooterbots/where.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

namespace {

namespace fs = std::filesystem;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

constexpr char kStoreMagic[8] = {'G', 'E', 'W', 'R', 'O', 'W', 'S', '1'};
constexpr double kTrackStepS = 0.1;  // a player's place is kept this often
constexpr size_t kRowEvery = 10;     // track points between rows (a row a second)
constexpr double kAheadS = 10;       // the label: the kind held this long after
constexpr float kAreaRadius = 512;   // the se-roles lab's default

bool read_bytes(const fs::path& path, std::vector<uint8_t>& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

// `bytes` written to `path` whole: to a file beside it first, then moved over it, so a reader
// never meets half a file.
bool write_whole(const fs::path& path, const std::vector<uint8_t>& bytes) {
  const fs::path part = path.string() + ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    if (!out) return false;
  }
  std::error_code ec;
  fs::rename(part, path, ec);
  return !ec;
}

// A name in the game's characters as plain text (the coloured half folded down).
std::string plain(const std::string& name) {
  std::string out;
  for (const char ch : name) {
    int c = static_cast<unsigned char>(ch) & 127;
    if (c >= 18 && c <= 27) c = '0' + c - 18;
    out += c >= 32 && c < 127 ? static_cast<char>(c) : '.';
  }
  return out;
}

// A key area's kind by its item's classname (Quake's), or null.
const char* area_kind(const std::string& classname, int spawnflags) {
  if (classname == "item_armorInv") return "ra";
  if (classname == "item_armor2") return "ya";
  if (classname == "weapon_rocketlauncher") return "rl";
  if (classname == "weapon_lightning") return "lg";
  if (classname == "item_artifact_super_damage") return "quad";
  if (classname == "item_artifact_invulnerability") return "pent";
  if (classname == "item_artifact_invisibility") return "ring";
  if (classname == "item_health" && (spawnflags & 2) != 0) return "mh";
  return nullptr;
}

struct Track {
  std::string name, team;
  std::vector<sb::RolePoint> points;
  std::vector<sb::HeldArea> roles;
};

// The role at time t: the last point at or before it; -2 when unseen for 2 s.
int role_at(const Track& p, double t) {
  const auto it = std::upper_bound(p.points.begin(), p.points.end(), t,
                                   [](double v, const sb::RolePoint& q) { return v < q.t; });
  if (it == p.points.begin()) return -2;
  const auto i = static_cast<size_t>(it - p.points.begin()) - 1;
  return t - p.points[i].t > 2 ? -2 : p.roles[i];
}

void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

uint32_t u32_at(std::span<const uint8_t> b, size_t at) {
  return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
         static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

}  // namespace

bool is_net_rule(std::string_view rule) {
  for (const ge::server::GameRule& r : kNetRules)
    if (rule == r.name) return true;
  return false;
}

bool where_rows_of(std::vector<uint8_t> bytes, const ge::classic::content::SearchPath& files,
                   sb::NetRows& out, std::string& map, std::string& error) {
  out = sb::NetRows{};
  out.inputs = sb::kWhereInputs;
  map.clear();
  Timedemo t;
  if (!open_demo(std::move(bytes), t.demo, error)) return false;
  const DemoState& s = t.demo.state;
  std::vector<sb::KeyArea> areas;
  std::vector<Track> tracks;
  std::array<int, 32> index{};
  index.fill(-1);
  double next = 0;
  for (;;) {
    const TimedemoStep st = timedemo_step(t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) break;
    if (map.empty() && !s.map.empty()) {
      map = s.map;
      std::vector<uint8_t> store;
      const std::span<const uint8_t> bsp =
          ge::classic::content::find_file(files, "maps/" + map + ".bsp", store);
      ge::bsp::Map m;
      std::string why;
      if (bsp.empty() || !ge::bsp::read_bsp(bsp, &m, &why)) {
        error = "no readable maps/" + map + ".bsp in the game's folders" +
                (why.empty() ? std::string() : ": " + why);
        return false;
      }
      std::map<std::string, int> seen;
      for (const ge::bsp::Entity& e : m.entities) {
        const char* k = area_kind(e.get("classname"), std::atoi(e.get("spawnflags").c_str()));
        float x = 0, y = 0, z = 0;
        if (k == nullptr || std::sscanf(e.get("origin").c_str(), "%f %f %f", &x, &y, &z) != 3)
          continue;
        const int n = ++seen[k];
        areas.push_back(
            {n == 1 ? std::string(k) : std::string(k) + std::to_string(n), {x, y, z}, kAreaRadius});
      }
    }
    if (s.map != map) break;  // the first level only
    const double now = t.timeline.t;
    if (now < next || s.intermission || s.paused) continue;
    next = now + kTrackStepS;
    for (size_t k = 0; k < s.players.size() && k < 32; k++) {
      const DemoEntity& p = s.players[k];
      if (!p.present || s.spectator[k] || p.dead || s.names[k].empty()) continue;
      const std::string name = plain(s.names[k]);
      if (index[k] < 0 || tracks[static_cast<size_t>(index[k])].name != name) {
        index[k] = -1;
        for (size_t j = 0; j < tracks.size(); j++)
          if (tracks[j].name == name) index[k] = static_cast<int>(j);
        if (index[k] < 0) {
          // A duel's sides are its two players: the name stands for a team.
          tracks.push_back({name, s.teams[k].empty() ? name : plain(s.teams[k]), {}, {}});
          index[k] = static_cast<int>(tracks.size()) - 1;
        }
      }
      tracks[static_cast<size_t>(index[k])].points.push_back({now, p.origin, s.frags[k]});
    }
  }
  if (map.empty()) {
    error = "the recording holds no level";
    return false;
  }
  if (areas.empty()) return true;  // a map with no key items teaches the head nothing
  for (Track& p : tracks) p.roles = sb::player_roles(p.points, areas);
  const auto kind_index = [&](int area) {
    if (area < 0) return sb::kWhereRoam;
    std::string k = areas[static_cast<size_t>(area)].name;
    while (!k.empty() && k.back() >= '0' && k.back() <= '9') k.pop_back();
    return sb::where_kind(k);
  };
  std::array<float, sb::kWhereInputs> in{};
  for (const Track& p : tracks)
    for (size_t i = 0; i < p.points.size(); i += kRowEvery) {
      const double now = p.points[i].t;
      const int later = role_at(p, now + kAheadS);
      if (later == -2 || p.roles[i] == -2) continue;
      std::vector<sb::HeldArea> team;
      sb::WhereSeen seen;
      for (const Track& q : tracks)
        if (q.team == p.team) {
          const int r = role_at(q, now);
          if (r == -2) continue;
          team.push_back(r);
          if (const int k = kind_index(r); &q != &p && k < sb::kWhereKinds)
            seen.mates[static_cast<size_t>(k)]++;
        }
      seen.distance.fill(-1);
      const sh::Vec3f o = p.points[i].origin;
      for (const sb::KeyArea& a : areas) {
        std::string kind = a.name;
        while (!kind.empty() && kind.back() >= '0' && kind.back() <= '9') kind.pop_back();
        const int k = sb::where_kind(kind);
        if (k >= sb::kWhereKinds) continue;
        const auto kk = static_cast<size_t>(k);
        const float d = sh::length(o - a.centre);
        if (seen.distance[kk] < 0 || d < seen.distance[kk]) seen.distance[kk] = d;
        seen.within[kk] = seen.within[kk] || d <= a.radius;
      }
      const sb::TeamPlan plan = sb::team_plan(team, static_cast<int>(areas.size()));
      seen.held = kind_index(p.roles[i]);
      seen.plan = plan.plan == sb::Plan::take ? 1 : plan.plan == sb::Plan::camp ? 2 : 0;
      seen.plan_kind = kind_index(plan.area);
      sb::where_view(seen, in);
      out.add(in.data(), static_cast<uint16_t>(kind_index(later)));
    }
  return true;
}

std::vector<uint8_t> write_net_rows(const std::vector<NetRowsBlock>& blocks) {
  std::vector<uint8_t> b(std::begin(kStoreMagic), std::end(kStoreMagic));
  put_u32(b, static_cast<uint32_t>(blocks.size()));
  for (const NetRowsBlock& k : blocks) {
    put_u32(b, static_cast<uint32_t>(k.name.size()));
    b.insert(b.end(), k.name.begin(), k.name.end());
    put_u32(b, k.rows.inputs);
    put_u32(b, static_cast<uint32_t>(k.rows.size()));
    for (const uint16_t l : k.rows.label) {
      b.push_back(static_cast<uint8_t>(l));
      b.push_back(static_cast<uint8_t>(l >> 8));
    }
    for (const float v : k.rows.x) {
      uint32_t bits = 0;
      std::memcpy(&bits, &v, 4);
      put_u32(b, bits);
    }
  }
  return b;
}

bool read_net_rows(std::span<const uint8_t> b, std::vector<NetRowsBlock>& out, std::string& error) {
  out.clear();
  if (b.size() < 12 || std::memcmp(b.data(), kStoreMagic, 8) != 0) {
    error = "it is no rows store (its first bytes are not GEWROWS1)";
    return false;
  }
  const uint32_t count = u32_at(b, 8);
  size_t at = 12;
  const auto have = [&](size_t n) { return n <= b.size() - at; };
  for (uint32_t i = 0; i < count; ++i) {
    NetRowsBlock k;
    if (!have(4)) break;
    const uint32_t name = u32_at(b, at);
    at += 4;
    if (!have(static_cast<size_t>(name) + 8)) break;
    k.name.assign(reinterpret_cast<const char*>(b.data() + at), name);
    at += name;
    k.rows.inputs = u32_at(b, at);
    const uint32_t rows = u32_at(b, at + 4);
    at += 8;
    const size_t floats = static_cast<size_t>(rows) * k.rows.inputs;
    if (k.rows.inputs > 4096 || !have(static_cast<size_t>(rows) * 2) ||
        floats > (b.size() - at - static_cast<size_t>(rows) * 2) / 4)
      break;
    k.rows.label.resize(rows);
    for (uint32_t r = 0; r < rows; ++r, at += 2)
      k.rows.label[r] = static_cast<uint16_t>(b[at] | b[at + 1] << 8);
    k.rows.x.resize(floats);
    for (size_t f = 0; f < floats; ++f, at += 4) {
      const uint32_t bits = u32_at(b, at);
      std::memcpy(&k.rows.x[f], &bits, 4);
    }
    out.push_back(std::move(k));
  }
  if (out.size() != count || at != b.size()) {
    error = "the rows store ends early or runs on (" + std::to_string(out.size()) + " of " +
            std::to_string(count) + " recordings read)";
    out.clear();
    return false;
  }
  return true;
}

bool refine_net(sb::Net& net, const std::vector<NetRowsBlock>& blocks,
                const sb::NetTrainOptions& options, NetRefine& out) {
  out.recordings = static_cast<int>(blocks.size());
  out.kept = false;
  if (blocks.size() < 2) return false;
  const sb::NetRows& held = blocks.back().rows;
  sb::NetRows train;
  train.inputs = net.inputs;
  for (size_t i = 0; i + 1 < blocks.size(); ++i)
    if (blocks[i].rows.inputs == net.inputs) {
      train.x.insert(train.x.end(), blocks[i].rows.x.begin(), blocks[i].rows.x.end());
      train.label.insert(train.label.end(), blocks[i].rows.label.begin(),
                         blocks[i].rows.label.end());
    }
  out.trained_rows = static_cast<int>(train.size());
  out.held_rows = static_cast<int>(held.size());
  if (train.size() == 0 || held.size() == 0 || !sb::net_rows_fit(net, train) ||
      !sb::net_rows_fit(net, held))
    return false;
  out.before = sb::net_score(net, held);
  sb::Net next = net;
  sb::NetTrainer trainer;
  sb::net_train(next, train, options, trainer);
  out.after = sb::net_score(next, held);
  if (out.after.loss < out.before.loss) {
    net = std::move(next);
    out.kept = true;
  }
  return true;
}

bool refine_where(std::vector<uint8_t> bytes, const std::string& name,
                  const ge::classic::content::SearchPath& files, const fs::path& dir,
                  NetRefine& out, std::string& error) {
  out = NetRefine{};
  NetRowsBlock block;
  block.name = name;
  if (!where_rows_of(std::move(bytes), files, block.rows, out.map, error)) {
    error.insert(0, name + ": ");
    return false;
  }
  out.rows = static_cast<int>(block.rows.size());
  std::error_code ec;
  fs::create_directories(dir, ec);
  const fs::path store = dir / "where.rows", file = dir / "where.genet";
  out.file = file.string();
  std::vector<NetRowsBlock> blocks;
  std::vector<uint8_t> old;
  if (read_bytes(store, old) && !read_net_rows(old, blocks, error)) {
    error = store.string() + " does not read: " + error + " (delete it to start it again)";
    return false;
  }
  for (const NetRowsBlock& k : blocks)
    if (k.name == name) out.read_before = true;
  if (out.read_before || block.rows.size() == 0) {
    out.recordings = static_cast<int>(blocks.size());
    return true;
  }
  blocks.push_back(std::move(block));
  if (blocks.size() > static_cast<size_t>(kNetKeepRecordings))
    blocks.erase(blocks.begin(), blocks.end() - kNetKeepRecordings);
  if (!write_whole(store, write_net_rows(blocks))) {
    error = "cannot write " + store.string() + ": check the folder and the disk";
    return false;
  }
  // The net in use: the server's own, else the shipped one.
  sb::Net net;
  std::vector<uint8_t> have;
  std::string why;
  if (!read_bytes(file, have) || !sb::read_net(have, net, why) || !sb::where_net_fits(net)) {
    const std::span<const uint8_t> shipped = sb::where_net_shipped();
    if (!sb::read_net(shipped, net, why)) {
      error = "the shipped where head does not read: " + why;
      return false;
    }
  }
  sb::NetTrainOptions o;
  o.epochs = 3;
  o.rate = 3e-4f;
  o.seed = static_cast<uint32_t>(blocks.size() * 2654435761u);
  if (refine_net(net, blocks, o, out) && out.kept && !write_whole(file, sb::write_net(net))) {
    error = "cannot write " + file.string() + ": check the folder and the disk";
    return false;
  }
  return true;
}

namespace {

struct Job {
  std::vector<uint8_t> bytes;
  std::string name, path, root, folder;
};

std::string said_of(const Job& job, const NetRefine& got) {
  std::string line = "sv_botnets: " + job.path;
  if (got.read_before) return line + " was read before";
  if (got.rows == 0) return line + " taught nothing (no key areas, or no one held one)";
  line += ": " + std::to_string(got.rows) + " rows of " + got.map;
  if (got.recordings < 2) return line + " kept; the next match's turn trains the head";
  const auto pct = [](double v) {
    char b[16];
    std::snprintf(b, sizeof b, "%.1f%%", 100 * v);
    return std::string(b);
  };
  line += got.kept ? ", the head refined (" : ", the head kept as it was (";
  line += "right on them " + pct(got.before.right) + " -> " + pct(got.after.right) + ")";
  return line;
}

class Worker {
 public:
  ~Worker() {
    {
      const std::lock_guard<std::mutex> lock(m_);
      stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
  }
  void add(Job job) {
    {
      const std::lock_guard<std::mutex> lock(m_);
      jobs_.push_back(std::move(job));
      if (!thread_.joinable()) thread_ = std::thread([this] { run(); });
    }
    wake_.notify_all();
  }
  std::vector<std::string> wait() {
    std::unique_lock<std::mutex> lock(m_);
    idle_.wait(lock, [this] { return jobs_.empty() && !busy_; });
    return std::exchange(said_, {});
  }

 private:
  void run() {
    std::unique_lock<std::mutex> lock(m_);
    for (;;) {
      wake_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
      if (jobs_.empty()) return;
      Job job = std::move(jobs_.front());
      jobs_.pop_front();
      busy_ = true;
      lock.unlock();
      std::string error, line;
      ge::classic::content::SearchPath files;
      NetRefine got;
      if (!ge::classic::content::open_game_dir(job.root, job.folder, files, error) ||
          !refine_where(std::move(job.bytes), job.name, files,
                        fs::path(ge::classic::content::kept_path(
                            (fs::path(job.root) / job.folder).string())) /
                            kNetsFolder,
                        got, error))
        line = "sv_botnets: " + error;
      else
        line = said_of(job, got);
      std::printf("%s\n", line.c_str());
      std::fflush(stdout);
      lock.lock();
      said_.push_back(std::move(line));
      busy_ = false;
      idle_.notify_all();
    }
  }

  std::mutex m_;
  std::condition_variable wake_, idle_;
  std::deque<Job> jobs_;
  std::vector<std::string> said_;
  bool busy_ = false, stop_ = false;
  std::thread thread_;
};

Worker& worker() {
  static Worker w;
  return w;
}

}  // namespace

std::string net_recorded(const ge::server::ServerConfig& config, std::string_view folder,
                         const std::string& path) {
  const auto rule = config.rules.find(kNetRules[0].name);
  if (rule == config.rules.end() || rule->second.empty() || rule->second == "0") return {};
  Job job;
  if (!read_bytes(path, job.bytes))
    return "sv_botnets: cannot read " + path + ": check that the recording is there";
  job.path = path;
  job.name = fs::path(path).filename().string();
  job.root = config.root;
  job.folder = std::string(folder);
  worker().add(std::move(job));
  return {};
}

std::vector<std::string> net_wait() { return worker().wait(); }

}  // namespace shooters_edge::client
