// Our own weapons' and items' sounds (own_sounds.hpp).
//
// ge:summary Which game file each of our sounds stands in for, and its rendering on the synth
// ge:keywords own-sounds weapon-sound synth sound-bank own_sound own_sound_of loop-seam
// ge:skill audio classic original-assets
// ge:test tests/classic_own_sounds_test.cpp
#include "shooters_edge/classic/own_sounds.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "audio/synth.hpp"
#include "core/libm/libm.hpp"

namespace ge::classic {

namespace {

// By the files' own names: public ones, that a mod's or a server's sound list spells out.
constexpr OwnSoundRow kFiles[] = {
    {"weapons/ax1.wav", "axe_swing"},
    {"player/axhit1.wav", "axe_hit_body"},
    {"player/axhit2.wav", "axe_hit_wall"},
    {"weapons/guncock.wav", "shotgun_fire"},
    {"weapons/shotgn2.wav", "double_shotgun_fire"},
    {"weapons/rocket1i.wav", "nailgun_fire"},
    {"weapons/spike2.wav", "heavy_nailgun_fire"},
    {"weapons/grenade.wav", "grenade_launch"},
    {"weapons/bounce.wav", "bomb_bounce_1"},
    {"weapons/sgun1.wav", "rocket_launch"},
    {"weapons/r_exp3.wav", "blast"},
    {"weapons/lstart.wav", "lightning_start"},
    {"weapons/lhit.wav", "lightning_run"},
    {"weapons/tink1.wav", "nail_hit"},
    {"weapons/ric1.wav", "ricochet_1"},
    {"weapons/ric2.wav", "ricochet_2"},
    {"weapons/ric3.wav", "ricochet_3"},
    {"weapons/pkup.wav", "weapon_taken"},
    {"weapons/lock4.wav", "ammo_taken"},
    {"weapons/grapple/grfire.wav", "grapple_thrown"},
    {"weapons/grapple/grhit.wav", "grapple_bites"},
    {"weapons/grapple/grpull.wav", "grapple_draws"},
    {"weapons/grapple/grhang.wav", "grapple_hangs"},
    {"weapons/grapple/grreset.wav", "grapple_home"},
    {"weapons/blastf1a.wav", "pistol_fire"},
    {"weapons/shotgf1b.wav", "shotgun_fire"},
    {"weapons/sshotf1b.wav", "double_shotgun_fire"},
    {"weapons/machgf1b.wav", "machine_gun_fire"},
    {"weapons/machgf2b.wav", "machine_gun_fire_2"},
    {"weapons/machgf3b.wav", "machine_gun_fire_3"},
    {"weapons/machgf4b.wav", "machine_gun_fire_4"},
    {"weapons/machgf5b.wav", "machine_gun_fire_5"},
    {"weapons/chngnu1a.wav", "minigun_wind_up"},
    {"weapons/chngnl1a.wav", "minigun_spin"},
    {"weapons/chngnd1a.wav", "minigun_wind_down"},
    {"weapons/grenlf1a.wav", "grenade_launch"},
    {"weapons/grenlb1b.wav", "bomb_bounce_1"},
    {"weapons/grenlx1a.wav", "blast"},
    {"weapons/hgrena1b.wav", "grenade_pin"},
    {"weapons/hgrenc1b.wav", "grenade_fuse"},
    {"weapons/hgrent1a.wav", "grenade_throw"},
    {"weapons/hgrenb1a.wav", "bomb_bounce_1"},
    {"weapons/hgrenb2a.wav", "bomb_bounce_2"},
    {"weapons/rocklf1a.wav", "rocket_launch"},
    {"weapons/rockfly.wav", "rocket_fly"},
    {"weapons/rocklx1a.wav", "blast"},
    {"weapons/hyprbf1a.wav", "plasma_fire"},
    {"weapons/hyprbl1a.wav", "plasma_idle"},
    {"weapons/hyprbd1a.wav", "plasma_wind_down"},
    {"weapons/railgf1a.wav", "rail_fire"},
    {"weapons/rg_hum.wav", "rail_hum"},
    {"weapons/railgr1b.wav", "rail_load"},
    {"weapons/bfg__f1y.wav", "room_charge"},
    {"weapons/bfg__l1a.wav", "room_fly"},
    {"weapons/bfg__x1b.wav", "room_burst"},
    {"weapons/bfg_hum.wav", "room_idle"},
    {"misc/lasfly.wav", "plasma_fly"},
    {"weapons/noammo.wav", "no_ammo"},
    {"weapons/change.wav", "weapon_change"},
    {"world/ric1.wav", "ricochet_1"},
    {"world/ric2.wav", "ricochet_2"},
    {"world/ric3.wav", "ricochet_3"},
    {"misc/w_pkup.wav", "weapon_taken"},
    {"misc/am_pkup.wav", "ammo_taken"},
    {"items/r_item1.wav", "health_small_taken"},
    {"items/health1.wav", "health_taken"},
    {"items/r_item2.wav", "health_mega_taken"},
    {"items/armor1.wav", "armour_taken"},
    {"items/s_health.wav", "health_small_taken"},
    {"items/n_health.wav", "health_taken"},
    {"items/l_health.wav", "health_large_taken"},
    {"items/m_health.wav", "health_mega_taken"},
    // The same two names, the other way round: Quake II's shard is the second, Quake III Arena's
    // the first.
    {"misc/ar1_pkup.wav", "armour_shard_taken", "q3"},
    {"misc/ar2_pkup.wav", "armour_taken", "q3"},
    {"misc/ar1_pkup.wav", "armour_taken"},
    {"misc/ar2_pkup.wav", "armour_shard_taken"},
    {"misc/ar3_pkup.wav", "guard_taken"},
    {"misc/power1.wav", "guard_lit"},
    {"misc/power2.wav", "guard_out"},
    // The powers. Quake's and Quake II's ward is by the name Quake III Arena gives its suit.
    {"items/damage.wav", "damage_taken"},
    {"items/quaddamage.wav", "damage_taken"},
    {"items/damage2.wav", "damage_ending"},
    {"items/damage3.wav", "damage_blow"},
    {"items/protect.wav", "suit_taken", "q3"},
    {"items/protect.wav", "ward_taken"},
    {"items/protect2.wav", "ward_ending"},
    {"items/protect3.wav", "ward_turned"},
    {"items/protect4.wav", "ward_turned"},
    {"items/inv1.wav", "veil_taken"},
    {"items/invisibility.wav", "veil_taken"},
    {"items/inv2.wav", "veil_ending"},
    {"items/inv3.wav", "veil_breath"},
    {"items/suit.wav", "suit_taken"},
    {"items/suit2.wav", "suit_ending"},
    {"items/airout.wav", "suit_ending"},
    {"items/haste.wav", "haste_taken"},
    {"items/regeneration.wav", "regen_taken"},
    {"items/regen.wav", "regen_drop"},
    {"items/flight.wav", "flight_run"},
    {"items/holdable.wav", "carry_taken"},
    {"items/use_medkit.wav", "case_used"},
    {"items/wearoff.wav", "power_gone"},
    {"weapons/melee/fstatck.wav", "saw_bite"},
    {"weapons/melee/fstrun.wav", "saw_run"},
    {"weapons/melee/fsthum.wav", "lightning_idle"},
    {"weapons/machinegun/machgf1b.wav", "machine_gun_fire"},
    {"weapons/machinegun/machgf2b.wav", "machine_gun_fire_2"},
    {"weapons/machinegun/machgf3b.wav", "machine_gun_fire_3"},
    {"weapons/machinegun/machgf4b.wav", "machine_gun_fire_4"},
    {"weapons/machinegun/ric1.wav", "ricochet_1"},
    {"weapons/machinegun/ric2.wav", "ricochet_2"},
    {"weapons/machinegun/ric3.wav", "ricochet_3"},
    {"weapons/shotgun/sshotf1b.wav", "double_shotgun_fire"},
    {"weapons/grenade/grenlf1a.wav", "grenade_launch"},
    {"weapons/grenade/hgrenb1a.wav", "bomb_bounce_1"},
    {"weapons/grenade/hgrenb2a.wav", "bomb_bounce_2"},
    {"weapons/rocket/rocklf1a.wav", "rocket_launch"},
    {"weapons/rocket/rockfly.wav", "rocket_fly"},
    {"weapons/rocket/rocklx1a.wav", "blast"},
    {"weapons/lightning/lg_fire.wav", "lightning_start"},
    {"weapons/lightning/lg_hum.wav", "lightning_run"},
    {"weapons/lightning/lg_hit.wav", "lightning_hit_1"},
    {"weapons/lightning/lg_hit2.wav", "lightning_hit_2"},
    {"weapons/lightning/lg_hit3.wav", "lightning_hit_3"},
    {"weapons/plasma/hyprbf1a.wav", "plasma_fire"},
    {"weapons/plasma/lasfly.wav", "plasma_fly"},
    {"weapons/plasma/plasmx1a.wav", "plasma_hit"},
    {"weapons/railgun/railgf1a.wav", "rail_fire"},
    {"weapons/railgun/rg_hum.wav", "rail_hum"},
    {"weapons/bfg/bfg_fire.wav", "room_fire"},
    {"weapons/bfg/bfg_hum.wav", "room_idle"},
    // THE MISSION PACKS. Quake's: Scourge of Armagon's first, then Dissolution of Eternity's. A
    // weapon's second kind of shot is told by its shot, so it sounds as what ours is there.
    {"hipweap/laserg.wav", "ricochet_fire"},
    {"hipweap/laserric.wav", "ricochet_skip"},
    {"hipweap/proxbomb.wav", "mine_launch"},
    {"hipweap/proxwarn.wav", "mine_warn"},
    {"hipweap/mjolhit.wav", "lightning_start"},
    {"hipweap/mjolslap.wav", "lightning_hit_1"},
    {"hipweap/mjoltink.wav", "axe_hit_wall"},
    {"hipitems/empathy.wav", "thorns_taken"},
    {"hipitems/empathy2.wav", "thorns_blow"},
    {"hipitems/horn.wav", "horn_call"},
    {"misc/weton.wav", "suit_taken"},
    {"misc/wetsuit.wav", "suit_ending"},
    {"lavagun/snail.wav", "heavy_nailgun_fire"},
    {"plasma/fire.wav", "pulse_fire"},
    {"plasma/flight.wav", "pulse_fly"},
    {"plasma/explode.wav", "pulse_burst"},
    {"belt/pickup.wav", "flight_taken"},
    {"belt/use.wav", "flight_run"},
    {"belt/fadeout.wav", "power_gone"},
    {"shield/pickup.wav", "guard_taken"},
    {"shield/hit.wav", "ward_turned"},
    {"shield/fadeout.wav", "guard_out"},
    {"sphere/sphere.wav", "hive_idle"},
    // Quake II's: The Reckoning's, then Ground Zero's.
    {"weapons/rippfire.wav", "ricochet_fire"},
    {"weapons/plasshot.wav", "pulse_fire"},
    {"weapons/plasexpl.wav", "pulse_burst"},
    {"weapons/phaloop.wav", "pulse_idle"},
    {"weapons/trapcock.wav", "charge_wind"},
    {"weapons/trapdown.wav", "charge_down"},
    {"weapons/traploop.wav", "charge_run"},
    {"weapons/trapsuck.wav", "charge_haul"},
    {"items/quadfire1.wav", "double_taken"},
    {"items/quadfire2.wav", "double_ending"},
    {"items/quadfire3.wav", "double_blow"},
    {"weapons/nail1.wav", "nailgun_fire"},
    {"weapons/shotg2.wav", "shotgun_fire"},
    {"weapons/disint2.wav", "pulse_fire"},
    {"weapons/disrupt.wav", "pulse_fly"},
    {"weapons/disrupthit.wav", "pulse_burst"},
    {"weapons/proxopen.wav", "mine_open"},
    {"weapons/proxwarn.wav", "mine_warn"},
    {"weapons/teslaopen.wav", "mine_open"},
    {"weapons/tesla.wav", "lightning_hit_2"},
    {"weapons/sawidle.wav", "saw_run"},
    {"weapons/sawhit.wav", "saw_bite"},
    {"weapons/nukewarn2.wav", "keg_fuse"},
    {"misc/ddamage1.wav", "double_taken"},
    {"misc/ddamage2.wav", "double_ending"},
    {"misc/ddamage3.wav", "double_blow"},
    {"misc/ir_start.wav", "sight_taken"},
    {"spheres/d_idle.wav", "horn_idle"},
    {"spheres/h_idle.wav", "hawk_idle"},
    {"spheres/h_lurk.wav", "hawk_idle"},
    {"spheres/h_active.wav", "hawk_hunts"},
    {"spheres/v_idle.wav", "hive_idle"},
    // Team Arena's.
    {"items/kamikazerespawn.wav", "keg_taken"},
    {"items/scout.wav", "scout_taken"},
    {"items/guard.wav", "trait_guard_taken"},
    {"items/doubler.wav", "double_taken"},
    {"items/ammoregen.wav", "feed_taken"},
    {"weapons/nailgun/wnalfire.wav", "heavy_nailgun_fire"},
    {"weapons/nailgun/wnalimpd.wav", "nail_hit"},
    {"weapons/nailgun/wnalimpm.wav", "nail_hit"},
    {"weapons/proxmine/wstbfire.wav", "mine_launch"},
    {"weapons/proxmine/wstbimpd.wav", "mine_stick"},
    {"weapons/proxmine/wstbimpm.wav", "mine_stick"},
    {"weapons/proxmine/wstbimpl.wav", "mine_stick_body"},
    {"weapons/proxmine/wstbactv.wav", "mine_warn"},
    {"weapons/proxmine/wstbtick.wav", "mine_tick"},
    {"weapons/proxmine/wstbexpl.wav", "blast"},
    {"weapons/vulcan/vulcanf1b.wav", "machine_gun_fire"},
    {"weapons/vulcan/vulcanf2b.wav", "machine_gun_fire_2"},
    {"weapons/vulcan/vulcanf3b.wav", "machine_gun_fire_3"},
    {"weapons/vulcan/vulcanf4b.wav", "machine_gun_fire_4"},
    {"weapons/vulcan/wvulfire.wav", "minigun_spin"},
    {"weapons/vulcan/wvulwind.wav", "minigun_wind_down"},
    // Return to Castle Wolfenstein's (its rockets, its bounces and what is taken up are above).
    {"weapons/colt/coltf1.wav", "heavy_pistol_fire"},
    {"weapons/colt/colt_reload.wav", "reload_magazine"},
    {"weapons/colt/colt_reload2.wav", "reload_magazine"},
    {"weapons/luger/lugerf1.wav", "pistol_fire"},
    {"weapons/luger/luger_reload.wav", "reload_magazine"},
    {"weapons/luger/silencerf1.wav", "silent_gun_fire"},
    {"weapons/luger/silencerattatch.wav", "tube_turned"},
    {"weapons/luger/silencerremove.wav", "tube_turned"},
    {"weapons/mp40/mp40f1.wav", "machine_gun_fire"},
    {"weapons/mp40/mp40e1.wav", "far_shot"},
    {"weapons/mp40/mp40_reload.wav", "reload_magazine"},
    {"weapons/thompson/thompson.wav", "submachine_gun_fire"},
    {"weapons/thompson/thompson_reload.wav", "reload_magazine"},
    {"weapons/sten/stenf1.wav", "silent_gun_fire"},
    {"weapons/sten/sten_reload.wav", "reload_magazine"},
    {"weapons/sten/sten_overheat.wav", "overheat"},
    {"weapons/fg42/fg42f1.wav", "automatic_rifle_fire"},
    {"weapons/fg42/fg42e1.wav", "far_shot"},
    {"weapons/fg42/fg42_reload.wav", "reload_magazine"},
    {"weapons/mauser/mauserf1.wav", "scoped_rifle_fire"},
    {"weapons/mauser/mauserf1_last.wav", "scoped_rifle_fire"},
    {"weapons/mauser/sniperf1.wav", "scoped_rifle_fire"},
    {"weapons/mauser/mausere1.wav", "far_shot"},
    {"weapons/mauser/mauser_reload.wav", "reload_clip"},
    {"weapons/mauser/sniper_reload.wav", "reload_clip"},
    {"weapons/garand/garandf1.wav", "night_rifle_fire"},
    {"weapons/garand/snooperf1.wav", "night_rifle_fire"},
    {"weapons/garand/garand_reload.wav", "reload_clip"},
    {"weapons/garand/snooper_reload.wav", "reload_magazine"},
    {"weapons/flamethrower/fl_start.wav", "flame_start"},
    {"weapons/flamethrower/fl_fire.wav", "flame_run"},
    {"weapons/flamethrower/fl_stream.wav", "flame_run"},
    {"weapons/flamethrower/fl_blow.wav", "flame_idle"},
    {"weapons/venom/venomf1.wav", "machine_gun_fire"},
    {"weapons/venom/venomsu1.wav", "minigun_wind_up"},
    {"weapons/venom/venomsd1.wav", "minigun_wind_down"},
    {"weapons/venom/venom_reload.wav", "reload_magazine"},
    {"weapons/venom/venom_overheat.wav", "overheat"},
    {"weapons/tesla/zap2.wav", "lightning_hit_1"},
    {"weapons/tesla/zap3.wav", "lightning_hit_3"},
    {"weapons/dynamite/dynamite_bounce.wav", "charge_down"},
    {"weapons/dynamite/dynamite_exp.wav", "blast"},
    {"weapons/grenade/hg_dirt1a.wav", "bomb_bounce_1"},
    {"weapons/grenade/hg_dirt2a.wav", "bomb_bounce_2"},
    {"weapons/grenade/hg_metal1a.wav", "bomb_bounce_1"},
    {"weapons/grenade/hg_metal2a.wav", "bomb_bounce_2"},
    {"weapons/grenade/hg_wood1a.wav", "bomb_bounce_1"},
    {"weapons/grenade/hg_wood2a.wav", "bomb_bounce_2"},
    {"weapons/knife/knife_slash1.wav", "axe_swing"},
    {"weapons/knife/knife_slash2.wav", "axe_swing"},
    {"weapons/knife/knife_hit1.wav", "axe_hit_body"},
    {"weapons/knife/knife_hit2.wav", "axe_hit_body"},
    {"weapons/knife/knife_hit3.wav", "axe_hit_body"},
    {"weapons/knife/knife_hit4.wav", "axe_hit_body"},
    {"weapons/knife/knife_hitwall1.wav", "axe_hit_wall"},
};

constexpr float kLapSeconds = 0.09f;  // a loop's end laid over its beginning

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool same(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
                                            [](char x, char y) { return lower(x) == lower(y); });
}

// `samples` at a loudest 10 ms of `level_db`, what would pass full scale bent under it.
void set_level(std::vector<float>& samples, float level_db) {
  constexpr size_t kWindow = audio::kRate / 100;
  double loudest = 0;
  for (size_t at = 0; at < samples.size(); at += kWindow) {
    double sum = 0;
    const size_t end = std::min(samples.size(), at + kWindow);
    for (size_t i = at; i < end; i++) sum += double(samples[i]) * double(samples[i]);
    loudest = std::max(loudest, std::sqrt(sum / double(end - at)));
  }
  if (loudest <= 0) return;
  const double gain = core::libm::pow(10, level_db / 20.0) / loudest;
  constexpr double kKnee = 0.7;  // straight below it
  for (float& s : samples) {
    double v = double(s) * gain;
    const double over = std::abs(v) - kKnee;
    if (over > 0)
      v = (v > 0 ? 1 : -1) * (kKnee + (1 - kKnee) * core::libm::tanh(over / (1 - kKnee)));
    s = static_cast<float>(v);
  }
}

}  // namespace

