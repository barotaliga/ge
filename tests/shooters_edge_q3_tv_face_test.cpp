// Quake III Arena's TV face (games/q3/net/q3_tv_face.hpp): a client of the game's own protocol
// joins the face, is given the match's level under the face's id with no file check, sees the match
// through the first player's eyes, takes the next with the fire button, hears the lines told to
// everyone and to the player it follows, is given a new level when the match changes its own,
// and is turned away without the face's password.
//
// ge:summary Tests of Quake III Arena's TV face: a stock client watches a broadcast state
// ge:keywords q3 tv face viewer follow fire next-player lines new-level password test
// ge:skill net replay
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_tv_face.hpp"

using namespace shooters_edge::net;

namespace {
namespace gn = ge::net;
namespace gc = ge::classic;

// Two players (slots 0 and 3), a rocket everyone sees and a mark for player 3 alone.
Q3TvState match(int server_id) {
  Q3TvState s;
  s.server_time = 1000;
  s.strings[kQ3CsServerInfo] = "\\mapname\\hall\\sv_hostname\\The match's\\fraglimit\\20";
  s.strings[kQ3CsSystemInfo] =
      "\\sv_serverid\\" + std::to_string(server_id) + "\\sv_pure\\1\\sv_cheats\\0";
  s.strings[40] = "models/rocket.md3";
  for (const int n : {0, 3}) {
    s.players[size_t(n)].present = true;
    Q3PlayerState& ps = s.players[size_t(n)].state;
    ps.client = n;
    ps.origin[0] = float(100 * (n + 1));
    ps.origin[2] = 24;
    ps.stats[gc::kQ3StatHealth] = 100 - n;
    ps.ground_entity = kQ3EntityNone;
    Q3TvEntity& body = s.entities[size_t(n)];
    body.present = true;
    body.state.number = n;
    body.state.client = n;
    body.state.origin[0] = ps.origin[0];
  }
  s.entities[70].present = true;
  s.entities[70].state.number = 70;
  s.entities[70].state.origin[1] = 512;
  s.entities[71].present = true;
  s.entities[71].audience = Q3TvFor::only;
  s.entities[71].client = 3;
  s.entities[71].state.number = 71;
  return s;
}

struct Table {
  gn::SimNetwork net = gn::make_sim_network(2, {});
  gn::Transport port, mine;
  Q3TvFace face;
  Q3TvState state = match(7);
  std::unique_ptr<Q3Join> join = std::make_unique<Q3Join>();
  int64_t now_us = 0;
  int32_t buttons = 0;
  std::vector<std::string> heard;
  std::string refused;

  explicit Table(const Q3TvFaceConfig& config = {}) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
    q3_tv_face_start(face, config, [this](const gn::Address& to, std::span<const uint8_t> d) {
      gn::transport_send(port, to, d.data(), d.size(), now_us);
    });
    q3_tv_face_show(face, state);
  }
  void connect(const std::string& more = "") {
    Q3ClientConfig cc;
    cc.info = "\\name\\Viewer\\rate\\25000\\snaps\\20" + more;
    q3_join_start(*join, mine, cc, gn::sim_address(0, kPortQ3), false, 3, now_us);
  }
  // The match stepped twenty times a second, the players walking along x.
  void run(double seconds) {
    const int64_t until = now_us + int64_t(seconds * 1e6);
    while (now_us < until) {
      now_us += 5000;
      const int32_t now = int32_t(now_us / 1000);
      gn::sim_advance(net, now_us);
      uint8_t bytes[2048];
      gn::Address from;
      for (int n; (n = gn::transport_receive(port, bytes, sizeof bytes, from, now_us)) > 0;)
        q3_tv_face_receive(face, from, {bytes, size_t(n)}, now);
      if (now % 50 == 0) {
        state.server_time += 50;
        state.lines.clear();
        for (const int n : {0, 3}) state.players[size_t(n)].state.origin[0] += 2;
        q3_tv_face_show(face, state);
      }
      q3_tv_face_frame(face, now);
      q3_join_frame(*join, now_us);
      for (const Q3ClientEvent& e : join->end.events) {
        if (e.kind == Q3ClientEvent::Kind::command) heard.push_back(e.text);
        if (e.kind == Q3ClientEvent::Kind::refused) refused = e.text;
      }
      join->end.events.clear();
      if (join->end.stage >= Q3ClientStage::primed && now % 10 == 0) {
        Q3Command move = {};
        move.server_time = now;
        move.buttons = buttons;
        q3_client_move(join->end, move, now);
      }
      q3_join_flush(*join, now_us);
    }
  }
  // A line told once, in the match's next step.
  void say(int client, const std::string& text) {
    state.lines.push_back({client, text});
    state.server_time += 50;
    q3_tv_face_show(face, state);
    state.lines.clear();
  }
  bool heard_line(const std::string& text) const {
    return std::find(heard.begin(), heard.end(), text) != heard.end();
  }
  const Q3Snapshot& newest() const { return join->end.stream.newest; }
  bool sees(int number) const {
    const Q3ServerStream& s = join->end.stream;
    for (int i = 0; i < s.newest.entity_count; i++)
      if (s.entity(s.newest, i).number == number) return true;
    return false;
  }
};

