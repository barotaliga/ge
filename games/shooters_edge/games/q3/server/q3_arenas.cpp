// Quake III Arena's single-player arenas (q3_arenas.hpp).
//
// ge:summary Quake III Arena's arenas read from the packs, an arena's limits and its bots' joins
// ge:keywords q3 arenas single-player ladder limits arena-bots
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_single_test.cpp
#include "shooters_edge/games/q3/server/q3_arenas.hpp"

#include <cstdio>
#include <cstdlib>

#include "gen3/info_lists.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kFirstJoinMs = 2000, kNextJoinMs = 1500, kTrainingWaitMs = 10000;
constexpr int kLadderFrags = 10;

void read_list(const Q3FileRead& read, std::string_view path, std::vector<Q3Arena>& out) {
  std::string text;
  if (!read(path, text)) return;
  for (const ge::gen3::InfoBlock& b : ge::gen3::read_info_lists(text)) {
    Q3Arena a;
    a.map = ge::gen3::info_value(b, "map");
    a.longname = ge::gen3::info_value(b, "longname");
    a.fraglimit = ge::gen3::info_value(b, "fraglimit");
    a.timelimit = ge::gen3::info_value(b, "timelimit");
    a.bots = ge::gen3::info_value(b, "bots");
    a.special = ge::gen3::info_value(b, "special");
    a.type = ge::gen3::info_value(b, "type");
    out.push_back(std::move(a));
  }
}

int whole(const std::string& text) { return std::atoi(text.c_str()); }

}  // namespace

std::vector<Q3Arena> q3_arenas(const Q3FileRead& read, const Q3FileList& list,
                               std::string_view arenas_file) {
  std::vector<Q3Arena> out;
  if (!read) return out;
  read_list(read, arenas_file.empty() ? "scripts/arenas.txt" : arenas_file, out);
  if (list)
    for (const std::string& path : list("scripts/", ".arena")) read_list(read, path, out);
  return out;
}

std::vector<std::string> q3_lists_said(const Q3FileRead& read, const Q3FileList& list,
                                       std::string_view bots_file, std::string_view arenas_file) {
  std::vector<std::string> out;
  if (!read) return out;
  const auto lacks = [&read, &out](std::string_view given, std::string_view fallback) {
    const std::string path(given.empty() ? fallback : given);
    if (std::string text; !read(path, text)) out.push_back("^1file not found: " + path);
  };
  lacks(bots_file, "scripts/bots.txt");
  out.push_back(std::to_string(q3_bot_roster(read, bots_file, list).size()) + " bots parsed");
  lacks(arenas_file, "scripts/arenas.txt");
  out.push_back(std::to_string(q3_arenas(read, list, arenas_file).size()) + " arenas parsed");
  return out;
}

const Q3Arena* q3_arena_of(const std::vector<Q3Arena>& arenas, std::string_view map) {
  const std::string wanted = ge::gen3::small_text(map);
  for (const Q3Arena& a : arenas)
    if (ge::gen3::small_text(a.map) == wanted) return &a;
  return nullptr;
}

std::vector<std::string> q3_arena_limits(const Q3Arena& arena) {
  const int frags = whole(arena.fraglimit), minutes = whole(arena.timelimit);
  if (frags == 0 && minutes == 0)
    return {"fraglimit " + std::to_string(kLadderFrags), "timelimit 0"};
  return {"fraglimit " + std::to_string(frags), "timelimit " + std::to_string(minutes)};
}

float q3_ladder_skill(float sp_skill) {
  if (sp_skill < 1) return 1;
  return sp_skill > 5 ? 5 : sp_skill;
}

std::vector<Q3ArenaBot> q3_arena_bots(const Q3Arena& arena, float skill) {
  std::vector<Q3ArenaBot> out;
  int32_t at =
      kFirstJoinMs + (ge::gen3::small_text(arena.special) == "training" ? kTrainingWaitMs : 0);
  char shown[32];
  std::snprintf(shown, sizeof shown, "%f", static_cast<double>(skill));
  size_t from = 0;
  while (from < arena.bots.size()) {
    const size_t space = arena.bots.find(' ', from);
    const size_t stop = space == std::string::npos ? arena.bots.size() : space;
    if (stop > from) {
      out.push_back(
          {arena.bots.substr(from, stop - from) + " " + shown + " free " + std::to_string(at), at});
      at += kNextJoinMs;
    }
    from = stop + 1;
  }
  return out;
}

}  // namespace shooters_edge::server
