// The kept servers in memory, each beside its bytes, and the thread that joins and writes them.
//
// ge:summary The kept servers' table, its file's bytes, forgetting and the write beside the game
// ge:keywords server-index kept-servers file bytes write-thread forget bounded
// ge:skill net
// ge:test tests/serverlist_server_index_test.cpp
#include "serverlist/server_index.hpp"

#include <algorithm>
#include <atomic>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>

#include "core/read_file.hpp"
#include "core/replace_file.hpp"
#include "save/fields.hpp"

namespace ge::serverlist {

namespace {

using save::field;
using save::many;

constexpr uint32_t kMark = 0x58565253;  // "SRVX"
constexpr uint32_t kVersion = 2;        // another shape of the fields below: another number
constexpr int64_t kWriteEveryS = 10;

using Bytes = std::vector<uint8_t>;

template <class Io, class A>
void address_field(Io& io, A& a) {
  field(io, a.family);
  field(io, a.port);
  for (auto& b : a.bytes) field(io, b);
}

template <class Io, class Kept>
void every_field(Io& io, Kept& k) {
  address_field(io, k.address);
  for (auto* n : {&k.heard_s, &k.named_s, &k.asked_s, &k.joined_s}) field(io, *n);
  for (auto* n : {&k.ping_ms, &k.misses, &k.joins}) field(io, *n);
  field(io, k.favourite);
  auto& s = k.info;
  for (auto* t : {&s.name, &s.map, &s.mode, &s.game, &s.state, &s.country}) field(io, *t);
  for (auto* n : {&s.players, &s.max_players, &s.bots, &s.spectators, &s.max_spectators,
                  &s.time_left_s, &s.skill})
    field(io, *n);
  field(io, s.locked);
  many(io, s.team_scores);
  for (auto& t : s.team_scores) {
    field(io, t.name);
    field(io, t.score);
    field(io, t.colour);
  }
  many(io, s.mods);
  for (auto& m : s.mods) field(io, m);
  many(io, s.roster);
  for (auto& p : s.roster) {
    field(io, p.name);
    field(io, p.team);
    for (auto* n : {&p.frags, &p.ping_ms, &p.minutes}) field(io, *n);
    field(io, p.spectator);
    field(io, p.bot);
    field(io, p.top);
    field(io, p.bottom);
  }
  many(io, s.keys);
  for (auto& [key, value] : s.keys) {
    field(io, key);
    field(io, value);
  }
  many(io, s.relays);
  for (auto& r : s.relays) {
    field(io, r.id);
    field(io, r.title);
    address_field(io, r.at);
    field(io, r.host);
    field(io, r.viewers);
  }
}

std::shared_ptr<const Bytes> bytes_of(const KeptServer& s) {
  save::FieldOut out;
  every_field(out, s);
  return std::make_shared<const Bytes>(std::move(out.bytes));
}

Bytes file_bytes(std::span<const std::shared_ptr<const Bytes>> servers,
                 std::span<const KeptSource> sources) {
  save::FieldOut out;
  out.whole(kMark);
  out.whole(kVersion);
  out.whole(sources.size());
  for (const KeptSource& s : sources) {
    field(out, s.name);
    field(out, s.answered_s);
  }
  out.whole(servers.size());
  for (const auto& s : servers) out.bytes.insert(out.bytes.end(), s->begin(), s->end());
  out.seal();
  return std::move(out.bytes);
}

struct Hash {
  size_t operator()(const net::Address& a) const {
    return static_cast<size_t>(net::address_hash(a));
  }
};

int64_t last_sign(const KeptServer& s) { return std::max(s.heard_s, s.named_s); }

}  // namespace

bool ask_due(const KeptServer& s, int64_t now_s) {
  if (s.quiet()) return now_s - s.asked_s >= kSilentAgesS;
  if (s.ping_ms < 0 && s.asked_s == 0) return true;  // known by another's word alone
  return now_s - std::max(s.heard_s, s.asked_s) >= kServerAgesS;
}

Bytes write_server_index(std::span<const KeptServer> servers, std::span<const KeptSource> sources) {
  std::vector<std::shared_ptr<const Bytes>> each;
  each.reserve(servers.size());
  for (const KeptServer& s : servers) each.push_back(bytes_of(s));
  return file_bytes(each, sources);
}

bool read_server_index(std::span<const uint8_t> bytes, std::vector<KeptServer>& servers,
                       std::vector<KeptSource>& sources) {
  servers.clear();
  sources.clear();
  save::FieldIn in;
  if (!save::sealed_body(bytes, in.bytes)) return false;
  if (in.whole() != kMark || in.whole() != kVersion) return false;
  many(in, sources);
  for (KeptSource& s : sources) {
    field(in, s.name);
    field(in, s.answered_s);
  }
  for (size_t left = in.count(); left > 0 && in.good; left--)
    every_field(in, servers.emplace_back());
  if (!in.good) {
    servers.clear();
    sources.clear();
  }
  return in.good;
}

struct ServerIndex::State {
  std::filesystem::path file;
  std::vector<KeptServer> servers;
  std::vector<std::shared_ptr<const Bytes>> bytes;  // each server's, null once it has changed
  std::unordered_map<net::Address, size_t, Hash> places;
  std::vector<KeptSource> sources;
  bool changed = false;
  int64_t written_s = 0;
  std::thread writer;
  std::atomic<bool> writing{false};

  KeptServer& at(const net::Address& a) {
    const auto [it, is_new] = places.try_emplace(a, servers.size());
    if (is_new) {
      servers.push_back({});
      servers.back().address = a;
      bytes.emplace_back();
    }
    bytes[it->second] = nullptr;
    changed = true;
    return servers[it->second];
  }

