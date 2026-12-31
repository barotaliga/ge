// Every player's keys off a multiview recording (client/demos/mvd_keys.hpp): a scripted walk
// written as a multiview recording and as its player's client recording is read into tracks and
// paired, the search names the keys of a run made with known keys, the keys rows file's header, a
// keys model guesses a track into row samples with their sureness, `rows_of_track` keeps only the
// sure ones, and `bots keys` pairs recordings by name.
//
// ge:summary Tests: multiview tracks, pairing a client recording, the search, keys rows, the guess
// ge:keywords test mvd multiview keys-model pairing keys_view guess_track keys-rows keys_games
// ge:skill shooterbots testing
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/bsp_world.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/net.hpp"
#include "shooters_edge/cli/bots_keys.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/mvd_keys.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

struct Halls {
  ge::bsp::Map map;
  sh::BspWorld bsp;
  sh::MoveWorld world;
};

void load_halls(Halls& h) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bytes, &error));
  CHECK(ge::bsp::read_bsp(bytes, &h.map, &error));
  CHECK(sh::bsp_world(h.map, &h.bsp, &error));
  sb::map_world(h.bsp.models[0], h.world);
}

// A track run through the move in the halls with `keys` (a choice 0..17) held, a frame each
// `per` commands of 13 ms.
cl::MvTrack run_track(const sh::MoveWorld& world, int keys, int frames, int per) {
  cl::MvTrack t{0, "runner", "halls", {}};
  sh::MoveState body;
  body.origin = {256, 192, 24};
  double clock = 0;
  for (int f = 0; f <= frames; ++f) {
    cl::MvFrame m;
    m.t = clock;
    m.origin = body.origin;
    m.angles = {0, 30, 0};
    m.weapon = 2;
    m.playing = true;
    t.frames.push_back(m);
    for (int k = 0; k < per; ++k) {
      sh::MoveCmd c;
      c.msec = 13;
      c.angles = {0, 30, 0};
      const int move = keys % 9;
      c.forward = static_cast<int16_t>((move / 3 - 1) * 400);
      c.side = static_cast<int16_t>((move % 3 - 1) * 400);
      sh::run_command(body, c, sh::MoveSettings{}, world);
      clock += 0.013;
    }
  }
  return t;
}

}  // namespace

TEST(a_multiview_and_its_players_client_recording_pair) {
  // One walk, written as a match's multiview (a walker and a player standing) and as the walker's
  // client recording, both at 20 frames a second.
  cl::DemoScript script = cl::loop_script("halls", {256, 192, 24}, 120, 400);
  script.frame_s = 0.05f;
  cl::MatchScript match;
  match.frames = static_cast<int>(script.origins.size());
  cl::MatchPlayer stander;
  stander.name = "stander";
  stander.origins = {{400, 192, 24}};
  stander.health = {100};
  stander.armour = {0};
  stander.weapon = {2};
  stander.frags = {0};
  cl::MatchPlayer walking = stander;
  walking.name = "walker";
  walking.team = "blue";
  walking.origins = script.origins;
  walking.angles = script.angles;
  match.players.push_back(stander);
  match.players.push_back(walking);
  cl::Demo mv, client;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_multiview_match(match), mv, error), error.c_str());
  CHECK_MSG(cl::open_demo(cl::write_client_demo(script), client, error), error.c_str());
  std::vector<cl::MvTrack> tracks;
  CHECK_MSG(cl::mvd_tracks(mv, tracks, error), error.c_str());
  CHECK(tracks.size() == 2);
  const cl::MvTrack* walker = nullptr;
  for (const cl::MvTrack& t : tracks)
    if (t.name == "walker") walker = &t;
  CHECK(walker != nullptr);
  if (walker == nullptr) return;
  CHECK(walker->frames.size() + 2 >= script.origins.size());
  CHECK(walker->map == "halls");

  cl::QwdTruth truth;
  CHECK_MSG(cl::qwd_truth(client, truth, error), error.c_str());
  CHECK(!truth.cmds.empty());
  cl::KeysPairing pairing;
  CHECK(cl::pair_truth(tracks, truth, pairing));
  CHECK(&tracks[static_cast<size_t>(pairing.slot)] == walker);
  int64_t known = 0, forward = 0;
  for (const cl::KeysTruth& k : pairing.truth) {
    known += k.known;
    forward += k.known && k.forward == 1 && k.side == 0;
  }
  CHECK(known * 10 >= static_cast<int64_t>(walker->frames.size()) * 8);
  CHECK(forward == known);  // the scripted client walks forward every command
}

TEST(a_multiview_is_no_truth) {
  cl::Demo multiview;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_demo(cl::loop_script("halls", {256, 192, 24}, 120, 50)),
                      multiview, error));
  cl::QwdTruth truth;
  CHECK(!cl::qwd_truth(multiview, truth, error));
  CHECK(error.find("next:") != std::string::npos);
}

