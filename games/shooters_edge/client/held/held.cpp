// The weapon in the player's hand, frame by frame (held.hpp).
//
// ge:summary The weapon in hand from the listen server: which one, a shot, the look, the stride
// ge:keywords held-weapon step_held attack_finished own_pack_place
// ge:skill shooter render
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/client/held/held.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "bsp/map.hpp"
#include "core/output.hpp"
#include "shooters_edge/classic/weapon_predict.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

void hold_hook(HeldState& s, bool shot, double t, view::HandInput& in) {
  const view::Weapon game = in.weapon;
  const auto grapple = static_cast<view::Weapon>(s.hook.place);
  if (s.hook.place < 0) return;
  if (shot && in.weapon != grapple) s.hook.gun = true;
  if (s.show < 0 && shows_hook(s.hook, t)) in.weapon = grapple;
  in.hook_out = s.hook.out && in.weapon == grapple;
  in.hook_runs = s.hook.runs;
  if (in.weapon == grapple && game != grapple) in.fired = false;
}

namespace {

constexpr double kDegRad = 0.017453292519943295;

}  // namespace

// The frame to draw of a whole view model (one resting past frame 0, its raise first) sent
// `frame`: its own frame from Quake II's hand, or Quake's frames as its rest and fire run
// (arms_kick.hpp's `WholeFrames`). Any other model's frame as sent.
int whole_drawn(const ge::viewmodel::HeldModel& m, WholeFrames& w, int frame, double t) {
  if (m.rest <= 0) return frame;
  read_whole_frames(w, frame, t);
  const int clip = ge::viewmodel::find_held_clip(m, "fire");
  if (clip < 0) return w.quake ? m.rest : frame;
  const ge::viewmodel::HeldClip& c = m.clips[static_cast<size_t>(clip)];
  return whole_frame(w, m.rest, c.first, c.first + c.count - 1, frame);
}

int start_drawn(const ge::viewmodel::HeldModel& m, StartHand& s, int weapon, int frame) {
  if (m.rest <= 0 || s.up) return frame;
  if (s.weapon < 0) s.weapon = weapon;
  const int clip = ge::viewmodel::find_held_clip(m, "fire");
  const int raised = clip >= 0 ? m.clips[static_cast<size_t>(clip)].first : m.rest;
  s.up = weapon != s.weapon || frame >= raised;
  return s.up ? frame : m.rest;
}

// The developer's look (`gun_next`, `gun_prev`): the frame asked shown still, held to the model's.
void gun_look(const view::ViewSettings& s, std::span<const ge::viewmodel::HeldModel> models,
              view::HandFrame& f) {
  const auto w = static_cast<size_t>(f.weapon);
  if (s.gun_frame <= 0 || w >= models.size() || models[w].frames.empty()) return;
  f.frame_a = f.frame_b = std::min(s.gun_frame, static_cast<int>(models[w].frames.size()) - 1);
  f.frame_t = 0;
}

void sway_between(SwayTrack& s, ge::shooter::Vec3f& gun_angles, ge::shooter::Vec3f& gun_offset,
                  double t, bool round) {
  namespace sh = ge::shooter;
  const auto same = [](const sh::Vec3f& a, const sh::Vec3f& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
  };
  const auto shown = [&s, t](const sh::Vec3f& a, const sh::Vec3f& b) {
    const auto g = static_cast<float>(std::clamp((t - s.at) / kFrameSpan, 0.0, 1.0));
    return sh::Vec3f{a.x + (b.x - a.x) * g, a.y + (b.y - a.y) * g, a.z + (b.z - a.z) * g};
  };
  if (s.at < 0 || t < s.at) {  // the first, or the clock turned back (a recording sought)
    s.from_angles = s.to_angles = gun_angles;
    s.from_offset = s.to_offset = gun_offset;
    s.at = t;
  } else if (!same(gun_angles, s.to_angles) || !same(gun_offset, s.to_offset)) {
    s.from_angles = shown(s.from_angles, s.to_angles);
    s.from_offset = shown(s.from_offset, s.to_offset);
    s.to_angles = gun_angles;
    s.to_offset = gun_offset;
    s.at = t;
  }
  gun_angles = shown(s.from_angles, s.to_angles);
  gun_offset = shown(s.from_offset, s.to_offset);
  const float line[6] = {gun_angles.x, gun_angles.y, gun_angles.z,
                         gun_offset.x, gun_offset.y, gun_offset.z};
  const double dt = t - s.eased_at;
  if (!round || s.eased_at < 0 || dt < 0 || dt > 2 * kFrameSpan) {  // off, the first, or a cut
    for (int k = 0; k < 6; ++k) s.eased[k] = line[k], s.speed[k] = 0;
  } else {
    // A critically damped follow of the line, stepped exactly for a target held over `dt`.
    const auto decay = static_cast<float>(std::exp(-kSwayFollow * dt));
    const auto w = static_cast<float>(kSwayFollow), h = static_cast<float>(dt);
    for (int k = 0; k < 6; ++k) {
      const float d = s.eased[k] - line[k];
      const float push = (s.speed[k] + w * d) * h;
      s.eased[k] = line[k] + (d + push) * decay;
      s.speed[k] = (s.speed[k] - w * push) * decay;
    }
  }
  s.eased_at = t;
  if (!round) return;
  gun_angles = {s.eased[0], s.eased[1], s.eased[2]};
  gun_offset = {s.eased[3], s.eased[4], s.eased[5]};
}

