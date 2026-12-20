// QuakeWorld's flags read off what a bot's client is sent (bot/q1/ctf_q1.hpp).
//
// ge:summary Tests for QuakeWorld's flag reader: match, side, announcements, flags drawn, carriers
// ge:keywords qw q1 ctf capture-the-flag announcement carrier dropped-flag test
// ge:skill bots
#include <array>
#include <string>

#include "bot/q1/ctf_q1.hpp"
#include "check.hpp"

namespace {

namespace net = shooters_edge::net;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

// A client seated in slot 0 on `side` ("red", "blue" or none) of a capture the flag server, with
// a mate in slot 1 and a foe in slot 2; model 1 is the flag's.
struct Seated {
  net::QwClientEnd c;
  net::Q1Ctf r;
  sb::CtfView v;
  explicit Seated(const std::string& side) {
    c.serverinfo = "\\deathmatch\\1\\teamplay\\931";
    c.models = {"", "progs/flag.mdl", "progs/player.mdl"};
    c.playernum = 0;
    const std::string other = side == "red" ? "blue" : "red";
    c.userinfos[0] = "\\name\\ann" + (side.empty() ? std::string() : "\\team\\" + side);
    c.userinfos[1] = "\\name\\bob\\team\\" + side;
    c.userinfos[2] = "\\name\\cyd\\team\\" + other;
    r.bases = {sh::Vec3f{-1000, 0, 0}, sh::Vec3f{1000, 0, 0}};
    r.have_bases = true;
    c.valid_frame = 1;
    c.ring[1].sequence = 1;
    c.ring[1].valid = true;
  }
  void flag(int skin, sh::Vec3f at) {
    net::EntityState e;
    e.number = 40 + skin;
    e.modelindex = 1;
    e.skin = skin;
    e.effects = 8;
    e.origin = at;
    c.ring[1].ents.push_back(e);
  }
  void seen(int slot, sh::Vec3f at, int effects = 0) {
    c.player_seen[slot] = true;
    c.players[slot].origin = at;
    c.players[slot].effects = effects;
  }
  void said(const std::string& name, const std::string& rest) {
    c.prints.push_back(name);
    c.prints.push_back(rest);
  }
  void read() { net::q1_read_ctf(c, r, v); }
};

// The mod's gold letters: the high bit set on each.
std::string gold(const std::string& s) {
  std::string out;
  for (const char ch : s) out += static_cast<char>(static_cast<unsigned char>(ch) | 0x80);
  return out;
}

}  // namespace

TEST(the_match_and_the_side_come_from_the_infos) {
  CHECK(net::q1_ctf_on("\\teamplay\\419"));
  CHECK(!net::q1_ctf_on("\\teamplay\\3"));
  CHECK(net::q1_ctf_side("\\name\\x\\team\\red") == 1);
  CHECK(net::q1_ctf_side("\\name\\x\\team\\blue") == 2);
  CHECK(net::q1_ctf_side("\\name\\x") == 0);
  Seated off("");  // not seated on a side yet: no view
  off.read();
  CHECK(!off.v.on);
  Seated plain("red");
  plain.c.serverinfo = "\\teamplay\\1";
  plain.read();
  CHECK(!plain.v.on);
}

TEST(an_announcement_is_read_by_who_what_and_whose_flag) {
  net::Q1CtfHeard h;
  CHECK(net::q1_ctf_hear("bob got the BLUE flag!", h));
  CHECK(h.name == "bob" && h.kind == net::Q1CtfHeard::Kind::got && h.side == 2);
  CHECK(net::q1_ctf_hear("Mr got the flag lost the RED flag!", h));
  CHECK(h.name == "Mr got the flag" && h.kind == net::Q1CtfHeard::Kind::lost && h.side == 1);
  CHECK(net::q1_ctf_hear("cyd captured the RED flag!", h));
  CHECK(h.kind == net::Q1CtfHeard::Kind::captured && h.side == 1);
  CHECK(!net::q1_ctf_hear("bob got the shotgun", h));
  CHECK(!net::q1_ctf_hear("Your flag has been taken!", h));
}

TEST(the_words_give_each_flags_state_until_a_frame_shows_it) {
  Seated s("red");
  s.seen(1, {900, 50, 0});
  s.said("bob", " " + gold("got") + " the " + gold("BLUE") + " flag!\n");
  s.read();
  CHECK(s.v.on);
  CHECK(s.v.theirs.state == sb::CtfFlagState::carried && s.v.theirs.carrier == 2);
  CHECK(s.v.theirs.at_known && s.v.theirs.at.x == 900);
  CHECK(s.v.ours.state == sb::CtfFlagState::home && s.v.ours.base.x == -1000);
  s.said("bob", " " + gold("lost") + " the " + gold("BLUE") + " flag!\n");
  s.read();
  CHECK(s.v.theirs.state == sb::CtfFlagState::dropped);
  s.said("cyd", " " + gold("returned") + " the " + gold("BLUE") + " flag!\n");
  s.read();
  CHECK(s.v.theirs.state == sb::CtfFlagState::home && s.v.theirs.at.x == 1000);
}

TEST(a_drawn_flag_is_home_at_its_base_and_dropped_elsewhere) {
  Seated s("blue");
  s.flag(0, {-1000, 0, 36});  // red's at its base
  s.flag(1, {200, 100, 0});   // blue's lying in the open
  s.read();
  CHECK(s.v.on);
  CHECK(s.v.theirs.state == sb::CtfFlagState::home);
  CHECK(s.v.ours.state == sb::CtfFlagState::dropped && s.v.ours.at.x == 200);
}

TEST(a_carrier_is_known_by_his_effects_and_lost_from_sight) {
  Seated s("red");
  s.seen(2, {-700, 20, 0}, 16 | 8);  // the foe holds red's flag
  s.read();
  CHECK(s.v.ours.state == sb::CtfFlagState::carried && s.v.ours.carrier == 3);
  CHECK(s.v.ours.at_known && s.v.ours.at.x == -700);
  s.c.player_seen[2] = false;
  s.read();
  CHECK(s.v.ours.state == sb::CtfFlagState::carried && !s.v.ours.at_known);
}
