// The player's own weapon in Return to Castle Wolfenstein's view (rtcw_held.hpp).
//
// ge:summary Return to Castle Wolfenstein's first-person weapon read, played, spun and placed
// ge:keywords rtcw rtcw_held first-person view-weapon clip-list moving-parts barrel-spin
// ge:keywords class-tools axis-sleeves weapon-sway weapon-bob muzzle-flash boot
// ge:skill classic shooter
// ge:test tests/rtcw_held_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"

#include "core/libm/libm.hpp"
#include "morph/tags.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <span>
#include <utility>

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace gen3 = ge::gen3;
namespace libm = ge::core::libm;
namespace morph = ge::morph;

namespace {

constexpr int32_t kRestartBit = 1 << 9;  // flipped each time a clip starts
constexpr int32_t kFlashMs = 30;

// The clip list ------------------------------------------------------------------------------

class ClipReader {
 public:
  explicit ClipReader(std::string_view text) : words_(text) {
    for (std::string_view w = words_.word(); !w.empty(); w = words_.word()) {
      if (w == "newfmt") parts_ = true;
      if (w[0] < '0' || w[0] > '9') continue;
      ahead_ = std::string(w);
      break;
    }
  }

  bool clip(RtcwHeldClip* out) {
    double first = 0, count = 0, rate = 0, repeat = 0;
    if (!number(&first) || !number(&count) || !number(&rate) || !number(&repeat)) return false;
    gen3::FigureClip& c = out->clip;
    c.first = int32_t(first);
    c.count = int32_t(count);
    c.frame_ms = c.lead_ms = int32_t(1000.0 / (rate == 0 ? 1.0 : rate));
    c.repeat = std::max(0, std::min(int32_t(repeat), c.count));
    if (!parts_) return true;
    double moving = 0, whole = 0, hidden = 0;
    if (!number(&moving) || !number(&whole) || !number(&hidden)) return false;
    out->moving = uint32_t(int32_t(moving));
    out->hidden = uint32_t(int32_t(hidden));
    return true;
  }

 private:
  bool number(double* out) {
    const std::string word = ahead_.empty() ? std::string(words_.word()) : std::move(ahead_);
    ahead_.clear();
    *out = std::strtod(word.c_str(), nullptr);
    return !word.empty();
  }

