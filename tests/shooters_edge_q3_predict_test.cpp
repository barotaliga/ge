// Quake III Arena's prediction (q3_predict.hpp): the guess is the server's answer, a shove is
// the only miss, the drawn player keeps up, events come once.
//
// ge:summary Tests of Quake III Arena's prediction over the simulated network
// ge:keywords q3 prediction test miss shove behind events replay item-pickup
// ge:skill net shooter
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_entity.hpp"
#include "shooters_edge/games/q3/net/q3_predict.hpp"
#include "shooters_edge/games/q3/net/q3_predict_trial.hpp"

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

namespace {

// A world with nothing in it: every box runs its whole way.
ge::classic::Q3Trace open_trace(void*, ge::shooter::Vec3f, ge::shooter::Vec3f, ge::shooter::Vec3f,
                                ge::shooter::Vec3f end, int32_t, int32_t) {
  ge::classic::Q3Trace t;
  t.end = end;
  return t;
}
int32_t no_contents(void*, ge::shooter::Vec3f, int32_t) { return 0; }

// The first row of the item table of `kind` (and `quantity`, when not 0).
int32_t item_row(int32_t kind, int32_t quantity = 0) {
  const auto items = ge::classic::q3_items();
  for (size_t i = 1; i < items.size(); i++)
    if (items[i].kind == kind && (quantity == 0 || items[i].quantity == quantity))
      return int32_t(i);
  return 0;
}

// A pad, brush model 7, that holds whoever stands below height 100.
ge::classic::Q3Trace pad_sweep(void*, ge::shooter::Vec3f start, ge::shooter::Vec3f end,
                               ge::shooter::Vec3f, ge::shooter::Vec3f, int32_t model,
                               ge::shooter::Vec3f, ge::shooter::Vec3f, int32_t) {
  ge::classic::Q3Trace t;
  t.end = end;
  t.start_solid = model == 7 && start.z < 100;
  return t;
}

}  // namespace

// A jump pad runs ahead too: the pad's launch taken as the server would, its event heard once
// however many moves stand on it.
TEST(a_jump_pad_launches_the_run_ahead_once) {
  namespace gc = ge::classic;
  cn::Q3ClientEnd end;
  end.stage = cn::Q3ClientStage::active;
  cn::Q3Snapshot& snap = end.stream.newest;
  snap.valid = true;
  snap.message = 1;
  snap.server_time = 1000;
  gc::Q3PlayerState& ps = snap.player;
  ps.command_time = 1000;
  ps.origin[2] = 24;
  ps.stats[gc::kQ3StatHealth] = 100;
  gc::Q3EntityState& pad = end.stream.entities[0];
  pad = {};
  pad.number = 9;
  pad.type = gc::kQ3KindPushTrigger;
  pad.solid = shooters_edge::server::kQ3SolidBrushModel;
  pad.model = 7;
  pad.origin2[2] = 800;
  snap.entity_count = 1;
  end.move_number = 2;
  for (int n = 1; n <= 2; n++) {
    end.moves[size_t(n)] = {};
    end.moves[size_t(n)].server_time = 1000 + 16 * n;
  }
  cn::Q3SolidWorld solids;
  solids.map.sweep = &pad_sweep;
  const auto launches = [](const cn::Q3Predict& p) {
    return std::count_if(p.events.begin(), p.events.end(), [](const auto& e) {
      return (e.event & ~gc::kQ3EventBits) == gc::kQ3EvJumpPad;
    });
  };
  cn::Q3Predict p;
  p.world.trace = &open_trace;
  p.world.contents = &no_contents;
  p.solids = &solids;
  ge::shooter::Vec3f drawn;
  CHECK(cn::q3_predict_step(p, end, 0.016, drawn));
  CHECK(launches(p) == 1);  // two moves on the pad, one launch
  CHECK(p.state.velocity[2] > 700 && p.state.origin[2] > 24 && p.state.jumppad_entity == 9);
  // Off the pad (the pad held below the start): no launch.
  ps.origin[2] = 200;
  cn::Q3Predict high;
  high.world = p.world;
  high.solids = &solids;
  CHECK(cn::q3_predict_step(high, end, 0.016, drawn));
  CHECK(launches(high) == 0 && high.state.jumppad_entity == 0);
}

// The run ahead takes an item it touches and may hold: its pickup heard at once, the item out of
// the frame, a weapon in hand; one it may not hold (health at full) stays, and with the switch
// off nothing is taken ahead of the server.
TEST(a_pickup_runs_ahead_of_the_server_once_a_frame) {
  namespace gc = ge::classic;
  cn::Q3ClientEnd end;
  end.stage = cn::Q3ClientStage::active;
  cn::Q3Snapshot& snap = end.stream.newest;
  snap.valid = true;
  snap.message = 1;
  snap.server_time = 1000;
  gc::Q3PlayerState& ps = snap.player;
  ps.command_time = 1000;
  ps.origin[2] = 24;
  ps.stats[gc::kQ3StatHealth] = 100;
  ps.stats[gc::kQ3StatMaxHealth] = 100;
  const int32_t weapon = item_row(gc::kQ3ItemWeapon), health = item_row(gc::kQ3ItemHealth, 25);
  CHECK(weapon > 0 && health > 0);
  const auto item = [&](int i, int32_t number, int32_t row, float x) {
    gc::Q3EntityState& e = end.stream.entities[size_t(i)];
    e = {};
    e.number = number;
    e.type = gc::kQ3KindItem;
    e.model = row;
    e.pos.base[0] = x;
    e.pos.base[2] = 24;
  };
  item(0, 5, weapon, 20);
  item(1, 6, health, -20);
  snap.entity_count = 2;
  end.move_number = 2;
  for (int n = 1; n <= 2; n++) {
    end.moves[size_t(n)] = {};
    end.moves[size_t(n)].server_time = 1000 + 16 * n;
  }

  cn::Q3Predict p;
  p.world.trace = &open_trace;
  p.world.contents = &no_contents;
  ge::shooter::Vec3f drawn;
  CHECK(cn::q3_predict_step(p, end, 0.016, drawn));
  CHECK(p.taken == std::vector<int32_t>{5});
  const auto picked = std::count_if(p.events.begin(), p.events.end(), [&](const auto& e) {
    return (e.event & ~gc::kQ3EventBits) == gc::kQ3EvItemPickup && e.parm == weapon;
  });
  CHECK(picked == 1);  // two moves touch it, one pickup
  const gc::Q3Item& row = gc::q3_items()[size_t(weapon)];
  CHECK((p.state.stats[gc::kQ3StatWeapons] & (1 << row.tag)) != 0 && p.state.ammo[row.tag] == 1);
  // The next frame runs the same moves again: the item is still out, the pickup not heard twice.
  CHECK(cn::q3_predict_step(p, end, 0.016, drawn));
  CHECK(p.taken == std::vector<int32_t>{5} && p.events.empty());
  // The switch off: nothing taken ahead.
  cn::Q3Predict off;
  off.world = p.world;
  off.items = false;
  CHECK(cn::q3_predict_step(off, end, 0.016, drawn));
  CHECK(off.taken.empty() && off.events.empty());
}