TEST(a_viewer_is_given_the_level_and_sees_the_match_through_the_first_players_eyes) {
  Table t;
  t.connect();
  t.run(2);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  const std::vector<std::string>& strings = t.join->end.stream.game.strings;
  CHECK(ge::gen3::packet_info_value(strings[kQ3CsServerInfo], "mapname") == "hall");
  CHECK(ge::gen3::packet_info_value(strings[kQ3CsServerInfo], "sv_hostname") ==
        "Shooter's Edge TV");
  CHECK(ge::gen3::packet_info_value(strings[kQ3CsSystemInfo], "sv_pure") == "0");
  CHECK(ge::gen3::packet_info_value(strings[kQ3CsSystemInfo], "sv_serverid") ==
        std::to_string(t.face.end.server_id));
  CHECK(ge::gen3::packet_info_value(strings[kQ3CsSystemInfo], "sv_serverid") != "7");
  CHECK(strings[40] == "models/rocket.md3");
  const Q3PlayerState& ps = t.newest().player;
  CHECK(t.newest().valid && ps.client == 0 && (ps.move_flags & gc::kQ3MfFollow) != 0);
  CHECK(ps.stats[gc::kQ3StatHealth] == 100);
  CHECK(ps.origin[0] > 150 && ps.origin[0] <= t.state.players[0].state.origin[0]);
  // The other player and the rocket, not the followed player's own body or another's mark.
  CHECK(t.sees(3) && t.sees(70) && !t.sees(0) && !t.sees(71));
  CHECK(q3_tv_face_viewers(t.face) == 1);
  CHECK(t.join->end.snapshots > 25);
}

TEST(the_fire_button_takes_the_next_player_and_follow_takes_one_by_number) {
  Table t;
  t.connect();
  t.run(1.5);
  t.buttons = gc::kQ3ButtonAttack;
  t.run(0.5);
  CHECK(t.newest().player.client == 3);
  CHECK(t.sees(0) && t.sees(71) && !t.sees(3));
  t.run(0.5);  // held: no second switch
  CHECK(t.newest().player.client == 3);
  t.buttons = 0;
  t.run(0.2);
  t.buttons = gc::kQ3ButtonAttack;
  t.run(0.5);
  CHECK(t.newest().player.client == 0);
  t.buttons = 0;
  q3_client_command(t.join->end, "follow 3");
  t.run(0.5);
  CHECK(t.newest().player.client == 3);
  q3_client_command(t.join->end, "follow 9");  // nobody there: stays
  t.run(0.5);
  CHECK(t.newest().player.client == 3);
  // The followed player leaves the match: the viewer is moved to one still in.
  t.state.players[3] = Q3TvPlayer{};
  t.state.entities[3] = Q3TvEntity{};
  t.run(0.5);
  CHECK(t.newest().player.client == 0);
}

TEST(lines_reach_everyone_or_the_followers_of_the_player_they_were_for) {
  Table t;
  t.connect();
  t.run(1.5);
  t.say(-1, "print \"The match is on.\\n\"");
  t.say(3, "cp \"You have the flag\"");
  t.say(0, "cp \"Your flag was taken\"");
  t.say(-1, "cs 40 models/other.md3");  // the string itself goes by the end's own means
  t.run(0.5);
  CHECK(t.heard_line("print \"The match is on.\\n\""));
  CHECK(t.heard_line("cp \"Your flag was taken\""));
  CHECK(!t.heard_line("cp \"You have the flag\""));
  CHECK(!t.heard_line("cs 40 models/other.md3"));
  // A string that changes is told once, by its number.
  t.state.strings[40] = "models/other.md3";
  t.run(0.5);
  CHECK(t.join->end.stream.game.strings[40] == "models/other.md3");
  // A viewer's say comes back to the viewers under the face's mark.
  q3_client_command(t.join->end, "say good game all");
  t.run(0.5);
  CHECK(t.heard_line("chat \"[TV] Viewer^7: good game all\""));
}

TEST(a_new_level_of_the_match_is_given_to_the_viewer_as_a_new_level) {
  Table t;
  t.connect();
  t.run(1.5);
  CHECK(t.join->end.game_states == 1);
  const int32_t before = t.face.end.server_id;
  Q3TvState next = match(8);
  next.strings[kQ3CsServerInfo] = "\\mapname\\yard";
  next.server_time = 200;
  t.state = next;
  t.run(2);
  CHECK(t.face.levels == 2 && t.face.end.server_id != before);
  CHECK(t.join->end.game_states == 2 && t.join->end.stage == Q3ClientStage::active);
  CHECK(ge::gen3::packet_info_value(t.join->end.stream.game.strings[kQ3CsServerInfo], "mapname") ==
        "yard");
  CHECK(t.newest().player.client == 0 && t.newest().server_time > 200);
}

TEST(a_face_with_a_password_turns_away_a_viewer_without_it_in_a_players_words) {
  Q3TvFaceConfig config;
  config.password = "letmein";
  Table t(config);
  t.connect();
  t.run(1);
  CHECK(t.join->end.stage < Q3ClientStage::primed);
  CHECK_MSG(t.refused.find("password") != std::string::npos, t.refused);
  CHECK(t.refused.find("next:") == std::string::npos && t.refused.find('`') == std::string::npos);
  Table with(config);
  with.connect("\\password\\letmein");
  with.run(2);
  CHECK(with.join->end.stage == Q3ClientStage::active);
}

TEST(with_nobody_in_the_match_a_viewer_waits_as_a_spectator) {
  Table t;
  t.state.players[0] = t.state.players[3] = Q3TvPlayer{};
  t.state.entities[0] = t.state.entities[3] = Q3TvEntity{};
  t.connect();
  t.run(2);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(t.newest().valid && t.newest().player.move_type == gc::kQ3MoveSpectator);
  CHECK((t.newest().player.move_flags & gc::kQ3MfFollow) == 0);
  CHECK(t.sees(70));
}

}  // namespace
