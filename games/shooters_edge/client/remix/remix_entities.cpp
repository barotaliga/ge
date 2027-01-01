// Classic remix's map (remix.hpp): the entity text's items swapped for the other game's, the
// weapons balanced and the pools laid, the remix's packs opened, the monsters swapped, a remixed
// map loaded.
//
// ge:summary Classic remix's map: the entity text rewritten, weapons balanced, monsters, the map
// ge:summary loaded
// ge:keywords remix remix_entities entity-text spawnflags balance-weapons pools remix_monsters
// ge:keywords load_remixed_map open_remix
// ge:skill shooter enhance
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/client/remix/remix.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <system_error>

#include "bsp/cells.hpp"
#include "bsp/read.hpp"
#include "bsp/rule_bits.hpp"
#include "quakec/entity_text.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/figure_bones.hpp"
#include "shooters_edge/classic/hosted_movers.hpp"
#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/classic/monster_might.hpp"
#include "shooters_edge/classic/rtcw_map.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/load_order.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix_arena_map.hpp"
#include "shooters_edge/profiles/monster_lands.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace pf = shooters_edge::profiles;

namespace {

// The value of `key` in a block ("" when it has none).
std::string_view value_of(const ge::quakec::EntityBlock& b, std::string_view key) {
  for (const auto& [k, v] : b.pairs)
    if (k == key) return v;
  return {};
}

void count(RemixReport& r, std::string_view from, std::string_view to) {
  for (RemixSwap& s : r.swaps)
    if (s.from == from && s.to == to) {
      s.count++;
      return;
    }
  r.swaps.push_back({std::string(from), std::string(to), 1});
}

std::string lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// The folder of the install at `basedir` named `name` in any case, as it is spelled on disk, or "".
std::string pack_folder(const std::string& basedir, std::string_view name) {
  std::error_code ec;
  for (const std::filesystem::directory_entry& e : std::filesystem::directory_iterator(basedir, ec))
    if (e.is_directory(ec) && lower_ascii(e.path().filename().string()) == name)
      return e.path().filename().string();
  return {};
}

void write_block(const ge::quakec::EntityBlock& b, std::string& out) {
  out += "{\n";
  for (const auto& [k, v] : b.pairs) {
    out += '"';
    out += k;
    out += "\" \"";
    out += v;
    out += "\"\n";
  }
  out += "}\n";
}

// One item of the map as the remix carries it.
struct Item {
  size_t block = 0;
  std::string cls;  // the map's class name
  int32_t flags = 0;
  float at[3] = {0, 0, 0};
  std::string becomes;  // "" dropped
  int32_t bits = 0;
  const pf::PoolItem* pool = nullptr;
  // More of a pool laid on this spot, past the one `becomes` names: (class, variant bits).
  std::vector<std::pair<std::string, int32_t>> also;
  const pf::PackSpawn* pack = nullptr;  // the played pack's own weapon for its role, if any
  std::string by_role;                  // what the role table gave, before the balance
};

std::string where(const Item& it) {
  char b[64];
  std::snprintf(b, sizeof b, "(%.0f %.0f %.0f)", static_cast<double>(it.at[0]),
                static_cast<double>(it.at[1]), static_cast<double>(it.at[2]));
  return b;
}

// The weapons of the map balanced in `to`'s tiers (profiles/remix.hpp).
void balance_weapons(std::vector<Item>& items, std::string_view to, const pf::RemixBalance& bal,
                     RemixReport& r) {
  std::vector<size_t> weapons;
  for (size_t i = 0; i < items.size(); i++)
    if (!items[i].becomes.empty() && pf::weapon_tier(to, items[i].becomes) > 0)
      weapons.push_back(i);
  const auto tier = [&](size_t i) { return pf::weapon_tier(to, items[i].becomes); };
  const auto strong_count = [&] {
    int n = 0;
    for (size_t i : weapons) n += tier(i) >= pf::kStrongTier ? 1 : 0;
    return n;
  };
  r.weapons = static_cast<int>(weapons.size());
  r.strong_by_role = strong_count();
  const int n = static_cast<int>(weapons.size());
  const int floor = n >= 2 ? std::min(bal.strong_min, n) : 0;
  const int cap = std::max(floor, static_cast<int>(std::ceil(bal.strong_share * float(n))));
  // Lowered: to the target's best weak weapon the map has fewest of (the first in the table on a
  // tie), the strong copy nearest a strong pickup first (`kStrongPickups`), else the last in it.
  int weak_tier = 0;
  for (const pf::WeaponTier& w : pf::kWeaponTiers)
    if (w.game == to && w.tier < pf::kStrongTier) weak_tier = std::max(weak_tier, w.tier);
  const auto weak_pick = [&] {
    std::string_view pick;
    int fewest = 1 << 30;
    for (const pf::WeaponTier& w : pf::kWeaponTiers) {
      if (w.game != to || w.tier != weak_tier) continue;
      int there = 0;
      for (size_t i : weapons) there += items[i].becomes == w.class_name ? 1 : 0;
      if (there < fewest) {
        fewest = there;
        pick = w.class_name;
      }
    }
    return pick;
  };
  const auto near_strong = [&](size_t i) {  // squared distance to the nearest strong pickup
    float best = -1;
    for (const Item& p : items) {
      bool strong = false;
      for (const pf::StrongPickup& s : pf::kStrongPickups)
        strong = strong || (s.game == to && p.becomes == s.class_name &&
                            (s.bits < 0 || (p.bits & pf::kItemBits) == s.bits));
      if (!strong) continue;
      float d2 = 0;
      for (int a = 0; a < 3; a++) {
        const float d = p.at[a] - items[i].at[a];
        d2 += d * d;
      }
      if (best < 0 || d2 < best) best = d2;
    }
    return best;
  };
  // One strong copy lowered, of `only` ("" any strong one); false when there is none.
  const auto lower = [&](std::string_view only, const std::string& why) {
    size_t pick = weapons.size();
    float pick_d2 = -1;
    for (size_t k = weapons.size(); k-- > 0;) {
      const Item& it = items[weapons[k]];
      if (tier(weapons[k]) < pf::kStrongTier || (!only.empty() && it.becomes != only)) continue;
      const float d2 = near_strong(weapons[k]);
      if (pick == weapons.size() || (d2 >= 0 && (pick_d2 < 0 || d2 < pick_d2))) {
        pick = k;
        pick_d2 = d2;
      }
    }
    const std::string_view weak = weak_pick();
    if (pick == weapons.size() || weak.empty()) return false;
    Item& it = items[weapons[pick]];
    r.notes.push_back(it.cls + " " + where(it) + ": " + it.becomes + " lowered to " +
                      std::string(weak) + ", " + why +
                      (pick_d2 >= 0 ? ", the copy nearest a strong armour" : ""));
    it.becomes = std::string(weak);
    return true;
  };
  // Too many of one kind: the copies past `strong_same` lowered.
  for (const pf::WeaponTier& w : pf::kWeaponTiers) {
    if (w.game != to || w.tier < pf::kStrongTier || bal.strong_same <= 0) continue;
    const auto copies = [&] {
      int c = 0;
      for (size_t i : weapons) c += items[i].becomes == w.class_name ? 1 : 0;
      return c;
    };
    while (copies() > bal.strong_same &&
           lower(w.class_name,
                 "the map had more than " + std::to_string(bal.strong_same) + " of it")) {
    }
  }
  // Raised: the best weak weapon (first in the map on a tie) to the strong one fewest lie as.
  while (strong_count() < floor) {
    size_t best = weapons.size();
    for (size_t k = 0; k < weapons.size(); k++)
      if (tier(weapons[k]) < pf::kStrongTier &&
          (best == weapons.size() || tier(weapons[k]) > tier(weapons[best])))
        best = k;
    if (best == weapons.size()) break;
    std::string_view pick;
    int fewest = 1 << 30;
    for (const pf::WeaponTier& w : pf::kWeaponTiers) {
      if (w.game != to || w.tier != pf::kStrongTier) continue;
      int there = 0;
      for (size_t i : weapons) there += items[i].becomes == w.class_name ? 1 : 0;
      if (there < fewest) {
        fewest = there;
        pick = w.class_name;
      }
    }
    Item& it = items[weapons[best]];
    r.notes.push_back(it.cls + " " + where(it) + ": " + it.becomes + " raised to " +
                      std::string(pick) + ", the map had too few strong weapons");
    it.becomes = std::string(pick);
  }
  while (strong_count() > cap && lower("", "the map had too many strong weapons")) {
  }
  r.strong = strong_count();
  // Too many of one weak weapon (after the strong ones were lowered into it): the copies past
  // `weak_same`, the last in the map first, laid down as its ammunition's box.
  if (bal.weak_same <= 0) return;
  for (const pf::WeaponTier& w : pf::kWeaponTiers) {
    if (w.game != to || w.tier >= pf::kStrongTier || w.ammo.empty()) continue;
    int seen = 0;
    for (size_t i : weapons) {
      Item& it = items[i];
      if (it.becomes != w.class_name || ++seen <= bal.weak_same) continue;
      r.notes.push_back(it.cls + " " + where(it) + ": " + it.becomes + " laid down as " +
                        std::string(w.ammo) + ", the map had more than " +
                        std::to_string(bal.weak_same) + " of it");
      it.becomes = std::string(w.ammo);
      it.bits = 0;  // the small box
      r.to_ammo++;
    }
  }
}

// The target's sizes whose sum comes nearest `total`, largest first: the fewest pickups on a
// tie, then the sum under the total. `sizes` is largest first; empty for a pool nearer nothing.
std::vector<const pf::PoolOutput*> nearest_sum(const std::vector<const pf::PoolOutput*>& sizes,
                                               int total) {
  std::vector<const pf::PoolOutput*> out;
  if (sizes.empty() || total <= 0) return out;
  const int top = total + sizes.front()->amount;
  constexpr int kNone = 1 << 30;
  std::vector<int> fewest(size_t(top) + 1, kNone);  // pickups that sum to s exactly
  std::vector<int> last(size_t(top) + 1, -1);       // the size the last one is
  fewest[0] = 0;
  for (int sum = 1; sum <= top; sum++)
    for (size_t k = 0; k < sizes.size(); k++) {
      const int a = sizes[k]->amount;
      if (a <= 0 || a > sum || fewest[size_t(sum - a)] == kNone) continue;
      if (fewest[size_t(sum - a)] + 1 < fewest[size_t(sum)]) {
        fewest[size_t(sum)] = fewest[size_t(sum - a)] + 1;
        last[size_t(sum)] = int(k);
      }
    }
  int best = 0;
  for (int sum = 1; sum <= top; sum++) {
    if (fewest[size_t(sum)] == kNone) continue;
    const int off = std::abs(sum - total), was = std::abs(best - total);
    if (off < was || (off == was && fewest[size_t(sum)] < fewest[size_t(best)])) best = sum;
  }
  for (int sum = best; sum > 0; sum -= sizes[size_t(last[size_t(sum)])]->amount)
    out.push_back(sizes[size_t(last[size_t(sum)])]);
  std::stable_sort(out.begin(), out.end(), [](const pf::PoolOutput* x, const pf::PoolOutput* y) {
    return x->amount > y->amount;
  });
  return out;
}

// The pools: health and armour near one another added up and laid down as the target's own
// sizes, the sum nearest the total (profiles/remix.hpp § THE BALANCE).
void lay_pools(std::vector<Item>& items, std::string_view to, const pf::RemixBalance& bal,
               RemixReport& r) {
  const float r2 = bal.pool_radius * bal.pool_radius;
  std::vector<bool> taken(items.size(), false);
  for (size_t i = 0; i < items.size(); i++) {
    if (items[i].pool == nullptr || taken[i]) continue;
    // The pool: every pickup of its kind within the radius of one already in it.
    std::vector<size_t> members{i};
    taken[i] = true;
    for (size_t m = 0; m < members.size(); m++)
      for (size_t j = i + 1; j < items.size(); j++) {
        if (taken[j] || items[j].pool == nullptr || items[j].pool->pool != items[i].pool->pool)
          continue;
        float d2 = 0;
        for (int a = 0; a < 3; a++) {
          const float d = items[j].at[a] - items[members[m]].at[a];
          d2 += d * d;
        }
        if (d2 <= r2) {
          taken[j] = true;
          members.push_back(j);
        }
      }
    int total = 0;
    for (size_t m : members) total += items[m].pool->amount;
    r.pooled += static_cast<int>(members.size());
    for (size_t m : members) items[m].becomes.clear();
    std::vector<const pf::PoolOutput*> sizes;  // the target's sizes, largest first (table order)
    for (const pf::PoolOutput& o : pf::kPoolOutputs)
      if (o.to == to && o.pool == items[i].pool->pool) sizes.push_back(&o);
    const std::vector<const pf::PoolOutput*> picks = nearest_sum(sizes, total);
    std::string laid;
    int sum = 0;
    for (size_t k = 0; k < picks.size(); k++) {
      Item& spot = items[members[k % members.size()]];
      if (k < members.size()) {
        spot.becomes = std::string(picks[k]->class_name);
        spot.bits = picks[k]->bits;
      } else {
        spot.also.emplace_back(std::string(picks[k]->class_name), picks[k]->bits);
      }
      sum += picks[k]->amount;
      r.laid++;
      laid += (laid.empty() ? "" : " + ") + std::to_string(picks[k]->amount);
    }
    if (picks.size() < members.size())
      r.pool_dropped += static_cast<int>(members.size() - picks.size());
    r.pool_total += total;
    r.pool_laid += sum;
    r.notes.push_back(std::to_string(members.size()) + " " + std::string(items[i].pool->pool) +
                      " pickups near " + where(items[i]) + " worth " + std::to_string(total) +
                      " laid down as " + (laid.empty() ? "nothing" : laid));
  }
}

std::string undrawn_line(const RemixReport& rep, std::string_view to) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(to);
  return std::to_string(rep.undrawn) + " monsters stay the game's own: the " +
         (p != nullptr ? std::string(p->what) : std::string(to)) +
         " loaded lacks their figures. Load its full game in SELECT GAME.";
}