  gc::rtcw_anim::Words words_;
  std::string ahead_;
  bool parts_ = false;
};

// The spin -----------------------------------------------------------------------------------

constexpr float kVenomRate = 1;  // degrees a millisecond, as it fires
constexpr int32_t kVenomRunDownMs = 2000;
constexpr float kTeslaFiringRate = .05f, kTeslaIdleRate = .15f;

float venom_turn(const RtcwHeldClock& clock, int32_t now_ms) {
  const int32_t ran = now_ms - clock.turned_at;
  if (clock.turning) return clock.turned + float(ran) * kVenomRate;
  const int32_t down = std::min(ran, kVenomRunDownMs);
  const float left = float(kVenomRunDownMs - down) / float(kVenomRunDownMs);
  return clock.turned + float(down) * (0.5f * (kVenomRate + left));
}

RtcwSpinSound turn_venom(const RtcwHeldNow& now, RtcwHeldClock& clock) {
  clock.shown_turn = venom_turn(clock, now.now_ms);
  const bool turning = now.firing && now.shooting;
  if (turning == clock.turning) return RtcwSpinSound::kNone;
  clock.turned = gen3::on_angle_steps(clock.shown_turn);
  clock.turned_at = now.now_ms;
  clock.turning = turning;
  return turning ? RtcwSpinSound::kUp : RtcwSpinSound::kDown;
}

void turn_tesla(const RtcwHeldNow& now, RtcwHeldClock& clock) {
  const float rate = now.firing ? kTeslaFiringRate : kTeslaIdleRate;
  clock.turned = gen3::on_angle_steps(clock.turned + float(now.now_ms - clock.turned_at) * rate);
  clock.turned_at = now.now_ms;
  clock.shown_turn = clock.turned;
}

// How a weapon's part is turned about its own length, in degrees.
float part_turn(int32_t weapon, int part, const RtcwHeldClock& clock) {
  if (weapon == gc::kRtcwWeaponTesla) return part < 2 ? clock.shown_turn : 0;
  if (weapon != gc::kRtcwWeaponVenom) return 0;
  if (part == 0) return clock.shown_turn;
  if (part == 1) return -clock.shown_turn;
  const bool belt = part == 2 && clock.clip == gc::kRtcwHandsAttack1;
  return belt ? clock.shown_turn / 8.0f : 0;
}

// A match's own models ------------------------------------------------------------------------

enum class Sleeve : int8_t { kNone = -1, kGun = 0, kThird = 3 };
struct MatchModel {
  std::string_view folder;  // under models/multiplayer/
  int32_t weapon;
  bool own;  // the gun is there too, not only the Axis's sleeve
  Sleeve sleeve;
};
constexpr MatchModel kMatchModels[] = {
    {"knife", gc::kRtcwWeaponKnife, true, Sleeve::kGun},
    {"mauser", gc::kRtcwWeaponMauser, false, Sleeve::kGun},
    {"mp40", gc::kRtcwWeaponMp40, false, Sleeve::kThird},
    {"thompson", gc::kRtcwWeaponThompson, false, Sleeve::kThird},
    {"syringe", kRtcwHeldSyringe, true, Sleeve::kGun},
    {"medpack", kRtcwHeldMedPack, true, Sleeve::kNone},
    {"ammopack", kRtcwHeldAmmoPack, true, Sleeve::kNone},
    {"pliers", kRtcwHeldPliers, true, Sleeve::kGun},
    {"smokegrenade", kRtcwHeldSmokeGrenade, true, Sleeve::kNone},
};

const MatchModel* match_model(gc::RtcwRelease release, int32_t weapon) {
  if (release != gc::RtcwRelease::kMulti) return nullptr;
  for (const MatchModel& m : kMatchModels)
    if (m.weapon == weapon) return &m;
  return nullptr;
}

std::string match_stem(const MatchModel& m) {
  std::string stem = "models/multiplayer/";
  stem += m.folder;
  stem += "/v_";
  stem += m.folder;
  return stem;
}

// The model file seen by the holder of `weapon`, without its ending; empty when it has none.
std::string stem_of(int32_t weapon, const MatchModel* match) {
  if (match != nullptr && match->own) return match_stem(*match);
  if (weapon >= gc::kRtcwWeaponCount) return {};
  const gc::RtcwSpItem& item = gc::rtcw_sp_items()[size_t(gc::rtcw_sp_find_weapon_item(weapon))];
  return std::string(item.models[1].substr(0, item.models[1].rfind('.')));
}

// Places ------------------------------------------------------------------------------------

morph::TagPose rolled(float degrees) {
  morph::TagPose out;
  if (degrees == 0) return out;
  const float turn[3] = {0, 0, degrees};
  out.axis = gen3::figure_axes(turn);
  return out;
}

// Where a child on the tag `name` stands; with no such tag, where the parent does.
morph::TagPose on_tag(const gen3::LodModel& parent, std::string_view name,
                      const morph::FramePair& frames, const morph::TagPose& at, float roll = 0) {
  morph::TagPose tag;
  if (parent.levels.empty() ||
      !morph::tag_between(parent.levels[0], name, frames.from, frames.to, frames.part, &tag))
    tag = morph::TagPose{};
  return morph::hung_on(at, tag, rolled(roll));
}

void along(morph::TagPose* at, const std::array<float, 3>& way, float far) {
  for (size_t k = 0; k < 3; ++k) at->origin[k] += way[k] * far;
}

// How much of a lean a weapon rolls back: a long gun less, so it stays on the screen.
float lean_share(int32_t weapon, float lean) {
  switch (weapon) {
    case gc::kRtcwWeaponGarand:
      return 3;
    case gc::kRtcwWeaponFlamethrower:
    case gc::kRtcwWeaponTesla:
    case gc::kRtcwWeaponMauser:
      return 2;
    case gc::kRtcwWeaponKnife:
    case gc::kRtcwWeaponGrenadeLauncher:
    case gc::kRtcwWeaponGrenadePineapple:
      return 1;
    default:
      return lean > 0 ? 1.3f : 1.0f;
  }
}

// Leaning, the gun stays about level and about where it was, its nose down: it cannot fire.
void lean_over(int32_t weapon, const RtcwHeldSway& sway, float (&angles)[3], morph::TagPose* at) {
  if (sway.lean == 0) return;
  angles[2] -= sway.lean / (lean_share(weapon, sway.lean) * 2.0f);
  along(at, gen3::figure_axes(angles)[1], -angles[2]);
  angles[0] += float(std::abs(int32_t(sway.lean))) / 2.0f;
  along(at, gen3::figure_axes(sway.angles)[1], sway.lean / 4.0f);
}

// A landing's dip follows the view's own at a quarter of it, quickly down and slowly back.
float landing_dip(const RtcwHeldSway& sway) {
  constexpr int32_t kDown = 150, kBack = 300;
  const float depth = sway.landing * 0.25f * sway.swing;
  if (sway.landed_ms < kDown) return depth * float(sway.landed_ms) / float(kDown);
  if (sway.landed_ms >= kDown + kBack) return 0;
  return depth * float(kDown + kBack - sway.landed_ms) / float(kBack);
}

void walk_and_drift(const RtcwHeldSway& sway, float (&angles)[3]) {
  constexpr float kNod = 0.005f, kSwing = 0.01f, kDrift = 0.8f;
  const float stride = sway.speed * sway.bob * sway.swing;
  const float side = sway.odd_step ? -stride : stride;
  const float drift = kDrift * sway.drift * float(libm::sin(double(sway.now_ms) * 0.001));
  angles[0] += stride * kNod + drift - sway.kick[0];
  angles[1] += side * kSwing + drift - sway.kick[1];
  angles[2] += side * kNod + drift - sway.kick[2];
}

void player_offset(const RtcwHeldSway& sway, float lower, morph::TagPose* at) {
  const gen3::FigureAxes view = gen3::figure_axes(sway.angles);
  along(at, view[0], sway.offset[0]);
  along(at, view[1], sway.offset[1]);
  along(at, view[2], sway.offset[2] - lower);
}

// `way` with all of it but what runs along the view's axis `ahead` made `k` times as long.
void widen(std::array<float, 3>& way, const std::array<float, 3>& ahead, float k) {
  const float deep = way[0] * ahead[0] + way[1] * ahead[1] + way[2] * ahead[2];
  for (size_t i = 0; i < 3; ++i) way[i] = deep * ahead[i] + k * (way[i] - deep * ahead[i]);
}

// The weapon's own lens: its place and its axes both, so all that hangs on it follows.
void through_own_lens(const RtcwHeldSway& sway, morph::TagPose* at) {
  if (sway.widen == 1) return;
  const std::array<float, 3> ahead = gen3::figure_axes(sway.angles)[0];
  std::array<float, 3> from_eye{};
  for (size_t i = 0; i < 3; ++i) from_eye[i] = at->origin[i] - sway.eye[i];
  widen(from_eye, ahead, sway.widen);
  for (size_t i = 0; i < 3; ++i) at->origin[i] = sway.eye[i] + from_eye[i];
  for (auto& axis : at->axis) widen(axis, ahead, sway.widen);
}

morph::TagPose at_eye(const RtcwHeldSway& sway) {
  morph::TagPose at;
  std::copy_n(sway.eye, 3, at.origin.begin());
  return at;
}

// What shows ----------------------------------------------------------------------------------

bool is_scope(int32_t weapon) {
  return weapon == gc::kRtcwWeaponSniperrifle || weapon == gc::kRtcwWeaponSnooperscope ||
         weapon == gc::kRtcwWeaponFg42scope;
}

// Weapons whose shot shows no flash model: blades and throws, the silent gun, and the two whose
// flame or arc is drawn by itself.
bool flashes(int32_t weapon) {
  constexpr int32_t kNone[] = {
      gc::kRtcwWeaponKnife,
      gc::kRtcwWeaponGrenadeLauncher,
      gc::kRtcwWeaponGrenadePineapple,
      gc::kRtcwWeaponDynamite,
      gc::kRtcwWeaponSten,
      gc::kRtcwWeaponFlamethrower,
      gc::kRtcwWeaponTesla,
  };
  if (weapon >= gc::kRtcwWeaponCount) return false;
  return std::find(std::begin(kNone), std::end(kNone), weapon) == std::end(kNone);
}

// A part's frames as the hands play `clip`: its own clips lie end to end, only those it moves in.
morph::FramePair part_frames(const RtcwHeldClips& clips, int32_t clip, uint32_t bit,
                             const morph::FramePair& hands) {
  const RtcwHeldClip& playing = clips[size_t(clip)];
  if ((playing.moving & bit) == 0) return {};
  int32_t start = 0;
  for (int32_t i = 0; i < clip; ++i)
    if (clips[size_t(i)].moving & bit) start += clips[size_t(i)].clip.count;
  start -= playing.clip.first;
  return {.from = start + hands.from, .to = start + hands.to, .part = hands.part};
}

}  // namespace

