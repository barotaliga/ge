// Whom the picture follows, asked for on the page: the page's word read (follow.hpp).
//
// ge:summary The page's ask for whom to follow read: auto, by hand, or a player's name in hex
// ge:keywords read_follow_ask follow-player hex-name
// ge:skill net
// ge:test tests/web_follow_test.cpp
#include "web/follow.hpp"

namespace ge::web {

FollowAsk read_follow_ask(std::string_view text) {
  if (text == "auto") return {FollowAsk::Kind::automatic, ""};
  if (text == "hand") return {FollowAsk::Kind::by_hand, ""};
  const auto digit = [](char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
  };
  FollowAsk a;
  if (text.empty() || text.size() % 2 != 0) return a;
  for (size_t i = 0; i < text.size(); i += 2) {
    const int hi = digit(text[i]), lo = digit(text[i + 1]);
    if (hi < 0 || lo < 0) return {};
    a.name += static_cast<char>(hi * 16 + lo);
  }
  a.kind = FollowAsk::Kind::player;
  return a;
}

}  // namespace ge::web