// `m`'s monsters made `remix`'s (`cr_monsters`); the line saying so added to `said`.
bool monsters_of(LoadedMap& m, const RemixFiles& remix, std::string& error, std::string* said) {
  const std::string_view to =
      remix.monsters.empty() ? std::string_view(remix.played) : remix.monsters;
  RemixReport rep;
  std::string text;
  if (!remix_monsters(m.spec.entities, remix.played, to, text, &rep, error, &remix.files,
                      remix.monsters_match))
    return false;
  if (said != nullptr && rep.undrawn > 0)
    *said += (said->empty() ? "" : " ") + undrawn_line(rep, to);
  if (rep.swaps.empty() && rep.matched == 0) return true;
  if (m.spec.brushes != nullptr && m.spec.brushes->entity_text == m.spec.entities) {
    auto b = std::make_shared<ge::bsp::Map>(*m.spec.brushes);
    if (!ge::bsp::parse_entities(text, &b->entities, &error)) return false;
    b->entity_text = text;
    m.spec.brushes = std::move(b);
  }
  m.spec.entities = std::move(text);
  int n = 0;
  for (const RemixSwap& s : rep.swaps) n += s.count;
  if (said != nullptr && n > 0)
    *said += (said->empty() ? "" : " ") + std::to_string(n) + " monsters swapped by classic remix.";
  return true;
}

}  // namespace

