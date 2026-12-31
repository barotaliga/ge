// Return to Castle Wolfenstein's player watching a scene (games/rtcw/server/rtcw_game_camera.hpp):
// held and unharmed, shown what the camera sees, free to skip it, and saved after it where he
// began.
//
// ge:summary Tests: Return to Castle Wolfenstein's scene cameras in the single player rules
// ge:keywords rtcw camera cutscene startcam stopcam skip current save test
// ge:skill shooter camera testing
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

namespace {

using namespace rtcw_hall;

constexpr std::string_view kScript =
    "player\n{\n  trigger show\n  {\n    startcamblack cellar.camera\n    startcam attic\n  }\n"
    "  trigger cameraInterrupt\n  {\n    stopcam\n  }\n}\n";

struct Scene : Hall {
  Scene()
      : Hall({{R"("classname" "ai_trigger" "ainame" "player" "target" "show")", true}}, kScript) {
    stand(100);
  }
  bool types(const std::vector<std::string_view>& words) {
    return sv::rtcw_camera_told(*r, 0, words);
  }
  // The place in `out` of a text sent, -1 when it was not.
  int64_t sent(std::string_view text) const {
    const auto at = std::find_if(r->out.begin(), r->out.end(),
                                 [&](const sv::RtcwClientText& t) { return t.text == text; });
    return at == r->out.end() ? -1 : at - r->out.begin();
  }
  gc::RtcwPlayerState& player() { return r->game.clients[0]; }
  sv::RtcwEnt& camera() { return r->game.ents[size_t(r->camera.entity)]; }
};

}  // namespace

TEST(a_script_sends_the_player_a_camera_and_calls_it_back) {
  Scene t;
  t.r->campaign.calls.push_back({"player", "show"});
  t.stand(100);
  CHECK(t.sent("startCam cellar.camera 1") >= 0);
  CHECK(t.sent("startCam attic 0") > t.sent("startCam cellar.camera 1"));

  CHECK(t.types({"cameraInterrupt"}));
  t.stand(100);
  CHECK(t.sent("stopCam") < 0);  // no scene is on
  CHECK(t.types({"startCamera"}) && t.types({"cameraInterrupt"}));
  t.stand(100);
  CHECK(t.sent("stopCam") >= 0 && sv::rtcw_watches(*t.r));  // until the client says so
}

TEST(a_player_who_watches_is_held_and_not_harmed) {
  Scene t;
  CHECK(!sv::rtcw_watches(*t.r) && !t.types({"say", "hello"}));
  CHECK(t.types({"startCamera"}) && sv::rtcw_watches(*t.r));
  CHECK(!sv::rtcw_save_problem(*t.r).empty());
  gc::RtcwCommand walks;
  walks.forward_move = 127;
  walks.buttons = gc::kRtcwButtonActivate;
  walks = sv::rtcw_held_command(*t.r, 0, walks);
  CHECK(walks.forward_move == 0 && walks.buttons == 0);
  CHECK(t.player().move_type == gc::kRtcwMoveFreeze);
  const int32_t health = t.player().stats[gc::kRtcwStatHealth];
  sv::rtcw_harm(*t.r, {.target = 0, .attacker = 0, .damage = 40, .cause = gc::kRtcwDeathUnknown});
  CHECK(t.player().stats[gc::kRtcwStatHealth] == health);

  t.stand(100);
  CHECK(t.types({"stopCamera"}) && !sv::rtcw_watches(*t.r));
  CHECK((t.player().entity_flags & gc::kRtcwFlagViewingCamera) == 0);
  t.stand(50);
  CHECK(t.player().move_type == gc::kRtcwMoveNormal && sv::rtcw_save_problem(*t.r).empty());
}

TEST(a_player_who_watches_is_a_point_to_what_he_stands_in) {
  // A trigger he only just reached would else go off again and again under him.
  Scene t;
  const auto& body = t.r->game.ents[0].r;
  CHECK(body.mins.x < 0 && body.maxs.z > 0);
  CHECK(t.types({"startCamera"}));
  t.stand(100);
  CHECK(body.mins.x == 0 && body.maxs.x == 0 && body.maxs.z == 0);
  CHECK(t.types({"stopCamera"}));
  t.stand(100);
  CHECK(body.mins.x < 0 && body.maxs.z > 0);
}

TEST(a_scene_cut_short_while_the_level_opens_lets_the_player_go) {
  Scene t;
  CHECK(t.types({"startCamera"}));
  t.stand(50);
  t.r->campaign.mission.leaving = sv::RtcwLeaving::kSave;
  CHECK(t.types({"stopCamera"}));
  t.stand(50);
  CHECK(t.player().move_type == gc::kRtcwMoveNormal);
}

TEST(the_snapshot_sees_from_where_the_camera_is) {
  Scene t;
  CHECK(t.types({"startCamera"}));
  CHECK(t.types({"setCameraOrigin", "300", "-20", "80.5"}));
  CHECK(t.types({"setCameraOrigin", "nan", "0", "0"}) && t.types({"setCameraOrigin", "1"}));
  t.stand(50);
  const sv::RtcwEnt& e = t.camera();
  CHECK(e.r.linked && e.r.sv_flags == sv::kRtcwSvPortal && e.s.type == sv::kRtcwTypeCamera);
  CHECK(e.s.origin2[0] == 300 && e.s.origin2[1] == -20 && e.s.origin2[2] == 80.5f);
  CHECK(e.r.origin.z == t.player().origin[2]);
  const int32_t number = t.r->camera.entity;
  CHECK(t.types({"startCamera"}) && t.r->camera.entity == number);
  CHECK(t.types({"stopCamera"}));
  CHECK(!t.r->game.ents[size_t(number)].r.linked);
}

TEST(a_scene_watched_where_the_player_began_is_saved_behind_him) {
  Scene t;
  CHECK(t.types({"startCamera"}) && t.types({"stopCamera"}));
  CHECK(t.r->saves.size() == 1 && t.r->saves[0].slot == "current");
  t.r->saves.clear();
  CHECK(t.types({"stopCamera"}) && t.r->saves.empty());

  t.player().origin[0] = 600;
  t.stand(100);
  CHECK(t.types({"startCamera"}) && t.types({"stopCamera"}) && t.r->saves.empty());
}
