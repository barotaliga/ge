// A DEMO SAVED AS A VIDEO FROM THE COMMAND LINE (`demos video`): a demo of the last search, a
// recording by its name or a file, or a stretch of one, drawn by the game's own program with no
// window (client/demos/video_save.hpp: the same way the window saves one), with nobody at the keys.
//
// AN .mp4 IS MADE TO PLAY ANYWHERE, phones too: H.264 pictures with AAC sound. The program writes
// those where the system has the encoders (macOS, Windows). Where it does not (Linux), ffmpeg
// makes them of what was written, when the player has it; without it the file is kept as it is and
// the answer says so, with what would help.
//
// WHOSE EYES: one player's recording is seen through his, and `--player` may name another who
// recorded the same match and whose demo lies here. A recording of everybody follows `--player`
// (a name, or the slot), else the action. TIMES ARE ALWAYS ON THE CLOCK OF THE DEMO NAMED: where
// another's recording is the one seen, the two are put on one clock first (demo_together.hpp).
//
// ge:summary secli demos video and demos moments: a demo or a stretch of it as a video, phones too
// ge:keywords secli demos-video demo-to-video mp4 h264 aac ffmpeg phone highlight player-eyes
// ge:skill replay agent-interface
// ge:test tests/shooters_edge_cli_demos_video_test.cpp
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "capture/phone.hpp"
#include "cli/game/server_finder.hpp"
#include "core/json_write.hpp"
#include "replay/series.hpp"
#include "server/process.hpp"
#include "shooters_edge/cli/demo_finder_internal.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_story.hpp"
#include "shooters_edge/client/demos/demo_together.hpp"
#include "shooters_edge/client/demos/demo_upright.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/window/args.hpp"

