// Return to Castle Wolfenstein's moving brushes as seen and heard (rtcw_game_movers.hpp).
//
// ge:summary Return to Castle Wolfenstein's movers: the model and light, and doors' noises by name
// ge:keywords rtcw mover model2 modelscale door-sound opening closing locked kicked quiet
// ge:skill shooter
// ge:test tests/rtcw_game_movers_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_movers.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

// The endings of a family's noises, as the doors list them: plain, soft and kicked for each.
struct Words {
  std::string_view plain, soft, kicked;
};
constexpr std::array<Words, size_t(RtcwDoorNoise::kCount)> kWords = {{
    {"open", "openq", "kicked"},     // sets out to open
    {"endo", "endoq", "kickedend"},  // is open
    {"close", "closeq", "close"},    // sets out to shut
    {"endc", "endcq", "endc"},       // is shut
    {"locked", "locked", "locked"},  // is locked
    {"loopo", "loopo", "loopo"},     // while it opens
    {"loopc", "loopc", "loopc"},     // while it shuts
}};
constexpr std::string_view kClick = "sound/movers/switches/butn2.wav";

// The noise of one that starts open: it says what the other way would.
RtcwDoorNoise turned(RtcwDoorNoise n) {
  switch (n) {
    case RtcwDoorNoise::kOpening:
      return RtcwDoorNoise::kShutting;
    case RtcwDoorNoise::kOpen:
      return RtcwDoorNoise::kShut;
    case RtcwDoorNoise::kShutting:
      return RtcwDoorNoise::kOpening;
    case RtcwDoorNoise::kShut:
      return RtcwDoorNoise::kOpen;
    case RtcwDoorNoise::kOpeningLoop:
      return RtcwDoorNoise::kShuttingLoop;
    case RtcwDoorNoise::kShuttingLoop:
      return RtcwDoorNoise::kOpeningLoop;
    default:
      return n;
  }
}

// What the client calls the noise `n` of `p`, made in `manner`; empty for none.
// The campaign's client knows a door's noises by their words, a match's by their files.
std::string word_for(const RtcwDoorPart& p, RtcwDoorNoise n, RtcwDoorManner manner, bool file) {
  if (p.noise == kRtcwDoorClicks)
    return n == RtcwDoorNoise::kOpening ? std::string(kClick) : std::string();
  if (p.noise == 0) return {};
  const Words& w = kWords[size_t(p.starts_open ? turned(n) : n)];
  const std::string_view end = manner == RtcwDoorManner::kSoft                 ? w.soft
                               : manner == RtcwDoorManner::kKicked && p.swings ? w.kicked
                                                                               : w.plain;
  const std::string word = "door" + std::to_string(p.noise) + "_" + std::string(end);
  return file ? "sound/movers/doors/" + word + ".wav" : word;
}

int32_t number_for(RtcwGameRules& r, const std::string& word) {
  return word.empty() ? 0 : rtcw_file_number(r, kRtcwSpTextSounds, word);
}

// Whether the player's place sees where `e` is.
bool near_player(RtcwGameRules& r, const RtcwEnt& e) {
  return rtcw_is_body(r, 0) && rtcw_sees(r.game.sight, r.game.ents[0].r.origin, e.r.origin);
}

void tell(RtcwGameRules& r, const RtcwDoorHeard& h) {
  constexpr int32_t kQuietMs = 4000;
  const RtcwDoorPart* p = rtcw_door_of(r.door_parts, h.entity);
  if (p == nullptr) return;
  RtcwEnt& e = r.game.ents[size_t(h.entity)];
  const bool opens = h.noise == RtcwDoorNoise::kOpening,
             shuts = h.noise == RtcwDoorNoise::kShutting;
  const bool quiet = opens && r.game.level_time <= kQuietMs;
  e.s.loop_sound = 0;
  if ((opens || shuts) && !quiet) {
    const auto drone = opens ? RtcwDoorNoise::kOpeningLoop : RtcwDoorNoise::kShuttingLoop;
    e.s.loop_sound = number_for(r, word_for(*p, drone, h.manner, !r.game.single()));
  }
  // A sliding door sets out alike however it is used.
  const bool setting_out = opens || shuts;
  const RtcwDoorManner manner = setting_out && !p->swings ? RtcwDoorManner::kPlain : h.manner;
  const int32_t sound = number_for(r, word_for(*p, h.noise, manner, !r.game.single()));
  const bool unseen = p->swings && (shuts || h.noise == RtcwDoorNoise::kShut) && !near_player(r, e);
  if (sound != 0 && !quiet && !unseen) rtcw_tell_on(r, e, kRtcwSpEventSound, sound);
}

float number_in(std::string_view text, float otherwise) {
  float out = otherwise;
  std::sscanf(std::string(text).c_str(), "%f", &out);
  return out;
}

void light_up(RtcwEnt& ent, std::string_view light, std::string_view color) {
  static constexpr float kUsual = 100, kFull = 255;
  float c[3] = {1, 1, 1};
  std::sscanf(std::string(color).c_str(), "%f %f %f", &c[0], &c[1], &c[2]);
  const auto byte = [](float v) { return uint32_t(std::clamp(v, 0.0f, kFull)); };
  ent.s.constant_light =
      int32_t(byte(c[0] * kFull) | byte(c[1] * kFull) << 8 | byte(c[2] * kFull) << 16 |
              byte(number_in(light, kUsual) / 4) << 24);
}

