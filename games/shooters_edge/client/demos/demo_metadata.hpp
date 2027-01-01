// A RECORDING READ INTO METADATA (docs/demo-metadata/, engine/replay/metadata.hpp): who was there
// and when, every match in the file with its scores, and what each player did in it.
//
// `DemoGather` is what the games share. It walks the recording once, frame by frame, nothing drawn,
// and keeps:
//
// - THE CLOCK: the demo's own time from its first frame, as the play bar shows it (timedemo.hpp's
//   `DemoTimeline`).
// - THE PEOPLE: who sits in which slot. A new name in a slot is the same person renamed while the
//   server's number for him stays the same, else another; one who leaves and comes back under his
//   name is one person with two stretches. A level that loads empties every slot: whoever is back
//   when it has loaded never left.
// - THE MATCHES: from the word that one begins to the word that it ended. A level whose server says
//   neither is a match of its own, unless the server showed that it waited for players. Scores are
//   the scoreboard's; the deaths and the weapons' kills come from the lines that tell them, and
//   only where every one of them was heard: with a match's beginning missing, or a team mate killed
//   whom the line does not name, a figure is left unknown rather than too low.
//
// A GAME ADDS ITS OWN WORDS with a `DemoWords`: which lines begin and end a match, what day it was,
// the statistics its servers print or hide in the file. What it tells of a player (`told`) stands
// before what is counted here. A game whose recording says who is there and how they stand another
// way than the shared state has its own `DemoRoster`. `ClientModule::metadata_words` makes them.
//
// A REPLAY FILE (`.ged`) opens as the recording inside it, so its game's words read it too; what
// its recorder wrote about it (when it was, where) is added, and one that describes itself whole
// is taken at its word (engine/replay/metadata_stream.hpp).
//
// ge:summary Any game's recording walked once into the demo metadata standard: people and matches
// ge:keywords demo-metadata metadata demo-gather demo_words read_demo_metadata players present
// ge:keywords matches scores deaths kills obituaries warmup cut-start cut-end mode winner teams
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/metadata.hpp"
#include "replay/metadata_index.hpp"
#include "shooter/obituaries.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

namespace md = ge::replay::metadata;

// What the lines and the frames tell of one player in one match.
struct CountedWeapon {
  int64_t kills = 0, team_kills = 0, suicides = 0, deaths = 0;
};
struct Counted {
  int64_t kills = 0, team_kills = 0, suicides = 0, world_deaths = 0;
  int64_t deaths = 0;       // by the lines
  int64_t deaths_seen = 0;  // by his health, where the recording carries it
  std::map<std::string, CountedWeapon, std::less<>> weapons;
};

// One player in one match, while it is read.
struct GatherRow {
  size_t person = 0;  // into `DemoGather::people`
  std::string raw_team;
  std::optional<int64_t> score, ping;
  double played_s = 0;
  bool left = false;
  Counted counted;
  // The server's own closing figures of him; `told.player` is not read.
  md::MatchPlayer told;
};

struct GatherTeam {
  std::string raw_name;
  std::optional<int64_t> told_score;
};

struct GatherMatch {
  std::string map, title;
  std::string mode;       // the standard's word, when the game told it
  std::string mode_name;  // the server's own
  bool told_begin = false, told_end = false;
  double begin_s = 0, end_s = 0;
  double intermission_s = -1;
  double paused_s = 0;
  std::optional<md::Pause> pause;  // running now
  std::vector<md::Pause> pauses;
  std::optional<md::Level> level;  // a campaign's
  bool going_already = false;      // it had begun when the recording did
  bool cut_end = false;
  std::string end;  // the standard's word; "" unknown
  int64_t overtimes = 0;
  std::optional<int64_t> limit_s, limit_score;
  std::optional<int64_t> told_duration_s;
  bool teamplay = false;
  bool teams_sum = true;  // a team's score is its players' together
  bool scored = false;    // somebody's score or a death was seen to change
  // The teams (raw) one of whom died, or killed one of his own, in a line that does not say who.
  std::vector<std::string> unnamed_victims, unnamed_killers;
  std::vector<GatherRow> rows;
  std::vector<GatherTeam> teams;
};

struct GatherPerson {
  std::string raw_name;
  std::vector<std::string> other_names;  // raw
  int top = 0, bottom = 0;
  bool coloured = false;
  std::optional<bool> bot;
  std::string account;               // "" none told
  std::vector<md::Stretch> present;  // `team` holds the raw name until the end
};

