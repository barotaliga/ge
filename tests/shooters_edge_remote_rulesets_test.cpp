// games/shooters_edge/net/remote_rulesets.hpp: the window's ruleset follows the loaded game's
// book, is locked while joined, and the match-only refusals hold while the player plays (joined,
// not watching, the server's status not Standby).
//
// ge:summary Test: the ruleset on a server joined: the book, the lock while joined, playing
// ge:keywords test ruleset rulesets remote playing standby f_ruleset
// ge:skill net testing
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/net/remote.hpp"

namespace cn = shooters_edge::net;

namespace {

bool printed(const ge::console::Console& c, const std::string& text) {
  for (const std::string& l : c.output())
    if (l.find(text) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(the_book_follows_the_loaded_game) {
  ge::console::Console con{false};
  cn::Remote r;
  bool q2 = false;
  r.game = [&q2] { return q2 ? cn::net_module("q2") : nullptr; };
  cn::add_remote_commands(con, r);
  con.execute("ruleset smackdown");
  cn::remote_rulesets_frame(r, con);
  CHECK(r.rulesets->current()->name == "smackdown");
  CHECK(r.fair_facts.ruleset == "smackdown");
  q2 = true;  // Quake II has no smackdown: back to default
  cn::remote_rulesets_frame(r, con);
  CHECK(r.rulesets->current()->name == "default");
  con.execute("ruleset duel");
  cn::remote_rulesets_frame(r, con);
  CHECK(r.rulesets->current()->name == "duel");
}

TEST(the_ruleset_is_locked_while_joined) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  r.active = true;
  cn::remote_rulesets_frame(r, con);
  con.clear_output();
  con.execute("ruleset qcon");
  cn::remote_rulesets_frame(r, con);
  CHECK(r.rulesets->current()->name == "default");
  CHECK(printed(con, "The ruleset can only be changed while you are not connected to a server."));
  r.active = false;
  cn::remote_rulesets_frame(r, con);
  con.execute("ruleset qcon");
  cn::remote_rulesets_frame(r, con);
  CHECK(r.rulesets->current()->name == "qcon");
}

TEST(playing_is_joined_not_watching_and_not_standby) {
  cn::Remote r;
  CHECK(!cn::remote_playing(r));
  r.active = true;
  r.joined = &shooters_edge::net::q1_net_module;  // a QuakeWorld server joined
  CHECK(cn::remote_playing(r));
  r.demo.state.serverinfo = {{"status", "Standby"}};
  CHECK(!cn::remote_playing(r));
  r.demo.state.serverinfo = {{"status", "Countdown"}};
  CHECK(cn::remote_playing(r));
  shooters_edge::net::q1_join(r).end.cfg.spectator = true;
  CHECK(!cn::remote_playing(r));
}

TEST(the_team_overlay_is_kept_from_a_rulesets_match_but_not_from_watching) {
  ge::console::Console con{false};
  cn::Remote r;
  r.game = [] { return cn::net_module(""); };
  cn::add_remote_commands(con, r);
  cn::remote_rulesets_frame(r, con);
  r.active = true;
  r.joined = &shooters_edge::net::q1_net_module;  // a QuakeWorld server joined
  CHECK(cn::remote_team_overlay_allowed(r));      // default: as the server allows
  r.active = false;
  con.execute("ruleset smackdown");
  cn::remote_rulesets_frame(r, con);
  CHECK(cn::remote_team_overlay_allowed(r));  // a recording, TV
  r.active = true;
  CHECK(!cn::remote_team_overlay_allowed(r));  // a match played
  shooters_edge::net::q1_join(r).end.cfg.spectator = true;
  CHECK(cn::remote_team_overlay_allowed(r));  // a match watched
}

TEST(a_ruleset_rests_while_only_watching_and_holds_again_before_playing) {
  ge::console::Console con{false};
  cn::Remote r;
  r.game = [] { return cn::net_module(""); };
  cn::add_remote_commands(con, r);
  con.cvars().add({.name = "r_mirrors", .fallback = "1"});
  const auto mirrors = [&] {
    cn::remote_rulesets_frame(r, con);
    return con.cvars().find("r_mirrors")->value;
  };
  con.execute("ruleset smackdown");
  CHECK(mirrors() == "2");
  r.recording_shown = true;  // a demo
  CHECK(mirrors() == "1");
  CHECK(r.rulesets->current()->name == "smackdown");
  con.execute("r_mirrors 0; r_mirrors 1");  // his own to set
  r.active = true;                          // a server joined over it: held from the first frame
  r.joined = &shooters_edge::net::q1_net_module;
  CHECK(mirrors() == "2");
  shooters_edge::net::q1_join(r).end.cfg.spectator = true;  // a live match watched: still held
  CHECK(mirrors() == "2");
  r.watch = std::make_shared<int>(0);  // TV
  CHECK(mirrors() == "1");
  CHECK(r.rulesets->current()->name == "smackdown");
  r.watch.reset();
  r.active = r.recording_shown = false;
  CHECK(mirrors() == "2");
}

TEST(f_ruleset_alone_explains_the_answers) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  con.clear_output();
  con.execute("f_ruleset");
  CHECK(printed(con, "f_ruleset check: ask everyone now."));
  con.execute("f_ruleset check");
  CHECK(printed(con, "You are not connected to a server."));
}

TEST(a_change_of_cl_fakeshaft_in_a_match_is_said_to_everyone) {
  ge::console::Console con{false};
  cn::Remote r;
  r.game = []() -> const cn::NetModule* { return nullptr; };
  cn::add_remote_commands(con, r);
  con.cvars().add({.name = "cl_fakeshaft", .fallback = "1"});
  std::vector<std::string> said;
  con.add_command("say", "", [&said](ge::console::Console&, const ge::console::Args& a) {
    said.push_back(a[1]);
  });
  cn::remote_rulesets_frame(r, con);
  con.execute("cl_fakeshaft 0.5");  // not on a server: nothing said
  cn::remote_rulesets_frame(r, con);
  con.run();
  CHECK(said.empty());
  r.active = true;
  con.execute("cl_fakeshaft 0");
  cn::remote_rulesets_frame(r, con);
  con.run();
  CHECK(said.size() == 1 && said.back() == "fakeshaft off");
  cn::remote_rulesets_frame(r, con);  // no change: said once
  con.run();
  CHECK(said.size() == 1);
}