namespace {

// v_stride_gun: the stride's sway on the weapon in place of the hand's own.
void stride_sway(const StrideSettings& st, const ge::classic::StrideClock& clock,
                 ge::shooter::Vec3f velocity, bool dead, double t, double motion,
                 view::HandInput& in) {
  if (!st.gun) return;
  const std::array<float, 3> a = stride_gun_angles(st, clock, velocity, dead, t, motion);
  in.game_sway = true;
  in.place.game_turn[0] = -a[1] * kDegRad;  // its yaw is to the left, ours to the right
  in.place.game_turn[1] = -a[0] * kDegRad;  // its pitch is down, ours up
  in.place.game_turn[2] = a[2] * kDegRad;
}

}  // namespace

void q2_gun_sway(ge::shooter::Vec3f gun_angles, ge::shooter::Vec3f gun_offset,
                 ge::shooter::Vec3f view_angles, view::HandInput& in) {
  in.game_sway = true;
  in.place.game_turn[0] = -gun_angles.y * kDegRad;  // its yaw is to the left, ours to the right
  in.place.game_turn[1] = -gun_angles.x * kDegRad;  // its pitch is down, ours up
  in.place.game_turn[2] = gun_angles.z * kDegRad;
  const ge::shooter::ViewAxes ax = ge::shooter::angle_vectors(view_angles);
  in.place.game_shift_m[0] = ge::shooter::dot(gun_offset, ax.right) * ge::bsp::kUnitM;
  in.place.game_shift_m[1] = ge::shooter::dot(gun_offset, ax.up) * ge::bsp::kUnitM;
  in.place.game_shift_m[2] = ge::shooter::dot(gun_offset, ax.forward) * ge::bsp::kUnitM;
}

bool load_held_set(const GameAdapter& game, const SearchPath& files,
                   std::span<const std::string> dirs, std::vector<ge::viewmodel::HeldModel>& out) {
  namespace out_ = ge::core::output;
  std::string why;
  out.clear();
  if (!files.folder.empty()) {
    if (game.held_weapons(game, files, out, why)) {
      out_::status("shooters_edge: the held weapons are the game's own, from its files");
      return true;
    }
    // A game that lists none draws its own another way (a third-family game's): nothing is missing.
    if (why.empty() && game.game->held_weapons.empty()) return false;
    out_::status("shooters_edge: no weapon is drawn: " +
                 (why.empty() ? std::string("the game's files hold no held weapons") : why) +
                 "; next: add the game's own packs to " + files.folder +
                 " (a classic game draws only its own weapons)");
    return false;
  }
  for (const std::string& dir : dirs)
    if (view::load_weapon_models(dir, out, &why)) return false;
  out_::status("shooters_edge: no weapon is drawn: " + why +
               "; next: pass -models <the tree's games/shooters_edge/content/models/view>");
  return false;
}