class DemoGather;

// Who is in which slot and how each stands. The shared state's own unless a game points it at
// lists it keeps itself.
struct DemoRoster {
  const std::array<std::string, 32>* names = nullptr;
  const std::array<std::string, 32>* teams = nullptr;
  const std::array<int32_t, 32>* scores = nullptr;
  const std::array<int, 32>* pings = nullptr;
  uint32_t scores_told = ~0U;  // bit k: slot k's score is known
};

// One game's part. The gatherer calls each; the default does nothing.
class DemoWords {
 public:
  DemoWords() = default;
  DemoWords(const DemoWords&) = delete;
  DemoWords& operator=(const DemoWords&) = delete;
  virtual ~DemoWords() = default;
  virtual void open(DemoGather&, Demo&) {}
  // Called each frame before anything is read of it.
  virtual void roster(const DemoState&, DemoRoster&) {}
  // A name or a line in plain letters.
  virtual std::string plain(std::string_view raw);
  // The level `m` was played on is over and `next` is what follows: how it ended, when only this
  // tells (`m.end`).
  virtual void level_over(DemoGather&, GatherMatch& m, const DemoState& next) {
    (void)m, (void)next;
  }
  // A slot that holds nobody though it has a name (a mod's stand-in for one who left).
  virtual bool nobody(const DemoState&, size_t slot) {
    (void)slot;
    return false;
  }
  // The standard's name of the weapon an obituary's key names ("": none of its own).
  virtual std::string_view weapon(std::string_view key) { return key; }
  // A printed line: as sent without its newline, and in plain letters.
  virtual void line(DemoGather&, int level, std::string_view raw, std::string_view plain) {
    (void)level, (void)raw, (void)plain;
  }
  virtual void frame(DemoGather&, const Demo&) {}  // after its lines
  virtual void close(DemoGather&, const Demo&) {}  // after the last one, before it is written
  // The rest of the document: what recorded it, the server, the mod.
  virtual void finish(DemoGather&, const Demo&, md::Demo&) {}
  ge::shooter::ObituaryBook book;
};

class DemoGather {
 public:
  explicit DemoGather(DemoWords& words) : words_(words) {}

  // The whole of `d` (as `open_demo` left it) into `out`. False with a line for people when it
  // breaks off; what was read stays.
  bool read(Demo& d, md::Demo& out, std::string& error);

  // --- for a game's words ---
  double now_s() const { return line_.t; }
  // The match running (told or not), or null; and the one its server last ended, which stays open
  // for its closing figures until the next begins.
  GatherMatch* running() { return running_ ? &matches_.back() : nullptr; }
  GatherMatch* ended() { return !running_ && !matches_.empty() ? &matches_.back() : nullptr; }
  void begin_match();
  // `end`: the standard's word, or "" to work it out from the clock and the scores.
  void end_match(std::string_view end = {});
  // The level so far was a wait for players, no match.
  void waiting() { waited_ = true; }
  double level_began_s() const { return level_s_; }
  // It was in play when the recording began.
  void going_already();
  // The demo's first moment: `date` was the clock at `at_s` of the demo.
  void dated(std::string_view date, double at_s, std::string_view source);
  bool has_date() const { return !start_.empty(); }
  void death_seen(size_t slot);
  // A death the game told by slots and not by a line; `killer` -1: nobody's doing.
  void death_told(size_t victim, int killer, std::string_view weapon);
  // The row of who is called `plain` in `m` ("": any team); null: nobody. `make`: a row for one
  // the frames did not show.
  GatherRow* row_named(GatherMatch& m, std::string_view plain, bool make = false);
  // The row of who has just these bytes for a name, made when there is none.
  GatherRow& row_raw(GatherMatch& m, std::string_view raw);
  void team_score(GatherMatch& m, std::string_view plain, int64_t score);
  std::vector<GatherPerson> people;
  // Who sits in `slot` (into `people`), playing or watching; -1 nobody.
  int seated(size_t slot) const { return slot < seats_.size() ? seats_[slot].person : -1; }

 private:
  struct Seat {
    int person = -1;
    std::string raw_name, raw_team;
    int32_t user = 0;
    bool spectator = false;
    int old_ping = 0;  // told for the one who sat here before; 0 none
  };

