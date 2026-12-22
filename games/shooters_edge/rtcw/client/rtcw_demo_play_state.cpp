// The level a playback stands in and the server's words to it (rtcw_demo_play.hpp).
//
// ge:summary Return to Castle Wolfenstein's playback: a level's texts, its lists, server commands
// ge:keywords rtcw demo-play config-string server-command new-level model-list sound-list
// ge:keywords startcam stopcam rockandroll centre-print objective-print screen-fade
// ge:skill shooter replay
// ge:test tests/rtcw_demo_play_test.cpp
#include <algorithm>
#include <mutex>
#include <set>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play_internal.hpp"

namespace shooters_edge::client::rtcw_play {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kBrushSolid = 0xffffff;
constexpr size_t kSlots = 32;  // the shared state's
constexpr float kMessageY = 360, kMessageCell = 8;
constexpr std::string_view kGameOver = "endgame";
constexpr int32_t kBeginSoundMs = 1000;  // all sound comes back over it as the level waits

void write_server_info(DemoState& s, const std::string& info) {
  s.serverinfo.clear();
  // `\key\value\key\value`
  size_t at = info.starts_with('\\') ? 1 : 0;
  while (at < info.size()) {
    const size_t key_end = info.find('\\', at);
    if (key_end == std::string::npos) break;
    const size_t end = std::min(info.find('\\', key_end + 1), info.size());
    s.serverinfo.emplace_back(info.substr(at, key_end - at),
                              info.substr(key_end + 1, end - key_end - 1));
    at = end + 1;
  }
  s.map = g3::packet_info_value(info, "mapname");
}

std::string under_sound(std::string_view name) {
  constexpr std::string_view kFolder = "sound/";
  if (name.starts_with(kFolder)) name.remove_prefix(kFolder.size());
  return std::string(name);
}

void write_player(DemoState& s, const Play& p, size_t slot) {
  const std::string& info = text_of(p, kTextPlayers + int32_t(slot));
  // The campaign's one player needs no line saying who is watched.
  if (p.release == gc::RtcwRelease::kMulti) s.names[slot] = g3::packet_info_value(info, "n");
  constexpr std::string_view kSides[] = {"", "red", "blue", ""};
  const auto side = size_t(g3::packet_number(g3::packet_info_value(info, "t")));
  s.teams[slot] = side < std::size(kSides) ? kSides[side] : "";
  s.spectator[slot] = !info.empty() && side == 3;
}

void fade_told(Play& p) {
  const std::string& text = text_of(p, kTextFade);
  if (text.empty()) return;
  std::vector<std::string> words;
  g3::line_words(text, words);
  if (words.size() < 3) return;
  p.hud.fade_from = hud::rtcw_hud_fade(p.hud, p.time_ms);
  p.hud.fade_to = g3::read_float(words[0]);
  p.hud.fade_since = g3::read_int(words[1]);
  p.hud.fade_ms = g3::read_int(words[2]);
}

// A text changed (`n` the server's own number).
void text_told(DemoState& s, Play& p, int32_t n) {
  const auto is = [&](int32_t campaign) { return n == text_at(p, campaign); };
  const auto within = [&](int32_t campaign, int32_t many) {
    const int32_t first = text_at(p, campaign);
    return n >= first && n < first + many ? n - first : -1;
  };
  const std::string& text = (*p.texts)[size_t(n)];
  if (n == kTextServer) write_server_info(s, text);
  if (is(kTextTitle)) s.title = text;
  if (is(kTextMusic)) {
    s.cdname = text;
    rtcw_music_level(p.music, text, p.time_ms);
  }
  if (is(kTextFade)) fade_told(p);
  if (is(kTextFog)) fog_told(p);
  if (p.release == gc::RtcwRelease::kSingle && n == kTextMusicNext) rtcw_music_queue(p.music, text);
  if (p.release == gc::RtcwRelease::kSingle && n == kTextExit) p.hud.exit_numbers = text;
  if (within(kTextModels, kListed) > 0) p.book_due = true;
  if (const int32_t row = within(kTextSounds, kListed); row > 0)
    s.sounds[size_t(row)] = under_sound(text);
  if (const int32_t slot = within(kTextPlayers, kClients); slot >= 0) {
    p.book_due = true;
    if (size_t(slot) < kSlots) write_player(s, p, size_t(slot));
  }
}

void centre(DemoState& s, Play& p, std::string text) {
  if (p.files) text = hud::rtcw_words_for(p.files->words, text);
  p.hud.centre = text;
  p.hud.centre_since = p.time_ms;
  p.hud.centre_y = kMessageY;
  p.hud.centre_cell = kMessageCell;
  s.centre = std::move(text);
}

void talk(DemoState& s, Play& p) {
  start_sound(s, p, kRtcwTalkSound, RtcwChannel::kLocal, RtcwCueFrom::kEars, {});
}

using Words = std::vector<std::string>;
const std::string& word(const Words& w, size_t n) {
  static const std::string kNone;
  return n < w.size() ? w[n] : kNone;
}

void chat(DemoState& s, Play& p, const Words& w) {
  constexpr char kNameEnds = '\x19';
  std::string line = word(w, 1);
  std::erase(line, kNameEnds);
  s.prints.push_back({3, line + "\n"});
  talk(s, p);
}

void print(DemoState& s, Play& p, const Words& w) {
  const std::string& text = word(w, 1);
  s.prints.push_back({2, p.files ? hud::rtcw_words_for(p.files->words, text) : text});
}

void centre_told(DemoState& s, Play& p, const Words& w) { centre(s, p, word(w, 1)); }

void dynamite_told(DemoState& s, Play& p, const Words& w) {
  const auto said = [&](std::string_view name) {
    return p.files ? hud::rtcw_words_for(p.files->words, name) : std::string(name);
  };
  std::string line = said("dynamitetimer");
  line.append(" ").append(std::to_string(g3::read_int(word(w, 1)))).append(" ");
  centre(s, p, line.append(said("seconds")));
}

void objective_told(DemoState&, Play& p, const Words& w) {
  p.hud.objective = word(w, 2);
  p.hud.objective_since = p.time_ms;
  p.pages.news = p.hud.note = 2;
  ++p.pages.told;
}

void camera_starts(DemoState&, Play& p, const Words& w) {
  p.asked = {.file = gc::rtcw_camera_file(word(w, 1)), .black = g3::read_int(word(w, 2)) != 0};
}

void camera_stops(DemoState&, Play& p, const Words&) {
  p.asked = {};
  gc::rtcw_scene_stops(p.camera, p.time_ms);
}

// The level is ready and waits, black, for the player to begin it.
void level_waits(DemoState&, Play& p, const Words&) {
  p.waits = true;
  p.hud.fade_from = p.hud.fade_to = 1;
  p.hud.fade_since = p.time_ms;
  p.hud.fade_ms = 0;
  p.pages.page = "pregame";
  ++p.pages.opened;
  p.music.all.go(1, kBeginSoundMs, p.time_ms);
}

void nothing(DemoState&, Play&, const Words&) {}

struct Answer {
  std::string_view word;
  void (*take)(DemoState& s, Play& p, const Words& w);
};
constexpr Answer kAnswers[] = {
    {"print", print},
    {"chat", chat},
    {"tchat", chat},
    {"lchat", chat},
    {"cp", centre_told},
    {"dp", dynamite_told},
    {"oid", objective_told},
    {"startCam", camera_starts},
    {"stopCam", camera_stops},
    {"rockandroll", level_waits},
    // The scoreboard's and the connection's, and the player's own speed asked for.
    {"scores", nothing},
    {"tinfo", nothing},
    {"mvspd", nothing},
    {"map_restart", nothing},
    {"remapShader", nothing},
    {"loaddeferred", nothing},
    {"clientLevelShot", nothing},
    {"addToBuild", nothing},
    {"vchat", nothing},
    {"vtchat", nothing},
    {"vtell", nothing},
    {"disconnect", nothing},
    {"bcs0", nothing},
    {"bcs1", nothing},
};

}  // namespace