namespace {

// Quake II's weapons fired whole by our rules (classic remix's `cr_items q2`): the rules step
// Quake II's hand and keep its frame in `weaponframe`, so the view model (every frame kept,
// qw_adapter.cpp) is drawn on that frame; the frames carry the firing; the view's kick is
// Quake II's, read off the same frames (arms_kick.hpp, client/view/present.cpp).
view::HandFrame step_q2_arms_held(const Listen& l, const PlayerState& p, const ViewState& v,
                                  HeldState& s, const view::ViewSettings& settings,
                                  std::span<const ge::viewmodel::HeldModel> models, double t,
                                  double dt) {
  const int w = static_cast<int>(status_of(l, t).weapon);
  const int frame = static_cast<int>(field_named(l, p.entity, "weaponframe"));
  view::HandInput in;
  in.weapon = static_cast<view::Weapon>(settings.gun_model >= 0 ? settings.gun_model : w);
  in.q2 = true;
  in.dead = p.dead;
  in.air = v.breathing.air;  // the breath held under water, as the head's
  in.place.look_yaw = v.pose.yaw;
  in.place.look_pitch = v.pose.pitch;
  const double vx = p.velocity.x, vy = p.velocity.y;
  in.place.ground_speed = std::sqrt(vx * vx + vy * vy) * ge::bsp::kUnitM;
  in.place.grounded = p.on_ground;
  if (p.on_ground && in.place.ground_speed > kWalking) s.stride_s += dt;
  in.place.stride_s = s.stride_s;
  in.place.bob_m = v.eyes.bob;
  // A shot each time the hand passes a frame that fires (the rules step past the shot's frame at
  // once, so a held trigger's next shot shows only as the frames going back into the fire run):
  // the flash, the hand's kick, its fire and its spent case come with every one.
#if SE_BUILT_Q2
  if (const profiles::HeldFrames* hf =
          profiles::held_frames(string_field_named(l, p.entity, "weaponmodel"));
      hf != nullptr && !p.dead && s.q2_weapon == w && s.q2_frame >= 0) {
    const ge::classic::Q2Arm& arm = ge::classic::q2_arm(hf->arm);
    in.fired = ge::classic::q2_frame_fired(arm.frames, arm.held, s.q2_frame, frame);
  }
#endif
  s.q2_frame = frame;
  s.q2_weapon = w;
  if (in.fired) ++s.shots;
  hold_hook(s, in.fired, t, in);
  view::HandFrame f = view::step_hand(s.hand, in, settings, models, v.pose, dt, v.motion);
  const auto held = static_cast<size_t>(f.weapon);
  if (held < models.size() && static_cast<int>(held) == w) {
    const int count = static_cast<int>(models[held].frames.size());
    // The rules step Quake II's own hand, so its frames are drawn as sent: never read as Quake's
    // (the guess took a fresh map's frame 0, held while the player spawns, for Quake's rest and
    // drew the raise that follows as the fire run).
    const int drawn = settings.classic ? frame : start_drawn(models[held], s.start, w, frame);
    const int wf = drawn >= 0 && drawn < count ? drawn : 0;
    if (s.recorded_weapon != w) s.recorded = FrameTrack{};
    int from = -1;
    float g = 1;
    track_frame(s.recorded, wf, t, from, g, kFrameSpan);
    f.frame_b = wf;
    f.frame_a = settings.lerp && from >= 0 ? from : wf;
    f.frame_t = settings.lerp && from >= 0 ? g : 0;
    view::aim_hand(s.hand, settings, models, v.pose, f);  // the muzzle on these frames
  }
  s.recorded_weapon = w;
  gun_look(settings, models, f);
  return f;
}

// The recording's or the joined server's player fired `game` since the last step.
bool demo_shot(const DemoState& s, const HeldState& h, int game, int now_frame) {
  if (h.own_shots >= 0 && s.own_shots > h.own_shots) return true;
  const auto slot = static_cast<size_t>(s.player);
  if (third_generation(s.format))
    return s.player >= 0 && slot < s.fired.size() && h.shot_at >= 0 && s.fired[slot] > h.shot_at;
  if (now_frame == h.last_frame || h.last_frame < 0) return false;
  return s.module != nullptr && s.module->demo_fires != nullptr
             ? s.module->demo_fires(game, h.last_frame, now_frame)
             : now_frame != 0;
}

view::HandFrame listen_hand(const Listen& l, const PlayerState& p, const ViewState& v, HeldState& s,
                            const view::ViewSettings& settings,
                            std::span<const ge::viewmodel::HeldModel> models, double t, double dt) {
  view::HandInput in;
  // Rules that keep the hand themselves (a game module's: its weapon and the frame it is on).
  for (const ClientModule* m : client_modules())
    if (view::HandFrame f; m->held != nullptr && m->held(l, p, v, s, settings, models, t, dt, f))
      return f;
  // A single-player program's player: the weapon is gone at once when he dies, and is not drawn
  // over the intermission's camera, whichever game's weapon he holds.
  const bool hidden = l.campaign_host != nullptr && (p.dead || l.campaign.end != LevelEnd::none);
  if (listen_q2_arms(l)) {
    view::HandFrame f = step_q2_arms_held(l, p, v, s, settings, models, t, dt);
    if (hidden) f.drawn = false;
    return f;
  }
  auto game = static_cast<view::Weapon>(status_of(l, t).weapon);
  if (const int pack = pack_held_weapon(string_field_named(l, p.entity, "weaponmodel"),
                                        models.size(), s.hand.is_ours(game));
      pack >= 0)
    game = static_cast<view::Weapon>(pack);
  in.weapon = s.show >= 0 ? static_cast<view::Weapon>(s.show) : game;
  in.dead = p.dead;          // the weapon sinks out of view (view/hand.hpp)
  in.air = v.breathing.air;  // the breath held under water, as the head's
  const float attack = field_named(l, p.entity, "attack_finished");
  const double now = l.server ? l.server->sv.time : 0;
  hold_hook(s, attack > s.attack_finished && static_cast<double>(attack) > now + 1e-3, t, in);
  in.fired = !p.dead && in.weapon == game && attack > s.attack_finished &&
             static_cast<double>(attack) > now + 1e-3;
  s.attack_finished = attack;
  if (in.fired) {
    ++s.shots;
    // The mod's own weapon frame as the shot starts it: which of the axe's swings it chose.
    in.fire_frame = static_cast<int>(field_named(l, p.entity, "weaponframe"));
  }
  in.place.look_yaw = v.pose.yaw;
  in.place.look_pitch = v.pose.pitch;
  const double vx = p.velocity.x, vy = p.velocity.y;
  in.place.ground_speed = std::sqrt(vx * vx + vy * vy) * ge::bsp::kUnitM;
  in.place.grounded = p.on_ground;
  if (p.on_ground && in.place.ground_speed > kWalking) s.stride_s += dt;
  in.place.stride_s = s.stride_s;
  in.place.bob_m = v.eyes.bob;  // the stride's bob, the weapon pushed forward by its share
  in.quake = true;              // Quake's own view (view/hand.hpp's classic motion)
  stride_sway(v.stride, v.stride_clock, p.velocity, p.dead, t, v.motion, in);
  view::HandFrame f = view::step_hand(s.hand, in, settings, models, v.pose, dt, v.motion);
  if (hidden) f.drawn = false;
  return f;
}

}  // namespace