namespace shooters_edge::cli::demos {
namespace {

using ge::core::json_bool;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;

constexpr double kAfterMomentS = 4;  // shown after a moment
constexpr double kTellS = 10;        // how often it says how far it is
constexpr int kLeastVideoFov = 60;   // closer is a scope, no view of a game

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

bool is_number(const std::string& s) {
  return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}

// The recording read to its end: who plays in it, and its moments.
bool story_of(const Picked& p, const std::string& file, ge::shooter::MatchStory& out,
              std::string& why) {
  cl::SearchPath files;
  const GameDemos& g = *p.in;
  if (!cl::open_game_dir(g.at.basedir, g.at.game, files, why, profiles::content_of(*g.game), true))
    return false;
  cl::DemoStories stories;
  stories.show_game(cl::adapter_of(*g.game), files.vfs);
  out = stories.now(file, false);
  if (out.state == ge::shooter::MatchStory::State::ready) return true;
  why = file + " does not read to its end";
  return false;
}

// The players' own recordings inside a joined demo (`file`, a .geds of one match), each written to
// a file of its own under the CLI's state: whose, the file, and how long he recorded.
struct Inside {
  std::string player, file;
  double length_s = 0;
};
std::vector<Inside> views_inside(const gc::Ctx& ctx, const Picked& p) {
  std::vector<Inside> out;
  std::vector<uint8_t> bytes;
  gr::SeriesView series;
  std::string why;
  if (lower(fs::path(p.file).extension().string()) != ".geds" || !read_bytes(p.file, bytes) ||
      !gr::read_series(bytes, series, why))
    return out;
  std::error_code ec;
  const fs::path dir = fs::path(ctx.places.state) / "demo-views";
  fs::create_directories(dir, ec);
  for (size_t i = 0; i < series.entries.size(); i++) {
    const std::string file =
        (dir / (fs::path(p.file).stem().string() + "-" + std::to_string(i + 1) + ".ged")).string();
    gr::RecordingFacts f;
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char*>(series.entries[i].bytes.data()),
               static_cast<std::streamsize>(series.entries[i].bytes.size()));
    if (cl::list_demo_file(file, &cl::adapter_of(*p.in->game), f, why) == cl::ListedDemo::read &&
        !f.recorder.empty())
      out.push_back({f.recorder, file, static_cast<double>(f.duration_ms) / 1000});
  }
  // The same player twice (he stopped and started again): his longer one first.
  std::stable_sort(out.begin(), out.end(),
                   [](const Inside& a, const Inside& b) { return a.length_s > b.length_s; });
  return out;
}

// Who is watched, and in which file.
struct Eyes {
  std::string file{};    // the recording seen
  std::string player{};  // whose eyes, where they were named
  int track = -1;        // the slot followed in a recording of everybody
  std::string clock{};   // the recording whose clock times are on; "": `file`'s own
};

// The eyes of `who` in `p`, whose facts are `f`. False with `why`, which names those there are.
bool eyes_of(gc::Ctx& ctx, const Picked& p, const gr::RecordingFacts& f, const std::string& who,
             Eyes& out, std::string& why) {
  const std::string asked = lower(who);
  const auto his = [&asked](const std::string& name) {
    return lower(plain(name)).find(asked) != std::string::npos;
  };
  std::string names;
  const auto other = [&names](const std::string& name) {
    names += (names.empty() ? "" : ", ") + plain(name);
  };
  if (!f.recorder.empty()) {  // one player's view: his, one joined to it, or one beside it
    std::vector<Inside> all = views_inside(ctx, p);
    out.clock = p.file;
    for (const Inside& v : all)
      if (v.player == f.recorder && out.clock == p.file) out.clock = v.file;
    if (all.empty())
      for (const MatchView& v : find_views(ctx, p, f, Beside::leave, 0).all)
        all.push_back({v.player, v.file});
    for (const Inside& v : all) {
      if (his(v.player)) {
        out.file = v.file;
        out.player = plain(v.player);
        if (out.clock == out.file) out.clock.clear();
        return true;
      }
      other(v.player);
    }
    why =
        "no recording of this match here is seen through " + who + "'s eyes; those here: " + names;
    return false;
  }
  ge::shooter::MatchStory story;
  if (!story_of(p, p.file, story, why)) return false;
  for (const ge::shooter::StoryPlayer& one : story.players) {
    if (is_number(who) ? one.slot == std::stoi(who.substr(0, 4)) : his(one.name)) {
      out.track = one.slot;
      out.player = one.name;
      return true;
    }
    other(one.name);
  }
  why = "nobody in it is called " + who + "; its players: " + names;
  return false;
}

// Two recordings of one match on one clock.
class OneClock {
 public:
  bool open(const Picked& p, const std::string& from, const std::string& to, std::string& why) {
    std::vector<cl::TogetherFile> files{{from, {}}, {to, {}}};
    for (cl::TogetherFile& f : files)
      if (!read_bytes(f.name, f.bytes)) {
        why = "cannot read " + f.name;
        return false;
      }
    const std::atomic<bool> stop{false};
    if (cl::join_demos(std::move(files), cl::client_module(p.in->game->id), stop, both_, why))
      return true;
    why = "the two players' demos do not go on one clock: " + why;
    return false;
  }
  // The moment `s` of the first on the second's clock, or back; -1 it was not recording then.
  double there(double s) const { return cl::line_at(both_, 1, cl::match_at(both_, 0, s)); }
  double back(double s) const { return cl::line_at(both_, 0, cl::match_at(both_, 1, s)); }

 private:
  cl::Together both_;
};

// "4:31", "4:31.5" or seconds; -1 it is no time.
double read_time(const std::string& text) {
  const size_t colon = text.find(':');
  const std::string whole = colon == std::string::npos ? "0" : text.substr(0, colon);
  const std::string rest = colon == std::string::npos ? text : text.substr(colon + 1);
  if (!is_number(whole) || whole.size() > 5 || rest.empty() || rest.size() > 9 ||
      rest.find_first_not_of("0123456789.") != std::string::npos)
    return -1;
  return std::stoi(whole) * 60 + std::strtod(rest.c_str(), nullptr);
}

// What the program said since the last look.
struct Said {
  std::string log;
  std::streamoff at = 0;
  std::string rest{}, saved{}, failed{}, last{};
  double at_s = 0, of_s = 0;
  bool anywhere = false;