bool read_rtcw_held_clips(std::string_view text, RtcwHeldClips* out, std::string* why) {
  *out = {};
  ClipReader reader(text);
  for (int i = 0; i < kRtcwHeldClips; ++i) {
    if (reader.clip(&(*out)[size_t(i)])) continue;
    *why =
        "the list ends in clip " + std::to_string(i + 1) + " of " + std::to_string(kRtcwHeldClips);
    return false;
  }
  return true;
}

bool load_rtcw_held(const gen3::LodFind& find, int32_t weapon, RtcwHeldModel* out, std::string* why,
                    gc::RtcwRelease release) {
  *out = {};
  why->clear();
  out->weapon = weapon;
  const MatchModel* match = match_model(release, weapon);
  const std::string stem = stem_of(weapon, match);
  if (stem.empty()) {
    *why = "weapon " + std::to_string(weapon) + " has no model seen by its holder";
    return false;
  }
  const auto open_at = [&](std::string path, gen3::LodModel* model) {
    std::string fault;
    path += ".md3";
    if (gen3::open_lod_model(find, path, *model, fault, {.compressed_first = true})) return true;
    if (!fault.empty()) *why = fault;
    return false;
  };
  const auto open = [&](std::string_view tail, gen3::LodModel* model) {
    std::string path = stem;
    path += tail;
    return open_at(std::move(path), model);
  };
  if (!open("", &out->gun)) {
    if (why->empty()) *why = stem + ".md3: not in the packs";
    return false;
  }
  open("_hand", &out->hands);
  open("_flash", &out->flash);
  open("_scope", &out->scope);
  for (int i = 0; i < kRtcwHeldParts; ++i)
    open(i == 0 ? "_barrel" : "_barrel" + std::to_string(i + 1), &out->parts[size_t(i)]);
  if (match != nullptr && match->sleeve != Sleeve::kNone) {
    std::string path = match_stem(*match);
    out->sleeve_part = int(match->sleeve);
    if (out->sleeve_part > 0) path += "_barrel" + std::to_string(out->sleeve_part);
    open_at(path + "_axis", &out->sleeve);
  }

  const std::string list = stem.substr(0, stem.rfind('/') + 1) + "weapon.cfg";
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find(list, store);
  std::string fault = "not in the packs";
  if (bytes.empty() ||
      !read_rtcw_held_clips({reinterpret_cast<const char*>(bytes.data()), bytes.size()},
                            &out->clips, &fault)) {
    *why = list;
    *why += ": ";
    *why += fault;
  }
  return true;
}

