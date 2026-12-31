// LAB `se-remix-voice`: QUAKE III ARENA'S ANNOUNCER IN QUAKE (classic remix's `cr_announcer q3`,
// client/remix/remix_voice.hpp). Bots play a deathmatch under Quake's own rules (`rules q1`) on the
// test arena with a frag limit and a time limit; every server frame each bot's standing (its frags,
// the best of the others', the limits, the clock) is told to a voice of its own, as the window
// tells its player's, and every word the voice starts is kept with its time. Then a lobby's count
// down of six seconds is told to one more voice. Tables: every word each bot heard, why, and when;
// the count down's words. Each bot's frags are judged as Quake III Arena's awards too (`cr_awards
// q3`): a frag within three seconds of the last says "excellent". Picture: the frags against the
// clock, the words of the bot that ended with the most frags marked on it. The lab fails when no
// bot heard the lead change or the count down said no "fight".
//
// ge:summary Lab: Quake III Arena's announcer over a Quake deathmatch: lead, frags and time left
// ge:keywords lab se-remix-voice cr_announcer remix-voice announcer lead-change frag-limit
// ge:keywords time-limit count-down quake-rules arena bots
// ge:skill shooter labs audio
// ge:test tests/shooters_edge_remix_voice_test.cpp
// A build without the games it compares has no such lab (Quake III's announcer in Quake's arena;
// SE_GAMES).
#if SE_BUILT_Q1 && SE_BUILT_Q3
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "arena_chart.hpp"
#include "core/num_text.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/remix/remix_medals.hpp"
#include "shooters_edge/client/remix/remix_voice_q3.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/rules_arena.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gc = ge::classic;
namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;
using Inputs = std::vector<std::pair<std::string, std::string>>;

constexpr double kFrame = 0.013;  // a server frame, s

double time_of(const sv::ModMatchReport& r, size_t frame) {
  return r.end_time - kFrame * static_cast<double>(r.frames) +
         kFrame * static_cast<double>(frame + 1);
}

// The recording's name without its folder and kind: "feedback/takenlead.wav" -> "takenlead".
std::string word_of(std::string_view file) {
  const size_t slash = file.rfind('/');
  std::string w(slash == std::string_view::npos ? file : file.substr(slash + 1));
  if (w.size() > 4) w.resize(w.size() - 4);
  return w;
}

struct Heard {
  double at = 0;
  std::string word;
  int score = 0, best_other = 0;
};

// Every word bot `k` hears over the match.
std::vector<Heard> listen_as(const sv::ModMatchReport& r, size_t k, int32_t frag_limit,
                             int32_t time_limit) {
  std::vector<Heard> out;
  cl::RemixVoice voice;
  cl::RemixAwards awards;  // cr_awards q3: the bot's frags judged as Quake III Arena's medals
  const sv::PlayerPath& me = r.players[k];
  for (size_t i = 0; i < me.frags_at.size(); i++) {
    cl::VoiceStanding s;
    s.in_game = true;
    s.level = 1;
    s.time_ms = static_cast<int32_t>(std::lround(time_of(r, i) * 1000));
    s.played_ms = s.time_ms;
    s.frag_limit = frag_limit;
    s.time_limit = time_limit;
    s.score = static_cast<int32_t>(me.frags_at[i]);
    for (size_t o = 0; o < r.players.size(); o++) {
      if (o == k || i >= r.players[o].frags_at.size()) continue;
      const int32_t f = static_cast<int32_t>(r.players[o].frags_at[i]);
      if (!s.others || f > s.best_other) s.best_other = f, s.others = true;
    }
    cl::remix_awards_frame(awards, s);
    std::vector<gc::Q3Word> words;
    cl::remix_voice_frame(voice, s, true, words);
    for (const gc::Q3Word& w : words)
      out.push_back({time_of(r, i), word_of(w.file), s.score, s.best_other});
  }
  return out;
}

