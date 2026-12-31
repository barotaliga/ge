// KTX's hidden match statistics (ktx_stats.hpp).
//
// ge:summary KTX's hidden match statistics read into a gathered match's rows
// ge:keywords ktx statistics json weapons items demo-metadata ktx_mode
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#include "shooters_edge/games/q1/client/ktx_stats.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/json_tree.hpp"

namespace shooters_edge::client {

namespace {

using ge::core::JsonNode;

// A member along a path of keys, null when any is missing.
template <class... Keys>
const JsonNode* down(const JsonNode* n, Keys... keys) {
  for (const std::string_view k : {std::string_view(keys)...})
    if (n != nullptr) n = n->find(k);
  return n;
}

template <class... Keys>
md::Whole whole(const JsonNode& n, Keys... keys) {
  const JsonNode* at = down(&n, keys...);
  if (at == nullptr || at->kind != JsonNode::Kind::number) return {};
  return std::llround(at->number());
}
template <class... Keys>
md::Number number(const JsonNode& n, Keys... keys) {
  const JsonNode* at = down(&n, keys...);
  if (at == nullptr || at->kind != JsonNode::Kind::number) return {};
  return at->number();
}
template <class... Keys>
md::Whole seconds(const JsonNode& n, Keys... keys) {
  const md::Number s = number(n, keys...);
  return s ? md::Whole(std::llround(*s * 1000)) : md::Whole();
}
std::string text_of(const JsonNode& n, std::string_view key) {
  const JsonNode* at = n.find(key);
  return at != nullptr && at->kind == JsonNode::Kind::string ? at->text : std::string();
}
// A name as the game has it. The file writes a byte past the plain letters as the character of its
// number, older ones the byte itself.
std::string name_of(const JsonNode& n, std::string_view key) {
  const std::string text = text_of(n, key);
  const std::string bytes = md::raw_bytes(text);
  return md::raw_text(bytes) == text ? bytes : text;
}

constexpr std::pair<std::string_view, std::string_view> kItems[] = {
    {"health_15", "health_15"},
    {"health_25", "health_25"},
    {"health_100", "health_100"},
    {"ga", "armor_green"},
    {"ya", "armor_yellow"},
    {"ra", "armor_red"},
    {"q", "quad"},
    {"p", "pent"},
    {"r", "ring"},
    {"s", "suit"},
    {"rune_res", "rune_resistance"},
    {"rune_str", "rune_strength"},
    {"rune_hst", "rune_haste"},
    {"rune_rgn", "rune_regeneration"}};

md::Weapon weapon_from(const JsonNode& w) {
  md::Weapon out;
  out.shots = whole(w, "acc", "attacks");
  out.hits = whole(w, "acc", "hits");
  if (out.shots && out.hits && *out.shots > 0)
    out.accuracy_pct =
        std::round(1000.0 * static_cast<double>(*out.hits) / static_cast<double>(*out.shots)) / 10;
  out.blast_hits = whole(w, "acc", "virtual");
  out.blast_hits_hurt = whole(w, "acc", "real");
  out.kills = whole(w, "kills", "total");
  out.team_kills = whole(w, "kills", "team");
  out.suicides = whole(w, "kills", "self");
  out.armed_kills = whole(w, "kills", "enemy");
  out.deaths = whole(w, "deaths");
  out.damage_given = whole(w, "damage", "enemy");
  out.damage_team = whole(w, "damage", "team");
  out.picked_up = whole(w, "pickups", "total-taken");
  out.picked_up_new = whole(w, "pickups", "taken");
  out.picked_up_map = whole(w, "pickups", "spawn-total-taken");
  out.picked_up_map_new = whole(w, "pickups", "spawn-taken");
  out.dropped = whole(w, "pickups", "dropped");
  return out;
}

void player_from(const JsonNode& p, GatherRow& r) {
  md::MatchPlayer& t = r.told;
  t = {};
  t.score = whole(p, "stats", "frags");
  t.deaths = whole(p, "stats", "deaths");
  t.ping_ms = whole(p, "ping");
  md::Stats& s = t.stats.emplace();
  s.kills = whole(p, "stats", "kills");
  s.team_kills = whole(p, "stats", "tk");
  s.suicides = whole(p, "stats", "suicides");
  s.spawn_kills = whole(p, "stats", "spawn-frags");
  s.damage_given = whole(p, "dmg", "given");
  s.damage_taken = whole(p, "dmg", "taken");
  s.damage_team = whole(p, "dmg", "team");
  s.damage_self = whole(p, "dmg", "self");
  s.damage_given_armed = whole(p, "dmg", "enemy-weapons");
  s.damage_team_armed = whole(p, "dmg", "team-weapons");
  s.spree_max = whole(p, "spree", "max");
  s.quad_spree_max = whole(p, "spree", "quad");
  s.control_ms = seconds(p, "control");
  s.speed_max = number(p, "speed", "max");
  s.speed_avg = number(p, "speed", "avg");
  if (const JsonNode* all = p.find("weapons"); all != nullptr) {
    int64_t sum = 0;
    for (const auto& w : all->members) {
      md::Weapon one = weapon_from(w.value);
      sum += one.kills.value_or(0);
      if (w.key == "rl") one.handed_over = whole(p, "xferRL");
      if (w.key == "lg") one.handed_over = whole(p, "xferLG");
      s.weapons.emplace_back(w.key, std::move(one));
    }
    // One who left and came back has his kills from the return only, and all of his weapons'.
    if (s.kills && sum > *s.kills) {
      s.kills = sum;
      md::set_source(t.sources, "stats.kills", md::kCalculated);
    }
  }
  if (const JsonNode* all = p.find("items"); all != nullptr)
    for (const auto& i : all->members) {
      const auto* known =
          std::ranges::find(kItems, i.key, &std::pair<std::string_view, std::string_view>::first);
      if (known == std::end(kItems)) continue;
      md::Item one;
      one.taken = whole(i.value, "took");
      one.held_ms = seconds(i.value, "time");
      s.items.emplace_back(std::string(known->second), std::move(one));
    }
  if (const JsonNode* c = p.find("ctf"); c != nullptr) {
    s.flag_points = whole(*c, "points");
    s.captures = whole(*c, "caps");
    s.flag_defends = whole(*c, "defends");
    s.carrier_defends = whole(*c, "carrier-defends");
    s.flag_carriers_killed = whole(*c, "carrier-frags");
    s.flags_taken = whole(*c, "pickups");
    s.flags_returned = whole(*c, "returns");
  }
}

// "2026-12-30 16:30:52 +0100" as "2026-12-30T16:30:52+01:00".
std::string date_of(std::string_view t) {
  if (t.size() < 19) return {};
  std::string d(t.substr(0, 19));
  d[10] = 'T';
  if (t.size() >= 25 && (t[20] == '+' || t[20] == '-'))
    d += std::string(t.substr(20, 3)) + ":" + std::string(t.substr(23, 2));
  return md::is_date(d) ? d : std::string();
}

}  // namespace

std::string_view ktx_mode(std::string_view word) {
  if (word == "duel" || word == "1on1") return "duel";
  if (word == "team" || word == "2on2" || word == "3on3" || word == "4on4" || word == "10on10")
    return "team";
  if (word == "ffa" || word == "ctf") return word;
  if (word == "clan-arena" || word == "rocket-arena" || word == "ca" || word == "ra" ||
      word == "wipeout")
    return "arena";
  if (word == "midair" || word == "instagib" || word == "race" || word == "coop") return word;
  return "";
}

std::vector<std::string> ktx_texts(std::span<const HiddenBlock> blocks) {
  std::vector<std::string> out;
  std::string text;
  for (const HiddenBlock& b : blocks) {
    if (b.kind != kHiddenStats || b.bytes.size() < 2) continue;
    text.append(b.bytes.begin() + 2, b.bytes.end());
    if (b.bytes[0] == 0 && b.bytes[1] == 0) out.push_back(std::exchange(text, {}));
  }
  return out;
}

bool read_ktx_stats(std::string_view text, DemoGather& g, GatherMatch& m, KtxTold& told) {
  JsonNode doc;
  std::string error;
  while (!text.empty() && (text.back() == '\0' || text.back() == '\n')) text.remove_suffix(1);
  if (!ge::core::parse_json(text, doc, error)) return false;
  const JsonNode* players = doc.find("players");
  if (players == nullptr || players->kind != JsonNode::Kind::array) return false;
  told.date = date_of(text_of(doc, "date"));
  told.event = md::raw_bytes(name_of(doc, "matchtag"));
  const std::string word = text_of(doc, "mode");
  if (const std::string_view mode = ktx_mode(word); !mode.empty()) {
    m.mode = mode;
    if (mode != word && m.mode_name.empty()) m.mode_name = word;
  } else if (!word.empty()) {
    m.mode_name = word;
  }
  if (const md::Whole tl = whole(doc, "tl"); tl && *tl > 0) m.limit_s = *tl * 60;
  m.told_duration_s = whole(doc, "duration");
  for (const JsonNode& p : players->items) {
    const std::string raw = name_of(p, "name");
    if (raw.empty()) continue;
    GatherRow& r = g.row_raw(m, raw);
    player_from(p, r);
    if (const std::string team = name_of(p, "team"); !team.empty()) r.raw_team = team;
    if (const std::string login = text_of(p, "login"); !login.empty())
      g.people[r.person].account = login;
  }
  return true;
}

}  // namespace shooters_edge::client
