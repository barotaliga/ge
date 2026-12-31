// QUAKE III ARENA'S WORDS for the script player (labs/gen3_script_player.hpp): what a player of the
// game joins with, what his keys are to it, how he is as text, which of the server's commands are
// worth a line, and his moves foreseen by the game's own run ahead (games/q3/net/q3_predict.hpp).
//
// FORESEEING NEEDS THE LEVEL'S BRUSHES, read off the packs named (`Q3PlayMaps::files`); without
// them a player walks as well and nothing is foreseen. It goes by the game's own rules: on a
// server that wears another game's physics it is wrong by what those differ.
//
// ge:summary Quake III Arena's table for the script player: hands, state as text, told lines,
// ge:summary its run ahead over the packs' maps
// ge:keywords q3 script-player q3playgame play-script foreseen run-ahead told-lines state-text
// ge:skill net labs
// ge:test tests/shooters_edge_q3_script_player_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/q3/defs/q3_config_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_predict.hpp"
#include "shooters_edge/labs/gen3_script_player.hpp"

namespace shooters_edge::labs {

struct Q3PlayMaps {
  std::function<bool(std::string_view path, std::string& bytes)> files;  // the packs' files
  std::map<std::string, std::shared_ptr<const ge::bsp::Map>, std::less<>> read;
};

struct Q3PlayAhead {
  std::shared_ptr<const ge::bsp::Map> map;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  std::unique_ptr<net::Q3SolidWorld> solids;
  std::unique_ptr<net::Q3Predict> run;
  int64_t answered = 0, missed = 0;  // on the levels before this one
  double worst_before = 0;

  int64_t answers() const { return answered + (run ? run->answers : 0); }
  int64_t misses() const { return missed + (run ? run->misses : 0); }
  double worst() const { return std::max(worst_before, run ? double(run->worst_miss) : 0.0); }

  // The level the server told of made ready. False: nothing is foreseen on it, `why` saying so
  // ("" when no packs were given at all).
  bool level(const net::Q3ClientEnd& end, Q3PlayMaps& maps, std::string& why) {
    answered = answers();
    missed = misses();
    worst_before = worst();
    run.reset();
    if (!maps.files) return false;
    const auto& strings = end.stream.game.strings;
    const std::string& info = strings[size_t(net::kQ3CsServerInfo)];
    const std::string name = ge::gen3::packet_info_value(info, "mapname");
    std::shared_ptr<const ge::bsp::Map>& known = maps.read[name];
    if (!known) {
      std::string file;
      if (!maps.files("maps/" + name + ".bsp", file)) {
        why = "the packs hold no map " + name;
        return false;
      }
      auto read = std::make_shared<ge::bsp::Map>();
      const std::vector<uint8_t> bytes(file.begin(), file.end());
      if (!ge::bsp::read_bsp(bytes, read.get(), &why)) return false;
      known = std::move(read);
    }
    map = known;
    tracer = std::make_unique<ge::bsp::BrushTracer>(*map, ge::bsp::TraceRules::q3);
    solids = std::make_unique<net::Q3SolidWorld>();
    solids->map = server::q3_brush_collide(*tracer);
    run = std::make_unique<net::Q3Predict>();
    run->solids = solids.get();
    run->world = solids->world();
    run->game_type = ge::gen3::packet_number(ge::gen3::packet_info_value(info, "g_gametype"));
    return true;
  }
  bool step(const net::Q3ClientEnd& end, double dt) {
    ge::shooter::Vec3f drawn;
    return run && net::q3_predict_step(*run, end, dt, drawn) && run->predicted;
  }
};

struct Q3PlayGame {
  using End = net::Q3EndGame;
  using Maps = Q3PlayMaps;
  using Ahead = Q3PlayAhead;

  static std::string info() {
    return "\\rate\\25000\\snaps\\20\\model\\sarge\\headmodel\\sarge\\handicap\\100\\color1\\4"
           "\\color2\\5\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1\\teamtask\\0";
  }

  static void hands(const PlayHands& h, double now_s, const net::Q3ServerStream& stream,
                    net::Q3Command& cmd) {
    namespace gc = ge::classic;
    if (now_s < h.fire_until) cmd.buttons |= gc::kQ3ButtonAttack;
    if (now_s < h.use_until) cmd.buttons |= gc::kQ3ButtonUseHoldable;
    if (now_s < h.duck_until) cmd.up_move = -127;
    if (now_s < h.jump_until) cmd.up_move = 127;
    cmd.weapon = uint8_t(h.key > 0 ? h.key : stream.newest.player.weapon);
  }

  static std::string state(const ge::classic::Q3PlayerState& me) {
    namespace gc = ge::classic;
    if (me.persistant[gc::kQ3PersTeam] == gc::kQ3TeamSpectator) return "watching";
    if (me.move_type == gc::kQ3MoveIntermission) return "at the end of the match";
    const std::string score = ", score " + std::to_string(me.persistant[gc::kQ3PersScore]);
    if (me.stats[gc::kQ3StatHealth] <= 0) return "dead" + score;
    std::string text = "alive, health " + std::to_string(me.stats[gc::kQ3StatHealth]) + ", armor " +
                       std::to_string(me.stats[gc::kQ3StatArmor]) + ", weapon " +
                       std::to_string(me.weapon);
    if (me.weapon > 0 && me.weapon < gc::kQ3MaxWeapons && me.ammo[me.weapon] >= 0)
      text += " with " + std::to_string(me.ammo[me.weapon]);
    if (me.persistant[gc::kQ3PersTeam] == gc::kQ3TeamRed) text += ", red";
    if (me.persistant[gc::kQ3PersTeam] == gc::kQ3TeamBlue) text += ", blue";
    return text + score;
  }

  static std::string told(std::string_view command) {
    std::vector<std::string> words;
    ge::gen3::line_words(command, words);
    if (words.empty()) return "";
    const std::string& word = words[0];
    if (word == "map_restart") return "the level starts again";
    if (words.size() < 2) return "";
    if (word == "print" || word == "chat" || word == "tchat" || word == "cp")
      return ge::gen3::clean_text(words[1]);
    if (word != "cs") return "";
    const int32_t which = ge::gen3::packet_number(words[1]);
    const std::string value = words.size() > 2 ? words[2] : std::string();
    if (which == server::kQ3CsWarmup) return value.empty() ? "warmup over" : "warmup " + value;
    if (which == server::kQ3CsIntermission && value == "1") return "the match is over";
    return "";
  }

  static ge::shooter::Vec3f place(const net::Q3EntityState& e, int32_t at_ms) {
    return ge::classic::q3_at(e.pos, at_ms);
  }
};

}  // namespace shooters_edge::labs