void size_up(RtcwEnt& ent, const RtcwSpEntity& e) {
  float each[3];
  rtcw_spawn_size(e, each);
  if (each[0] == 1 && each[1] == 1 && each[2] == 1) return;
  ent.s.density = kRtcwMoverScaled;
  std::copy_n(each, 3, ent.s.angles2);
}

}  // namespace

void rtcw_spawn_size(const RtcwSpEntity& e, float (&each)[3]) {
  each[0] = each[1] = each[2] = number_in(rtcw_sp_spawn_value(e.pairs, "modelscale"), 1);
  std::sscanf(std::string(rtcw_sp_spawn_value(e.pairs, "modelscale_vec")).c_str(), "%f %f %f",
              &each[0], &each[1], &each[2]);
}

void rtcw_mover_look(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kWaits = 1;
  switch (e.spawn) {
    case kRtcwSpawnFuncButton:
    case kRtcwSpawnFuncDoor:
    case kRtcwSpawnFuncDoorRotating:
    case kRtcwSpawnFuncStatic:
    case kRtcwSpawnFuncRotating:
    case kRtcwSpawnScriptMover:
      break;
    default:
      return;
  }
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  if (!e.model2.empty()) ent.s.model2 = rtcw_file_number(r, kRtcwSpTextModels, e.model2);
  const std::string_view light = rtcw_sp_spawn_value(e.pairs, "light");
  const std::string_view color = rtcw_sp_spawn_value(e.pairs, "color");
  if (!light.empty() || !color.empty()) light_up(ent, light, color);
  // One that waits to be called keeps its model's own size.
  if (e.spawn == kRtcwSpawnScriptMover && (e.spawnflags & kWaits) == 0) size_up(ent, e);
}

void rtcw_door_noises_known(RtcwGameRules& r) {
  for (const RtcwDoorPart& p : r.door_parts.parts) {
    if (p.noise == kRtcwDoorClicks) number_for(r, std::string(kClick));
    if (p.noise <= 0) continue;
    for (int n = 0; n < int(RtcwDoorNoise::kCount); ++n)
      for (const auto manner :
           {RtcwDoorManner::kPlain, RtcwDoorManner::kSoft, RtcwDoorManner::kKicked})
        number_for(r, word_for(p, RtcwDoorNoise(n), manner, !r.game.single()));
  }
}

void rtcw_door_noises(RtcwGameRules& r) {
  for (const RtcwDoorPart& p : r.door_parts.parts)
    if (rtcw_door_of(r.door_parts, p.entity) == &p) rtcw_hush(r, r.game.ents[size_t(p.entity)]);
  for (const RtcwDoorHeard& h : std::exchange(r.door_parts.heard, {})) tell(r, h);
}

void rtcw_sounds_told(RtcwGameRules& r) {
  std::erase_if(r.speaking, [&](int32_t n) {
    RtcwEnt& e = r.game.ents[size_t(n)];
    rtcw_hush(r, e);
    return e.r.event_time == 0;
  });
  for (const RtcwAnimSound& s : std::exchange(r.game.anims.sounds, {})) {
    const int32_t n = rtcw_file_number(r, kRtcwSpTextSounds, s.sound);
    if (n == 0 || s.slot < 0 || s.slot >= int32_t(r.game.ents.size())) continue;
    if (s.slot < kRtcwGameClients) {
      rtcw_tell_player(r, s.slot, kRtcwSpEventSound, n);
      continue;
    }
    rtcw_tell_on(r, r.game.ents[size_t(s.slot)], kRtcwSpEventSound, n);
    if (std::find(r.speaking.begin(), r.speaking.end(), s.slot) == r.speaking.end())
      r.speaking.push_back(s.slot);
  }
}

namespace {
// What the music command `words` leaves playing, for a saved game to take up again.
void keep_track(std::string& track, std::string_view words) {
  const auto word = [&] {
    const size_t end = words.find(' ');
    const std::string_view first = words.substr(0, end);
    words = end == std::string_view::npos ? std::string_view() : words.substr(end + 1);
    return first;
  };
  const std::string_view what = word();
  if (what == "mu_start" || what == "mu_play") track = word();
}
}  // namespace

void rtcw_scene_told(RtcwGameRules& r) {
  RtcwScene& scene = r.campaign.scene;
  for (const RtcwScene::Loop& l : std::exchange(scene.loops, {}))
    r.game.ents[size_t(l.entity)].s.loop_sound = number_for(r, l.sound);
  for (const RtcwScene::Hanging& h : std::exchange(scene.hangings, {}))
    rtcw_hang(r, h.entity, h.on, h.tag);
  for (std::string& w : std::exchange(scene.words, {})) {
    if (w.starts_with("mu_")) keep_track(r.campaign.track, w);
    r.out.push_back({-1, std::move(w)});
  }
  for (std::string& track : std::exchange(scene.music, {}))
    rtcw_set_text(r, kRtcwSpTextNextTrack, std::move(track));
  if (std::exchange(scene.stats, false)) rtcw_send_stats(r);
}

}  // namespace shooters_edge::server
