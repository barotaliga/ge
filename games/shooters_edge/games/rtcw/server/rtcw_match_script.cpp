// Return to Castle Wolfenstein's match by map script (rtcw_match_script.hpp).
//
// ge:summary Return to Castle Wolfenstein's wm_ script commands carried out over the match
// ge:keywords rtcw match map-script wm_setwinner wm_announce wm_endround objective-status remove
// ge:skill shooter
// ge:test tests/rtcw_match_script_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/space.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;
using Act = RtcwEntityAction;

// The config texts a match is told in: the first of the objectives' two rows is for objective 1.
constexpr int32_t kTextMatch = 15, kTextWinner = 16, kTextMap = 17, kTextObjectives = 18,
                  kTextHeldBy = 24;
constexpr int32_t kMostObjectives = 6;

// `value` under `key` of text `n`; nobody hears of what they know already.
void tell(RtcwGameRules& r, int32_t n, std::string_view key, std::string_view value) {
  std::string text = r.texts[size_t(n)];
  if (g3::same_word(g3::info_get(text, key), value)) return;
  g3::packet_info_set(text, key, value);
  rtcw_set_text(r, n, std::move(text));
}

int32_t said(const RtcwGameRules& r, int32_t n, std::string_view key, int32_t unsaid) {
  const std::string word = g3::info_get(r.texts[size_t(n)], key);
  return word.empty() ? unsaid : std::atoi(word.c_str());
}

// One order as it is carried out.
struct Doing {
  RtcwGameRules& r;
  const RtcwMatchOrder& order;

  std::string_view word(size_t n) const {
    return n < order.words.size() ? std::string_view(order.words[n]) : std::string_view();
  }
  int32_t number(size_t n) const { return std::atoi(std::string(word(n)).c_str()); }

  void refuse(std::string_view why) const {
    const std::string& name = r.game.sp[size_t(order.entity)].script_name;
    r.printed.append("the map's script for " + name + ": " + std::string(why) +
                     "; the command is left out\n");
  }

  // The word `n` as a number from `low` to `high`, into `to`.
  bool within(size_t n, int32_t low, int32_t high, std::string_view what, int32_t& to) const {
    to = number(n);
    if (!word(n).empty() && to >= low && to <= high) return true;
    refuse(std::string(what) + " must be " + std::to_string(low) + " to " + std::to_string(high));
    return false;
  }

  // Objective `<n> <value>` under `key` of its text in the row that starts at `row`.
  void objective(int32_t row, std::string_view key) const {
    int32_t n = 0;
    if (!within(0, 1, kMostObjectives, "an objective's number", n)) return;
    if (word(1).empty()) return refuse("nothing follows the objective's number");
    tell(r, row + n - 1, key, word(1));
  }

  void waves(size_t side) const {
    if (word(0).empty()) return refuse("the seconds between waves must follow");
    const int32_t own = r.set.own_wave_s[side];
    r.match.wave_ms[side] = (own != 0 ? own : number(0)) * 1000;
  }

  void round_limit() const {
    if (word(0).empty()) return refuse("the round's minutes must follow");
    const bool to_beat = r.set.game_type == gc::kRtcwGameStopwatch && r.rounds.next_limit > 0;
    double minutes = std::strtod(std::string(word(0)).c_str(), nullptr);
    if (r.set.own_time_limit != 0) minutes = r.set.own_time_limit;
    r.match.round.limit_minutes = to_beat ? r.rounds.next_limit : minutes;
  }

  void held_by() const {
    int32_t n = 0, side = 0;
    if (within(0, 1, kMostObjectives, "an objective's number", n) &&
        within(1, -1, 1, "who holds it", side)) {
      tell(r, kTextHeldBy + n - 1, "status", word(1));
      RtcwHeld& held = r.match.held[size_t(n - 1)];
      if (!held.began)
        held.began = side;
      else if (held.now != side)
        held.since_ms = r.game.level_time;
      held.now = side;
    }
  }

  // The thing itself, and all that knows of it.
  void remove() const {
    const int32_t gone = order.entity;
    rtcw_ground_removed(r, gone);
    rtcw_item_away(r, gone);
    std::erase_if(r.match.flags, [&](const RtcwFlag& f) { return f.entity == gone; });
    std::erase_if(r.match.places, [&](const RtcwObjectivePlace& p) { return p.entity == gone; });
    std::erase_if(r.spots, [&](const RtcwSpot& s) { return s.entity == gone; });
    RtcwEnt& e = r.game.ents[size_t(gone)];
    if (e.r.linked) g3::space_unlink(r.space, e);
    e.r.contents = 0;
    r.game.sp[size_t(gone)].number = -1;
  }