  void place_all() {
    places.clear();
    for (size_t i = 0; i < servers.size(); i++) places.emplace(servers[i].address, i);
  }

  void forget(int64_t now_s) {
    const auto stays = [](const KeptServer& s) { return s.favourite || s.joins > 0; };
    int64_t oldest = now_s - kForgetAfterS;  // no sign of it since: it goes
    if (servers.size() > kMostKept) {
      std::vector<int64_t> signs;
      for (const KeptServer& s : servers)
        if (!stays(s)) signs.push_back(last_sign(s));
      const size_t over = std::min(servers.size() - kMostKept, signs.size());
      if (over > 0) {
        const auto nth = signs.begin() + static_cast<std::ptrdiff_t>(over - 1);
        std::nth_element(signs.begin(), nth, signs.end());
        oldest = std::max(oldest, *nth + 1);
      }
    }
    size_t to = 0;
    for (size_t i = 0; i < servers.size(); i++) {
      if (!stays(servers[i]) && last_sign(servers[i]) < oldest) continue;
      if (to != i) {
        servers[to] = std::move(servers[i]);
        bytes[to] = std::move(bytes[i]);
      }
      to++;
    }
    if (to == servers.size()) return;
    servers.resize(to);
    bytes.resize(to);
    place_all();
    changed = true;
  }

  void wait() {
    if (writer.joinable()) writer.join();
  }

  void write(int64_t now_s) {
    wait();
    written_s = now_s;
    if (!changed) return;
    changed = false;
    if (file.empty()) return;
    for (size_t i = 0; i < servers.size(); i++)
      if (bytes[i] == nullptr) bytes[i] = bytes_of(servers[i]);
    writing = true;
    writer = std::thread([this, to = file, each = bytes, from = sources] {
      std::error_code none;
      if (to.has_parent_path()) std::filesystem::create_directories(to.parent_path(), none);
      // One that fails is tried again with the next change: what is lost is only asked again.
      core::replace_file(to, file_bytes(each, from));
      writing = false;
    });
  }
};

ServerIndex::ServerIndex() : st_(std::make_unique<State>()) {}

ServerIndex::~ServerIndex() {
  st_->write(st_->written_s);
  st_->wait();
}

void ServerIndex::open(const std::filesystem::path& file) {
  State& st = *st_;
  st.write(st.written_s);
  st.wait();
  st.file = file;
  st.servers.clear();
  st.sources.clear();
  std::vector<uint8_t> all;
  std::error_code none;
  if (!file.empty() && std::filesystem::exists(file, none) && core::read_file(file, all))
    read_server_index(all, st.servers, st.sources);
  st.bytes.assign(st.servers.size(), nullptr);
  st.place_all();
  st.changed = false;
}

const std::filesystem::path& ServerIndex::file() const { return st_->file; }
const std::vector<KeptServer>& ServerIndex::servers() const { return st_->servers; }

int ServerIndex::find(const net::Address& a) const {
  const auto it = st_->places.find(a);
  return it == st_->places.end() ? -1 : static_cast<int>(it->second);
}

void ServerIndex::heard(const net::Address& a, const net::ServerInfo& info, int32_t ping_ms,
                        int64_t now_s) {
  KeptServer& s = st_->at(a);
  s.info = info;
  s.ping_ms = ping_ms;
  s.heard_s = now_s;
  s.misses = 0;
}

void ServerIndex::heard_of(const net::Address& a, const net::ServerInfo& info, int64_t then_s) {
  if (const int at = find(a); at >= 0 && servers()[static_cast<size_t>(at)].heard_s >= then_s)
    return;
  KeptServer& s = st_->at(a);
  s.info = info;
  s.heard_s = then_s;
  s.misses = 0;
}

void ServerIndex::missed(const net::Address& a, int64_t now_s) {
  if (find(a) < 0) return;
  KeptServer& s = st_->at(a);
  s.asked_s = now_s;
  s.misses++;
}

void ServerIndex::named(const net::Address& a, int64_t now_s) { st_->at(a).named_s = now_s; }

void ServerIndex::joined(const net::Address& a, int64_t now_s) {
  KeptServer& s = st_->at(a);
  s.joins++;
  s.joined_s = now_s;
}

void ServerIndex::set_favourite(const net::Address& a, bool on) {
  const int i = find(a);
  if (i < 0 ? !on : st_->servers[static_cast<size_t>(i)].favourite == on) return;
  st_->at(a).favourite = on;
}

bool ServerIndex::source_due(std::string_view source, int64_t now_s, bool pressed) const {
  for (const KeptSource& s : st_->sources)
    if (s.name == source) return now_s - s.answered_s >= (pressed ? kSourcePressedS : kSourceAgesS);
  return true;
}

int64_t ServerIndex::source_age(std::string_view source, int64_t now_s) const {
  for (const KeptSource& s : st_->sources)
    if (s.name == source) return now_s - s.answered_s;
  return -1;
}

void ServerIndex::source_answered(std::string_view source, int64_t now_s) {
  st_->changed = true;
  for (KeptSource& s : st_->sources)
    if (s.name == source) {
      s.answered_s = now_s;
      return;
    }
  st_->sources.push_back({std::string(source), now_s});
}

void ServerIndex::keep_up(int64_t now_s) {
  State& st = *st_;
  if (!st.changed || st.writing || now_s - st.written_s < kWriteEveryS) return;
  st.forget(now_s);
  st.write(now_s);
}

void ServerIndex::save_now(int64_t now_s) {
  st_->forget(now_s);
  st_->write(now_s);
}

void ServerIndex::wait() { st_->wait(); }

}  // namespace ge::serverlist