std::span<const OwnSoundRow> own_sound_rows() { return kFiles; }

const OwnSound* find_own_sound(std::string_view name) {
  for (const OwnSound& s : own_sounds())
    if (s.name == name) return &s;
  return nullptr;
}

const OwnSound* own_sound_of(std::string_view file, std::string_view game) {
  constexpr std::string_view kFolder = "sound/";
  if (file.size() > kFolder.size() && same(file.substr(0, kFolder.size()), kFolder))
    file.remove_prefix(kFolder.size());
  for (const OwnSoundRow& r : kFiles)
    if (same(r.file, file) && (r.game.empty() || r.game == game)) return find_own_sound(r.sound);
  return nullptr;
}

audio::Pcm own_sound(const OwnSound& s) {
  audio::Pcm out;
  out.rate = audio::kRate;
  const auto length = static_cast<size_t>(s.seconds * audio::kRate);
  const size_t lap = s.loops ? static_cast<size_t>(kLapSeconds * audio::kRate) : 0;
  const audio::SoundDef def{s.name, s.what, s.voices};
  audio::Synth synth;
  audio::play_def(synth, def, {.pitch = s.pitch});
  std::vector<float> stereo((length + lap) * 2);
  synth.render(stereo.data(), static_cast<int>(length + lap));
  std::vector<float> mono(length + lap);
  for (size_t i = 0; i < mono.size(); i++) mono[i] = 0.5f * (stereo[i * 2] + stereo[i * 2 + 1]);
  if (s.loops) {
    // What comes after the end is laid over the beginning as the end fades out of it, by shares
    // whose squares sum to one: two stretches of a noise keep their level so.
    for (size_t i = 0; i < lap; i++) {
      const float t = (float(i) + 0.5f) / float(lap);
      mono[i] = mono[i] * std::sqrt(t) + mono[length + i] * std::sqrt(1 - t);
    }
    out.loop_start = 0;
    out.loop_end = static_cast<int64_t>(length);
  } else {
    const size_t fade = std::min(length, size_t(audio::kRate / 100));  // it ends in silence
    for (size_t i = 0; i < fade; i++) mono[length - 1 - i] *= float(i) / float(fade);
  }
  mono.resize(length);
  set_level(mono, s.level_db);
  out.samples = std::move(mono);
  return out;
}

}  // namespace ge::classic