// The same match as a demo watched (or a server joined) shows it to bot `k`: each frame a stream's
// state (every slot's frags, the server's info with the limits, the clock), told through
// `demo_voice_standing` as the window tells a demo's player, with the awards judged too.
std::vector<Heard> watch_as(const sv::ModMatchReport& r, size_t k, int32_t frag_limit,
                            int32_t time_limit) {
  std::vector<Heard> out;
  cl::RemixVoice voice;
  cl::RemixAwards awards;
  cl::DemoVoiceClock clock;
  cl::DemoState ds;
  ds.protocol = 28;
  ds.map = "arena";
  ds.levels = 1;
  ds.player = static_cast<int>(k);
  ds.serverinfo = {{"timelimit", std::to_string(time_limit)},
                   {"fraglimit", std::to_string(frag_limit)}};
  for (size_t o = 0; o < r.players.size() && o < ds.names.size(); o++)
    ds.names[o] = r.players[o].name;
  for (size_t i = 0; i < r.players[k].frags_at.size(); i++) {
    ds.time = time_of(r, i);
    for (size_t o = 0; o < r.players.size() && o < ds.frags.size(); o++)
      if (i < r.players[o].frags_at.size())
        ds.frags[o] = static_cast<int32_t>(r.players[o].frags_at[i]);
    cl::VoiceStanding s = cl::demo_voice_standing(ds, clock);
    cl::remix_awards_frame(awards, s);
    std::vector<gc::Q3Word> words;
    cl::remix_voice_frame(voice, s, true, words);
    for (const gc::Q3Word& w : words)
      out.push_back({ds.time, word_of(w.file), s.score, s.best_other});
  }
  return out;
}

// Why a word was said, in the lab's words.
std::string why_of(const Heard& h) {
  if (h.word == "takenlead") return "ahead of every other bot";
  if (h.word == "tiedlead") return "level with the best of the others";
  if (h.word == "lostlead") return "someone else ahead";
  if (h.word == "excellent") return "a frag within three seconds of the last";
  if (h.word.find("frag") != std::string::npos) return "the leader that near the frag limit";
  if (h.word.find("minute") != std::string::npos || h.word == "sudden_death")
    return "the time limit that near";
  return "";
}

sv::ModMatchReport play(gl::Lab& lab) {
  sv::ModMatchOptions o;
  o.native = &sv::arena_rules();
  o.entities = sv::kBaselineArenaEntities;
  o.press_when_dead = true;
  o.bots = static_cast<int>(lab.arg_num("bots"));
  o.max_frames = static_cast<int>(lab.arg_num("frames"));
  o.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  o.console = {"localinfo rules q1", "deathmatch 1", "timelimit " + lab.arg("timelimit"),
               "fraglimit " + lab.arg("fraglimit")};
  return sv::run_mod_match(o);
}

// A lobby's count down of six seconds, told every tenth of a second, then the match's first
// frame on the map the lobby restarted for it.
std::vector<Heard> count_down() {
  std::vector<Heard> out;
  cl::RemixVoice voice;
  constexpr int32_t kStarts = 16000;
  for (int32_t t = 10000; t <= kStarts + 100; t += 100) {
    cl::VoiceStanding s;
    s.in_game = true;
    s.level = t < kStarts ? 1 : 2;
    s.time_ms = s.played_ms = t < kStarts ? t : t - kStarts;
    s.warm_up = t < kStarts;
    s.starts_ms = t < kStarts ? kStarts : 0;
    std::vector<gc::Q3Word> words;
    cl::remix_voice_frame(voice, s, true, words);
    for (const gc::Q3Word& w : words) out.push_back({(t - kStarts) / 1000.0, word_of(w.file)});
  }
  return out;
}

