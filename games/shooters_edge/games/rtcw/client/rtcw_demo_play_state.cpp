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
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play_internal.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

namespace shooters_edge::client::rtcw_play {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kBrushSolid = 0xffffff;
constexpr size_t kSlots = 32;  // the shared state's
constexpr float kMessageY = 360, kMessageCell = 8;
constexpr std::string_view kGameOver = "endgame";
constexpr std::string_view kBeginSound = "snd_fade 1 1000";  // it comes back as the level waits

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
  if (p.release == gc::RtcwRelease::kMulti && !(within(kTextModels, kListed) > 0) &&
      !(within(kTextSounds, kListed) > 0))
    p.match_due = true;
  if (n == kTextServer) write_server_info(s, text);
  if (is(kTextTitle)) s.title = text;
  if (is(kTextMusic)) {
    s.cdname = text;
    rtcw_music_tell(p.music, RtcwMusicWord::Kind::level, text, p.time_ms);
  }
  if (is(kTextFade)) fade_told(p);
  if (is(kTextFog)) fog_told(p);
  if (p.release == gc::RtcwRelease::kSingle && n == kTextMusicNext)
    rtcw_music_tell(p.music, RtcwMusicWord::Kind::queue, text, p.time_ms);
  if (p.release == gc::RtcwRelease::kSingle && n == kTextExit) p.hud.exit_numbers = text;
  if (within(kTextModels, kListed) > 0 || within(kRtcwTextHung, kRtcwMostHung + 1) > 0)
    p.book_due = true;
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

bool muted(const DemoState& s, size_t place) {
  constexpr size_t kPlaces = 32;  // as many as `muted` has bits
  return place < kPlaces && (s.muted >> place & 1U) != 0;
}

// Whether a line of talk is a muted player's: his name comes first, in the marks that say to whom
// he speaks, with the colour put back after it.
bool muted_line(const DemoState& s, std::string_view line) {
  constexpr std::string_view kLateOrFar = "[lof]";
  if (line.starts_with(kLateOrFar)) line.remove_prefix(kLateOrFar.size());
  const auto spoken_by = [](std::string_view text, std::string_view name) {
    constexpr std::string_view kWhite = "^7";
    if (!text.starts_with(name)) return false;
    text.remove_prefix(name.size());
    if (text.starts_with(kWhite)) text.remove_prefix(kWhite.size());
    return text.starts_with(": ") || text.starts_with(")") || text.starts_with("]");
  };
  const bool marked = line.starts_with("(") || line.starts_with("[");
  for (size_t k = 0; k < s.names.size(); ++k) {
    if (!muted(s, k) || s.names[k].empty()) continue;
    if (spoken_by(line, s.names[k]) || (marked && spoken_by(line.substr(1), s.names[k])))
      return true;
  }
  return false;
}

void chat(DemoState& s, Play& p, const Words& w) {
  if (w[0] == "chat" && rtcw_own_view().calls.side_only) return;
  constexpr char kNameEnds = '\x19';
  // A line of the server's own is translated where its marks say so; a player's is his own words.
  const bool servers = p.release == gc::RtcwRelease::kMulti && g3::read_int(word(w, 2)) != 0;
  std::string line = servers ? hud::rtcw_say_told(word(w, 1)) : word(w, 1);
  std::erase(line, kNameEnds);
  if (!servers && muted_line(s, line)) return;
  // What a waiting player says to the others waiting is read on the side page alone.
  if (p.release == gc::RtcwRelease::kMulti) {
    if (w[0] != "lchat") hud::rtcw_match_say(p.match.chat, line, hud::kRtcwChatKept, p.time_ms);
    std::vector<hud::RtcwSaidLine>& page = p.match.page_chat;
    if (page.size() == hud::kRtcwPageChatKept) page.erase(page.begin());
    page.push_back({line, p.time_ms});
  }
  // A match's own screen shows its talk and news, so the console alone is told them (`quiet`).
  s.prints.push_back({3, line + "\n", p.release == gc::RtcwRelease::kMulti});
  talk(s, p);
}

// Client `n`'s place on the map, by name; empty: not known.
std::string_view place_of(const hud::RtcwMatchTold& m, int32_t n) {
  for (const hud::RtcwMate& mate : m.mates)
    if (mate.client == n && mate.place > 0 && size_t(mate.place) < m.texts->places.size())
      return m.texts->places[size_t(mate.place)];
  return {};
}

// A player calls something out: whether only the voice, who, the line's colour, the word, where.
void called(DemoState& s, Play& p, const Words& w, RtcwHeardBy by) {
  const RtcwCallSwitches& on = rtcw_own_view().calls;
  if (p.release == gc::RtcwRelease::kSingle || !p.files || !p.match.texts) return;
  if (on.no_taunts && rtcw_call_is_taunt(word(w, 4))) return;
  if (on.side_only && by != RtcwHeardBy::side) return;
  const auto number = [&w](size_t n) { return g3::read_int(word(w, n)); };
  const int32_t told = number(2);
  const int32_t who = told >= 0 && size_t(told) < p.match.texts->players.size() ? told : 0;
  if (muted(s, size_t(who))) return;
  const hud::RtcwMatchPlayerText& player = p.match.texts->players[size_t(who)];
  const RtcwCall* call = rtcw_call(p.files->voices, player.side, word(w, 4), p.rng);
  if (call == nullptr) return;
  if (!on.no_voices) {
    constexpr const char* kUsual = "sprites/voiceChat";
    start_sound(s, p, call->file, RtcwChannel::kVoice, RtcwCueFrom::kEars, {});
    const bool usual = call->sign.empty();
    p.match.spoke[size_t(who)] = {.at = {float(number(5)), float(number(6)), float(number(7))},
                                  .until = p.time_ms + on.sign_ms * (usual ? 1 : 2),
                                  .sign = usual ? kUsual : kept_name(call->sign)};
  }
  if (number(1) != 0 || on.no_lines) return;
  std::string line = rtcw_call_line(by, player.name, hud::rtcw_say(place_of(p.match, who)),
                                    number(3), hud::rtcw_say(call->line));
  hud::rtcw_match_say(p.match.chat, line, hud::kRtcwChatKept, p.time_ms);
  s.prints.push_back({2, line += '\n', true});
}

template <RtcwHeardBy kBy>
void called_to(DemoState& s, Play& p, const Words& w) {
  called(s, p, w, kBy);
}

void print(DemoState& s, Play& p, const Words& w) {
  const std::string& text = word(w, 1);
  if (p.release == gc::RtcwRelease::kMulti) return notice(s, p, hud::rtcw_say_told(text));
  s.prints.push_back({2, p.files ? hud::rtcw_words_for(p.files->words, text) : text});
}

// Whether a match's message across the screen is news for everyone, not a word to the one watched
// (`Arming dynamite...`): an objective's fate ranks highest, the rest is known by its words.
bool everyones_news(std::string_view text, int32_t rank) {
  constexpr int32_t kObjective = 2;
  constexpr std::string_view kNews[] = {"joined the ", "Dynamite planted near ",
                                        "disarmed the Dynamite"};
  return rank == kObjective || std::ranges::any_of(kNews, [text](std::string_view news) {
           return text.find(news) != std::string_view::npos;
         });
}

// A match's message says how much it matters, and maybe what to put before it. What is everyone's
// goes on the match's record of lines too, as the deaths do.
void centre_told(DemoState& s, Play& p, const Words& w) {
  if (p.release == gc::RtcwRelease::kSingle) return centre(s, p, word(w, 1));
  const std::string text = hud::rtcw_say_told(word(w, 1));
  if (everyones_news(word(w, 1), g3::read_int(word(w, 2)))) {
    std::string line = text.substr(0, text.find_last_not_of('\n') + 1);
    std::ranges::replace(line, '\n', ' ');
    s.prints.push_back({2, std::move(line += '\n'), true});
  }
  match_centre(p, word(w, 3) + text, g3::read_int(word(w, 2)), w.size() > 2);
}

void dynamite_told(DemoState& s, Play& p, const Words& w) {
  const auto said = [&](std::string_view name) {
    return p.files ? hud::rtcw_words_for(p.files->words, name) : std::string(name);
  };
  std::string line = said("dynamitetimer");
  line.append(" ").append(std::to_string(g3::read_int(word(w, 1)))).append(" ");
  centre(s, p, line.append(said("seconds")));
}

void objective_told(DemoState&, Play& p, const Words& w) {
  if (p.release == gc::RtcwRelease::kMulti) {
    p.hud.objective = hud::rtcw_say_told(word(w, 1));
    p.hud.objective_since = p.time_ms;
    return;
  }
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
  rtcw_music_tell(p.music, RtcwMusicWord::Kind::words, kBeginSound, p.time_ms);
}

void view_rocks(DemoState&, Play& p, const Words& w) {
  rtcw_eye_rock(p.eye, g3::read_float(word(w, 1)), p.rng, p.time_ms);
}

void surface_changes(DemoState&, Play& p, const Words& w) {
  constexpr size_t kWhole = 4;
  if (w.size() == kWhole) p.swaps.append(w[1]).append("=" + w[2] + ":" + w[3] + "@");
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
    {"vchat", called_to<RtcwHeardBy::all>},
    {"vtchat", called_to<RtcwHeardBy::side>},
    {"vtell", called_to<RtcwHeardBy::one>},
    {"cp", centre_told},
    {"dp", dynamite_told},
    {"oid", objective_told},
    {"startCam", camera_starts},
    {"stopCam", camera_stops},
    {"shake", view_rocks},
    {"rockandroll", level_waits},
    // The scoreboard's and the connection's, and the player's own speed asked for.
    {"mvspd", nothing},
    {"map_restart", nothing},
    {"remapShader", surface_changes},
    {"loaddeferred", nothing},
    {"clientLevelShot", nothing},
    {"addToBuild", nothing},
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

void write_match(Play& p) {
  p.match_due = false;
  p.match.texts = std::make_shared<const hud::RtcwMatchTexts>(hud::rtcw_match_texts(*p.texts));
}

void notice(DemoState& s, Play& p, std::string line) {
  hud::rtcw_match_say(p.match.notices, line, hud::kRtcwNoticesKept, p.time_ms);
  if (!line.ends_with('\n')) line += '\n';
  s.prints.push_back({2, std::move(line), true});
}

void match_centre(Play& p, std::string text, int32_t rank, bool longer) {
  constexpr int32_t kLongerMs = 2000, kShownMs = 5000;
  const bool stands = p.hud.centre_since != 0 && p.time_ms < p.hud.centre_since + kShownMs;
  if (stands && rank < p.match.centre_rank) return;
  p.hud.centre = std::move(text);
  p.hud.centre_since = p.time_ms + (longer ? kLongerMs : 0);
  p.match.centre_rank = rank;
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
  constexpr size_t kGreeting = 4;
  const std::string& info = strings[size_t(kTextServer)];
  JoinGreeting told = greeting_of(info, strings[size_t(kTextTitle)]);
  told.greeting = strings[kGreeting];  // its colours are drawn
  greeted(g3::packet_info_value(info, "mapname"), std::move(told));
  p.seen.fill({});
  p.torn.reset();
  s.frags.fill(0);
  p.own_read = false;
  p.own = {};
  p.keep = {};
  p.eye = {};
  p.shot_ms = 0;
  p.run_on = {};
  p.fight = {};
  p.camera = {};
  p.asked = {};
  p.hud = {};
  p.match = {};
  p.calls = {};
  p.match.own = client;
  if (p.release == gc::RtcwRelease::kMulti) write_match(p);
  s.multiplayer = p.release == gc::RtcwRelease::kMulti;  // its packs, not the campaign's
  p.music = {};
  p.taken_item = 0;
  p.pages.page.clear();
  p.pages.held = 0;
  p.waits = false;
  p.time_ms = 0;
  p.sounds.restart();
  p.fade = {};
  p.swaps.clear();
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
  s.entities.assign(size_t(gc::kRtcwMaxEntities) + kRtcwLoopSeats, {});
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
  if (words.empty() || rtcw_music_tell(p.music, RtcwMusicWord::Kind::words, text, p.time_ms))
    return;
  if (p.release == gc::RtcwRelease::kMulti && hud::rtcw_match_word(p.match, words, p.time_ms))
    return;
  for (const Answer& a : kAnswers)
    if (a.word == words[0]) return a.take(s, p, words);
  s.prints.push_back({2, "Unknown client game command: " + words[0] + "\n"});
}

}  // namespace shooters_edge::client::rtcw_play
