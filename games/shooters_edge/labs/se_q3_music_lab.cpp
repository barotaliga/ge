// LAB se-q3-music: Quake III Arena's music played from its packs (q3/client/q3_music.hpp). A
// level's music line (an intro and a loop) is kept once as FLAC in a cache, played through the
// window's music player on a synth and rendered offline: the loudness a twentieth of a second is
// charted with the moment the intro hands over to the loop. Without packs the lab writes its own
// pack (a one-second rising intro, a two-second falling loop), which the smoke run digests; with
// `--pack` the player's own packs and a line of theirs (`--line`) are played (a private page only:
// nothing of them is committed). The first seconds are written as a WAV beside the report.
//
// ge:summary Lab: Quake III Arena's music from its packs, intro then loop, rendered and charted
// ge:keywords lab se-q3-music q3 music music-line intro loop wav flac kept cache loudness
// ge:skill classic audio labs
// ge:test tests/shooters_edge_q3_music_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "audio/music_console.hpp"
#include "audio/synth.hpp"
#include "audio/voice.hpp"
#include "audio/wav.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/plot.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/take_in.hpp"
#include "shooters_edge/q3/client/q3_music.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;
namespace gl = ge::lab;

constexpr int kFrame = ge::audio::kRate / 50;  // a window frame's share of sound: 20 ms
constexpr double kLabLength = 4.0;             // seconds rendered of the lab's own pack

// A tone stereo at 22050 a second, gliding from `from` to `to` Hz over `seconds`.
std::vector<uint8_t> glide(double from, double to, double seconds) {
  const int n = static_cast<int>(seconds * 22050);
  std::vector<float> s;
  s.reserve(static_cast<size_t>(n) * 2);
  double phase = 0;
  for (int i = 0; i < n; ++i) {
    const double f = from + (to - from) * i / n;
    phase += f / 22050;
    const float v = 0.3f * static_cast<float>(ge::core::libm::sin(phase * 6.283185307179586));
    s.push_back(v);
    s.push_back(v * 0.5f);
  }
  return ge::audio::wav_bytes(s, 2, 22050);
}

// The decode runs on a worker: the render waits for it, so every run renders the same samples.
void wait_for_decode(ge::audio::MusicConsole& m, ge::audio::Synth& synth, ge::console::Console& c) {
  for (int tries = 0; tries < 20000 && !m.player.playing().empty() && !m.player.sounding();
       ++tries) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    ge::audio::music_frame(m, synth, c);
  }
}

