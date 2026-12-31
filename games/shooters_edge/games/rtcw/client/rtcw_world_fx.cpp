// RETURN TO CASTLE WOLFENSTEIN'S ROW IN THE WORLD'S EFFECTS (client/effects/world_fx.hpp's
// FxModule): the game draws its own characters and things; in the modern look its fights are the
// shared effects (rtcw_shared_fx.hpp), and every other effect answers "not its own".
//
// ge:summary The effects' row of this game: its things' maker, its blasts, its bodies' sounds
// ge:keywords rtcw return-to-castle-wolfenstein fx-module make_things world-fx client
// ge:keywords rtcw_shared_fx blast_says body-sounds
// ge:skill render
// ge:test tests/rtcw_shared_fx_test.cpp
#include <array>

#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lent_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"

namespace shooters_edge::client {

namespace {

// By the blast's code, RtcwHitKind and one more; what a map asks for burns like a rocket. So does a
// grenade: this game's own picture of one is a whole ball of fire, which the weak fire of the
// shared grenade's blast loses in daylight.
void rtcw_blast_says(const FxState& /*s*/, const FxScene& /*l*/, int code, BlastSays& out) {
  using effects::BlastOf;
  static constexpr std::array kBlasts{BlastOf::common, BlastOf::common, BlastOf::big,
                                      BlastOf::big,    BlastOf::big,    BlastOf::grenade};
  out.known = code > 0;
  if (!out.known) return;
  if (code == kRtcwGreatPlasma) {
    out.of = BlastOf::great_plasma;
    return;
  }
  const auto kind = static_cast<size_t>(code - 1);
  out.of = kind < kBlasts.size() ? kBlasts[kind] : BlastOf::common;
}

}  // namespace

extern const FxModule rtcw_fx_module;
const FxModule rtcw_fx_module = [] {
  FxModule row = no_fx();
  row.id = "rtcw";
  row.make_things = &make_rtcw_things;
  row.lends = &rtcw_lends;
  row.lend_things = &make_rtcw_lent_things;
  row.lent_fire = &rtcw_lent_fire;
  row.shots_enhanced_only = true;  // the classic look's are its own drawing's
  row.flash_case = &rtcw_any_flash_case;
  row.gibs_its_dead = true;
  row.body_sounds = {.thud = "sound/player/land1.wav",
                     .wet = "sound/working/bullethitflesh1.wav",
                     .clatter = "sound/weapons/grenade/hgrenb1a.wav"};
  row.own_hand_fires = rtcw_hand_fires();
  row.own_arrivals = true;
  row.blast_says = &rtcw_blast_says;
  row.effect = [](FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out) {
    return stage == FxStage::named && rtcw_worn_effect(h, s, t, out);
  };
  // The balls of fire and smoke Quake II's weapons leave, while any of them burns.
  row.draw_model_fx = [](FxState& s, int models, const PlayerState& me, int entity, double t,
                         FxFrame& out) {
    if (s.game_fx != nullptr) fx_of("q2").draw_model_fx(s, models, me, entity, t, out);
  };
  return row;
}();

RtcwShared rtcw_shared_fx(const ge::classic::look::Picture* picture, bool classic, bool lent) {
  if (picture == nullptr || classic) return {};
  const FxSwitches on = fx_switches(*picture);
  return {.trails = on.trails,
          .explosions = on.explosions,
          .scorches = on.explosions && on.decals,
          .hits = on.hits,
          .holes = on.hits && on.decals,
          .blood = on.blood,
          .shells = on.shells,
          .muzzles = on.muzzles && !lent,
          .lent_fires = on.muzzles && lent,
          .arcs = on.beams};
}

}  // namespace shooters_edge::client