  void read() {
    std::ifstream in(log, std::ios::binary);
    in.seekg(at);
    std::string more((std::istreambuf_iterator<char>(in)), {});
    at += static_cast<std::streamoff>(more.size());
    rest += more;
    for (size_t end = 0; (end = rest.find('\n')) != std::string::npos; rest.erase(0, end + 1)) {
      const std::string line = rest.substr(0, end);
      const cl::VideoLine l = cl::read_video_line(line);
      if (l.kind == cl::VideoLine::Kind::at) at_s = l.at_s, of_s = l.of_s;
      if (l.kind == cl::VideoLine::Kind::saved) saved = l.words;
      if (l.kind == cl::VideoLine::Kind::failed) failed = l.words;
      if (line.find(cl::kPlaysAnywhere) != std::string::npos) anywhere = true;
      if (!line.empty()) last = line;
    }
  }
};

void tell(const std::string& line) {
  std::fprintf(stderr, "%s\n", line.c_str());
  std::fflush(stderr);
}

std::string clock(double s) {
  const auto t = static_cast<long long>(s);
  char b[32];
  std::snprintf(b, sizeof b, "%lld:%02lld", t / 60, t % 60);
  return b;
}

std::string clock_exact(double s) {
  const auto t = std::llround(s * 10);
  char b[32];
  std::snprintf(b, sizeof b, "%lld:%02lld.%lld", t / 600, t / 10 % 60, t % 10);
  return b;
}

// `file` made H.264 and AAC by the player's ffmpeg, in its place. False with `why`.
bool for_phones(const std::string& file, const std::string& log, std::string& why) {
  const std::string part = fs::path(file).replace_extension(".part.mp4").string();
  int code = 0;
  std::error_code ec;
  if (!ge::server::run_wait(
          {"ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error",     "-y",         "-i",
           file,     "-c:v",     "libx264",      "-crf",      "19",        "-pix_fmt",   "yuv420p",
           "-c:a",   "aac",      "-b:a",         "192k",      "-movflags", "+faststart", part},
          log, code, why)) {
    why = "ffmpeg is not installed here";
    return false;
  }
  if (code == 0) fs::rename(part, file, ec);
  if (code == 0 && !ec) return true;
  fs::remove(part, ec);
  why = "ffmpeg could not do it (read " + log + ")";
  return false;
}

}  // namespace

