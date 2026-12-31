// QUAKE II'S EVENTS ON THE LISTEN SERVER (client/listen/listen.cpp asks through Quake II's row of
// the client's module table, client_module.hpp): its guns' flashes heard and drawn, a tesla's bolt,
// its own teleport bursts and specks, its blasts' and hits' kind bytes, the mission packs' own
// point effects and their sounds, and what its world throws once a rules frame.
//
// ge:summary Quake II's events on the listen server: flashes, bursts, specks, blasts, pack effects
// ge:keywords q2 listen take_named flash tesla splash teleport-burst blast-code puff pack-te
// ge:keywords item-back fountain listen-fx client-module
// ge:skill shooter
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/games/q2/client/q2_listen.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/client/q2_flash_fx.hpp"
#include "shooters_edge/games/q2/client/q2_model_fx.hpp"
#include "shooters_edge/games/q2/client/q2_own_kick.hpp"
#include "shooters_edge/games/q2/client/q2_temp_fx.hpp"
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_look.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

extern const ClientModule q2_client_module;

bool listen_is_q2(const Listen& l) { return listen_module(l) == &q2_client_module; }

namespace {

// The sound the Quake II client plays itself for one of the packs' temporary entities (the
// server sends none for them: q2_temp_fx.hpp), heard where it happened.
void pack_sound(Listen& l, int code, const sh::Vec3f& at) {
  const Q2TempSound ts = q2_temp_sound(code, 0);
  if (ts.name == nullptr || !listen_is_q2(l) || l.sounds.size() >= kMostListenSounds) return;
  DemoSound o;
  o.entity = -1;
  o.channel = 0;
  o.name = ts.name;
  o.attenuation = ts.attenuation;
  o.origin = at;
  l.sounds.push_back(o);
}

}  // namespace

bool q2_listen_named(Listen& l, const sv::NetEvent& ev, Effect& e) {
  // Quake II's gun flashes (q2_flash_fx.hpp): a player's shot is its sounds and the flash at his
  // gun (his own: the sounds alone); a monster's flash line plays its gun's sound beside the look.
  const bool player_flash = ev.text == "q2_flash";
  const bool monster_flash = ev.kind == sv::EventKind::trail_effect && ev.values[3] > 0 &&
                             ev.text.starts_with("te_monster_flash.");
  if ((player_flash || monster_flash) && l.sounds.size() < kMostListenSounds) {
    const int value = static_cast<int>(player_flash ? ev.values[0] : ev.values[3]);
    const bool own = player_flash && ev.ent == 1;
    std::vector<DemoEffect> drawn;
    const auto pick = static_cast<uint32_t>(ev.ent * 7919 + static_cast<int>(ev.time * 10) * 31);
    q2_flash_fx(value, monster_flash, ev.ent, ev.origin, own ? l.view : sh::Vec3f{}, own, pick,
                l.sounds, drawn);
    if (player_flash) {
      for (const DemoEffect& d : drawn) {
        Effect f;
        f.kind = EffectKind::named_trail;
        f.code = -1;
        f.name = d.name;
        f.entity = d.entity;
        f.at = d.at;
        f.end = d.end;
        f.flash = d.flash;
        l.effects.push_back(std::move(f));
      }
      return true;
    }
  }
  if (monster_flash) {  // its gun's spent cases (shells.hpp)
    e.flash = static_cast<int>(ev.values[3]);
    e.flash_monster = true;
  }
  if (ev.kind == sv::EventKind::trail_effect && ev.text == "te_lightning") {
    // A tesla's bolt: from the tesla (`level`) to what it strikes (`ent`), one bolt a pair, its
    // crackle on the tesla's weapon channel each time it is sent.
    e.kind = EffectKind::named_trail;
    e.entity = ev.level;
    e.colour = ev.ent;
    e.at = ev.origin;
    e.end = {ev.values[0], ev.values[1], ev.values[2]};
    l.effects.push_back(std::move(e));
    if (listen_is_q2(l) && l.sounds.size() < kMostListenSounds) {
      DemoSound o;
      o.entity = ev.level;
      o.channel = 1;
      o.name = "weapons/tesla.wav";
      o.origin = ev.origin;
      l.sounds.push_back(o);
    }
    return true;
  }
  if (ev.kind == sv::EventKind::trail_effect && ev.text == kHookCable) {
    e.kind = EffectKind::named_trail;
    e.entity = ev.ent;
    e.way = ev.offset;
    e.at = ev.origin + ev.offset;
    e.end = {ev.values[0], ev.values[1], ev.values[2]};
    l.effects.push_back(std::move(e));
    return true;
  }
  // The bubbles along a round's way under the surface, a beam's the second kind.
  if (ev.kind == sv::EventKind::trail_effect && ev.text.starts_with(gc::kQ2Bubbles)) {
    e.kind = EffectKind::named_trail;
    e.name = ev.text == gc::kQ2Bubbles ? "sq_bubbles" : "sq_bubbles2";
    e.at = ev.origin;
    e.end = {ev.values[0], ev.values[1], ev.values[2]};
    l.effects.push_back(std::move(e));
    return true;
  }
  if (ev.kind != sv::EventKind::point_effect) return false;
  const float n = ev.values[3];  // the times asked for, 1..255 (NaN: once)
  const int count = !(n >= 1) ? 1 : n > 255 ? 255 : static_cast<int>(n);
  const std::string_view name = ev.text;
  if ((name == "te_teleport" || name == "te_boss_teleport") && listen_is_q2(l)) {  // its own burst
    e.kind = EffectKind::named;
    e.name = name == "te_boss_teleport" ? "sq_boss_teleport" : "sq_teleport";
    e.at = e.end = ev.origin;
    l.effects.push_back(std::move(e));
    return true;
  }
  // Quake II's own specks: a laser's sparks in its colour; a splash in its kind's
  // (q2_temp_fx.hpp).
  if ((listen_is_q2(l) || listen_q2_arms(l)) &&
      (name == "te_laser_sparks" || name.starts_with("te_splash") || name == "te_welding_sparks" ||
       name == "te_tunnel_sparks")) {
    e.kind = EffectKind::named;
    e.name = name == "te_laser_sparks"     ? "sq_laser_sparks"
             : name == "te_welding_sparks" ? "sq_welding"
             : name == "te_tunnel_sparks"  ? "sq_tunnel_sparks"
                                           : "sq_splash";
    e.at = e.end = ev.origin;
    e.way = {ev.values[0], ev.values[1], ev.values[2]};
    e.count = n >= 1 ? count : 8;  // none asked: the wire's 8
    e.colour = ev.level;
    for (const Q2Splash& splash : kQ2Splashes)
      if (name == splash.name) e.colour = splash.colour;
    l.effects.push_back(std::move(e));
    return true;
  }
  return false;
}