  // What still counts once the end is shown.
  bool lasting() const {
    switch (order.op) {
      case Act::kSetWinner:
      case Act::kSetObjectiveStatus:
      case Act::kSetDefendingTeam:
      case Act::kAnnounce:
      case Act::kEndRound:
        return false;
      default:
        return true;
    }
  }

  void run() const {
    int32_t n = 0;
    if (rtcw_match_at_end(r) && !lasting()) return;
    switch (order.op) {
      case Act::kMapDescription:
        return rtcw_set_text(r, kTextMap, std::string(word(0)));
      case Act::kOverviewImage:
        return tell(r, kTextMatch, "overviewimage", word(0));
      case Act::kObjectiveCount:
        if (within(0, 1, kMostObjectives, "how many objectives there are", n))
          tell(r, kTextMatch, "numobjectives", word(0));
        return;
      case Act::kObjectiveAxisText:
        return objective(kTextObjectives, "axis_desc");
      case Act::kObjectiveAlliedText:
        return objective(kTextObjectives, "allied_desc");
      case Act::kObjectiveShortAxisText:
        return objective(kTextObjectives, "short_axis_desc");
      case Act::kObjectiveShortAlliedText:
        return objective(kTextObjectives, "short_allied_desc");
      case Act::kObjectiveImage:
        return objective(kTextObjectives, "image");
      case Act::kSetObjectiveStatus:
        return held_by();
      case Act::kAxisRespawnTime:
        return waves(0);
      case Act::kAlliedRespawnTime:
        return waves(1);
      case Act::kSetRoundTimeLimit:
        return round_limit();
      case Act::kSetWinner:
        if (within(0, -1, 1, "the winner", n)) rtcw_match_set_winner(r, n);
        return;
      case Act::kSetDefendingTeam:
        if (within(0, 0, 1, "the defender", n)) tell(r, kTextMatch, "defender", word(0));
        return;
      case Act::kAnnounce:
        r.out.push_back({-1, "cp \"" + std::string(word(0)) + "\" 2"});
        return;
      case Act::kEndRound:
        return rtcw_match_end_round(r, "Wolf EndRound.");
      case Act::kRemove:
        return remove();
      default:
        return;
    }
  }
};

void carry_out(RtcwGameRules& r) {
  for (const RtcwMatchOrder& order : std::exchange(r.campaign.orders, {})) Doing{r, order}.run();
}

}  // namespace

std::string rtcw_match_script_file(std::string_view map, int32_t game_type) {
  const bool checkpoints =
      game_type == gc::kRtcwGameCheckpoint || game_type == gc::kRtcwGameCaptureHold;
  return "maps/" + std::string(map) + (checkpoints ? "_cp.script" : ".script");
}

void rtcw_match_script_starts(RtcwGameRules& r) {
  r.match.wave_ms = r.set.wave_ms;
  r.match.round.limit_minutes = r.set.time_limit;
  carry_out(r);
}

void rtcw_match_script_frame(RtcwGameRules& r) {
  // The scripts of that name, each told the word.
  for (const RtcwMatchCall& call : std::exchange(r.match.calls, {}))
    for (const RtcwCampaignScript& s : r.campaign.scripts)
      if (g3::same_word(s.script.name, call.script)) {
        r.campaign.things.push_back({s.number, RtcwEntityEvent::kTrigger, std::string(call.word)});
        break;
      }
  r.campaign.calls.clear();  // a match has no characters to call
  rtcw_campaign_frame(r.game, r.campaign, r.set.tells_scripts ? &r.printed : nullptr);
  carry_out(r);
}

int32_t rtcw_match_winner(const RtcwGameRules& r) { return said(r, kTextWinner, "winner", 0); }

void rtcw_match_set_winner(RtcwGameRules& r, int32_t side) {
  tell(r, kTextWinner, "winner", std::to_string(side));
}

int32_t rtcw_match_defender(const RtcwGameRules& r) { return said(r, kTextMatch, "defender", 0); }

}  // namespace shooters_edge::server