int cmd_demos_video(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  std::string asked_out;
  if (ctx.words.size() == 2) {
    asked_out = ctx.words[1];
    ctx.words.pop_back();
  }
  std::error_code ec;
  fs::path out = asked_out.empty() ? fs::path() : fs::absolute(asked_out, ec);
  const std::string ext = lower(out.extension().string());
  if (!out.empty() && ext != ".mp4" && ext != ".webm" && ext != ".mkv" && ext != ".gif")
    return gc::refuse(ctx, 2, out.filename().string() + " names no video",
                      "end its name in .mp4 (plays anywhere), .webm, .mkv or .gif (no sound)");
  if (const std::string fov = ctx.flag("fov");
      ctx.has("fov") && (!is_number(fov) || fov.size() > 3 || std::stoi(fov) < kLeastVideoFov ||
                         std::stoi(fov) > static_cast<int>(cl::kMostVideoFov)))
    return gc::refuse(ctx, 2, "--fov=" + fov + " is no field of view",
                      "a whole number from 60 (close) to 140 (wide)");
  Picked p;
  int exit = 0;
  if (!pick(ctx, "demos video", p, exit)) return exit;
  gr::RecordingFacts f;
  std::string why;
  if (cl::list_demo_file(p.file, &cl::adapter_of(*p.in->game), f, why) != cl::ListedDemo::read)
    return gc::refuse(ctx, 1, p.file + " does not play: " + why, "secli demos find (pick another)");
  if (why = missing_for(*p.in, f); !why.empty())
    return gc::refuse(ctx, 1, "the demo is at " + p.file + ", but " + why,
                      "put what is missing in place");
  Eyes eyes{.file = p.file};
  if (ctx.has("player") && !eyes_of(ctx, p, f, ctx.flag("player"), eyes, why))
    return gc::refuse(ctx, 1, why, "--player=<one of those>, or leave it out");
  if (eyes.file.empty()) eyes.file = p.file;
  const std::string& file = eyes.file;
  std::map<std::string, std::string> times;
  for (const char* const at : {"from", "to"})
    if (ctx.has(at)) times[at] = ctx.flag(at);
  if (!times.empty() && !eyes.clock.empty()) {  // the same moment in another's recording
    OneClock clocks;
    if (!clocks.open(p, eyes.clock, file, why))
      return gc::refuse(ctx, 1, why, "name " + file + " itself, with times on its own clock");
    for (auto& [name, text] : times) {
      std::string flag = "--";
      flag.append(name).append("=").append(text);
      const double asked = read_time(text);
      if (asked < 0) return gc::refuse(ctx, 2, flag + " is no time", "write it as 4:31");
      const double there = clocks.there(asked);
      if (there < 0)
        return gc::refuse(ctx, 1, eyes.player + " was not recording at " + text,
                          "another moment, or another player");
      text = clock_exact(there);
    }
  }
  if (out.empty()) {  // here, by the demo's name
    std::string name = fs::path(p.file).filename().string();
    name.resize(std::min(name.find('.'), name.size()));
    out = fs::absolute(name + ".mp4", ec);
  }
  if (fs::exists(out, ec))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "name another file, or delete it");

  const std::string program = ge::server::program_path(ctx.flag("bin", ctx.self_dir), "se");
  std::vector<std::string> job = {"-demovideo", file, out.string()};
  for (const auto& [name, text] : times)
    job.emplace_back("--").append(name).append("=").append(text);
  for (const char* same : {"highlight", "size", "fps"})
    if (ctx.has(same)) job.push_back("--" + std::string(same) + "=" + ctx.flag(same));
  cl::VideoPlace place{.program = program,
                       .game = base_game(p.in->ctx).game,
                       .basedir = p.in->at.basedir,
                       .folder = p.in->at.game};
  if (ctx.has("clean"))
    place.sets = {{"demo_video_text", "0"}, {"demo_video_messages", "0"}, {"demo_video_hud", "0"}};
  std::vector<std::string> argv = cl::program_args(place, job, cl::this_process());
  if (eyes.track >= 0) argv.insert(argv.end(), {"+demo_track", std::to_string(eyes.track)});
  if (ctx.has("fov")) argv.insert(argv.end(), {"+demo_video_fov", ctx.flag("fov")});
  if (ctx.has("classic")) argv.insert(argv.end(), {"+vid_classic", "1"});
  std::string line;
  for (const std::string& w : argv)
    line += (line.empty() ? "" : " ") + (w.find(' ') == std::string::npos ? w : "'" + w + "'");
  const auto answer = [&](const std::string& made, bool anywhere, const std::string& text,
                          const std::string& summary, const std::string& next) {
    return gc::answer(
        ctx,
        json_obj({{"file", json_str(made)},
                  {"bytes",
                   json_num(made.empty() ? 0LL : static_cast<long long>(fs::file_size(made, ec)))},
                  {"plays_anywhere", made.empty() ? "null" : json_bool(anywhere)},
                  {"demo", json_str(file)},
                  {"map", json_str(f.map)},
                  {"player", json_str(eyes.player)},
                  {"command", json_str(line)}}),
        text, summary, next);
  };
  if (ctx.has("dry-run"))
    return answer("", false, line + "\n",
                  "would make the video (--dry-run: nothing started)" +
                      std::string(times.empty() || eyes.clock.empty()
                                      ? ""
                                      : "; the times above are the same moment on the clock of " +
                                            eyes.player + "'s own demo"),
                  "the same without --dry-run");
  if (!fs::exists(program, ec))
    return gc::refuse(ctx, 1, program + " is not there",
                      "build it, or pass --bin=<the folder holding se>");
  fs::create_directories(ctx.places.logs, ec);
  Said said{.log = (fs::path(ctx.places.logs) / "video.log").string()};
  said.at = fs::exists(said.log, ec) ? static_cast<std::streamoff>(fs::file_size(said.log, ec)) : 0;
  long pid = 0;
  if (!ge::server::spawn_detached(argv, "", said.log, pid, why))
    return gc::refuse(ctx, 1, why, "read " + said.log);
  for (double told = now_s(); ge::server::process_alive(pid);) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    if (now_s() - told < kTellS) continue;
    told = now_s();
    said.read();
    tell("video: " +
         (said.at_s > 0 ? clock(said.at_s) + " of " +
                              (said.of_s > 0 ? clock(said.of_s) : std::string("the demo"))
                        : std::string("loading the map (a minute, many without a graphics card)")));
  }
  said.read();
  if (said.saved.empty())
    return gc::refuse(ctx, 1,
                      "no video was made: " + (!said.failed.empty() ? said.failed : said.last),
                      "read " + said.log);
  // `.mp4` is asked for by those who want it to play anywhere.
  bool anywhere = said.anywhere;
  std::string next = "play it, or send it";
  if (!anywhere && lower(fs::path(said.saved).extension().string()) == ".mp4") {
    tell("video: made ready for phones (H.264 and AAC)");
    anywhere = for_phones(said.saved, said.log, why);
    if (!anywhere)
      next = why +
             ", and this system has no H.264 and AAC encoder of its own, so an iPhone may not "
             "play it; with ffmpeg installed the same command makes one that does";
  }
  int w = 0, h = 0;
  if (cl::size_named(ctx.flag("size"), w, h) && ge::capture::upright(w, h))
    if (const std::string longer = ge::capture::phone_limits(said.of_s > 0 ? said.of_s : said.at_s);
        !longer.empty())
      next = longer + " " + next;
  return answer(said.saved, anywhere, said.saved + "\n",
                anywhere ? "saved, and it plays on phones too" : "saved", next);
}