// The frags of every bot against the clock, `first`'s words marked; `watched` the same match as a
// demo watched (the picture's id and its title say which).
gl::LineChart chart_of(const sv::ModMatchReport& r, size_t top, const std::vector<Heard>& first,
                       bool watched) {
  gl::LineChart c;
  c.spikes = false;
  c.frame = {
      watched ? "QUAKE III ARENA'S ANNOUNCER OVER A QUAKE DEATHMATCH WATCHED AS A DEMO"
              : "QUAKE III ARENA'S ANNOUNCER OVER A QUAKE DEATHMATCH",
      "each bot's frags under Quake's rules; marked: every word " + r.players[top].name +
          (watched ? " heard from the stream (demo_voice_standing)" : " heard (cr_announcer q3)"),
      "server time (s)", "frags"};
  for (const sv::PlayerPath& p : r.players) {
    gl::Trace t{p.name, {}, {}};
    for (size_t i = 0; i < p.frags_at.size(); i++) {
      t.x.push_back(time_of(r, i));
      t.y.push_back(p.frags_at[i]);
    }
    c.traces.push_back(t);
  }
  for (const Heard& h : first) c.marks.push_back({h.at, h.word});
  return c;
}

// The same count down heard on a match server joined (or in its demo): no start time on the
// wire, only the centre print it sends each second ("Countdown: 6" in its colours), read by
// `demo_voice_standing`.
std::vector<Heard> count_down_joined() {
  std::vector<Heard> out;
  cl::RemixVoice voice;
  cl::DemoVoiceClock clock;
  cl::DemoState ds;
  ds.protocol = 28;
  ds.map = "dm2";
  ds.levels = 1;
  ds.names[0] = "player";
  constexpr int kStartsTenths = 160;
  for (int tenth = 100; tenth <= kStartsTenths + 1; tenth++) {
    ds.time = tenth / 10.0;
    const int left = (kStartsTenths - tenth) / 10;
    ds.centre = tenth % 10 == 0 && left > 0
                    ? "^Countdown^: " + std::to_string(left) + "\n\nDeathmatch 1\n"
                    : std::string();
    std::vector<gc::Q3Word> words;
    cl::remix_voice_frame(voice, cl::demo_voice_standing(ds, clock), true, words);
    for (const gc::Q3Word& w : words)
      out.push_back({ds.time - kStartsTenths / 10.0, word_of(w.file)});
  }
  return out;
}

void draw(gl::Lab& lab, const sv::ModMatchReport& r, size_t top, const std::vector<Heard>& first,
          const std::vector<Heard>& watched, const Inputs& in) {
  la::shoot(lab, "voice-watched", gl::line_chart(chart_of(r, top, watched, true)),
            "The same match as a demo watched or a server joined shows it: each frame a stream's "
            "state (every slot's frags, the server's info, the clock) told to the voice through "
            "demo_voice_standing, as the window tells a demo's player. The words and the awards "
            "come at the same moments as in the match hosted.",
            "the same marks as the hosted chart's, at the same times", in);
  la::shoot(lab, "voice", gl::line_chart(chart_of(r, top, first, false)),
            "Each bot's frags under Quake's own deathmatch rules, a server frame a point, and "
            "every word Quake III Arena's announcer said to the bot that ended with the most "
            "frags: the lead taken when it "
            "went ahead of every other bot, tied when it drew level with the best of them, lost "
            "when one passed it; the frags left as the leader came within three, two and one of "
            "the limit; the time left by the limit; excellent for a frag within three seconds of "
            "the last (cr_awards q3).",
            "a takenlead mark where the marked bot's line rises above every other, a lostlead mark "
            "where another line passes it; a frags-left mark where the top line reaches the limit "
            "less three, two and one",
            in);
}