view::HandFrame step_held(const Listen& l, const ViewState& v, HeldState& s,
                          const view::ViewSettings& settings,
                          std::span<const ge::viewmodel::HeldModel> models, double t, double dt) {
  const PlayerState p = player_state(l);
  view::HandFrame f = listen_hand(l, p, v, s, settings, models, t, dt);
  // Only a Quake game's player has the power: its status holds the seconds left of it.
  const double left = status_of(l, t).power_s[static_cast<size_t>(hud::Power::cloak)];
  cloak_hand(s.cloak, {.on = left > 0 && !p.dead, .left_s = left}, p.entity, true, settings, t, dt,
             f);
  return f;
}

int own_pack_place(size_t pack, size_t held) {
  constexpr size_t kEight = static_cast<size_t>(view::kWeapons);
  if (pack >= std::size(view::kPackKinds)) return -1;
  // One past the eight alone is our grapple (own_held.hpp): the packs' come all three.
  if (pack < kOwnPackGuns && held >= kEight + kOwnPackGuns) return static_cast<int>(kEight + pack);
  return static_cast<int>(view::kPackKinds[pack]);
}

int pack_held_weapon(std::string_view model, size_t held, bool ours) {
  const auto& packs = profiles::q1_game().pack_held_weapons;
  // Not a Quake set with the packs'.
  if (!ours && held != size_t{view::kWeapons} + packs.size()) return -1;
  for (size_t k = 0; k < packs.size(); ++k)
    if (packs[k] == model)
      return ours ? own_pack_place(k, held) : view::kWeapons + static_cast<int>(k);
  return -1;
}