int cmd_demos_moments(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  Picked p;
  int exit = 0;
  if (!pick(ctx, "demos moments", p, exit)) return exit;
  gr::RecordingFacts f;
  std::string why;
  if (cl::list_demo_file(p.file, &cl::adapter_of(*p.in->game), f, why) != cl::ListedDemo::read)
    return gc::refuse(ctx, 1, p.file + " does not play: " + why, "secli demos find (pick another)");
  Eyes eyes{.file = p.file, .player = plain(f.recorder)};
  if (ctx.has("player") && !eyes_of(ctx, p, f, ctx.flag("player"), eyes, why))
    return gc::refuse(ctx, 1, why, "--player=<one of those>, or leave it out");
  if (eyes.file.empty()) eyes.file = p.file;
  ge::shooter::MatchStory story;
  if (!story_of(p, eyes.file, story, why))
    return gc::refuse(ctx, 1, why, "secli demos find (pick another)");
  std::vector<ge::shooter::StoryMoment> best = std::move(story.moments);
  const auto side = [&](const ge::shooter::StoryMoment& m) {  // a team's, no player's
    return m.slot < 0 &&
           std::ranges::any_of(f.teams, [&](const auto& t) { return plain(t.name) == m.who; });
  };
  if (ctx.has("player"))
    std::erase_if(
        best, [&](const auto& m) { return side(m) || (!m.who.empty() && m.who != eyes.player); });
  if (!eyes.clock.empty()) {  // told on the clock of the demo named
    OneClock clocks;
    if (!clocks.open(p, eyes.clock, eyes.file, why))
      return gc::refuse(ctx, 1, why, "secli demos moments " + eyes.file);
    for (ge::shooter::StoryMoment& m : best)
      m.from_s = clocks.back(m.from_s), m.at_s = clocks.back(m.at_s);
    std::erase_if(best, [](const auto& m) { return m.from_s < 0 || m.at_s < 0; });
  }
  std::stable_sort(best.begin(), best.end(),
                   [](const auto& a, const auto& b) { return a.worth > b.worth; });
  const size_t count = best.size();
  best.resize(
      std::min(count, static_cast<size_t>(std::max(1.0, gc::seconds_flag(ctx, "limit", 20)))));
  std::vector<std::string> rows, players;
  std::string text;
  for (const ge::shooter::StoryMoment& m : best) {
    const std::string from = clock(m.from_s), to = clock(m.at_s + kAfterMomentS);
    rows.push_back(json_obj({{"from", json_str(from)},
                             {"to", json_str(to)},
                             {"at", json_str(clock_exact(m.at_s))},
                             {"player", json_str(side(m) ? "" : m.who)},
                             {"side", json_str(side(m) ? m.who : "")},
                             {"what", json_str(m.what)}}));
    text.append("  ").append(from).append(" to ").append(to);
    text.append("  (at ").append(clock_exact(m.at_s)).append(")  ");
    if (!m.who.empty()) text.append(m.who).append(": ");
    text.append(m.what).append("\n");
  }
  for (const ge::shooter::StoryPlayer& one : story.players)
    players.push_back(json_obj({{"slot", json_num(static_cast<long long>(one.slot))},
                                {"name", json_str(one.name)},
                                {"team", json_str(one.team)},
                                {"score", json_num(static_cast<long long>(one.score))}}));
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(p.file)},
                {"length", json_str(clock(story.length_s))},
                {"moments", json_arr(rows)},
                {"players", json_arr(players)}}),
      text,
      count == 0 ? "no moments found in it" : std::to_string(count) + " moments, the best first",
      "secli demos video " + ctx.words[0] + " <out>.mp4 --from=<m:ss> --to=<m:ss> --player=<name>");
}