bool remix_entities(std::string_view text, std::string_view from, std::string_view to,
                    std::string& out, RemixReport* report, std::string& error,
                    const pf::RemixBalance& balance, const pf::RemixPacks& packs) {
  RemixReport mine;
  RemixReport& r = report != nullptr ? *report : mine;
  r = {};
  if (from == to) {
    out.assign(text);
    return true;
  }
  std::vector<ge::quakec::EntityBlock> blocks;
  const std::string owned(text);
  if (!ge::quakec::parse_entity_text(owned.c_str(), blocks, error)) return false;
  // By role, then the pools, then the weapons weighed.
  std::vector<Item> items;
  for (size_t bi = 0; bi < blocks.size(); bi++) {
    const std::string_view cls = value_of(blocks[bi], "classname");
    if (!pf::is_item_class(cls)) continue;
    Item it;
    it.block = bi;
    it.cls = std::string(cls);
    it.flags = std::atoi(std::string(value_of(blocks[bi], "spawnflags")).c_str());
    std::sscanf(std::string(value_of(blocks[bi], "origin")).c_str(), "%f %f %f", &it.at[0],
                &it.at[1], &it.at[2]);
    it.pool = pf::pool_item(from, to, cls, it.flags);
    if (it.pool == nullptr) {
      const pf::ItemSwap swap = pf::remix_item(from, to, cls, it.flags, packs);
      it.becomes = std::string(swap.becomes);
      it.bits = swap.bits;
      it.by_role = it.becomes;
      if (swap.known) it.pack = pf::pack_spawn(from, to, cls, it.flags, packs);
    }
    items.push_back(std::move(it));
  }
  r.items = static_cast<int>(items.size());
  lay_pools(items, to, balance, r);
  balance_weapons(items, to, balance, r);
  // The played pack's own weapon where the balance left the role's base weapon standing.
  for (Item& it : items)
    if (it.pack != nullptr && !it.becomes.empty() && it.becomes == it.by_role) {
      it.becomes = std::string(it.pack->class_name);
      it.bits = it.pack->bits;
    }
  std::vector<const Item*> by_block(blocks.size(), nullptr);
  for (const Item& it : items) {
    by_block[it.block] = &it;
    count(r, it.cls, it.becomes);
    for (const auto& more : it.also) count(r, it.cls, more.first);
    (it.becomes.empty() ? r.dropped : r.swapped)++;
  }
  out.clear();
  out.reserve(text.size());
  for (size_t bi = 0; bi < blocks.size(); bi++) {
    ge::quakec::EntityBlock& b = blocks[bi];
    const Item* it = by_block[bi];
    if (it == nullptr) {
      write_block(b, out);
      continue;
    }
    if (it->becomes.empty()) continue;
    const int32_t now = (it->flags & ~pf::kItemBits) | it->bits;
    bool has_flags = false;
    for (auto& [k, v] : b.pairs) {
      if (k == "classname") v = it->becomes;
      if (k == "spawnflags") {
        v = std::to_string(now);
        has_flags = true;
      }
    }
    if (!has_flags && now != 0) b.pairs.emplace_back("spawnflags", std::to_string(now));
    // The middle of its floor kept (profiles::item_foot), a little above it.
    const float* was = pf::item_foot(from, it->cls);
    const float* is = pf::item_foot(to, it->becomes);
    if (was != nullptr && is != nullptr) {
      float at[3];
      for (int a = 0; a < 3; a++) at[a] = it->at[a] + was[a] - is[a];
      at[2] += pf::kFootLift;
      char place[96];
      std::snprintf(place, sizeof place, "%g %g %g", static_cast<double>(at[0]),
                    static_cast<double>(at[1]), static_cast<double>(at[2]));
      for (auto& [k, v] : b.pairs)
        if (k == "origin") v = place;
    }
    write_block(b, out);
    // A pool's further pickups stacked on the spot, each its own block.
    for (const auto& [cls, bits] : it->also) {
      ge::quakec::EntityBlock more = b;
      const int32_t f = (it->flags & ~pf::kItemBits) | bits;
      bool flagged = false;
      for (auto& [k, v] : more.pairs) {
        if (k == "classname") v = cls;
        if (k == "spawnflags") {
          v = std::to_string(f);
          flagged = true;
        }
      }
      if (!flagged && f != 0) more.pairs.emplace_back("spawnflags", std::to_string(f));
      write_block(more, out);
    }
  }
  return true;
}

