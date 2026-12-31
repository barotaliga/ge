// Our TV node for Return to Castle Wolfenstein built (rtcw_tv_node.hpp).
//
// ge:summary Return to Castle Wolfenstein's TV node: how a viewer follows, the kit's parts made
// ge:keywords rtcw tv node relay face instantiate mark_followed left_out seat_info
// ge:skill net gen3
// ge:test tests/rtcw_tv_node_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_tv_node.hpp"

#include <algorithm>
#include <array>

#include "gen3/tv_demo_impl.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/net/gen3_tv_node.hpp"
#include "shooters_edge/net/gen3_tv_relay_impl.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace g3 = ge::gen3;

// The face sends the texts and the levels its own way, and no line of the match's shuts a viewer
// out.
bool RtcwTvNode::left_out(std::string_view line) {
  constexpr std::array kWords = {std::string_view("cs"),         std::string_view("bcs0"),
                                 std::string_view("bcs1"),       std::string_view("bcs2"),
                                 std::string_view("disconnect"), std::string_view("map_restart")};
  return std::ranges::find(kWords, line.substr(0, line.find_first_of(" \n"))) != kWords.end();
}

void RtcwTvNode::mark_followed(Player& ps) {
  ps.move_flags = (ps.move_flags & ~gc::kRtcwFlagLimbo) | gc::kRtcwFlagFollow;
}

void RtcwTvNode::nobody_followed(Player& ps, int slot) {
  ps.client = slot;
  ps.ground_entity = gc::kRtcwEntityNone;
  ps.move_type = gc::kRtcwMoveSpectator;
  ps.persistant[server::kRtcwKeptTeam] = server::kRtcwTeamSpectator;
}

std::string RtcwTvNode::chat_line(const std::string& name, const std::string& said) {
  return "chat \"^3[TV]^7 " + name + "^7:" + said + "\"";
}

std::string RtcwTvNode::seat_info(const std::string& name, const std::string& password) {
  std::string info;
  const auto add = [&info](std::string_view key, std::string_view value) {
    info.append("\\").append(key).append("\\").append(value);
  };
  add("name", name);
  add("snaps", "20");
  add("rate", "25000");
  if (!password.empty()) add("password", password);
  return info;
}

void RtcwTvNode::eye(const Stream& stream, const Shown& snap, int player, RtcwTvState& out) {
  g3::tv_from_eye<RtcwTvEye>(stream, snap, player, out);
}

bool RtcwTvNode::from_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& stream,
                           std::string& error) {
  g3::TvDemoNotes notes;
  return g3::tv_from_demo<RtcwTvEye>(recording, stream, notes, error);
}

// For whoever runs a relay without the node: a test, a lab.
template void gen3_tv_relay_open(RtcwTvRelay&, ge::net::Transport&, ge::net::Transport&,
                                 const ge::net::Address&, const Gen3TvRelayConfig&, int64_t);
template void gen3_tv_relay_serve_wire(RtcwTvRelay&, ge::net::Transport&, int);
template void gen3_tv_relay_update(RtcwTvRelay&, int64_t);

bool rtcw_tv_open(const TvOpen& asked, ModuleTv& out, std::string& said, std::string& error,
                  std::string& next) {
  return gen3_tv_open<RtcwTvNode>(asked, out, said, error, next);
}

}  // namespace shooters_edge::net