void q2_listen_blast(Listen& l, std::string_view name, const sh::Vec3f& at) {
  // Our rules' plain blast is a rocket's in Quake II.
  const int code = name.empty() ? 7 : q2_blast_code(name);
  if (code <= 0) return;
  l.explosion_codes.resize(l.explosions.size());  // its ball, light and specks
  l.explosion_codes.back() = static_cast<uint8_t>(code);
  if (code >= 35) pack_sound(l, code, at);  // Ground Zero's: the client's own sound
}

void q2_listen_puff(const sv::NetEvent& ev, Effect& hit) {
  if (const Q2Puff* puff = q2_puff(std::string_view(ev.text)); puff != nullptr) {
    hit.q2_specks = puff->count;
    hit.colour = puff->colour;
    hit.code = puff->code;  // its smoke and flash (q2_model_fx.hpp) by the kind byte
    hit.way = {ev.values[0], ev.values[1], ev.values[2]};
  }
}

bool q2_listen_point(Listen& l, const sv::NetEvent& ev, Effect& e) {
  const int code = q2_pack_te_code(ev.text);  // Ground Zero's, by its kind byte
  if (code <= 0) return false;
  e.code = code;
  pack_sound(l, code, ev.origin);
  return true;
}

// The rules' hit kick and landing dip told apart in the view they made this frame, for v_jolt.
void watch_own_kick(Listen& l, const sv::Q2Server& sq) {
  const sv::Q2Player& me = sq.players[0];
  const sv::PlayerNumbers& n = l.server->world.clients[0].numbers;
  const PlayerState seen = player_state(l);
  HeadKnocks told;
  const Q2OwnShare own =
      step_q2_own_kick(q2_own_kick_in(l.own_kick),
                       {.time = static_cast<double>(sq.frame_number) * 0.1,
                        .kick = {n.kick[0], n.kick[1], n.kick[2]},
                        .view_angles = seen.v_angle,
                        .velocity = seen.velocity,
                        .on_ground = seen.on_ground,
                        .hurt = me.hit_frame == sq.frame_number && me.hit_bits != 0,
                        .alive = !seen.dead,
                        .stock = static_cast<int>(n.health + n.armour)},
                       told);
  for (const HeadKnock& one : told.last)  // his landings are read off his move (present.cpp)
    if (one.kind == HeadKnock::Kind::blow) knock(l.knocks, one);
  l.own_kick_angles = own.kick;
  l.own_dip = own.eye;
}

void q2_listen_frame_fx(Listen& l, const sv::RulesCommon& s) {
  // Quake II's world, once a rules frame: an item back throws its glow, a teleporter's pad its
  // rising specks (Quake II's own arrivals, effects.hpp), as a joined client draws them.
  const sv::Q2Server* sq = l.rules != nullptr ? sv::q2_of(*l.rules) : nullptr;
  if (sq == nullptr) return;
  // The player hurt, told on the step it happens (`cr_hurt`).
  if (const sv::Q2Player& me = sq->players[0];
      me.hit_frame != l.q2_hurt_frame && (me.hit_bits & 1) != 0) {
    l.q2_hurt_frame = me.hit_frame;
    l.hurts++;
  }
  if (sq->frame_number == l.q2_fx_frame) return;
  l.q2_fx_frame = sq->frame_number;
  watch_own_kick(l, *sq);
  for (int n = 1; n < s.world.entity_count && size_t(n) < s.world.entities.size(); n++) {
    const sh::WorldEntity& w = s.world.entities[size_t(n)];
    if (w.free) continue;
    const char* name = w.event == 1                                 ? "sq_item_back"
                       : (w.effects & sv::kSqTeleporterEffect) != 0 ? "sq_fountain"
                                                                    : nullptr;
    if (name == nullptr) continue;
    Effect e;
    e.code = -1;
    e.kind = EffectKind::named;
    e.name = name;
    e.at = e.end = w.origin;
    l.effects.push_back(std::move(e));
  }
}

bool q2_effects_mark(int effects, Missile& m) {
  const ge::classic::Q2Look look = ge::classic::q2_look(static_cast<uint32_t>(effects), 0);
  const ge::classic::Q2Look::Missile k = look.missile;
  if (k < ge::classic::Q2Look::Missile::flag1 && !look.spinning) return false;
  if (k >= ge::classic::Q2Look::Missile::flag1) m.q2_mark = static_cast<uint8_t>(k);
  m.q2_spin = look.spinning;
  m.tint = ge::classic::q2_bolt_tint(static_cast<uint32_t>(effects));
  return true;
}

}  // namespace shooters_edge::client