std::string remix_line(const RemixReport& r, std::string_view to) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(to);
  const std::string whose = p != nullptr ? std::string(p->what) : std::string(to);
  const int unmatched = r.dropped - r.pool_dropped;
  std::string line =
      "Classic remix: the map's " + std::to_string(r.items) + " items swapped for " + whose + "'s";
  if (r.pooled > 0)
    line +=
        ", " + std::to_string(r.pooled) + " small pickups gathered into " + std::to_string(r.laid);
  if (unmatched > 0) line += ", " + std::to_string(unmatched) + " with no match left out";
  if (r.strong != r.strong_by_role)
    line += ", the weapons rebalanced to " + std::to_string(r.strong) + " strong of " +
            std::to_string(r.weapons);
  line += ".";
  return line;
}

namespace {

// Every mission pack of `content` its install at `basedir` holds, mounted over `files`.
bool add_packs(SearchPath& files, const ge::classic::content::Profile& content,
               const std::string& basedir, std::string& why) {
  for (const ge::classic::content::MissionPack& p : content.packs) {
    const std::string dir = pack_folder(basedir, p.folder);
    if (!dir.empty() &&
        !ge::vfs::add_game(&files.vfs, basedir, dir, &why, load_order_of(content).layout))
      return false;
  }
  return true;
}

// The sources of `from` mounted over `files`, in their order.
bool add_sources(SearchPath& files, std::vector<ge::vfs::Source> from, std::string& why) {
  for (ge::vfs::Source& src : from) {
    const bool ok =
        src.kind == ge::vfs::SourceKind::directory
            ? ge::vfs::add_directory(&files.vfs, src.path, src.game, &why)
            : ge::vfs::add_archive(&files.vfs, src.path, std::move(src.bytes), src.game, &why);
    if (!ok) return false;
  }
  return true;
}

// The base game of a guest's install at `basedir`. Of a game with two programs (load_order.hpp's
// `two_programs`), the packs of both: its campaign's maps and its matches' are all played.
bool open_guest(const std::string& basedir, SearchPath& out, std::string& why,
                const ge::classic::content::Profile& content) {
  if (!open_game_dir(basedir, "", out, why, content)) return false;
  if (!ge::classic::content::two_programs(content)) return true;
  SearchPath match;
  if (!open_game_dir(basedir, "", match, why, content, true)) return false;
  std::erase_if(match.vfs.sources, [&](const ge::vfs::Source& src) {
    return std::any_of(out.vfs.sources.begin(), out.vfs.sources.end(),
                       [&](const ge::vfs::Source& had) { return had.path == src.path; });
  });
  return add_sources(out, std::move(match.vfs.sources), why);
}

// One game's whole install: its mission packs (`packs`), its base game over them.
bool add_other_game(SearchPath& files, const ge::classic::content::Profile& content,
                    const std::string& basedir, bool packs, std::string& why) {
  SearchPath base;
  return open_guest(basedir, base, why, content) &&
         (!packs || add_packs(files, content, basedir, why)) &&
         add_sources(files, std::move(base.vfs.sources), why);
}

// "Quake II's", "Quake II's and Quake III Arena's": the games whose maps a remix plays.
std::string whose_maps(const RemixState& st) {
  std::vector<std::string> ids = {st.other};
  for (const KnownGame& g : st.more) ids.push_back(g.id);
  std::string out;
  for (size_t i = 0; i < ids.size(); i++) {
    const ge::classic::content::Profile* p = ge::classic::content::find_profile(ids[i]);
    if (i > 0) out += i + 1 == ids.size() ? " and " : ", ";
    out += (p != nullptr ? std::string(p->what) : ids[i]) + "'s";
  }
  return out;
}

}  // namespace

