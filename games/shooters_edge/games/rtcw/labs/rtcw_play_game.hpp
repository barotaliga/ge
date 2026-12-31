// RETURN TO CASTLE WOLFENSTEIN'S WORDS for the script player (labs/gen3_script_player.hpp), in a
// match: what a player of the game joins with, what his keys are to it, how he is as text, which
// of the server's commands are worth a line, and his moves foreseen by the game's own run ahead
// (net/rtcw_ahead.hpp).
//
// - A PLAYER CHOOSES HIS SIDE AND CLASS BY COMMAND: `server team r 0 3 0 0` is the Axis, a
//   soldier, the MP40. Before it he watches, and he comes in with the next wave.
// - Foreseeing needs the level's brushes, read off the packs (`RtcwPlayMaps::files`); without them
//   a player walks as well and nothing is foreseen.
//
// ge:summary Return to Castle Wolfenstein's table for the script player: hands, state as text,
// ge:summary told lines, its run ahead over the packs' maps
// ge:keywords rtcw script-player rtcwplaygame play-script foreseen run-ahead told-lines state-text
// ge:skill net labs
// ge:test tests/rtcw_script_player_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_ahead.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"
#include "shooters_edge/labs/gen3_script_player.hpp"

namespace shooters_edge::labs {

struct RtcwPlayMaps {
  std::function<bool(std::string_view path, std::string& bytes)> files;  // the packs' files
  std::map<std::string, std::shared_ptr<const ge::bsp::Map>, std::less<>> read;
};

class RtcwPlayAhead {
 public:
  int64_t answers() const { return answered_ + (on_ ? on_->run.answers : 0); }
  int64_t misses() const { return missed_ + (on_ ? on_->run.misses : 0); }
  double worst() const { return std::max(worst_, on_ ? double(on_->run.worst_miss) : 0.0); }

  // The level the server told of made ready. False: nothing is foreseen on it, `why` saying so
  // ("" when no packs were given at all).
  bool level(const net::RtcwMpClientEnd& end, RtcwPlayMaps& maps, std::string& why) {
    answered_ = answers();
    missed_ = misses();
    worst_ = worst();
    on_.reset();
    if (!maps.files) return false;
    const auto& strings = end.stream.game.strings;
    const std::shared_ptr<const ge::bsp::Map> map = read_map(
        maps, ge::gen3::packet_info_value(strings[size_t(ge::gen3::kCsServerInfo)], "mapname"),
        why);
    if (!map) return false;
    on_ = std::make_unique<Level>(map);
    net::rtcw_ahead_told(on_->run, strings);
    return true;
  }
  bool step(const net::RtcwMpClientEnd& end, double dt) {
    ge::shooter::Vec3f drawn;
    return on_ && net::rtcw_ahead_step(on_->run, end, dt, drawn) && on_->run.predicted;
  }

 private:
  static constexpr auto kMatch = ge::classic::RtcwRelease::kMulti;
  struct Level {
    std::shared_ptr<const ge::bsp::Map> map;
    ge::bsp::BrushTracer tracer;
    net::RtcwSolids<kMatch> solids;
    net::RtcwAhead<kMatch> run;

    explicit Level(std::shared_ptr<const ge::bsp::Map> of)
        : map(std::move(of)), tracer(*map, ge::bsp::TraceRules::q3) {
      solids.map = server::rtcw_brush_collide(tracer);
      run.solids = &solids;
      run.tracer = &tracer;
    }
    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;
  };

  static std::shared_ptr<const ge::bsp::Map> read_map(RtcwPlayMaps& maps, const std::string& name,
                                                      std::string& why) {
    if (const auto known = maps.read.find(name); known != maps.read.end()) return known->second;
    std::string file;
    if (!maps.files("maps/" + name + ".bsp", file)) {
      why = "the packs hold no map " + name;
      return nullptr;
    }
    auto read = std::make_shared<ge::bsp::Map>();
    const std::vector<uint8_t> bytes(file.begin(), file.end());
    if (!ge::bsp::read_bsp(bytes, read.get(), &why)) return nullptr;
    maps.read[name] = read;
    return read;
  }

  std::unique_ptr<Level> on_;          // null: nothing is foreseen
  int64_t answered_ = 0, missed_ = 0;  // on the levels before this one
  double worst_ = 0;
};

struct RtcwPlayGame {
  using End = net::RtcwMpEndGame;
  using Maps = RtcwPlayMaps;
  using Ahead = RtcwPlayAhead;

