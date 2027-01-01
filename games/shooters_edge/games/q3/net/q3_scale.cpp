// Quake III Arena served as people come (`sesv --scale`, net/scale_games.hpp): what strangers ask
// its port, so the port answers while no server runs. Browsers ask `getinfo` and `getstatus` with a
// word of theirs that comes back in the answer; the connect is packed from its ninth letter on, so
// the number in it is read and changed through `recode`.
//
// ge:summary Quake III Arena's row for `sesv --scale`: its port, what it is asked, its TV's words
// ge:keywords q3 scale sleep on-demand scale_games getchallenge status browser
// ge:skill net shooter
// ge:test tests/shooters_edge_scale_games_test.cpp
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/adaptive.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace shooters_edge::net {
namespace {

constexpr std::string_view kConnect = SE_OOB "connect ";
constexpr size_t kInfoRoom = 16384;  // the most a packed connect unpacks to

bool recode(bool pack, const std::string& in, std::string& out) {
  if (!in.starts_with(kConnect) || in.size() == kConnect.size()) return false;
  const std::span<const uint8_t> tail{reinterpret_cast<const uint8_t*>(in.data()) + kConnect.size(),
                                      in.size() - kConnect.size()};
  bool cut = false;
  const std::vector<uint8_t> turned =
      pack ? ge::gen3::adaptive_pack(tail) : ge::gen3::adaptive_unpack(tail, kInfoRoom, cut);
  if (cut) return false;
  out.assign(kConnect);
  out.append(turned.begin(), turned.end());
  return true;
}

}  // namespace

ge::server::ScaleEntry q3_scale() {
  using ge::server::SleepAsk;
  static constexpr SleepAsk kAsks[] = {
      {SE_OOB "getinfo"},
      {SE_OOB "getstatus"},
      {SE_OOB "getinfo ", true},
      {SE_OOB "getstatus ", true},
  };
  static const std::string native = native_ask_words("getchallenge");
  static const std::array<SleepAsk, 3> challenges{
      {{SE_OOB "getchallenge"}, {native}, {SE_OOB "getchallenge ", false, true}}};
  static const ge::server::SleepTalk talk{
      .asks = kAsks,
      .challenges = challenges,
      .join = kConnect,
      .refuse_head = SE_OOB "print\n",
      .refuse_tail = "\n",
      .recode = recode,
      .protocol = native_protocol(),
  };
  return {.id = "q3",
          .title = "Quake III Arena",
          .port = kPortQ3,
          .args = "+set fs_basegame q3",
          .sleep = &talk,
          .tv =
              "setv +set fs_basegame q3 --server={server} --port={port} --web={web} "
              "--match-of={public}",
          .tv_feed = "+set sv_tvport {feed}",
          .forward = "sefwd --server={server} --port={port}",
          .proxy = "seproxy far --allow={server} --port={port}"};
}

}  // namespace shooters_edge::net