std::string remix_on_line(const RemixState& st) {
  return "Classic remix is on: " + whose_maps(st) + " maps can be played too.";
}

bool open_remix(RemixFiles& r, const RemixState& state, std::string_view played,
                const std::string& basedir, const std::string& game, std::string& error,
                bool multiplayer) {
  const pf::RemixBalance keep = r.balance;
  r = RemixFiles{};
  r.balance = keep;
  r.played = std::string(played);
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(played);
  if (mine != nullptr && (state.expansions || !state.on))
    if (const auto* p = ge::classic::content::find_pack(*mine, game); p != nullptr)
      r.pack = std::string(p->folder);
  if (!state.on) return true;
  const ge::classic::content::Profile* other = ge::classic::content::find_profile(state.other);
  if (other == nullptr || mine == nullptr) {
    error = "Classic remix does not know the game " + state.other + ".";
    return false;
  }
  std::string why;
  SearchPath base, own;
  if (!open_guest(state.other_basedir, base, why, *other) ||
      !open_game_dir(basedir, game, own, why, *mine, multiplayer)) {
    error = "Classic remix could not open the games' files: " + why;
    r.files = {};
    return false;
  }
  // Quake II's capture the flag under everything (`cr_grapple`, `cr_techs`): only what it alone
  // holds, the hook, the cable and the techs with their sounds, comes from it.
  if (const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
      !state.flag_basedir.empty() && q2 != nullptr &&
      !ge::vfs::add_game(&r.files.vfs, state.flag_basedir, std::string(kFlagFolder), &why,
                         load_order_of(*q2).layout)) {
    error = "Classic remix could not open Quake II's capture the flag: " + why;
    r.files = {};
    return false;
  }
  // The further games' files under the other's (`RemixState::more`), each as the other's are laid.
  for (const KnownGame& g : state.more) {
    const ge::classic::content::Profile* p = ge::classic::content::find_profile(g.id);
    if (p != nullptr && add_other_game(r.files, *p, g.basedir, state.expansions, why)) continue;
    error = "Classic remix could not open the games' files: " + why;
    r.files = {};
    return false;
  }
  // The other game's mission packs first (`cr_expansions`), under its base game, so only what the
  // packs alone hold (their maps) comes from them; then the played game's over both.
  if (state.expansions && !add_packs(r.files, *other, state.other_basedir, why)) {
    error = "Classic remix could not open the games' files: " + why;
    r.files = {};
    return false;
  }
  r.other_sources = r.files.vfs.sources.size() + base.vfs.sources.size();
  if (!add_sources(r.files, std::move(base.vfs.sources), why) ||  // the other's base, then the
      !add_sources(r.files, std::move(own.vfs.sources), why)) {   // played game's over it
    error = "Classic remix could not open the games' files: " + why;
    r.files = {};
    return false;
  }
  r.files.folder = own.folder;
  r.files.guest_sources = r.other_sources;
  r.files.multiplayer = own.multiplayer;
  r.state = state;
  return true;
}

