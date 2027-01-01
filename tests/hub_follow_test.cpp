// engine/hub/follow.hpp: the Auto button waits hidden among the controls over the picture, and the
// pages with scores beside a picture carry the script that makes the names follow. What they do in
// a browser is tried there (docs/hub.md § Whom the picture follows).
//
// ge:summary Test: the hub's Auto button hidden among the picture's controls; names as buttons
// ge:keywords test hub follow auto-track track_button scoreboard who
// ge:skill net testing
#include "hub/follow.hpp"

#include <string>

#include "check.hpp"
#include "hub/board.hpp"
#include "hub/picture_buttons.hpp"
#include "hub/spec.hpp"
#include "net/status.hpp"

using namespace ge::hub;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }
}  // namespace

TEST(the_auto_button_waits_with_the_controls_over_the_picture) {
  const std::string h = picture_tools(HubSpec{}, "");
  const size_t at = h.find("id=\"track\"");
  CHECK(at != h.npos && h.find("hidden", at) < h.find("</button>", at));
  CHECK(h.find("id=\"sizes\"") < at && at < h.find("id=\"fullscreen\""));
}

TEST(a_plain_table_s_names_can_take_the_keyboard) {
  ge::net::Status s;
  ge::net::StatusPlayer p;
  p.name = "high";
  s.players = {p};
  const std::string h = side_scores(HubSpec{}, s, "", nullptr);
  CHECK(has(h, "data-p=\"68696768\"><td><span class=\"who\">high</span>"));
}
