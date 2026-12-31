// THE EFFECTS' SCENE READ OFF THE LISTEN SERVER (world_fx.hpp's `fx_scene`): what `step_fx` reads
// of a game played in this window: the models placed, the clock the picture is one server frame
// behind on, the players' bodies, the local player and how any player is placed.
//
// ge:summary The effects' scene off the listen server: models, clock, bodies, the local player
// ge:keywords fx-scene fx_scene listen-scene placed_of model-lerp-clock own-player bodies
// ge:skill render shooter
#include <algorithm>

#include "shooter/hull.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"

namespace shooters_edge::client {

void fx_scene(const Listen& l, const ViewState& v, FxScene& out) {
  out.map = l.map.get();
  listen_area_bits(l, out.areas);
  out.light_styles = {};
  if (l.server != nullptr) out.light_styles = l.server->world.lightstyles;
  out.server = l.server ? &l.server->sv : nullptr;
  out.pose = v.pose;
  out.body = v.body_cut;
  out.missiles = v.missiles;
  out.explosions = l.explosions;
  out.explosion_codes = l.explosion_codes;
  out.explosion_told = l.explosion_told;
  out.effects = l.effects;
  out.blows = l.blows;
  out.bonuses = l.bonuses;
  for (int k = 0; k < 4; k++) out.air_tint[k] = l.cshift[k];
  out.campaign = l.campaign_host != nullptr;
  const ClientModule* game = listen_module(l);
  out.game_fx = &fx_of(game);
  out.q2_arms = game_fires_q2_arms(l) || listen_q2_arms(l);
  out.arms_fx = out.q2_arms ? &fx_of("q2") : out.game_fx;
  const auto* rules = out.game_fx->rules_tint && l.server != nullptr
                          ? &l.server->world.clients[0].numbers
                          : nullptr;
  for (int k = 0; k < 4; k++) {
    out.q2_blend[k] = rules != nullptr ? rules->blend[k] : 0;
    out.q2_apart[k] = rules != nullptr ? rules->blend_apart[k] : 0;
    out.q2_damage[k] = rules != nullptr ? rules->damage_blend[k] : 0;
  }
  out.effect_models = effect_model(l, EffectModel::explosion);
  if (l.server != nullptr) {
    out.beam_model = listed_model(l.server->models, "progs/beam.mdl");
    out.hook_model = listed_model(l.server->models, ge::classic::kQ2HookFiles.hook);
  }
  place_models(l, out.models);
  if (out.game_fx->world_lasers)
    scene_lasers(l, out.beams);
  else
    out.beams.clear();
  // The items coming back, each one's time left as the picture will see it: the real item shows
  // with the first state past its time, which the window reaches `owed` sooner than the state's
  // clock says.
  const double tic = l.server != nullptr ? listen_tic(l) : 0;
  place_returning(l, ge::classic::kHologramLeadS + tic, out.returning);
  for (Returning& r : out.returning) r.in_s -= std::min(l.owed, tic);
  // The picture one server frame behind the newest state, as far past it as the wall clock is.
  out.clock = {};
  if (l.server != nullptr) {
    out.clock.moves = true;
    out.clock.state_s = l.server->sv.time;
    out.clock.drawn_s = l.server->sv.time + std::min(l.owed, listen_tic(l)) - listen_tic(l);
  }
  out.bodies.clear();
  out.own = 0;
  out.placed_of = nullptr;
  out.health_of = nullptr;
  out.corpse_of = nullptr;
  listen_signs(l, out.signed_players);
  out.carriers = game != nullptr ? game->carriers : std::span<const CarrierMark>();
  out.sign_s = l.server != nullptr ? l.server->sv.time : 0;
  out.prints = l.prints;
  out.print_levels = l.print_levels;
  if (!l.server) return;
  const int clients = std::min(l.server->sv.num_edicts - 1, int(sh::kMaxClients));
  for (int e = 1; e <= clients; e++) {
    const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
    if (ed.free || ed.modelindex <= 0) continue;
    out.bodies.push_back({e, ed.origin, field_named(l, e, "health") > 0});
  }
  out.me = player_state(l);
  out.own = out.me.entity;
  out.own_steps = l.own_steps;
  out.me_effects = int(field_named(l, out.own, "effects"));
  out.waterlevel = field_named(l, out.own, "waterlevel");
  out.watertype = field_named(l, out.own, "watertype");
  out.me_items = int(field_named(l, out.own, "items"));
  out.eye_contents = 0;
  if (l.map != nullptr && l.map->from_file && !l.map->bsp.world.models.empty()) {
    const sh::Edict& ed = l.server->sv.edicts[size_t(out.own)];
    out.eye_contents =
        sh::point_contents(l.map->bsp.world.models[0].hulls[0], ed.origin + out.me.view_ofs);
  }
  const Listen* lp = &l;
  out.placed_of = [lp](int e) {
    Placed m;
    if (lp->server == nullptr) return m;  // a warp outliving its server draws nothing new
    const sh::Edict& ed = lp->server->sv.edicts[size_t(e)];
    m.entity = e;
    m.modelindex = ed.modelindex;
    if (program_vm(*lp) != nullptr) {
      m.frame = int(field_named(*lp, e, "frame"));
      m.skin = int(field_named(*lp, e, "skin"));
    } else if (size_t(e) < lp->server->world.entities.size()) {
      // Rules of our own (no program): the world row holds the frame (as place_models reads it),
      // so the own figure's shadow runs its animation rather than standing on frame 0.
      const sv::WorldEntity& row = lp->server->world.entities[size_t(e)];
      m.frame = row.frame;
      m.skin = row.skin;
      if (row.carried_model > 0 && row.carried_model < int(lp->server->models.size()))
        m.carried = row.carried_model;
    }
    m.origin = ed.origin;
    m.angles = ed.angles;
    return m;
  };
  out.health_of = [lp](int e) { return field_named(*lp, e, "health"); };
  out.corpse_of = [lp](int e) {
    return e > sh::kMaxClients && field_named(*lp, e, "deadflag") > 0;
  };
}

}  // namespace shooters_edge::client