RtcwSpinSound run_rtcw_held(const RtcwHeldModel& held, const RtcwHeldNow& now,
                            RtcwHeldClock& clock) {
  const int32_t clip = std::clamp(now.anim & ~kRestartBit, 0, kRtcwHeldClips - 1);
  clock.clip = clip;
  const gen3::FigureClip& playing = held.clips[size_t(clip)].clip;
  const bool at_once =
      clip == gc::kRtcwHandsRaise || clip == gc::kRtcwHandsAltFrom || clip == gc::kRtcwHandsAltTo;
  if (clock.hands.playing < 0 || (at_once && clock.hands.playing != now.anim))
    gen3::reset_part(playing, clock.hands, now.anim, now.now_ms);
  gen3::run_part(playing, clock.hands, now.anim, now.now_ms, 1);

  if (held.weapon == gc::kRtcwWeaponVenom) return turn_venom(now, clock);
  if (held.weapon == gc::kRtcwWeaponTesla) turn_tesla(now, clock);
  return RtcwSpinSound::kNone;
}

morph::TagPose rtcw_held_place(int32_t weapon, const RtcwHeldSway& sway) {
  morph::TagPose at = at_eye(sway);
  float angles[3] = {sway.angles[0], sway.angles[1], sway.angles[2]};
  lean_over(weapon, sway, angles, &at);
  walk_and_drift(sway, angles);
  at.origin[2] += landing_dip(sway);
  // A wide view shows more below: the gun goes lower.
  player_offset(sway, 0.2f * std::max(0.0f, sway.fov - 90.0f), &at);
  at.axis = gen3::figure_axes(angles);
  through_own_lens(sway, &at);
  return at;
}