  void look(Demo& d);
  void levels(const DemoState& s);
  void seats(const DemoState& s);
  void play(const DemoState& s, double dt);
  void closing(const DemoState& s);
  void lines(const DemoState& s);
  void told_line(int level, std::string_view raw);
  void death(const ge::shooter::Obituary& o);
  void count_death(ge::shooter::FragKind kind, GatherRow* victim, GatherRow* killer,
                   const std::string& weapon);
  void sit(Seat& seat, size_t slot, const DemoState& s);
  void leave(Seat& seat);
  void stretch(const Seat& seat);
  GatherRow& row_of(GatherMatch& m, size_t person);
  void open_match();
  void close_match();
  void write(const Demo& d, md::Demo& out);

  DemoWords& words_;
  DemoTimeline line_;
  int level_ = -1;
  std::vector<std::string> maps_;
  double level_s_ = 0;  // when the level began
  std::array<Seat, 32> seats_;
  std::array<int, 32> sat_ = [] {  // who sat in each last, an index of `people`
    std::array<int, 32> none;
    none.fill(-1);
    return none;
  }();
  std::array<std::string, 8> partial_;  // each print level's line not ended yet
  std::vector<GatherMatch> matches_;
  bool running_ = false, waited_ = false, paused_ = false;
  double closing_until_ = -1;
  std::string start_, start_source_;
  std::string told_start_;  // the recording's own line about it, as read last
  const DemoState* state_ = nullptr;
  DemoRoster roster_;
};

// The demo began at `date`, as its recorder knew it: its matches' starts follow.
void began_at(md::Demo& demo, std::string_view date);
// What a `.ged` says of itself. `whole`: it carries its own description, and `told` is it; else
// `told` holds the little its recorder wrote (when, where), when it `says` any.
struct DemoSelf {
  bool ged = false, whole = false, says = false;
  md::Demo told;
};
DemoSelf demo_self(std::span<const uint8_t> file);
// `d`, just opened from the file `self` is of, read by its game's `words`.
bool read_opened_metadata(Demo& d, DemoWords& words, DemoSelf self, md::Demo& out,
                          std::string& error);
// A plain recording read for the `.ged` it is packed into: `told` is what whoever packs it knows,
// believed before it. False when its game has no words, or it holds nothing.
bool describe_recording(std::span<const uint8_t> recording, std::string_view name, md::Demo told,
                        md::Demo& out);
// `file` (unpacked, called `name`) read by its game's words; false with the reason when it does not
// open or breaks off.
bool read_demo_metadata(std::span<const uint8_t> file, std::string_view name, md::Demo& out,
                        std::string& error);
// The words of `d`'s game; null when it brings none. `name`: its file's.
std::unique_ptr<DemoWords> words_for(const Demo& d, std::string_view name);
// The server into `out`, when anything is known of it: its name as sent, its program ("": not
// told) and those of its settings anyone may read: none that says who runs it, where it is or how
// to get in, and none of `elsewhere`, whose place is another member's.
void add_demo_server(DemoWords& words, std::string_view raw_name, std::string_view program,
                     std::span<const std::pair<std::string, std::string>> settings,
                     std::span<const std::string_view> elsewhere, md::Demo& out);
// Whether `name` ends in one of `endings`, in either case.
bool demo_ending(std::string_view name, std::span<const std::string_view> endings);
// How a campaign's level ended when no closing screen came: with another level after it, it was
// finished; with itself again, it was not.
inline std::string_view campaign_end(const GatherMatch& m, const DemoState& next) {
  return m.map == next.map ? "failed" : "completed";
}
// The day a file's name tells, with the clock when it has one; "" none.
std::string demo_named_date(std::string_view name);

// `date`'s moment in Unix seconds, 0 when it is none: a clock without a zone is this machine's, so
// a day reads back as it was written, and a day alone is its noon.
int64_t date_here(std::string_view date);
// `date` (a standard's, with or without a zone) `by_s` later; the same when it has no clock.
std::string date_moved(std::string_view date, int64_t by_s);

// The readers of every game built, each game's own (client_module.hpp's `metadata_readers`), and
// one for the replay files of them all, for whoever lists or indexes recordings.
std::vector<md::DemoReader> demo_metadata_readers();

}  // namespace shooters_edge::client
