// DEMO METADATA (docs/demo-metadata/): what a recording says about itself, as this engine's
// programs hold it: who played, when, on which map, every match's scores and statistics. The
// standard's document is the authority; these structs are its objects, member for member and by the
// same names, so its text explains them.
//
// - UNKNOWN IS AN EMPTY OPTIONAL. A reader fills what the recording tells and leaves the rest: a 0
//   says that it was nought.
// - ONE DESCRIPTION. `describe` (metadata.cpp) names each struct's members once, for the writer and
//   the reader both, so the two cannot differ.
// - NOTHING IS LOST. Members this version does not know (`x_…`, a later 1.x) are kept in `more` and
//   written again.
//
//   read_metadata   the text of a demo's own file, or of an index of one: a `Metadata`
//   write_metadata  a demo's own file: `<demo's file name>.json`
//   write_index     a folder's index: `demos.json` (metadata_index.hpp builds one)
//   source_of       where a value is from: recorded, calculated, inferred, external
//   date_text, date_seconds   a date as the standard writes it, and back
//   raw_text        a name's own bytes as the standard keeps them (`raw_name`)
//
// Each game reads its own demos into a `Demo` (metadata_index.hpp's `DemoReader`); what is common
// to every `.ged` is read here (metadata_stream.hpp).
//
// ge:summary Demo metadata: the standard's objects as structs, read from and written to its JSON
// ge:keywords demo-metadata metadata demo recording json standard players matches scores stats
// ge:keywords weapons items present sources recorded calculated inferred external raw_name date
// ge:keywords rfc3339 read_metadata write_metadata write_index source_of date_text date_seconds
// ge:skill replay
// ge:test tests/replay_metadata_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "core/json_tree.hpp"

namespace ge::replay::metadata {

inline constexpr std::string_view kVersion = "1.2";
inline constexpr std::string_view kFormat = "demo-metadata";
inline constexpr std::string_view kIndexFormat = "demo-metadata-index";

using Whole = std::optional<int64_t>;
using Number = std::optional<double>;
using Truth = std::optional<bool>;
using Text = std::optional<std::string>;
using More = std::vector<core::JsonMember>;
// By name, in the order written (weapons, items, awards, settings, sources).
template <class T>
using Named = std::vector<std::pair<std::string, T>>;

inline constexpr std::string_view kRecorded = "recorded", kCalculated = "calculated",
                                  kInferred = "inferred", kExternal = "external";
// A member's path in its object ("stats.weapons.lg", "*") to one of the four words above.
using Sources = Named<std::string>;

struct Generator {
  std::string name;
  Text version;
  More more;
};

struct Weapon {
  Whole shots, hits, team_hits;
  Number accuracy_pct;
  Whole blast_hits, blast_hits_hurt;
  Number blast_pct;
  Whole kills, team_kills, suicides, deaths, armed_kills;
  Whole damage_given, damage_team, damage_self;
  Whole damage_raw_given, damage_raw_team, damage_raw_self;
  Whole picked_up, picked_up_new, picked_up_map, picked_up_map_new, dropped, handed_over;
  Whole held_ms;
  More more;
};

struct Item {
  Whole taken, held_ms;
  More more;
};

struct Stats {
  Whole kills, spawn_kills, team_kills, suicides, world_deaths, spree_max, quad_spree_max;
  Whole damage_given, damage_taken, damage_team, damage_self, damage_world;
  Whole damage_raw_given, damage_raw_taken, damage_raw_team, damage_raw_self;
  Whole damage_given_armed, damage_team_armed;
  Number speed_avg, speed_max;
  Whole ping_min_ms, ping_avg_ms, ping_max_ms;
  Whole control_ms;
  Whole captures, flags_taken, flags_returned, flag_defends, carrier_defends, flag_carriers_killed;
  Whole flag_points;
  Named<Weapon> weapons;
  Named<Item> items;
  Named<int64_t> awards;
  More more;
};

// A stretch of time somebody was there, as a player or a spectator.
struct Stretch {
  int64_t from_ms = 0, to_ms = 0;
  std::string as = "player";
  Text team;
  Whole ping_ms;  // the last one the server told for them in it
  Sources sources;
  More more;
};

struct Player {
  int64_t id = 0;  // from 1; matches name a player by it
  std::string name;
  Text raw_name;
  std::optional<std::vector<std::string>> names;
  Truth bot;
  Text account, country;
  std::optional<std::vector<int64_t>> colors;
  std::optional<std::vector<Stretch>> present;
  Sources sources;
  More more;
};

struct Team {
  std::string name;
  Text raw_name;
  std::optional<std::vector<int64_t>> colors;
  Whole score;
  std::optional<Stats> stats;
  Sources sources;
  More more;
};

struct MatchPlayer {
  int64_t player = 0;  // a `Player::id`
  Text team, role;     // `role`: the standard's `class`
  Whole score, deaths, ping_ms;
  Number handicap_pct;
  Whole played_ms;
  Truth left;
  std::optional<Stats> stats;
  Sources sources;
  More more;
};

struct Limits {
  Whole time_ms, score, rounds;
  More more;
};

struct Pause {
  int64_t from_ms = 0, to_ms = 0;
  More more;
};

struct Winner {
  Text team;
  Whole player;
  More more;
};

struct Level {
  Whole skill, monsters, monsters_total, secrets, secrets_total;
  Whole objectives, objectives_total, treasure, treasure_total;
  More more;
};

// Which part of a contest played in parts a match is, as a stopwatch match's two halves.
struct Round {
  Whole number, of, beat_ms;
  More more;
};

// A task of a match: whose it is, whether it was done and when.
struct Objective {
  std::string name;
  Text team;
  Truth done;
  Whole done_ms;
  More more;
};

struct Match {
  std::string map;
  Text map_title, mode, mode_name;
  Text start;  // a date
  Whole start_ms, end_ms, intermission_ms, duration_ms;
  Truth cut_start, cut_end;
  Text end;
  std::optional<Limits> limits;
  Whole overtimes;
  std::optional<Round> round;
  std::optional<std::vector<Objective>> objectives;
  std::optional<std::vector<Pause>> pauses;
  std::optional<std::vector<Team>> teams;
  std::optional<std::vector<MatchPlayer>> players;
  std::optional<Winner> winner;
  std::optional<Level> level;
  Sources sources;
  More more;
};

struct Mod {
  Text id, name, version;
  More more;
};

struct HowRecorded {
  Text type;
  std::optional<std::variant<int64_t, std::string>> protocol;
  Text view;
  std::optional<std::vector<int64_t>> seen_by;
  Text program;
  Truth complete;
  Sources sources;
  More more;
};

struct Server {
  Text name, raw_name, address, program;
  Named<std::string> settings;
  Sources sources;
  More more;
};

struct Event {
  Text name, stage, url;
  More more;
};

struct Demo {
  std::optional<Generator> generator;
  Text generated;  // a date
  std::string filename;
  Whole size;
  Text sha256, modified, content_sha256, url;
  Text game;  // empty: written as null, the file could not be told
  std::optional<Mod> mod;
  std::optional<HowRecorded> recording;
  std::optional<Server> server;
  Text start;  // a date
  Whole duration_ms;
  Text title;
  std::optional<Event> event;
  std::optional<std::vector<std::string>> tags, maps;
  std::optional<std::vector<Player>> players;
  std::optional<std::vector<Match>> matches;
  std::optional<std::vector<std::string>> problems;
  Sources sources;
  More more;