int32_t text_at(const Play& p, int32_t n) {
  return p.release == gc::RtcwRelease::kSingle ? n : gc::rtcw_mp_text(n);
}

const std::string& text_of(const Play& p, int32_t n) {
  static const std::string kNone;
  const int32_t at = text_at(p, n);
  return p.texts && size_t(at) < p.texts->size() ? (*p.texts)[size_t(at)] : kNone;
}

const char* kept_name(std::string name) {
  static std::mutex lock;  // two recordings may be read at once
  static std::set<std::string, std::less<>> names;
  const std::lock_guard<std::mutex> hold(lock);
  return names.insert(std::move(name)).first->c_str();
}

void write_book(DemoState& s, Play& p) {
  p.book_due = false;
  p.book = std::make_shared<const RtcwSceneBook>(rtcw_scene_book(*p.texts, p.release, 0));
  // The parts of the map met so far keep their numbers after the book's.
  const std::vector<std::string>& listed = p.book->models;
  if (s.models.size() < listed.size()) s.models.resize(listed.size());
  std::copy(listed.begin(), listed.end(), s.models.begin());
  for (size_t row = 0; row < s.figure_keys.size(); ++row)
    s.figure_keys[row] = row < p.book->figures.size() ? p.book->figures[row] : std::string();
}