// The medals as a player sees them (`cr_awards q3`): an excellent, a third impressive and a twelfth
// humiliation, each at the moment it shows, over `backdrop` (a view of a Quake map, else a plain
// field). The pictures are Quake III Arena's from `q3` (its baseq3 folder); without it a plain
// stand-in of each, so the run needs no install.
void shoot_medals(gl::Lab& lab, const Inputs& in) {
  constexpr int kW = 960, kH = 540;
  cl::RemixMedals m;
  if (const std::string q3 = lab.arg("q3"); !q3.empty()) {
    const size_t cut = q3.find_last_of('/');
    cl::SearchPath files;
    std::string why;
    const ge::classic::content::Profile* p = ge::classic::content::find_profile("q3");
    if (p != nullptr && cl::open_game_dir(q3.substr(0, cut), q3.substr(cut + 1), files, why, *p))
      cl::read_medal_pictures(m, files);
    else
      lab.note("se-remix-voice: Quake III Arena's files did not open (" + why + "): stand-ins");
  }
  for (size_t a = 0; a < m.pictures.size(); a++)
    if (m.pictures[a].empty())
      m.pictures[a] = ge::ui::make_image(32, 32, {0.9F, 0.7F - 0.1F * float(a), 0.2F, 1});
  ge::ui::Image back = ge::ui::make_image(kW, kH, {0.18F, 0.16F, 0.13F, 1});
  if (const std::string b = lab.arg("backdrop"); !b.empty())
    if (std::optional<gl::Picture> pic = gl::read_png(b);
        pic && pic->width == kW && pic->height >= kH) {
      pic->rgba.resize(size_t(kW) * kH * 4);
      back.rgba = std::move(pic->rgba);
    }
  const struct {
    gc::Q3Award award;
    int32_t count;
    const char* name;
  } shown[] = {{gc::Q3Award::excellent, 1, "excellent"},
               {gc::Q3Award::impressive, 3, "impressive"},
               {gc::Q3Award::humiliation, 12, "humiliation"}};
  for (const auto& s : shown) {
    m.show = {};
    gc::Q3AwardCounts before = {}, now = {};
    before[size_t(s.award)] = s.count - 1;
    now[size_t(s.award)] = s.count;
    cl::remix_medals_frame(m, before, now, 1000);
    cl::remix_medals_frame(m, now, now, 1500);  // half a second on
    ge::ui::DrawList dl;
    dl.begin(kW, kH);
    cl::draw_remix_medal(dl, kW, kH, m);
    ge::ui::Image img = back;
    ge::ui::render(dl, img);
    gl::Picture pic;
    pic.width = img.width, pic.height = img.height, pic.rgba = std::move(img.rgba);
    lab.shot({std::string("medal-") + s.name, std::string("A MEDAL IN QUAKE: ") + s.name,
              "Quake III Arena's " + std::string(s.name) +
                  " medal (cr_awards q3) as it shows in "
                  "a Quake match half a second after the player earns it, the player's " +
                  std::to_string(s.count) +
                  (s.count >= 10 ? ": one medal and the count under it" : ": that many in a row"),
              "the medal above the middle of the view, the Quake view and status bar under it", in},
             pic);
  }
}