bool lone_game_files(const RemixFiles& r, std::string_view game, SearchPath& out) {
  if (!r.state.on) return false;
  std::string basedir = game == r.state.other ? r.state.other_basedir : std::string();
  for (const KnownGame& g : r.state.more)
    if (g.id == game) basedir = g.basedir;
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(game);
  std::string why;
  return p != nullptr && !basedir.empty() && open_guest(basedir, out, why, *p);
}

std::string open_remix_for(RemixFiles& r, const RemixSettings& s, const BaseGame& base,
                           std::string_view played, const std::string& basedir,
                           const std::string& game, bool multiplayer) {
  const RemixState st = remix_check(s, played, known_games(base, played, basedir));
  std::string why;
  if (!open_remix(r, st, played, basedir, game, why, multiplayer)) return why;
  if (!st.on) return st.why;
  return remix_on_line(st) + (st.why.empty() ? "" : " " + st.why);
}

bool remix_monsters(std::string_view text, std::string_view played, std::string_view to,
                    std::string& out, RemixReport* report, std::string& error,
                    const SearchPath* files, bool match) {
  std::vector<ge::quakec::EntityBlock> blocks;
  const std::string owned(text);
  if (!ge::quakec::parse_entity_text(owned.c_str(), blocks, error)) return false;
  if (!pf::renames_monsters(played)) {
    out = owned;
    return true;
  }
  // Another game's module's (classic/lent_monsters.hpp): the played rules' `monster_lent`, told
  // which, and what stands there when it can't.
  const ge::classic::LentMonsters* lent = to == played ? nullptr : server::lent_monsters(to);
  std::map<std::string_view, bool> figures;  // each folder asked for once
  const auto drawn = [&](const ge::classic::LentMonster& row) {
    if (files == nullptr) return true;
    const auto [at, fresh] = figures.try_emplace(row.folder, false);
    if (fresh) at->second = ge::classic::figure_bones_at(*files, row.folder);
    return at->second;
  };
  // Monster `own`'s block told to be as hard as `was`, the played game's it stands for.
  const auto as_hard = [&](ge::quakec::EntityBlock& b, const ge::classic::MonsterMight& own,
                           std::string_view was) {
    const ge::classic::MonsterMight theirs = pf::monster_might(was);
    if (!match || own.name == was || own.health[1] <= 0 || theirs.health[1] <= 0) return;
    // Neither Quake's nor Quake II's monsters have more health at one skill than at another.
    const ge::classic::MonsterMatch m = pf::match_guest(own, theirs, 1);
    char harm[32];
    std::snprintf(harm, sizeof harm, "%.4f", static_cast<double>(m.harm));
    if (m.health > 0)
      b.pairs.emplace_back(ge::classic::kMatchHealthKey,
                           std::to_string(static_cast<int>(m.health)));
    b.pairs.emplace_back(ge::classic::kMatchHarmKey, harm);
    if (report != nullptr) report->matched++;
  };
  out.clear();
  out.reserve(text.size());
  for (ge::quakec::EntityBlock& b : blocks) {
    const int flags = std::atoi(std::string(value_of(b, "spawnflags")).c_str());
    for (auto& [k, v] : b.pairs) {
      if (k != "classname" || !pf::is_matched_monster(v)) continue;
      if (pf::stays_put(played, v, flags)) break;
      std::string_view becomes = pf::monster_as(v, to);
      const ge::classic::LentMonster* row =
          lent != nullptr ? ge::classic::lent_monster(*lent, becomes) : nullptr;
      if (row != nullptr && !drawn(*row)) {
        if (report != nullptr) report->undrawn++;
        row = nullptr;  // the played game's own stands there
      }
      if (row != nullptr) {
        if (report != nullptr) count(*report, v, becomes);
        const std::string was(pf::monster_as(v, played));
        v = pf::kLentMonster;
        b.pairs.emplace_back("lent", std::string(to) + "/" + std::string(becomes));
        b.pairs.emplace_back("was", was);
        as_hard(b, ge::classic::lent_might(*row), was);
        break;
      }
      if (!pf::runs_monster(played, becomes)) becomes = pf::monster_as(v, played);
      const std::string was(pf::monster_as(v, played)), now(becomes);
      if (now != v) {
        if (report != nullptr) count(*report, v, now);
        v = now;
      }
      as_hard(b, pf::monster_might(now), was);  // the last: `v` is of `b.pairs`
      break;
    }
    write_block(b, out);
  }
  return true;
}

