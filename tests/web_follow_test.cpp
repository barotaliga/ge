// engine/web/follow.hpp: the page's word for whom to follow, read: auto, by hand, a name whatever
// its bytes; nonsense asks for nothing.
//
// ge:summary Test: the hub page's ask for whom to follow: auto, by hand, a name in hex, nonsense
// ge:keywords test web follow auto-track read_follow_ask
// ge:skill net testing
#include "web/follow.hpp"

#include "check.hpp"

using ge::web::FollowAsk;
using ge::web::read_follow_ask;

TEST(the_page_asks_for_auto_for_hand_or_for_a_name) {
  CHECK(read_follow_ask("auto").kind == FollowAsk::Kind::automatic);
  CHECK(read_follow_ask("hand").kind == FollowAsk::Kind::by_hand);
  const FollowAsk a = read_follow_ask("68c969");  // a classic name is no UTF-8
  CHECK(a.kind == FollowAsk::Kind::player && a.name == "h\xC9i");
}

TEST(nonsense_asks_for_nothing) {
  for (const char* bad : {"", "6", "6g", "AUTO", "68 9", "6869z0"}) {
    const FollowAsk a = read_follow_ask(bad);
    CHECK(a.kind == FollowAsk::Kind::nothing && a.name.empty());
  }
}
