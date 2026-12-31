// engine/hub/side_panel.hpp: the panel's tabs start hidden with the scores showing, the log says
// which letters it takes, and `/side` draws a record's scores, escaped, and refuses what is none.
//
// ge:summary Test: the panel beside the hub's picture and the board of a viewer's own scores
// ge:keywords test hub side-panel tabs scores log-tab side_answer
// ge:skill net testing
#include "hub/side_panel.hpp"

#include <string>

#include "check.hpp"
#include "hub/page_parts.hpp"
#include "net/status.hpp"

using namespace ge::hub;

namespace {
bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}
}  // namespace

TEST(the_panel_and_a_viewers_own_scores) {
  GameSkin skin;
  const std::string own = side_panel(side_empty("<p>x</p>"), "g1", &skin);
  CHECK(has(own, "data-game=\"g1\" data-letters=\"own\""));
  CHECK(has(own, "role=\"tablist\" hidden"));
  CHECK(has(own, "<div id=\"live-score\"><p>x</p></div>"));
  skin.tint = true;
  CHECK(has(side_panel(side_empty(), "", &skin), "data-letters=\"tint\""));
  CHECK(has(side_panel(side_empty(), "", nullptr), "data-letters=\"\""));

  const HubSpec spec;
  ge::net::Status s;
  s.map = "tower";
  s.players.push_back({"a<b>", "", 17});
  uint8_t bytes[512];
  const size_t n = ge::net::status_write(s, bytes, sizeof bytes);
  std::string hex;
  for (size_t i = 0; i < n; i++) {
    hex += "0123456789abcdef"[bytes[i] >> 4];
    hex += "0123456789abcdef"[bytes[i] & 15];
  }
  Answer a;
  CHECK(!side_answer(spec, nullptr, "/sides", a));
  CHECK(side_answer(spec, nullptr, "/side?game=g1&r=" + hex, a));
  CHECK(a.code == 200);
  CHECK(has(a.body, "id=\"live-score\"") && has(a.body, "a&lt;b&gt;") && has(a.body, "17"));
  CHECK(side_answer(spec, nullptr, "/side?r=" + hex.substr(0, 20), a));
  CHECK(a.code == 400);
  CHECK(side_answer(spec, nullptr, "/side?r=xx", a));
  CHECK(a.code == 400);
}
