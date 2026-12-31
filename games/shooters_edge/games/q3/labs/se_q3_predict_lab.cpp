// THE se-q3-predict LAB: Quake III Arena's prediction
// (games/shooters_edge/games/q3/net/q3_predict.hpp) on each network: is the player drawn where the
// server will put it, how far behind would it be drawn without prediction, how many answers
// differed from their guess and why, and how a miss the client could not know (the server shoves
// the player) is drawn away.
//
// ge:summary The se-q3-predict lab: Quake III Arena's own player predicted on each network
// ge:keywords lab q3 prediction miss shove behind smoothing replay presets
// ge:skill net labs
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/q3/net/q3_predict_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
using ge::core::num::to_fixed;

std::vector<std::string> list_of(const std::string& text) {
  std::vector<std::string> out;
  for (std::string rest = text; !rest.empty();) {
    const size_t comma = rest.find(',');
    out.push_back(rest.substr(0, comma));
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
  }
  return out;
}

// The samples of `r` between two times, one series.
std::vector<double> between(const cn::Q3PredictTrialReport& r, const std::vector<double>& values,
                            double from_s, double to_s) {
  std::vector<double> out;
  for (size_t i = 0; i < r.s.size(); i++)
    if (r.s[i] >= from_s && r.s[i] <= to_s) out.push_back(values[i]);
  return out;
}

