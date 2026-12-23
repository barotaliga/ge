// Single player games saved and loaded (rtcw_save.hpp).
//
// ge:summary Return to Castle Wolfenstein's saves written, read over a started level, and digested
// ge:keywords rtcw save load savegame chunk meta digest attempts
// ge:skill save shooter
// ge:test tests/rtcw_save_test.cpp
#include "shooters_edge/rtcw/server/rtcw_save.hpp"

#include <cstdlib>

#include <utility>

#include "gen3/oob.hpp"
#include "save/file.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/rtcw/server/rtcw_save_rules.hpp"

namespace shooters_edge::server {

RTCW_SAVED(RtcwSaveHead, map, skill, level_ms, health, episode);

namespace {

namespace save = ge::save;

constexpr uint32_t kHead = save::tag("RWHD"), kLevel = save::tag("RWLV");
constexpr uint16_t kChunkVersion = 1;
constexpr double kMsPerSecond = 1000;

// A door, by its team's first part, that is not shut: sight goes through.
bool open_lead(const RtcwDoorPart& p) {
  return p.lead == p.entity && p.state != RtcwDoorState::kShut;
}

// The file opened, its game, its versions and its head checked.
bool open_save(save::FileReader& f, std::span<const uint8_t> bytes, std::string_view name,
               RtcwSaveHead& head, std::string& error) {
  if (!f.open(bytes, name, kRtcwSaveGame)) {
    error = f.problem();
    return false;
  }
  if (f.meta().game_version > kRtcwSaveVersion) {
    error = std::string(name) + ": written by a newer version of the game";
    return false;
  }
  if (!f.get(kHead, 0, kChunkVersion, head)) {
    error = f.problem();
    return false;
  }
  return true;
}

}  // namespace

std::string rtcw_episode(const RtcwGameRules& r) {
  std::string episode;
  for (const RtcwScene::Setting& s : r.campaign.scene.settings)
    if (ge::gen3::same_word(s.name, "g_episode")) episode = s.value;
  return episode;
}

std::string rtcw_save_problem(const RtcwGameRules& r) {
  if (!r.game.single()) return "Only single player games can be saved.";
  if (r.held || r.seats.empty() || r.seats[0].state != RtcwSeatState::kPlaying)
    return "There is no game to save.";
  if (r.game.clients[0].stats[gc::kRtcwStatHealth] <= 0) return "You cannot save when dead.";
  if (rtcw_out_of_play(r)) return "You cannot save while a level begins or ends.";
  if (rtcw_watches(r)) return "You cannot save during a scene.";
  return "";
}

bool rtcw_save(const RtcwGameRules& r, int64_t saved_unix, std::vector<uint8_t>& out,
               std::string& error) {
  error = rtcw_save_problem(r);
  return error.empty() && rtcw_save_now(r, saved_unix, out, error);
}

bool rtcw_save_now(const RtcwGameRules& r, int64_t saved_unix, std::vector<uint8_t>& out,
                   std::string& error) {
  const RtcwMission& mission = r.campaign.mission;
  save::Meta meta;
  meta.game = kRtcwSaveGame;
  meta.game_version = kRtcwSaveVersion;
  meta.place = r.level.message;
  meta.play_s = (mission.play_ms + r.game.level_time - mission.aged_at) / kMsPerSecond;
  // What a menu's list shows of it: the mission (its picture is found by it,
  // rtcw_menu.cpp), the level and how long it was played.
  constexpr int kMinute = 60;
  const auto played = int(meta.play_s);
  const std::string seconds = std::to_string(played % kMinute);
  const std::string episode = rtcw_episode(r);
  meta.title = "Mission " + std::to_string(std::atoi(episode.c_str()) + 1) + ": " + r.set.map_name +
               ", " + std::to_string(played / kMinute) + (seconds.size() < 2 ? ":0" : ":") +
               seconds;
  meta.saved_unix = saved_unix;
  save::FileWriter f(out, meta);
  f.put(kHead, 0, kChunkVersion,
        RtcwSaveHead{.map = r.set.map_name,
                     .skill = r.set.skill,
                     .level_ms = r.game.level_time,
                     .health = r.game.clients[0].stats[gc::kRtcwStatHealth],
                     .episode = episode});
  f.put(kLevel, 0, kChunkVersion, r);
  return f.finish(&error);
}

bool rtcw_save_head(std::span<const uint8_t> bytes, std::string_view name, RtcwSaveHead& head,
                    std::string& error) {
  save::FileReader f;
  return open_save(f, bytes, name, head, error);
}

bool rtcw_load(RtcwGameRules& r, std::span<const uint8_t> bytes, std::string_view name,
               std::string& error) {
  save::FileReader f;
  RtcwSaveHead head;
  if (!open_save(f, bytes, name, head, error)) return false;
  if (head.map != r.set.map_name || head.skill != r.set.skill || !r.game.single()) {
    error = std::string(name) + ": the save is of map " + head.map + " at skill " +
            std::to_string(head.skill) + ", not of the level started";
    return false;
  }
  // What the level opened as it started, for the server's sight to take back.
  std::vector<RtcwDoor> doors;
  for (const RtcwDoorPart& p : r.door_parts.parts)
    if (open_lead(p)) doors.push_back({p.entity, false});
  if (!f.get(kLevel, 0, kChunkVersion, r)) {
    error = f.problem();
    return false;
  }
  r.texts_changed.clear();
  r.out.clear();
  r.drops.clear();
  for (const RtcwDoorPart& p : r.door_parts.parts)
    if (open_lead(p)) doors.push_back({p.entity, true});
  r.doors = std::move(doors);
  r.held = true;
  RtcwMission& mission = r.campaign.mission;
  ++mission.attempts;
  return true;
}

uint64_t rtcw_save_digest(const RtcwGameRules& r) {
  std::vector<uint8_t> bytes;
  save::write(bytes, r, kChunkVersion);
  return save::xxh64(bytes.data(), bytes.size());
}

}  // namespace shooters_edge::server