int32_t brush_number(DemoState& s, const Play& p, int32_t brush) {
  const std::string name = std::string("*").append(std::to_string(brush));
  const auto first = s.models.begin() + std::ptrdiff_t(p.book->models.size());
  const auto at = std::find(first, s.models.end(), name);
  const auto n = int32_t(at - s.models.begin());
  if (at == s.models.end()) s.models.push_back(name);
  return n;
}

void fog_told(Play& p) {
  const gc::RtcwFogTurn home = gc::rtcw_map_fog(p.map ? p.map->air : gc::RtcwNamedFog{});
  const std::string& text = text_of(p, kTextFog);
  p.fade.turn(text.empty() ? home : gc::rtcw_read_fog(text, p.release), home.fog, p.time_ms);
}

void camera_opens(DemoState& s, Play& p) {
  if (p.asked.file.empty()) return;
  if (p.asked.at_ms < 0) p.asked.at_ms = p.time_ms;
  if (!p.files) return;
  const CameraAsked asked = std::exchange(p.asked, {});
  std::string text, why;
  if (p.files->open) p.files->open(asked.file, text);
  // Without its file the scene cannot be seen; the server is told that it is over.
  if (!gc::rtcw_scene_starts(p.camera, text, asked.black, asked.at_ms, why) && !text.empty())
    s.prints.push_back({2, why + "\n"});
}

void new_level(Demo& d, Play& p, const std::vector<std::string>& strings,
               std::span<const Entity> baselines, int32_t client) {
  DemoState& s = d.state;
  // What a player keeps through a level: the packs' files, the release. All else begins again.
  p.long_string.clear();
  p.texts = std::make_shared<const std::vector<std::string>>(strings);
  p.seen.fill({});
  p.own_read = false;
  p.own = {};
  p.keep = {};
  p.eye = {};
  p.shot_ms = 0;
  p.camera = {};
  p.asked = {};
  p.hud = {};
  p.taken_item = 0;
  p.pages.page.clear();
  p.pages.held = 0;
  p.waits = false;
  p.time_ms = 0;
  p.sounds.restart();
  p.fade = {};
  fog_told(p);

  ++s.levels;
  p.rng = ge::core::make_rng(uint32_t(s.levels));
  s.models.clear();
  s.sounds.assign(size_t(kListed), {});
  write_book(s, p);
  for (const Entity& e : baselines)
    if (e.solid == kBrushSolid && e.model > 0) brush_number(s, p, e.model);
  for (int32_t n = 1; n < kListed; ++n)
    s.sounds[size_t(n)] = under_sound(text_of(p, kTextSounds + n));
  for (size_t slot = 0; slot < kSlots; ++slot) write_player(s, p, slot);
  for (const int32_t n :
       {kTextServer, kTextTitle, kTextMusic, kTextFade, kTextMusicNext, kTextExit})
    if (!text_of(p, n).empty()) text_told(s, p, text_at(p, n));
  s.entities.assign(size_t(gc::kRtcwMaxEntities), {});
  s.players.assign(kSlots, {});
  s.player = client;
  s.intermission = false;
  s.eye_unset = true;  // until a snapshot places it
  s.centre.clear();
}

void take_command(Demo& d, Play& p, std::vector<std::string>& strings, std::string text) {
  DemoState& s = d.state;
  if (const int n = g3::take_string_command(strings, p.long_string, text); n >= 0) {
    p.texts = std::make_shared<const std::vector<std::string>>(strings);
    text_told(s, p, n);
    return;
  }
  Words words;
  g3::line_words(text, words);
  if (!words.empty() && words[0] == kGameOver) {
    d.stuffed.emplace_back(kGameOver);  // the window's: it leaves the level for the credits
    return;
  }
  if (words.empty() || rtcw_music_order(p.music, text, p.time_ms)) return;
  for (const Answer& a : kAnswers)
    if (a.word == words[0]) return a.take(s, p, words);
  s.prints.push_back({2, "Unknown client game command: " + words[0] + "\n"});
}

}  // namespace shooters_edge::client::rtcw_play