morph::TagPose rtcw_boot_place(const RtcwHeldSway& sway) {
  morph::TagPose at = at_eye(sway);
  player_offset(sway, 0, &at);
  const float angles[3] = {std::max(0.0f, sway.angles[0]), sway.angles[1], sway.angles[2]};
  at.axis = gen3::figure_axes(angles);
  return at;
}

bool rtcw_held_hidden(const gc::RtcwPlayerState& ps, const RtcwHeldEye& eye) {
  constexpr int32_t kBusy = gc::kRtcwEntityZooming | gc::kRtcwFlagMountedGun;
  if (!eye.drawn || eye.third_person || eye.scene) return true;
  if (ps.move_type == gc::kRtcwMoveSpectator || ps.move_type == gc::kRtcwMoveIntermission)
    return true;
  if ((ps.entity_flags & kBusy) != 0) return true;
  if (ps.weapon <= gc::kRtcwWeaponNone || ps.weapon == gc::kRtcwWeaponGauntlet) return true;
  return is_scope(ps.weapon) || is_scope(eye.chosen);
}

void rtcw_held_pieces(const RtcwHeldModel& held, const RtcwHeldClock& clock,
                      const morph::TagPose& at, const RtcwHeldLook& look, RtcwHeldPose* out) {
  static constexpr std::string_view kPartTags[kRtcwHeldParts] = {
      "tag_barrel", "tag_barrel2", "tag_barrel3", "tag_barrel4", "tag_barrel5", "tag_barrel6"};
  out->pieces.clear();
  const morph::FramePair hands{
      .from = clock.hands.before, .to = clock.hands.frame, .part = 1.0f - clock.hands.back};
  const morph::TagPose gun = on_tag(held.hands, "tag_weapon", hands, at);
  const bool grey = look.axis && !held.sleeve.levels.empty();
  const bool grey_gun = grey && held.sleeve_part == 0;
  out->pieces.push_back({grey_gun ? &held.sleeve : &held.gun, "gun", {}, gun});

  const uint32_t hidden = held.clips[size_t(clock.clip)].hidden;
  for (int i = 0; i < kRtcwHeldParts; ++i) {
    const gen3::LodModel& model = held.parts[size_t(i)];
    const uint32_t bit = 1u << i;
    if (model.levels.empty() || (hidden & bit) != 0) continue;
    out->pieces.push_back(
        {grey && held.sleeve_part == i + 1 ? &held.sleeve : &model, "part",
         part_frames(held.clips, clock.clip, bit, hands),
         on_tag(held.hands, kPartTags[i], hands, at, part_turn(held.weapon, i, clock))});
  }
  if (look.owns_scope && held.weapon == gc::kRtcwWeaponMauser && !held.scope.levels.empty())
    out->pieces.push_back({&held.scope, "scope", {}, on_tag(held.gun, "tag_scope", {}, gun)});

  const bool second = look.second_pistol && held.weapon == gc::kRtcwWeaponAkimbo;
  out->muzzle = on_tag(held.gun, second ? "tag_flash2" : "tag_flash", {}, gun, look.flash_roll);
  out->brass = on_tag(held.gun, second ? "tag_brass2" : "tag_brass", {}, gun);
  if (look.shot_ms < kFlashMs && flashes(held.weapon) && !held.flash.levels.empty())
    out->pieces.push_back({&held.flash, "flash", {}, out->muzzle});
}

float rtcw_held_lowered(const RtcwHeldTold& told, int32_t now_ms) {
  if (told.change_for_ms <= 0) return 0;
  const float done =
      std::clamp(float(now_ms - told.change_from_ms) / float(told.change_for_ms), 0.0f, 1.0f);
  return told.raising ? 1 - done : done;
}

}  // namespace shooters_edge::client