  static std::string info() {
    return "\\rate\\25000\\snaps\\20\\model\\multi\\head\\default\\color\\4\\handicap\\100"
           "\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1\\cg_autoReload\\1"
           "\\cg_autoactivate\\1";
  }

  template <class Stream>
  static void hands(const PlayHands& h, double now_s, const Stream& stream, net::RtcwCommand& cmd) {
    namespace gc = ge::classic;
    constexpr int8_t kFull = 127;
    if (now_s < h.fire_until) cmd.buttons |= gc::kRtcwButtonAttack;
    if (now_s < h.use_until) cmd.buttons |= gc::kRtcwButtonActivate;
    if (now_s < h.duck_until) cmd.up_move = -kFull;
    if (now_s < h.jump_until) cmd.up_move = kFull;
    // A key held is what ends a wait to come back.
    if (cmd.buttons != 0 || cmd.up_move != 0 || cmd.forward_move != 0 || cmd.right_move != 0)
      cmd.buttons |= uint8_t(gc::kRtcwButtonAny);
    cmd.weapon = uint8_t(h.key > 0 ? h.key : stream.newest.player.weapon);
  }

  static std::string state(const ge::classic::RtcwPlayerState& me) {
    namespace gc = ge::classic;
    constexpr size_t kScore = 0, kTeam = 3;  // of the kept values
    constexpr std::string_view kClasses[] = {"soldier", "medic", "engineer", "lieutenant"};
    if (me.move_type == gc::kRtcwMoveIntermission) return "at the end of the round";
    const int32_t team = me.persistant[kTeam];
    const bool waits = (me.move_flags & gc::kRtcwFlagLimbo) != 0;
    if (!waits && (me.move_flags & gc::kRtcwFlagFollow) != 0)
      return "watching client " + std::to_string(me.client);
    if (team != server::kRtcwTeamAxis && team != server::kRtcwTeamAllies) return "watching";
    std::string side = team == server::kRtcwTeamAxis ? "Axis " : "Allied ";
    const auto of = size_t(std::max(me.stats[gc::kRtcwStatPlayerClass], 0));
    side += of < std::size(kClasses) ? kClasses[of] : std::string_view("player");
    side += ", score " + std::to_string(me.persistant[kScore]);
    if (waits) return "waiting for the next wave, " + side;
    if (me.stats[gc::kRtcwStatHealth] <= 0) return "down, " + side;
    std::string text = "alive, health " + std::to_string(me.stats[gc::kRtcwStatHealth]) +
                       ", weapon " + std::to_string(me.weapon);
    if (me.weapon > 0 && me.weapon < gc::kRtcwMaxWeapons)
      text += " with " + std::to_string(me.ammo_clip[size_t(me.weapon)]);
    return text + ", " + side;
  }

  static std::string told(std::string_view command) {
    std::vector<std::string> words;
    ge::gen3::line_words(command, words);
    if (words.empty()) return "";
    const std::string& word = words[0];
    if (word == "map_restart") return "the level starts again";
    if (words.size() < 2) return "";
    for (const std::string_view line : {"print", "chat", "tchat", "lchat", "cp"})
      if (word == line) return ge::gen3::clean_text(hud::rtcw_say_told(words[1]));
    if (word != "cs" || words.size() < 3) return "";
    constexpr int32_t kTextStage = 36;  // where the round stands
    if (ge::gen3::packet_number(words[1]) != kTextStage) return "";
    switch (server::RtcwStage(
        ge::gen3::packet_number(ge::gen3::packet_info_value(words[2], "gamestate")))) {
      case server::RtcwStage::kFight:
        return "the round begins";
      case server::RtcwStage::kCounting:
      case server::RtcwStage::kWarmup:
        return "warmup";
      case server::RtcwStage::kShown:
        return "the round is over";
      case server::RtcwStage::kWaiting:
        return "waiting for players";
      default:
        return "";
    }
  }

  static ge::shooter::Vec3f place(const ge::classic::RtcwEntityState& e, int32_t at_ms) {
    float at[3];
    server::rtcw_path_at(e.pos, at_ms, at);
    return {at[0], at[1], at[2]};
  }
};

}  // namespace shooters_edge::labs