TEST(the_search_names_the_keys_of_a_known_run) {
  Halls h;
  load_halls(h);
  // Forward and right held, a frame each four commands (a multiview at about 20 a second).
  const int keys = cl::keys_choice(1, 1, false);
  const cl::MvTrack t = run_track(h.world, keys, 30, 4);
  cl::KeysCarry carry;
  cl::KeysSearch search;
  std::vector<float> view(cl::kKeysInputs);
  int right = 0, ok = 0;
  for (size_t i = 0; i + 1 < t.frames.size(); ++i) {
    if (!cl::keys_stretch_ok(t, i)) continue;
    ok++;
    cl::keys_view(h.world, sh::MoveSettings{}, t, i, carry, search, view);
    right += search.pick == keys;
    for (float v : view) CHECK(v == v);  // no value is not a number
  }
  CHECK(ok == 30);
  CHECK(right >= 25);
}

TEST(keys_rows_carry_the_keys_view_and_heads) {
  const std::vector<uint8_t> head = cl::keys_rows_header();
  CHECK(head.size() == 8 + 12 + 4 * cl::kKeysHeads);
  const auto u32 = [&](size_t at) {
    return static_cast<uint32_t>(head[at] | head[at + 1] << 8 | head[at + 2] << 16 |
                                 head[at + 3] << 24);
  };
  CHECK(u32(8) == cl::kKeysViewVersion);
  CHECK(u32(12) == static_cast<uint32_t>(cl::kKeysInputs));
  CHECK(u32(16) == static_cast<uint32_t>(cl::kKeysHeads));
  CHECK(u32(20) == 9);
  CHECK(u32(20 + 4 * 3) == static_cast<uint32_t>(cl::kKeysChoices));
  // A keys rows file is refused as the bots' net's rows.
  cl::RowSet set;
  std::string error;
  CHECK(!cl::read_rows(head, set, error));
}

TEST(a_keys_model_guesses_a_track_and_its_sureness_filters_rows) {
  Halls h;
  load_halls(h);
  const cl::MvTrack t = run_track(h.world, cl::keys_choice(1, 0, false), 120, 4);
  // A net that always answers forward, no fire, and is unsure of the jump.
  sb::Net net;
  net.view_version = cl::kKeysViewVersion;
  net.inputs = cl::kKeysInputs;
  sb::NetLayer out;
  out.inputs = cl::kKeysInputs;
  out.outputs = cl::kKeysOutputs;
  out.weights.assign(static_cast<size_t>(cl::kKeysInputs) * static_cast<size_t>(cl::kKeysOutputs),
                     0.0f);
  out.biases.assign(cl::kKeysOutputs, 0.0f);
  out.biases[7] = 10;   // forward, no side: 3 x 2 + 1
  out.biases[11] = 10;  // fire held: no
  net.layers.push_back(out);
  cl::RowTrack rows;
  std::string error;
  CHECK_MSG(cl::guess_track(h.world, sh::MoveSettings{}, net, t, rows, error), error.c_str());
  CHECK(rows.samples.size() == 120);
  CHECK(rows.segments == 1);
  for (const cl::RowSample& s : rows.samples) {
    CHECK(s.action.forward == 1 && s.action.side == 0 && s.action.fire == 0);
    CHECK(s.sure > 0.49f && s.sure < 0.51f);  // the move's odds near 1, the jump's one half
  }
  cl::RowSet all, sure;
  cl::rows_of_track(h.world, rows, all);
  cl::rows_of_track(h.world, rows, sure, 0.6f);
  CHECK(all.rows() > 0);
  CHECK(sure.rows() == 0);
  // Another net is refused.
  net.view_version = sb::kNetViewVersion;
  CHECK(!cl::guess_track(h.world, sh::MoveSettings{}, net, t, rows, error));
  CHECK(error.find("next:") != std::string::npos);
}

TEST(bots_keys_pairs_recordings_by_name) {
  const std::vector<shooters_edge::cli::KeysGame> games = shooters_edge::cli::keys_games({
      "d/a_dm3.mvd",
      "d/a_dm3.qwd",
      "d/b_dm3.mvd",
      "d/b_dm3-1.qwd",
      "d/b_dm3-2.qwd",
      "d/b_dm3-2.mvd",
      "d/b_dm3-2-1.qwd",
      "d/c_dm3-2_g2.mvd",
      "d/c_dm3-2_g2.qwd",
      "d/lone_dm4.qwd",
      "d/none_dm6.mvd",
  });
  CHECK(games.size() == 4);
  if (games.size() != 4) return;
  CHECK(games[0].name == "a_dm3" && games[0].qwds.size() == 1);
  CHECK(games[1].name == "b_dm3" && games[1].qwds.size() == 1);    // -1; -2 is its own game
  CHECK(games[2].name == "b_dm3-2" && games[2].qwds.size() == 2);  // -2 exactly, and -2-1
  CHECK(games[3].name == "c_dm3-2_g2" && games[3].qwds.size() == 1);
}