view::HandFrame step_demo_held(const DemoState& s, HeldState& h, const view::ViewSettings& settings,
                               std::span<const ge::viewmodel::HeldModel> models,
                               const ge::render::FrameView& frame, double t, double dt,
                               const DemoEyes* walk) {
  ge::camera::Pose pose;
  pose.eye = {frame.eye[0], frame.eye[1], frame.eye[2]};
  pose.yaw = frame.heading;
  pose.pitch = frame.pitch;
  pose.fov_y = frame.fov_y;
  pose.near_m = frame.near_m;
  view::HandInput in;
  const auto slot = static_cast<size_t>(s.player);
  const int now_frame = s.format == DemoFormat::single             ? s.weapon_frame
                        : s.player >= 0 && slot < s.players.size() ? s.players[slot].weapon_frame
                                                                   : 0;
  auto game = static_cast<view::Weapon>(demo_status(s, t).weapon);
  if (s.module != nullptr && s.module->demo_weapon != nullptr)
    game = static_cast<view::Weapon>(s.module->demo_weapon(s));
  if (const int gun = s.stats[kStatWeapon];
      s.format != DemoFormat::q2 && gun > 0 && static_cast<size_t>(gun) < s.models.size())
    if (const int pack = pack_held_weapon(s.models[static_cast<size_t>(gun)], models.size(),
                                          h.hand.is_ours(game));
        pack >= 0)
      game = static_cast<view::Weapon>(pack);
  // r_viewmodel_lastfired, played back: the weapon that last fired stays drawn while the player
  // flicks through others, until another one fires (or the watched player changes).
  if (!settings.last_fired || !h.recording || s.stats[kStatWeapon] == 0 ||
      h.last_fired_player != s.player)
    h.last_fired = -1;
  if (settings.last_fired && h.recording && s.stats[kStatWeapon] != 0) {
    if (now_frame != 0) {
      h.last_fired = static_cast<int>(game);
      h.last_fired_player = s.player;
    } else if (h.last_fired >= 0) {
      game = static_cast<view::Weapon>(h.last_fired);
    }
  }
  in.weapon = settings.gun_model >= 0 ? static_cast<view::Weapon>(settings.gun_model)
              : h.show >= 0           ? static_cast<view::Weapon>(h.show)
                                      : game;
  hold_hook(h, demo_shot(s, h, static_cast<int>(game), now_frame), t, in);
  in.place.look_yaw = pose.yaw;
  in.place.look_pitch = pose.pitch;
  in.place.grounded = true;
  if (walk != nullptr) {  // the walk, as on a map played here: the stride's swing and the bob
    const double vx = walk->velocity.x, vy = walk->velocity.y;
    in.place.ground_speed = std::sqrt(vx * vx + vy * vy) * ge::bsp::kUnitM;
    in.place.grounded = walk->was_grounded;
    if (in.place.grounded && in.place.ground_speed > kWalking) h.stride_s += dt;
    in.place.stride_s = h.stride_s;
    in.place.bob_m = walk->eyes.bob;
  }
  // Dead, the recorder's weapon sinks out of view (the recording clears the weapon at once: the
  // one shown goes on being drawn as it sinks).
  in.dead = s.stats[kStatHealth] <= 0;
  in.air = walk != nullptr ? walk->breathing.air : 1.0;  // held under water, as the head's
  // A joined server's weapon predicted: each shot it fired fires the hand (net/remote_weapon.hpp).
  if (h.own_shots >= 0 && s.own_shots > h.own_shots && !in.dead && in.weapon == game) {
    in.fired = true;
    in.fire_frame = s.own_shot_frame;
  }
  h.own_shots = s.own_shots;
  // Our own weapons in the game's place (own_held.hpp) play their own fire: a shot is the game's
  // firing run beginning, and for a gun that fires while the trigger is held, each frame of it.
  if (h.hand.is_ours(game) && now_frame != h.last_frame && h.last_frame >= 0 && now_frame != 0 &&
      s.own_shots <= 0 && !in.dead && in.weapon == game) {
    const bool runs = game == view::Weapon::nailgun || game == view::Weapon::heavy_nailgun ||
                      game == view::Weapon::beam_gun;
    in.fired = s.module != nullptr && s.module->demo_fires != nullptr
                   ? s.module->demo_fires(static_cast<int>(game), h.last_frame, now_frame)
                   : runs || h.last_frame == 0 || now_frame < h.last_frame;
  }
  h.last_frame = now_frame;
  // The third family sends no weapon frame: its shot event says one left (one of ours in a slot).
  if (third_generation(s.format)) {
    const double shot = s.player >= 0 && slot < s.fired.size() ? s.fired[slot] : 0;
    in.fired = shot > h.shot_at && h.shot_at >= 0 && !in.dead && in.weapon == game;
    h.shot_at = shot;
  }
  if (s.module != nullptr && s.module->demo_reload != nullptr) {
    in.rules_reload = true;
    in.reload = in.weapon == game ? s.module->demo_reload(s) : -1;
  }
  // A whole view model (Quake II's: its frame 0 the bottom of its raise, out of sight) is drawn
  // from the frames sent from the start.
  const auto shown = static_cast<size_t>(game);
  const bool whole_view = shown < models.size() && models[shown].rest > 0;
  if (now_frame != 0 || whole_view) h.frames_live = true;
  // Rules that never animate the weapon frame (our arena's), unpredicted: the shot the server's
  // weapon sound on the player says, once per frame read (any game, a demo or a joined server).
  if (!in.fired && !h.frames_live && s.frames != h.frames_read && !in.dead && in.weapon == game) {
    for (const DemoSound& snd : s.started) {
      if (snd.entity != s.player + 1 || snd.channel != 1 || snd.name != nullptr) continue;
      if (snd.sound <= 0 || static_cast<size_t>(snd.sound) >= s.sounds.size()) continue;
      if (ge::classic::weapon_sound_bit_of_sample(s.sounds[static_cast<size_t>(snd.sound)]) != 0 &&
          s.sounds[static_cast<size_t>(snd.sound)] != "weapons/lhit.wav")
        in.fired = true;
    }
  }
  h.frames_read = s.frames;
  in.quake = s.format != DemoFormat::q2 && !third_generation(s.format);
  // ... or Quake's weapon lent to Quake II's rules, by its view model.
  if (const int gun = s.stats[kStatWeapon];
      s.format == DemoFormat::q2 && gun > 0 && static_cast<size_t>(gun) < s.models.size())
    in.quake = s.models[static_cast<size_t>(gun)].starts_with("progs/v_");
  if (s.format == DemoFormat::q2) {
    ge::shooter::Vec3f angles = s.gun_angles, offset = s.gun_offset;
    sway_between(h.sway, angles, offset, t, settings.lerp);
    q2_gun_sway(angles, offset, s.angles, in);
  } else if (!third_generation(s.format) && walk != nullptr && walk->view != nullptr) {
    stride_sway(walk->view->stride, walk->stride_clock, walk->velocity, in.dead, t,
                walk->view->motion, in);
  }
  const double motion = walk != nullptr && walk->view != nullptr ? walk->view->motion : 1.0;
  view::HandFrame f = view::step_hand(h.hand, in, settings, models, pose, dt, motion);  // v_motion
  // A classic set's frame as the server sent it: its fire animations played as recorded.
  const auto w = static_cast<size_t>(f.weapon);
  if (!h.hand.is_ours(f.weapon) && w < models.size() && f.weapon == game && h.frames_live) {
    int wf = whole_drawn(models[w], h.whole, now_frame, t);
    if (in.quake && s.format != DemoFormat::q2 && !settings.classic)
      wf = start_drawn(models[w], h.start, static_cast<int>(w), wf);
    if (s.module != nullptr && s.module->demo_frame != nullptr)
      wf = s.module->demo_frame(s, static_cast<int>(w), wf,
                                static_cast<int>(models[w].frames.size()));
    if (wf < 0 || static_cast<size_t>(wf) >= models[w].frames.size()) wf = 0;
    if (h.recorded_weapon != static_cast<int>(w)) h.recorded = FrameTrack{};
    h.recorded_weapon = static_cast<int>(w);
    int from = -1;
    float g = 1;
    track_frame(h.recorded, wf, t, from, g, kFrameSpan);
    f.frame_b = wf;
    f.frame_a = settings.lerp && from >= 0 ? from : wf;
    f.frame_t = settings.lerp && from >= 0 ? g : 0;
    view::aim_hand(h.hand, settings, models, pose, f);  // the muzzle on these frames
  }
  f.drawn = f.drawn && !s.intermission && (s.stats[kStatWeapon] != 0 || (in.dead && h.shown));
  h.shown = f.drawn;
  gun_look(settings, models, f);
  if (s.module != nullptr && s.module->demo_lit != nullptr) s.module->demo_lit(s, models, f);
  cloak_hand(h.cloak, cloak_of(s, h.cloak, t), s.player, in.quake, settings, t, dt, f);
  return f;
}

}  // namespace shooters_edge::client
