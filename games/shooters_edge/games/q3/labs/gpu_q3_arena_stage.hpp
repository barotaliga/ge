// TEAM ARENA'S BLASTS STAGED FOR A LAB'S PICTURE: the events its holdables and obelisks send,
// started where the scene's first figure stands and aged to the frame, through the client's own
// effects (shooters_edge/games/q3/client/q3_effects.hpp), so the frame draws them as a match would.
//
//   std::string error;
//   if (!lm::stage_arena("blast:1200,hit:300", scene, error)) fail(error);
//
// Each word is `<what>:<ms>`, how long before the frame it happened:
//
//   blast    a kamikaze gone off           hit      a shot met an invulnerability sphere
//   juiced   a sphere's holder juiced      obelisk  an obelisk destroyed (its foot under him)
//
// ge:summary Lab helper: Team Arena's blasts staged at a scene's figure, aged to the frame
// ge:keywords lab q3 team-arena kamikaze-blast juiced shield-impact obelisk-explode stage_arena
// ge:skill classic labs
#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace ge::classic::labs {

inline bool stage_arena(std::string_view words, shooters_edge::client::Q3Scene& scene,
                        std::string& error) {
  namespace cl = shooters_edge::client;
  if (words.empty()) return true;
  if (scene.figures.empty()) {
    error = "there is no figure to stage Team Arena's blasts at";
    return false;
  }
  struct Named {
    std::string_view word;
    int32_t event;
  };
  constexpr Named kEvents[] = {{"blast", kQ3EvKamikaze},
                               {"hit", kQ3EvInvulnerabilityImpact},
                               {"juiced", kQ3EvJuiced},
                               {"obelisk", kQ3EvObeliskExplode}};
  std::vector<cl::Q3LiveEffect> live;
  while (!words.empty()) {
    const size_t comma = words.find(',');
    const std::string_view word = words.substr(0, comma);
    words = comma == std::string_view::npos ? std::string_view{} : words.substr(comma + 1);
    const size_t colon = word.find(':');
    const Named* named = nullptr;
    for (const Named& n : kEvents)
      if (word.substr(0, colon) == n.word) named = &n;
    if (named == nullptr || colon == std::string_view::npos) {
      error = "'" + std::string(word) + "' is not blast:, hit:, juiced: or obelisk: and its ms";
      return false;
    }
    cl::Q3EffectAsk ask;
    ask.event = named->event;
    ask.at = scene.figures[0].origin;
    ask.angles = {90, scene.figures[0].pose.view[1], 0};  // a hit facing its holder's way
    const int32_t ago = std::atoi(std::string(word.substr(colon + 1)).c_str());
    cl::q3_effects_start(ask, scene.time_ms - ago, live);
  }
  cl::q3_effects_show(live, scene.time_ms, scene);
  return true;
}

}  // namespace ge::classic::labs
