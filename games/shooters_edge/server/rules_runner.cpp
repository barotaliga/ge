// The rules runner's handle (each program form's table of calls is its own: Quake's QC server's
// in games/q1/server/qc_runner.cpp).
//
// The C++ mods on top of any runner on the loop's program seam: each map's hosts, laid over the
// program the runner made the loop with, their log lines and their part of the digest.
//
// ge:summary The rules runner's handle, the C++ mods on top, the info pairs
// ge:keywords rules-runner runner-calls host start_mods log_mods rules_hash info_value
// ge:skill quakec shooter
// ge:test tests/shooters_edge_rules_runner_test.cpp
#include <algorithm>

#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

RulesRunner& RulesRunner::operator=(RulesRunner&& o) noexcept {
  if (this != &o) {
    if (rules != nullptr && calls->destroy != nullptr) calls->destroy(rules);
    calls = o.calls;
    rules = o.rules;
    common = o.common;
    o.calls = nullptr;
    o.rules = nullptr;
    o.common = nullptr;
  }
  return *this;
}

RulesRunner::~RulesRunner() {
  if (rules != nullptr && calls->destroy != nullptr) calls->destroy(rules);
}

bool start_mods(RulesCommon& s, const RunnerCalls& calls, std::string& error) {
  RulesMods& m = s.mods;
  m.hosts.clear();
  if (m.tables.empty()) return true;
  if (!calls.program_seam && calls.own_mods != nullptr) {
    if (!calls.own_mods(s, error)) {
      m.hosts.clear();
      return false;
    }
    log_mods(s);
    return true;
  }
  if (!calls.program_seam) {
    error = std::string("This map's rules (") + calls.form +
            ") can't run C++ mods yet. Take the mod out of sv_mod, or play it on a Quake map.";
    return false;
  }
  for (size_t k = 0; k < m.tables.size(); k++) {
    auto h = std::make_unique<sim::ModHost>();
    const uint32_t seed = m.seed + static_cast<uint32_t>(k);
    m.instances.resize(m.tables.size());
    const std::vector<std::string> refused =
        k < m.packages.size() && m.packages[k] != nullptr
            ? sim::host_package(*h, *m.packages[k], m.instances[k], nullptr, nullptr, s.sv.program,
                                seed)
            : sim::create_mod_host(*h, m.tables[k], s.sv.program, seed);
    if (!refused.empty()) {
      error = "the mod " + (k < m.names.size() ? m.names[k] : std::to_string(k + 1)) +
              " was refused: " + refused.front();
      m.hosts.clear();
      return false;
    }
    s.sv.program = sim::mod_program(*h);
    m.hosts.push_back(std::move(h));
  }
  for (const auto& h : m.hosts) sim::mod_match_start(*h, s.sv);
  log_mods(s);
  return true;
}

void log_mods(RulesCommon& s) {
  RulesMods& m = s.mods;
  for (size_t k = 0; k < m.hosts.size(); k++) {
    sim::ModHost& h = *m.hosts[k];
    if (h.log.empty() && h.log_dropped == 0) continue;
    std::string who = "mod ";
    who.append(k < m.names.size() ? m.names[k] : std::to_string(k + 1)).append(": ");
    for (const std::string& line : h.log) s.console.push_back(who + line);
    if (h.log_dropped > 0)
      s.console.push_back(who + std::to_string(h.log_dropped) + " more lines dropped");
    h.log.clear();
    h.log_dropped = 0;
  }
}

uint64_t rules_hash(const RulesCommon& s) {
  uint64_t h = sh::server_hash(s.sv);
  for (const auto& m : s.mods.hosts) h = sim::mod_hash(m->run, h);
  return h;
}

bool carry_server_state(const RulesCommon& from, const char* from_form, RulesCommon& to,
                        const char* to_form, const std::map<std::string, std::string>* owned) {
  const std::string_view a = from_form, b = to_form;
  if (a != b || (a != "qc" && a != "qvm")) return false;
  for (const ge::console::Cvar* c : from.cvars.sorted())
    if (!c->is_default() && (owned == nullptr || !owned->contains(c->name)))
      to.cvars.set(c->name, c->value, ge::console::Source::local, true);
  for (const auto& [k, v] : from.localinfo) {
    std::string old;
    set_info_value(to.localinfo, k, v, old);
  }
  for (const auto& [k, v] : from.serverinfo) {
    std::string old;
    set_info_value(to.serverinfo, k, v, old);
  }
  return true;
}

void RulesCommon::tell_turn(int slot, bool teleport, sh::Vec3f angles) {
  Turn& t = turns[slot];
  t = {true, teleport, angles, t.count + 1};
}

void RulesCommon::tell_turn(int slot, bool teleport, sh::Vec3f angles, const int16_t (&offset)[3]) {
  tell_turn(slot, teleport, angles);
  std::copy(offset, offset + 3, turn_offsets[slot][turns[slot].count % kTurnsKept]);
}

void RulesCommon::taken_offset(int slot, int64_t taken, int16_t (&offset)[3]) const {
  std::fill(offset, offset + 3, int16_t{0});
  const int64_t count = turns[slot].count;
  if (taken <= 0 || count == 0) return;
  const int64_t at =
      std::clamp<int64_t>(taken, std::max<int64_t>(count - kTurnsKept + 1, 1), count);
  std::copy_n(turn_offsets[slot][at % kTurnsKept], 3, offset);
}

void RulesCommon::take_turns() {
  for (int i = 0; i < sh::kMaxClients; i++) {
    sh::Edict& ed = sv.edicts[static_cast<size_t>(i) + 1];
    const bool living = clients[i].active && ed.health > 0;
    if (clients[i].active && ed.fixangle) {
      ed.v_angle = ed.angles;
      ed.fixangle = false;
      tell_turn(i, alive[i] && living, ed.angles);
    }
    alive[i] = living;
  }
}

std::string info_value(const std::vector<std::pair<std::string, std::string>>& info,
                       const std::string& key) {
  for (const auto& [k, v] : info)
    if (k == key) return v;
  return {};
}

bool set_info_value(std::vector<std::pair<std::string, std::string>>& info, const std::string& key,
                    const std::string& value, std::string& old) {
  for (auto& [k, v] : info) {
    if (k != key) continue;
    if (v == value) return false;
    old = v;
    v = value;
    return true;
  }
  old.clear();
  if (value.empty()) return false;
  info.emplace_back(key, value);
  return true;
}

}  // namespace shooters_edge::server