  const Player* player(int64_t id) const;
};

struct Metadata {
  bool index = false;  // of a folder; false: `demos` is the one demo
  std::string version;
  // An index's own.
  std::optional<Generator> generator;
  Text generated, detail, url;
  std::vector<Demo> demos;
  More more;
};

// What is known, or an empty one of its kind: for walking a list that may be unknown.
template <class T>
const T& known(const std::optional<T>& v) {
  static const T none{};
  return v ? *v : none;
}

// False with a line that says what is wrong and where ("matches[0].players[2].score: ...").
// `inside`: it was in the demo itself, where it need not name its file.
bool read_metadata(std::string_view text, Metadata& out, std::string& error, bool inside = false);

std::string write_metadata(const Demo& demo);
// The demos are written in the order the standard asks, by `filename`.
std::string write_index(const Metadata& index);

// The word for a value: that of the innermost object that has one for it. Called from the inside
// out, an object's answer being the fallback of the object in it:
//   source_of(row.sources, "stats.weapons.lg", source_of(match.sources, "players"))
std::string_view source_of(const Sources& sources, std::string_view path,
                           std::string_view fallback = kRecorded);
void set_source(Sources& sources, std::string_view path, std::string_view source);

// "2026-12-29T19:59:40Z".
std::string date_text(int64_t unix_s);
bool is_date(std::string_view text);
// The date's moment in Unix seconds; the first of those it allows when it is known in part, and as
// UTC when its zone is unknown. Nothing for what is no date.
std::optional<int64_t> date_seconds(std::string_view text);

// Each byte as the character of its number, U+0000 to U+00FF, in UTF-8.
std::string raw_text(std::string_view bytes);
// The bytes again; characters past U+00FF are left out.
std::string raw_bytes(std::string_view raw_name);

// Whether a path may stand as an index's `filename` (no way out of the folder).
bool filename_ok(std::string_view path);

// The statistics left out, for an index with `detail` "summary".
void drop_stats(Demo& demo);

}  // namespace ge::replay::metadata
