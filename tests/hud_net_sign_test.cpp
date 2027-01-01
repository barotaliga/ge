// engine/hud/net_sign: nothing on a good link at any server's rate; each trouble named, and gone
// once the link has been good for a while; a packet held back is not a lost one; the setting's
// value 2 draws the sign and only while something is wrong.
//
// ge:summary Tests the poor connection's sign: quiet on good links, each trouble named, then gone
// ge:keywords test net-sign connection-warning poor-connection scr_netgraph choke jitter
// ge:skill ui net testing
#include "check.hpp"
#include "console/console.hpp"
#include "hud/corner_readouts.hpp"
#include "hud/net_sign.hpp"
#include "lab/labs/net_sign_trial.hpp"

namespace gh = ge::hud;
namespace gl = ge::lab;
namespace gn = ge::net;

namespace {

gl::NetSignPlan broken(double server_hz) {
  gl::NetSignPlan p;
  gn::conditions_preset("broadband", p.link);
  p.then = p.link;
  p.change_s = 20;
  p.seconds = 45;
  p.server_hz = server_hz;
  return p;
}

// `n` packets `every_s` apart from `t` on, each judged as it comes; returns the time after.
double play(gh::NetWatch& w, gh::NetHistory& h, double t, int n, double every_s, double ms) {
  for (int i = 0; i < n; i++) {
    gh::net_arrived(h, ms);
    gh::watch_net(w, h, t + i * every_s);
  }
  return t + n * every_s;
}

}  // namespace

TEST(a_good_link_shows_nothing_at_any_rate) {
  for (const char* preset : {"lan", "broadband"})
    for (const int hz : {10, 20, 40, 77}) {
      gl::NetSignPlan p;
      gn::conditions_preset(preset, p.link);
      p.server_hz = hz;
      CHECK(gl::run_net_sign(p).shown == 0);
    }
}

TEST(each_trouble_is_named) {
  for (const int hz : {20, 40, 77}) {
    gl::NetSignPlan p = broken(hz);
    p.then.loss = 0.15;
    CHECK(gl::run_net_sign(p).end == gh::NetTrouble::loss);
    p = broken(hz);
    p.then.latency_ms = 130;
    CHECK(gl::run_net_sign(p).end == gh::NetTrouble::delay);
    p = broken(hz);
    p.then.jitter_ms = 100;
    CHECK(gl::run_net_sign(p).end == gh::NetTrouble::jumps);
    p = broken(hz);
    p.then_rate = 4300;
    CHECK(gl::run_net_sign(p).end == gh::NetTrouble::choked);
    p = broken(hz);
    p.then.loss = 1;
    const gl::NetSignReport r = gl::run_net_sign(p);
    CHECK(r.end == gh::NetTrouble::silent && r.first_s < 2);
  }
}

TEST(it_goes_once_the_link_has_been_good_for_a_while) {
  gl::NetSignPlan p = broken(20);
  gn::conditions_preset("awful", p.link);
  const gl::NetSignReport r = gl::run_net_sign(p);
  CHECK(r.shown > 0 && r.end == gh::NetTrouble::none);
  CHECK(r.last_s > 1 && r.last_s < 14);
}

TEST(joining_is_not_judged_and_a_new_history_starts_over) {
  gh::NetWatch w;
  gh::NetHistory h;
  gh::net_lost(h, 60);  // signing on: a rough start
  double t = play(w, h, 100, 40, 0.05, 900);
  CHECK(w.trouble == gh::NetTrouble::none);
  t = play(w, h, t, 400, 0.05, 40);
  CHECK(w.trouble == gh::NetTrouble::none);
  t = play(w, h, t, 100, 0.05, 300);
  CHECK(w.trouble == gh::NetTrouble::delay && !w.severe);
  CHECK(gh::net_sign_words(w) == "HIGH DELAY 300 MS");
  h = {};
  gh::watch_net(w, h, t);
  CHECK(w.trouble == gh::NetTrouble::none && !w.begun);
  gh::watch_net(w, h, t + 60);  // no packets yet: nobody is silent
  CHECK(w.trouble == gh::NetTrouble::none);
}

TEST(packets_held_back_are_not_lost) {
  gh::NetHistory h;
  gh::net_arrived(h, 40);
  gh::net_choked(h, 2);
  gh::net_arrived(h, 60);
  CHECK(gh::net_mark(h, 1) == gh::PacketMark::choked);
  CHECK(gh::net_loss_percent(h) == 0 && gh::net_ping_ms(h) == 50);
}

TEST(only_the_value_two_draws_it_and_only_when_poor) {
  ge::console::Console c;
  gh::ReadoutSettings s;
  gh::add_readout_cvars(c.cvars(), s);
  c.execute("scr_netgraph 2");
  CHECK(s.net == 2);
  const gh::Style style;
  const gh::Frame frame = gh::frame_for(1280, 720, style);
  ge::ui::DrawList dl;
  dl.begin(1280, 720);
  gh::NetWatch w;
  CHECK(gh::draw_net_sign(dl, frame, style, w, s.net) == 0);
  w.trouble = gh::NetTrouble::loss;
  w.amount = 8;
  CHECK(gh::net_sign_words(w) == "PACKET LOSS 8%");
  CHECK(gh::draw_net_sign(dl, frame, style, w, s.net, 40) > 0);
  CHECK(gh::draw_net_sign(dl, frame, style, w, 1) == 0);
  CHECK(gh::draw_net_graph(dl, frame, style, gh::NetHistory{}, s.net) == 0);
}
