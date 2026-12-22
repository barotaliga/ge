// What a fighter hears (ears.hpp): the mod's samples, a pickup put on its item, a spawn on its
// point.
//
// ge:summary What a fighter hears: the sample table, pickups snapped to items, spawns to points
// ge:keywords ears fighter_hear sound_table hears_as snap spawn-point
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_ears_test.cpp
#include "bot/brain/ears.hpp"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "bot/brain/blow_look.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/foe_ledger.hpp"
#include "bot/brain/knowledge.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
using sb::SoundClass;

constexpr float kSnapMin = 200;     // a guess is put on a spot this near it at the least, units
constexpr float kSnapSlack = 1.5f;  // and up to this many times the ear's error further
constexpr float kBlowNear = 160;  // a hit from nearer than this is a blast at its feet: no bearing

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

}  // namespace

std::span<const sb::SoundMeaning> sound_table(const BotArsenal& a) { return a.heard->sounds; }

const char* hears_as(const ItemSpot& it) { return it.heard; }

void ears_init(Fighter& f, sb::AimSkill skill, const char* entities) {
  f.ears = sb::hear_skill_of(skill);
  f.bot.senses.set.hear_players = false;  // its own ears decide what it hears
  f.spawns.clear();
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  if (!entities || !sb::parse_entity_text(entities, blocks, error)) return;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "info_player_deathmatch") != 0) continue;
    sh::Vec3f at;
    if (parse_vec(sb::block_value(b, "origin"), at)) f.spawns.push_back(at);
  }
}

EarNews fighter_hear(Fighter& f, const ge::shooterbots::BotView& s, int me, sh::Vec3f ear, double t,
                     bool fighting) {
  EarNews news;
  if (t == f.heard_t) return news;
  f.heard_t = t;
  sb::hear(f.bot.view, me, ear, f.ears, f.arsenal->heard->sounds, fighting, f.rng, f.heard,
           &f.hear_stats);
  const bool knows_map = f.sense != MapSense::novice;
  const int players = s.sv.set.maxclients;
  for (const sb::HeardSound& h : f.heard) {
    if (h.ent < 1 || h.ent > players) continue;  // a missile, a door, a lift: no one is there
    news.heard++;
    sh::Vec3f place = h.guess;
    const float snap = kSnapMin + kSnapSlack * f.ears.range_error * h.dist;
    // Only a UNIQUE pickup says which item went: an ammunition box's sound is a backpack's too,
    // and a health's is any of several, so a common one places the player and no more.
    if (knows_map && h.meaning && h.meaning->unique &&
        (h.cls == SoundClass::pickup || h.cls == SoundClass::power)) {
      // The item of that pickup nearest the guess, believed there until now.
      int32_t pick = -1;
      float best = snap;
      for (size_t i = 0; i < f.items.size(); i++) {
        const ItemSpot& it = f.items[i];
        if (!it.present || !item_in_mind(f, static_cast<int32_t>(i)) ||
            h.meaning->word != hears_as(it))
          continue;
        const float d = dist(it.at, h.guess);
        if (d < best) {
          best = d;
          pick = static_cast<int32_t>(i);
        }
      }
      if (pick >= 0) {
        ItemSpot& it = f.items[static_cast<size_t>(pick)];
        place = it.at;
        const bool times =
            f.timing == MapSense::expert || (f.timing == MapSense::average && !key_item(it));
        it.present = it.confirmed = it.stays;
        it.timed = times;
        it.back_at = t + it.respawn_s * (it.timed ? 1.f : kGuessLate);
        f.stats.taken++;
        f.stats.heard_taken++;
        mega_taken(f, pick, t, false);
        news.taken = pick;
      }
    } else if (knows_map && h.cls == SoundClass::spawn && !f.spawns.empty()) {
      float best = snap;
      for (const sh::Vec3f& sp : f.spawns) {
        const float d = dist(sp, h.guess);
        if (d < best) {
          best = d;
          place = sp;
        }
      }
      if (best < snap) {
        news.spawns++;
        f.stats.heard_spawns++;
      }
    }
    const int slot = h.ent - 1;
    const bool mate = (f.bot.senses.friends >> slot & 1u) != 0;
    if (mate) {
      for (Mate& m : f.mind.mates)
        if (m.slot == slot && t - m.at_t > 0) {
          m.at = place;
          m.at_t = t;
        }
    } else {
      foe_heard(f, h, t);  // what he took, fired or cried tells his might (temper.hpp)
      sb::sense_heard(f.bot.senses, h.ent, me, place, t, f.why);
    }
  }
  blow_note(f, s, me, t);
  // A BLOW FROM AFAR: a hit whose origin lies past kBlowNear is the enemy heard there (a person
  // shot from behind turns to it): the one believed nearest it, else any player not of its team.
  for (const sh::Vec3f& from : f.hurt_from) {
    if (dist(from, ear) < kBlowNear) continue;
    int who = -1;
    float best = 0;
    for (const sb::Contact& k : f.bot.senses.contacts) {
      if (k.ent < 1 || k.ent > players || k.ent == me) continue;
      const bool by_sight =
          ge::ai::known(k.seen) && (!ge::ai::known(k.heard) || k.seen.at >= k.heard.at);
      const ge::ai::Memory& mem = by_sight ? k.seen : k.heard;
      if (!ge::ai::known(mem)) continue;
      const sh::Vec3f p{static_cast<float>(mem.x), static_cast<float>(mem.y),
                        static_cast<float>(mem.z)};
      const float d = dist(p, from);
      if (who < 0 || d < best) {
        who = k.ent;
        best = d;
      }
    }
    for (int e = 1; who < 0 && e <= players; e++) {
      const sh::ClientSlot& cl = s.sv.clients[static_cast<size_t>(e - 1)];
      if (e != me && cl.active && !cl.spectator && (f.bot.senses.friends >> (e - 1) & 1u) == 0)
        who = e;
    }
    if (who < 0) continue;
    news.blows++;
    f.stats.blows_heard++;
    sb::sense_heard(f.bot.senses, who, me, from, t, f.why);
  }
  f.hurt_from.clear();
  return news;
}

}  // namespace ge::shooterbots