namespace {

// The map's own script beside it, "" when it has none.
std::string map_script(const SearchPath& files, const std::string& name) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> found =
      ge::classic::content::find_file(files, "maps/" + name + ".script", store);
  return {found.begin(), found.end()};
}

}  // namespace

bool find_other_map(std::span<const KnownGame> others, bool expansions, const std::string& name,
                    std::vector<uint8_t>& bytes, std::string* script) {
  const std::string file = "maps/" + name + ".bsp";
  std::string why;
  const auto holds = [&](const SearchPath& files) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> found = ge::classic::content::find_file(files, file, store);
    bytes.assign(found.begin(), found.end());
    if (!bytes.empty() && script != nullptr) *script = map_script(files, name);
    return !bytes.empty();
  };
  for (const KnownGame& g : others) {
    const ge::classic::content::Profile* p = ge::classic::content::find_profile(g.id);
    if (p == nullptr || g.basedir.empty()) continue;
    SearchPath base, packs;
    if (open_guest(g.basedir, base, why, *p) && holds(base)) return true;
    base = {};
    if (expansions && add_packs(packs, *p, g.basedir, why) && holds(packs)) return true;
  }
  return false;
}

std::string_view game_of_map(const ge::bsp::Map& map) { return ge::classic::map_look(map).game; }