void run(gl::Lab& lab) {
  const int32_t frag_limit = static_cast<int32_t>(lab.arg_num("fraglimit"));
  const int32_t time_limit = static_cast<int32_t>(lab.arg_num("timelimit"));
  const Inputs in = {{"bots", lab.arg("bots")},
                     {"fraglimit", lab.arg("fraglimit")},
                     {"timelimit min", lab.arg("timelimit")},
                     {"seed", lab.arg("seed")}};
  const sv::ModMatchReport r = play(lab);
  if (!r.ok || r.players.empty()) {
    lab.fail("se-remix-voice: " + r.error,
             "next: run tests/shooters_edge_quake_rules_test.cpp, which names the failing mode");
    return;
  }
  gl::LabTable words{"every word each bot heard",
                     {"bot", "time (s)", "word", "its frags", "best other's", "why"},
                     {}};
  int leads = 0, total = 0, medals = 0;
  std::vector<Heard> first;
  size_t top = 0;  // the bot charted: the one with the most frags at the end
  for (size_t k = 1; k < r.players.size(); k++)
    if (r.players[k].frags > r.players[top].frags) top = k;
  for (size_t k = 0; k < r.players.size(); k++) {
    const std::vector<Heard> heard = listen_as(r, k, frag_limit, time_limit);
    if (k == top) first = heard;
    for (const Heard& h : heard) {
      total++;
      if (h.word.find("lead") != std::string::npos) leads++;
      if (h.word == "excellent") medals++;
      words.rows.push_back({r.players[k].name, to_fixed(h.at, 2), h.word, std::to_string(h.score),
                            std::to_string(h.best_other), why_of(h)});
    }
  }
  lab.table(words);
  // The charted bot's words again, the match seen as a demo watched: the same words, at the same
  // moments but for the level's first frame (a stream's level clock starts at its first frame).
  const std::vector<Heard> watched = watch_as(r, top, frag_limit, time_limit);
  gl::LabTable seen{"the charted bot's words, hosted and watched as a demo",
                    {"word", "hosted (s)", "watched (s)"},
                    {}};
  size_t same = 0;
  for (size_t i = 0; i < std::max(first.size(), watched.size()); i++) {
    const bool h = i < first.size(), d = i < watched.size();
    if (h && d && first[i].word == watched[i].word) same++;
    seen.rows.push_back({h   ? first[i].word
                         : d ? watched[i].word
                             : "",
                         h ? to_fixed(first[i].at, 2) : "-", d ? to_fixed(watched[i].at, 2) : "-"});
  }
  lab.table(seen);
  lab.metric("voice.watched-words", static_cast<double>(watched.size()), "count");
  lab.metric("voice.watched-same", static_cast<double>(same), "count");
  const std::vector<Heard> counted = count_down();
  gl::LabTable cd{"a lobby's count down of six seconds", {"time to the match (s)", "word"}, {}};
  bool fight = false;
  for (const Heard& h : counted) {
    cd.rows.push_back({to_fixed(h.at, 1), h.word});
    fight = fight || h.word == "fight";
  }
  lab.table(cd);
  const std::vector<Heard> joined = count_down_joined();
  gl::LabTable cj{"the same count down on a match server joined, from its centre prints",
                  {"time to the match (s)", "word"},
                  {}};
  bool joined_fight = false;
  for (const Heard& h : joined) {
    cj.rows.push_back({to_fixed(h.at, 1), h.word});
    joined_fight = joined_fight || h.word == "fight";
  }
  lab.table(cj);
  lab.metric("voice.joined-count-down-words", static_cast<double>(joined.size()), "count");
  if (!joined_fight)
    lab.fail("se-remix-voice: the count down heard from a server's centre prints never said fight",
             "next: run tests/shooters_edge_remix_voice_test.cpp's centre print case");
  lab.metric("voice.words", total, "count");
  lab.metric("voice.lead-words", leads, "count");
  lab.metric("voice.excellent-words", medals, "count");
  lab.metric("voice.count-down-words", static_cast<double>(counted.size()), "count");
  lab.metric("match.end-s", r.end_time, "s");
  if (leads == 0)
    lab.fail("se-remix-voice: no bot heard the lead change",
             "next: run tests/shooters_edge_remix_voice_test.cpp's lead case");
  if (!fight)
    lab.fail("se-remix-voice: the count down never said fight",
             "next: run tests/shooters_edge_remix_voice_test.cpp's count down case");
  draw(lab, r, top, first, watched, in);
  shoot_medals(lab, in);
}

const gl::LabSpec kSpec{
    "se-remix-voice",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/client/remix/remix_voice.cpp (classic remix's cr_announcer q3: Quake III "
    "Arena's announcer) over a Quake deathmatch played by bots on the test arena",
    "shooter",
    "Does Quake III Arena's announcer speak in Quake when and as it does in its own game: the lead "
    "taken, tied and lost, the frags and the time left, the count down?",
    {
        {"bots", "4", "bots in the match, 1..32"},
        {"fraglimit", "10", "the match's frag limit"},
        {"timelimit", "2", "the match's time limit, whole minutes"},
        {"frames", "9500", "server frames of 13 ms at most"},
        {"seed", "1", "the server's generator; the bots' is seed + 1"},
        {"q3", "", "Quake III Arena's baseq3 folder, for its medals' pictures (else stand-ins)"},
        {"backdrop", "", "a 960 by 540 PNG (or taller, cut) of a Quake view the medals show over"},
    },
    "--fraglimit=5 --timelimit=1 --frames=2400",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1 && SE_BUILT_Q3
