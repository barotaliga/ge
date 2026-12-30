// ge:summary The QuakeWorld relays' recording names read into mode, sides, map and date for the hub
// ge:keywords hub relay-demos mvd demo-name sides map date
// ge:skill net
// ge:test tests/shooters_edge_hub_relay_names_test.cpp
#include "shooters_edge/hub/relay_names.hpp"

#include <utility>

#include "shooters_edge/classic/content/recording_name.hpp"

namespace shooters_edge::hub {

bool relay_demo_name(std::string_view name, ge::hub::RelayDemoRow& out) {
  // Only QuakeWorld's community has such relays, and their recordings are multiview ones.
  if (name.find(".mvd") != std::string_view::npos && name.find(".mvd2") == std::string_view::npos)
    out.game = "q1";
  ge::classic::RecordingNameParts p;
  if (!ge::classic::read_relay_name(name, p)) return false;
  out.mode = std::move(p.mode);
  out.map = std::move(p.map);
  out.sides = std::move(p.sides);
  out.time_s = p.time_s;
  return true;
}

namespace {

struct Ending {
  std::string_view end, game;
};
constexpr Ending kEndings[] = {
    {".dem", "q1"},     {".qwd", "q1"},   {".mvd", "q1"},   {".dm2", "q2"},     {".mvd2", "q2"},
    {".dm_68", "q3"},   {".dm_67", "q3"}, {".dm_66", "q3"}, {".dm_60", "rtcw"},  // a multiplayer
                                                                                 // match
    {".dm_49", "rtcw"},                                                          // the campaign
};

}  // namespace

std::string_view recording_game(std::string_view name) {
  if (name.ends_with(".gz")) name.remove_suffix(3);
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos) return "";
  for (const Ending& e : kEndings)
    if (name.substr(dot) == e.end) return e.game;
  return "";
}

std::vector<std::string> recording_endings() {
  std::vector<std::string> out;
  for (const Ending& e : kEndings) out.emplace_back(e.end);
  return out;
}

}  // namespace shooters_edge::hub