std::unique_ptr<LoadedMap> load_remixed_map(const SearchPath& files, const std::string& name,
                                            const RemixFiles* remix, std::string& error,
                                            std::string* said) {
  std::unique_ptr<LoadedMap> own = load_named_map(files, name, error);
  if (own && remix != nullptr && remix->state.on && name != "arena" &&
      !monsters_of(*own, *remix, error, said))
    return nullptr;
  if (own || remix == nullptr || !remix->state.on || name == "arena") return own;
  std::string why;
  std::unique_ptr<LoadedMap> m = load_named_map(remix->files, name, why);
  if (!m) return nullptr;  // the played game's own refusal stands
  const std::string from(game_of_map(m->bsp.map));
  if (from.empty() || from == remix->played) return nullptr;
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(remix->played);
  const std::string whose = mine != nullptr ? std::string(mine->what) : remix->played;
  // Every game's rules but Quake's trace brushes: a map of the classic family is given
  // them, its point tree's cells made brushes (bsp/cells.hpp).
  std::shared_ptr<ge::bsp::Map> cells;
  if (m->spec.brushes == nullptr && remix->played != "q1") {
    if (!m->from_file) {
      error = "Classic remix cannot play " + name + " in " + whose + ".";
      return nullptr;
    }
    cells = std::make_shared<ge::bsp::Map>(m->bsp.map);
    ge::bsp::cells_as_brushes(*cells);
  }
  m->from_game = from;
  m->played_by = remix->played;
  // Quake III Arena's own server, and Return to Castle Wolfenstein's, make the entities their own
  // as they read the map, and tell the window what stands there: the window's copy is what the
  // players collide with.
  if (remix->played == "q3" || remix->played == "rtcw") {
    if (!cells) cells = std::make_shared<ge::bsp::Map>(*m->spec.brushes);
    ge::bsp::rule_bits(*cells, ge::bsp::Family::v46);  // the server's copy says the same
    m->spec.brushes = std::move(cells);
    if (said != nullptr) *said = "";
    return m;
  }
  RemixReport rep;
  std::string text = m->spec.entities;
  const auto unread = [&] {
    error = "Classic remix could not read " + name + "'s items: " + why;
    return nullptr;
  };
  // Return to Castle Wolfenstein's in the words of the other maps of its family first.
  const bool arena = from == "q3" || from == "rtcw";
  if (std::string plain; from == "rtcw") {
    const std::string script = map_script(remix->files, name);
    if (!ge::classic::rtcw_map_entities({name, text, script}, m->bsp.map, remix->played, plain,
                                        why))
      return unread();
    text = std::move(plain);
  }
  std::string swapped;
  if (!remix_entities(text, from, remix->played, swapped, &rep, why, remix->balance,
                      {remix->state.expansions, remix->pack}))
    return unread();
  text = std::move(swapped);
  if (arena) {  // its pads, teleporters and movers as the played rules read them
    std::string mine_now;
    if (!arena_map_entities(text, m->bsp.map, remix->played, mine_now, why)) return unread();
    text = std::move(mine_now);
  }
  // The brushes' own entities are the same text: Quake II's rules read them there.
  if (!cells && m->spec.brushes != nullptr)
    cells = std::make_shared<ge::bsp::Map>(*m->spec.brushes);
  if (cells) {
    std::string moved;
    if (!ge::classic::hosted_movers(text, *cells, arena ? "q3" : from, remix->played, moved, why))
      return unread();
    text = std::move(moved);
    if (!ge::bsp::parse_entities(text, &cells->entities, &why)) return unread();
    cells->entity_text = text;
    ge::bsp::rule_bits(*cells, ge::bsp::Family::v38);  // the bits both other games' rules read
    m->spec.brushes = std::move(cells);
  }
  m->spec.entities = std::move(text);
  m->program_rules = m->spec.brushes != nullptr && remix->played == "q1";
  if (said != nullptr) *said = remix_line(rep, remix->played);
  if (!monsters_of(*m, *remix, error, said)) return nullptr;
  return m;
}

}  // namespace shooters_edge::client
