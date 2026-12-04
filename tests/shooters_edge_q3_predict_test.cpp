// Quake III Arena's prediction (q3_predict.hpp): the guess is the server's answer, a shove is
// the only miss, the drawn player keeps up, events come once.
//
// ge:summary Tests of Quake III Arena's prediction over the simulated network
// ge:keywords q3 prediction test miss shove behind events replay
// ge:skill net shooter
#include <algorithm>
#include <string>

#include "check.hpp"
#include "shooters_edge/q3/net/q3_predict_trial.hpp"

namespace cn = shooters_edge::net;

TEST(every_answer_is_the_guess_until_the_server_shoves_the_player) {
  for (const char* preset : {"lan", "broadband"}) {
    cn::Q3PredictTrialOptions o;
    o.preset = preset;
    const cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(o);
    CHECK(r.ok);
    CHECK(r.answers > 50);
    CHECK(r.misses_before_shove == 0);
    CHECK(r.misses >= 1);
    CHECK(r.worst_miss > 1.0f);
  }
}

TEST(with_no_shove_a_clean_link_has_no_miss_and_a_lossy_one_only_its_lost_moves) {
  for (const char* preset : {"lan", "broadband"}) {
    cn::Q3PredictTrialOptions o;
    o.preset = preset;
    o.shove_s = -1;
    const cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(o);
    CHECK(r.answers > 150);
    CHECK(r.misses == 0);
  }
  // A move lost on the way is never run by the server, which runs the next one over the longer
  // time: an honest miss, and a rare one.
  for (const char* preset : {"wifi", "bad"}) {
    cn::Q3PredictTrialOptions o;
    o.preset = preset;
    o.shove_s = -1;
    const cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(o);
    CHECK(r.answers > 150);
    CHECK(r.misses <= 10);
  }
}

TEST(the_predicted_player_is_drawn_where_the_server_will_put_it_and_the_unpredicted_one_behind) {
  cn::Q3PredictTrialOptions o;
  o.preset = "broadband";
  o.shove_s = -1;
  const cn::Q3PredictTrialReport ahead = cn::run_q3_predict_trial(o);
  o.predict = false;
  const cn::Q3PredictTrialReport behind = cn::run_q3_predict_trial(o);
  CHECK(ahead.behind_most < 0.01);
  CHECK(behind.behind_mean > 20);
  CHECK(ahead.replayed_mean_x100 > 300);
  CHECK(behind.replayed_mean_x100 == 0);
}

TEST(the_moves_events_reach_the_client_once_each) {
  cn::Q3PredictTrialOptions o;
  o.preset = "broadband";
  o.shove_s = -1;
  const cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(o);
  CHECK(r.jumps_server >= 5);
  // The last moves are still in flight at the end: the client may have heard what the server
  // has yet to run, never less.
  CHECK(r.jumps_heard >= r.jumps_server && r.jumps_heard <= r.jumps_server + 1);
  CHECK(r.events_heard >= r.events_server && r.events_heard <= r.events_server + 4);
}

TEST(a_miss_is_drawn_away_over_frames_and_at_once_when_smoothing_is_off) {
  cn::Q3PredictTrialOptions o;
  cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(o);
  double most = 0;
  for (const double c : r.correction) most = std::max(most, c);
  CHECK(most > 1.0);
  CHECK(r.correction.back() == 0.0);
  o.smooth = false;
  r = cn::run_q3_predict_trial(o);
  most = 0;
  for (const double c : r.correction) most = std::max(most, c);
  CHECK(most == 0.0);
}

TEST(a_player_the_server_puts_elsewhere_is_drawn_there_at_once_with_no_glide) {
  cn::Q3PredictTrialOptions o;
  o.shove_s = -1;
  o.put_s = 5;
  o.put_units = 400;
  const cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(o);
  CHECK_MSG(r.ok, r.error);
  CHECK(r.puts == 1);
  // Not a miss, nothing glided: one stride of about the whole way, and the run goes on ahead.
  CHECK_MSG(r.misses == 0, std::to_string(r.misses));
  CHECK_MSG(r.put_glide == 0.0, std::to_string(r.put_glide));
  CHECK_MSG(r.put_stride > 380 && r.put_stride < 420, std::to_string(r.put_stride));
  CHECK_MSG(r.behind_most < 4.0, std::to_string(r.behind_most));
}

TEST(a_session_replays_to_the_bit) {
  cn::Q3PredictTrialOptions o;
  o.preset = "bad";
  CHECK(cn::run_q3_predict_trial(o).digest == cn::run_q3_predict_trial(o).digest);
}