void run(gl::Lab& lab) {
  cl::SearchPath files;
  std::string error;
  const bool own = lab.arg("pack").empty();
  if (own) {
    std::vector<uint8_t> pak;
    if (!ge::vfs::write_pak(
            {{"music/intro.wav", glide(220, 880, 1.0)}, {"music/loop.wav", glide(660, 330, 2.0)}},
            &pak, &error) ||
        !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail("se-q3-music: the lab's pack was not written: " + error, "Skill: classic.");
      return;
    }
  } else {
    for (std::string rest = lab.arg("pack"); !rest.empty();) {
      const size_t comma = rest.find(',');
      const std::string path = rest.substr(0, comma);
      rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
      std::ifstream in(path, std::ios::binary);
      std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
      if (bytes.empty() || !cl::add_archive(files, path, std::move(bytes), error)) {
        std::string what = "se-q3-music: the pack ";
        what += path;
        what += " was not read: ";
        what += error;
        lab.fail(what, "Pass --pack=<the game's .pk3 files, comma-separated>. Skill: classic.");
        return;
      }
    }
  }
  const std::string line = !lab.arg("line").empty() ? lab.arg("line")
                           : own
                               ? std::string("music/intro.wav music/loop.wav")
                               : std::string("music/fla22k_04_intro.wav music/fla22k_04_loop.wav");
  const double length =
      lab.arg("seconds").empty() ? (own ? kLabLength : 40.0) : std::stod(lab.arg("seconds"));
  // A cache of the lab's own, emptied first: the first ask keeps the files, as a first start does.
  const fs::path cache = fs::temp_directory_path() / "se-q3-music-cache";
  std::error_code ec;
  fs::remove_all(cache, ec);

  ge::console::Console con;
  ge::audio::MusicConsole m;
  ge::audio::add_music_commands(con, m);
  cl::add_q3_music(con, m, &files, cache);
  std::vector<std::string> said;
  con.set_sink([&said](std::string_view s) { said.emplace_back(s); });
  ge::audio::Synth synth;
  const cl::MusicNames names = cl::music_names(line);
  cl::play_music_line(m, line);
  for (const std::string& s : said) lab.note(s);

  std::vector<float> out(static_cast<size_t>(kFrame) * 2);
  std::vector<float> heard;  // the first seconds, for the WAV
  gl::Trace left{"loudness", {}, {}};
  double handed_over = -1;  // when the loop took over from the intro
  const int frames = static_cast<int>(length * 50);
  double sum = 0, peak = 0;
  int sounding = 0, silent_after = 0;  // frames with sound; silent frames once it has begun
  for (int f = 0; f < frames; ++f) {
    ge::audio::music_frame(m, synth, con);
    wait_for_decode(m, synth, con);
    if (handed_over < 0 && m.manual == 0 && !names.intro.empty() && names.intro != names.loop &&
        m.player.loops())
      handed_over = f / 50.0;
    synth.render(out.data(), kFrame);
    double energy = 0;
    for (size_t i = 0; i < out.size(); i += 2) {
      energy += double(out[i]) * out[i];
      peak = std::max(peak, double(std::fabs(out[i])));
    }
    const double rms = std::sqrt(energy / kFrame);
    sum += rms;
    if (rms > 1e-4)
      sounding++;
    else if (sounding > 0)
      silent_after++;
    left.x.push_back(f / 50.0);
    left.y.push_back(rms);
    if (heard.size() < size_t{ge::audio::kRate} * 2 * 20)
      heard.insert(heard.end(), out.begin(), out.end());
  }
  size_t kept = 0;
  uint64_t kept_bytes = 0;
  for (auto it = fs::directory_iterator(cache / "music", ec); !ec && it != fs::directory_iterator();
       it.increment(ec)) {
    kept++;
    kept_bytes += it->file_size(ec);
  }
  lab.metric("kept-files", static_cast<double>(kept), "count");
  lab.metric("kept-size", static_cast<double>(kept_bytes) / 1024, "KiB");
  lab.metric("loop-from", handed_over, "s");
  lab.metric("sounding", sounding / 50.0, "s");
  lab.metric("gap", silent_after / 50.0, "s");
  lab.metric("loudness-mean", sum / std::max(frames, 1), "rms");
  lab.metric("peak", peak, "of full scale");
  if (!names.intro.empty() && names.intro != names.loop && handed_over < 0)
    lab.fail(
        "se-q3-music: the loop never took over from the intro in " + std::to_string(length) + " s",
        "Check play_music_line and music_frame's manual track. Skill: classic.");

  gl::LineChart chart;
  chart.frame = {"The music line played: " + line,
                 own ? "the lab's own pack" : "the player's packs", "t (s)",
                 "loudness (rms, left)"};
  chart.traces.push_back(left);
  chart.spikes = false;
  if (handed_over >= 0) chart.marks.push_back({handed_over, "the loop takes over"});
  const gl::Chart drawn = gl::line_chart(chart);
  lab.shot({"loudness",
            "THE INTRO, THEN THE LOOP ROUND AND ROUND",
            "The level's music line kept from the packs and played by the window's music player, "
            "its loudness a fiftieth of a second.",
            "sound from the first frame, the loop taking over where the intro ends (the gap metric "
            "says how long the hand-over is silent), and playing on to the end",
            {{"line", line}, {"packs", own ? "the lab's own" : "the player's"}}},
           gl::to_picture(drawn.plot));
  lab.attach("music.wav", ge::audio::wav_bytes(heard),
             own ? gl::Det::deterministic : gl::Det::measured);
  fs::remove_all(cache, ec);
}

const gl::LabSpec kSpec{
    "se-q3-music",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/q3/client/q3_music (Quake III Arena's music from its packs)",
    "classic",
    "Does a level's music line play from the packs: the intro once, then the loop round and "
    "round?",
    {{"pack", "", "the game's packs (comma-separated .pk3 files; none: a pack written here)"},
     {"line", "", "the music line to play (an intro and a loop; default: one of the packs')"},
     {"seconds", "", "how long to play (default 4 for the lab's pack, 40 for the player's)"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