void run(gl::Lab& lab) {
  cn::Q3PredictTrialOptions options;
  options.seconds = lab.arg_num("seconds");
  options.seed = uint32_t(lab.arg_num("seed"));
  options.shove_s = lab.arg_num("shove");
  const std::vector<std::string> presets = list_of(lab.arg("presets"));
  const std::string charted = lab.arg("chart");

  gl::LabTable table{
      "the player drawn against where the server will put it, each network",
      {"network", "answers held against a guess", "differed", "the largest (units)",
       "differed before the shove", "moves run on a frame", "drawn behind, predicted: mean", "most",
       "not predicted: mean", "most", "jumps heard / made", "digest"},
      {}};
  for (const std::string& preset : presets) {
    options.preset = preset;
    options.predict = true;
    const cn::Q3PredictTrialReport r = cn::run_q3_predict_trial(options);
    if (!r.ok) {
      lab.fail("se-q3-predict: the session over `" + preset + "` did not run: " + r.error,
               "next: name one of engine/net's presets in --presets; skill: net");
      return;
    }
    options.predict = false;
    const cn::Q3PredictTrialReport plain = cn::run_q3_predict_trial(options);
    char digest[20];
    std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(r.digest));
    table.rows.push_back(
        {preset, std::to_string(r.answers), std::to_string(r.misses), to_fixed(r.worst_miss, 2),
         std::to_string(r.misses_before_shove), to_fixed(r.replayed_mean_x100 / 100.0, 1),
         to_fixed(r.behind_mean, 2), to_fixed(r.behind_most, 1), to_fixed(plain.behind_mean, 1),
         to_fixed(plain.behind_most, 1),
         std::to_string(r.jumps_heard) + " / " + std::to_string(r.jumps_server), digest});
    lab.metric(preset + ".answers", double(r.answers), "count");
    lab.metric(preset + ".misses", double(r.misses), "count");
    lab.metric(preset + ".behind-predicted", r.behind_mean, "units");
    lab.metric(preset + ".behind-plain", plain.behind_mean, "units");
    lab.metric(preset + ".digest-low", double(r.digest & 0xFFFFFFFFu), "bits");
    lab.metric(preset + ".digest-high", double(r.digest >> 32), "bits");
    if (r.jumps_heard < r.jumps_server)
      lab.fail(
          "se-q3-predict: over `" + preset + "` the client heard " + std::to_string(r.jumps_heard) +
              " jumps of the " + std::to_string(r.jumps_server) + " the server's move made",
          "next: read the events' hand-out in games/shooters_edge/games/q3/net/q3_predict.cpp; "
          "skill: net");

    if (preset != charted) continue;
    const std::vector<std::pair<std::string, std::string>> args = {
        {"chart", preset}, {"seconds", lab.arg("seconds")}, {"shove", lab.arg("shove")}};
    const std::string of = "the `" + preset + "` network, seed " + lab.arg("seed");

    gl::LineChart behind;
    behind.frame = {"HOW FAR BEHIND THE PLAYER IS DRAWN", of, "session time (s)",
                    "units from where the server will put the newest move"};
    behind.spikes = false;
    behind.traces = {{"predicted", r.s, r.behind}, {"not predicted", plain.s, plain.behind}};
    if (options.shove_s >= 0) behind.marks.push_back({options.shove_s, "the server's shove"});
    lab.shot({"behind", behind.frame.title,
              "Each drawn frame's distance from where the server will put the player once it "
              "has run the newest move sent. Not predicted, the player is drawn a round trip "
              "and a snapshot late, further the faster it moves; predicted, it is drawn there, "
              "but for the moment after something the client could not know.",
              "one line along the bottom with one bump at the shove; the other well above it "
              "all the way",
              args},
             gl::to_picture(gl::line_chart(behind).plot));

    if (options.shove_s >= 0) {
      const double from = options.shove_s - 0.3, to = options.shove_s + 0.9;
      gl::LineChart shove;
      shove.frame = {"THE SHOVE, CLOSE UP: WHAT IS DRAWN", of, "session time (s)", "x (units)"};
      shove.spikes = false;
      shove.traces = {{"drawn, predicted and smoothed", between(r, r.s, from, to),
                       between(r, r.drawn_x, from, to)},
                      {"where the server will put it", between(r, r.s, from, to),
                       between(r, r.truth_x, from, to)},
                      {"drawn with no prediction", between(plain, plain.s, from, to),
                       between(plain, plain.drawn_x, from, to)}};
      shove.marks.push_back({options.shove_s, "the server's shove"});
      lab.shot({"shove", shove.frame.title,
                "The server pushes the player sideways without the client's knowing. The "
                "prediction runs on as if nothing happened until the first snapshot from after "
                "the shove arrives, then takes the server's word and the drawing glides over to "
                "it in a few frames, no jump.",
                "the drawn line leaves the server's at the mark, then bends back onto it "
                "smoothly; the unpredicted line follows both, late",
                args},
               gl::to_picture(gl::line_chart(shove).plot));

      gl::LineChart correction;
      correction.frame = {"THE CORRECTION STILL BEING DRAWN AWAY", of, "session time (s)", "units"};
      correction.spikes = false;
      correction.traces = {{"the correction's length", between(r, r.s, from, to),
                            between(r, r.correction, from, to)}};
      lab.shot({"correction", correction.frame.title,
                "What is added to the prediction while a miss is smoothed: the size of the "
                "miss when its answer arrives, down to nothing over the next frames.",
                "flat at 0, a step up when the answer to the shove arrives, a quick slope back "
                "to 0",
                args},
               gl::to_picture(gl::line_chart(correction).plot));
    }
  }
  lab.table(table);
  lab.metric("networks", double(presets.size()), "count");
}

const gl::LabSpec kSpec{
    "se-q3-predict",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_predict (Quake III Arena's own player run ahead of the "
    "server on the game's move): one client on a host over each network, a shove part way",
    "net",
    "Is our Quake III Arena player drawn where the server will put it on every network, how far "
    "behind would it be without prediction, and is a miss the client could not know drawn away "
    "smoothly?",
    {
        {"presets", "lan,broadband,wifi,mobile,bad", "the networks, engine/net's presets"},
        {"chart", "broadband", "the network the pictures are of"},
        {"seconds", "10", "a session's length"},
        {"shove", "6", "when the server shoves the player (s; below 0: never)"},
        {"seed", "1", "the network's seed"},
    },
    "--presets=lan,broadband --seconds=8",
    run,
};
GE_LAB(kSpec);

}  // namespace