void add_demo_video(gc::Spec& s) {
  s.commands.push_back({"demos moments", "<number|name|file>",
                        "the best moments of a demo, the best first: from when to when, whose and "
                        "what (a triple kill, a quad run, the lead taken); for demos video",
                        "demos moments 1", "shooters_edge", cmd_demos_moments});
  s.command_flags.push_back({"demos moments",
                             {{"limit", "<n>", "the most shown (default 20)"},
                              {"player", "<name|slot>",
                               "his alone: anybody's in a recording of everybody, else one who "
                               "recorded the same match"},
                              {"game", "<word>", "the game it is of, for one named by its name"},
                              {"wait", "<s>", "the most seconds to wait for a demo at a source"}}});
  s.commands.push_back(
      {"demos video", "<number|name|file> [<out>]",
       "a demo, or a stretch of it, saved as a video with its sound, and no window opens: an .mp4 "
       "(the default) plays on phones too; .webm, .mkv, or .gif without sound",
       "demos video 1 duel.mp4 --from=4:31 --to=4:50", "shooters_edge", cmd_demos_video});
  s.command_flags.push_back(
      {"demos video",
       {{"from", "<m:ss>", "where it starts, on the clock of the demo named (default: the start)"},
        {"to", "<m:ss>", "where it ends (default: the end)"},
        {"highlight", "<n>", "the followed player's nth highlight, in place of --from and --to"},
        {"player", "<name|slot>",
         "whose eyes: anybody's in a recording of everybody (default: the action), else one who "
         "recorded the same match"},
        {"size", "<size>",
         "480p, 720p, 1080p (the default), 1440p, 4k, <width>x<height>, or upright: 1080x1920 for "
         "Instagram, TikTok and YouTube Shorts"},
        {"fov", "<degrees>",
         "how wide it shows the game, 60 to 140, counted as the game's own fov is (default 90; "
         "upright 110)"},
        {"fps", "<n>", "pictures a second (default 60)"},
        {"clean", "", "the picture alone: no status bar, no words, no chat"},
        {"classic", "", "the original game's look in place of the newer one"},
        {"game", "<word>", "the game it is of, for one named by its name"},
        {"wait", "<s>", "the most seconds to wait for a demo at a source"},
        {"dry-run", "", "print the game's command line, make nothing"}}});
}

}  // namespace shooters_edge::cli::demos
