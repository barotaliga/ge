// `controls film`: a recording of a player's controls written as a movement for a film's actor
// (engine/movie/motion_controls.hpp), and a first film that plays it.
//
// ge:summary The controls film row: a recording to a .motion, and a .ges that plays it
// ge:keywords toolkit controls film motion convert movement actor acts run_controls_film
// ge:skill agent-interface movie
// ge:test tests/toolkit_controls_test.cpp
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "cli/toolkit/controls.hpp"
#include "console/binds.hpp"
#include "input/controls_file.hpp"
#include "input/move_script.hpp"
#include "movie/motion_controls.hpp"
#include "movie/pack.hpp"

namespace ge::toolkit {
namespace {

bool save(const std::filesystem::path& path, const std::string& text, Outcome& o) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out << text;
  out.close();
  if (out) {
    o.written.push_back(path.string());
    return true;
  }
  o.findings.push_back({Severity::error, "cannot write " + path.string(), path.string(),
                        "name a file in a folder that can be written"});
  return false;
}

std::string count(size_t n, const std::string& one) {
  return std::to_string(n) + " " + one + (n == 1 ? "" : "s");
}

}  // namespace

Outcome run_controls_film(const Call& call) {
  namespace fs = std::filesystem;
  Outcome o;
  const std::string& from = call.words[0];
  const fs::path to = call.words[1];
  const auto refuse = [&](std::string what, const std::string& where, std::string fix) {
    o.findings.push_back({Severity::error, std::move(what), where, std::move(fix)});
    return o;
  };
  const bool film = to.extension() == movie::kScriptEnding;
  if (!film && to.extension() != movie::kMotionEnding) {
    o.exit = 2;
    return refuse("the second name ends in .motion, or in .ges for a film that plays it",
                  to.string(), call.program + " controls film " + from + " run.ges");
  }
  if (film && fs::exists(to))
    return refuse(to.string() + " is there already, and may have been worked on", to.string(),
                  "name another film, or only the movement: " +
                      fs::path(to).replace_extension(movie::kMotionEnding).string());

  std::ifstream in(from, std::ios::binary);
  if (!in) return refuse("cannot read " + from, from, "check the path");
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  if (input::is_moves(text))
    return refuse(from + " is a movement script: it says which keys, not where they led", from,
                  "play it in the game and record that, then make a film of the recording: "
                  "+controls_play " +
                      from + " record=run fast quit");
  input::ControlsFile file;
  std::string error;
  if (!input::read_controls(text, file, error))
    return refuse(from + ": " + error, from, "the format is in engine/input/controls_file.hpp");

  movie::MotionWishes wishes;
  wishes.key_name = console::usage_key;
  for (const auto& [name, value] :
       {std::pair{"from", &wishes.from}, {"to", &wishes.to}, {"again", &wishes.again}}) {
    const std::string v = flag_value(call, name);
    if (v.empty()) continue;
    char* end = nullptr;
    *value = std::strtod(v.c_str(), &end);
    if (*end != 0 || !(*value >= 0)) {
      o.exit = 2;
      return refuse("--" + std::string(name) + " is a number of seconds, not " + v, from, "");
    }
  }
  movie::Motion motion;
  if (!movie::motion_of(file, wishes, motion, error))
    return refuse(from + ": " + error, from, "record it again in a map: controls_record");

  fs::path beside = to;
  beside.replace_extension(movie::kMotionEnding);
  const std::string named = beside.filename().string();
  if (!save(beside, movie::write_motion(motion, "made of " + fs::path(from).filename().string()),
            o))
    return o;
  size_t jumps = 0, shots = 0;
  for (size_t i = 0; i < motion.rows.size(); i++) {
    jumps += motion.rows[i].air && (i == 0 || !motion.rows[i - 1].air);
    shots += motion.rows[i].fires;
  }
  std::array<char, 64> lasts{};
  std::snprintf(lasts.data(), lasts.size(), "%.1f s", motion.seconds());
  o.summary = std::string(lasts.data()) + " of movement, " + count(jumps, "time") +
              " in the air, " + count(shots, "shot") + (motion.map.empty() ? "" : ", on ") +
              motion.map;
  std::snprintf(lasts.data(), lasts.size(), "%.3f", motion.seconds());
  o.result = "{\"seconds\":" + std::string(lasts.data()) +
             ",\"rows\":" + std::to_string(motion.rows.size()) +
             ",\"jumps\":" + std::to_string(jumps) + ",\"shots\":" + std::to_string(shots) + "}";
  std::string game = flag_value(call, "game");
  if (game.empty()) game = file.start.fact("game");
  const std::string script = movie::starter_film(motion, to.stem().string(), game, named);
  if (film) {
    if (save(to, script, o)) o.next = "see it in the game: +movie_play " + to.string();
  } else {
    o.text = script;
    o.next = "put the lines above in a film, beside " + named +
             ": an actor does it with `<name> "
             "acts " +
             named + "`, elsewhere with `at <mark> facing <degrees>`";
  }
  return o;
}

}  // namespace ge::toolkit
