// THE MATCH IN COUNTS, REPORTED (se-team, team_report.hpp): a team match's metrics: the trips and
// pushes, the messages, the deaths by how, the dodge and every weapon's hits, the map's places,
// plan, goals and nav, and where each player ended.
//
// ge:summary se-team's metrics: trips, pushes, messages, deaths by how, dodge, accuracy, the nav
// ge:keywords fetches pushes deaths-by-how dodge accuracy nav-nodes unrouted-items se-team
// ge:skill shooter bots labs
// ge:test tests/shooters_edge_team_test.cpp
#include "shooters_edge/labs/team_report.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "core/num_text.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/labs/team_finger.hpp"
#include "shooters_edge/labs/team_items.hpp"

// The match it reports on is recorded by this module (se_team_lab.cpp).
// needs-module: shooters_edge/games/q1

namespace shooters_edge::labs::se_team {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cn = shooters_edge::net;
namespace bt = shooters_edge::bots;
using ge::core::num::to_fixed;

void report_counts(gl::Lab& lab, const cn::TeamMatchReport& r, double secs) {
  const double minutes = lab.arg_num("minutes");
  lab.metric("team.areas-lost-seen",
             static_cast<double>(r.teams[0].lost_seen + r.teams[1].lost_seen), "count");
  lab.metric("team.retakes", static_cast<double>(r.teams[0].retakes + r.teams[1].retakes), "count");
  lab.metric("team.fetches", static_cast<double>(r.teams[0].fetches + r.teams[1].fetches), "count");
  lab.metric("team.fetched", static_cast<double>(r.teams[0].fetched + r.teams[1].fetched), "count");
  lab.metric("team.rl-fetches", static_cast<double>(r.teams[0].rl_fetches + r.teams[1].rl_fetches),
             "count");
  lab.metric("team.rl-fetched", static_cast<double>(r.teams[0].rl_fetched + r.teams[1].rl_fetched),
             "count");
  {
    for (const char* k : {"left", "taken", "plans"}) {
      const auto pick = [&](const cn::TeamTotals& side) {
        return k[0] == 'l' ? side.hold_left : k[0] == 't' ? side.hold_taken : side.hold_plans;
      };
      lab.metric(std::string("team.hold.") + k,
                 static_cast<double>(pick(r.teams[0]) + pick(r.teams[1])), "count");
    }
    static constexpr const char* kRlEnd[4] = {"role", "taken", "time", "death"};
    for (int e = 0; e < 4; e++)
      lab.metric(std::string("team.rl-fetch-end.") + kRlEnd[e],
                 static_cast<double>(r.teams[0].rl_fetch_end[e] + r.teams[1].rl_fetch_end[e]),
                 "count");
  }
  {
    // the last is not an end: thinks a taker backing off gave its armour up to a nearer enemy
    static constexpr const char* kEnd[5] = {"role", "gone", "time", "death", "retreat-thinks"};
    for (int e = 0; e < 5; e++)
      lab.metric(std::string("team.fetch-end.") + kEnd[e],
                 static_cast<double>(r.teams[0].fetch_end[e] + r.teams[1].fetch_end[e]), "count");
  }
  lab.metric("team.pushes", static_cast<double>(r.teams[0].pushes + r.teams[1].pushes), "count");
  {
    int64_t changes = 0;
    int64_t up = 0, failed = 0, swum = 0;
    for (const cn::TeamPlayer& p : r.players) {
      changes += p.goal_changes;
      up += p.surfaced;
      failed += p.surface_failed;
      swum += p.swim_fights;
    }
    lab.metric("team.surfaced", static_cast<double>(up), "count");
    shooters_edge::labs::report_packs(lab, r);
    lab.metric("team.swim-fights", static_cast<double>(swum), "count");
    // The share of the time alive waist deep in water (people's recordings: 9 %, se-people `wet`).
    int64_t wet = 0, alive = 0;
    for (const cn::TeamPlayer& p : r.players) {
      wet += p.wet;
      for (int k = 0; k < 4; k++) alive += p.mode_commands[k];
    }
    lab.metric("team.wet", alive > 0 ? static_cast<double>(wet) / static_cast<double>(alive) : 0,
               "share");
    shooters_edge::labs::report_hits(lab, r);
    // The wet time by cause (shooterbots/fighter.hpp kWetWhy), as shares of it: what keeps the bots
    // in the water; and wet aiming, swimming and walking, each's share, speed and time still.
    for (size_t w = 0; w < 12; w++) {
      int64_t why = 0;
      for (const cn::TeamPlayer& p : r.players) why += p.wet_why[w];
      lab.metric(std::string("team.wet-why.") + bt::kWetWhy[w],
                 wet > 0 ? static_cast<double>(why) / static_cast<double>(wet) : 0, "share");
    }
    static const char* kWetHow[3] = {"aiming", "swim", "walk"};
    for (size_t w = 0; w < 3; w++) {
      double sp = 0;
      int64_t n = 0, still = 0;
      for (const cn::TeamPlayer& p : r.players) {
        sp += p.wet_speed[w];
        n += p.wet_n[w];
        still += p.wet_still[w];
      }
      const std::string k = std::string("team.wet-") + kWetHow[w];
      lab.metric(k + ".share", wet > 0 ? static_cast<double>(n) / static_cast<double>(wet) : 0,
                 "share");
      lab.metric(k + ".speed", n > 0 ? sp / static_cast<double>(n) : 0, "units/s");
      lab.metric(k + ".still", n > 0 ? static_cast<double>(still) / static_cast<double>(n) : 0,
                 "share");
    }
    shooters_edge::labs::report_pickups(lab, r);
    lab.metric("team.surface-failed", static_cast<double>(failed), "count");
    lab.metric("team.goal-changes-per-min",
               static_cast<double>(changes) /
                   std::max(1.0, static_cast<double>(r.players.size()) * minutes),
               "per player-min");
  }
  lab.metric("team.push-joins", static_cast<double>(r.teams[0].joins + r.teams[1].joins), "count");
  lab.metric("team.spam-rockets",
             static_cast<double>(r.teams[0].spam_shots + r.teams[1].spam_shots), "count");
  lab.metric("team.hot-rockets", static_cast<double>(r.teams[0].hot_shots + r.teams[1].hot_shots),
             "count");
  lab.metric("team.hot-camps", static_cast<double>(r.teams[0].hot_camps + r.teams[1].hot_camps),
             "count");
  lab.metric("team.hot-jumps", static_cast<double>(r.hot_jump_links), "count");
  // The team messages: the first lines in the report, all of them as a file.
  {
    std::string all;
    for (const std::string& l : r.chat) all += l + "\n";
    lab.attach("chat.txt", std::vector<uint8_t>(all.begin(), all.end()), gl::Det::deterministic);
    for (size_t k = 0; k < r.chat.size() && k < 24; k++) lab.note(r.chat[k]);
  }
  // The deaths by how (the server's obituaries, the names taken out): what kills the players.
  {
    std::vector<std::string> names;
    names.reserve(r.players.size());
    for (const cn::TeamPlayer& p : r.players) names.push_back(p.name);
    std::map<std::string, int> how;
    std::string all;
    for (std::string l : r.prints) {
      all += l;
      while (!l.empty() && (l.back() == '\n' || l.back() == ' ')) l.pop_back();
      bool death = false;
      for (const std::string& n : names)
        for (size_t at = l.find(n); at != std::string::npos; at = l.find(n, at + 1)) {
          const bool word =
              (at == 0 || l[at - 1] == ' ') &&
              (at + n.size() == l.size() || l[at + n.size()] == ' ' || l[at + n.size()] == '\'');
          if (!word) continue;
          l.replace(at, n.size(), "*");
          death = true;
        }
      if (death && l.size() > 2 && l.find(": ") == std::string::npos) how[l]++;
    }
    lab.attach("prints.txt", std::vector<uint8_t>(all.begin(), all.end()), gl::Det::deterministic);
    std::string dl =
        "t\tplayer\tat\tliquid\tmode\tlink\tat 3 s before\tits mode\tthe way in (2, 1, 0.5 s "
        "before)\town\tlauncher\thealth 1 s before\tnearest enemy\tweapon\this weapon\this "
        "launcher\tpress\tpress note\trole\tpush\tfight\tgoal\ttaker\n";
    for (const std::string& l : r.deaths) dl += l + "\n";
    lab.attach("deaths.tsv", std::vector<uint8_t>(dl.begin(), dl.end()), gl::Det::deterministic);
    // THE SHOWINGS (M18r.md 18b): each key item as it showed and the bots then; a set's carry its
    // variant and seed. And by kind: how long it lay (p50) and the share with a bot going for it.
    std::string sl =
        "shown\titem\tlay s\tgoing\tnearest\tsoonest s\tbots (name:goal:mode:distance:armour:"
        "belief: here, t<s> timed, g<s> guessed:role:claim, THIS its own:route s, -1 none)\n";
    for (const std::string& l2 : r.shows) sl += l2 + "\n";
    lab.attach("shows.tsv", std::vector<uint8_t>(sl.begin(), sl.end()), gl::Det::deterministic);
    {
      std::map<std::string, std::vector<double>> lay;
      std::map<std::string, std::pair<int, int>> went;  // going, showings
      for (const std::string& l2 : r.shows) {
        std::vector<std::string> f2;
        size_t a = 0;
        for (size_t b = l2.find('\t'); a != std::string::npos;
             a = b == std::string::npos ? b : b + 1,
                    b = a == std::string::npos ? a : l2.find('\t', a))
          f2.push_back(l2.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (f2.size() < 5) continue;
        std::string kind = f2[1].substr(0, f2[1].find('@'));
        for (char& ch : kind)
          if (ch == ' ') ch = '-';
        lay[kind].push_back(std::atof(f2[2].c_str()));
        went[kind].first += std::atoi(f2[3].c_str()) > 0;
        went[kind].second++;
      }
      for (auto& [kind, v] : lay) {
        std::sort(v.begin(), v.end());
        lab.metric("team.show." + kind + ".lay-p50", v[v.size() / 2], "s");
        lab.metric("team.show." + kind + ".going",
                   static_cast<double>(went[kind].first) / static_cast<double>(went[kind].second),
                   "share");
      }
    }
    // The deaths in a liquid (a row's fourth field): in lava or slime, the legs' fault.
    for (const std::string_view liquid : {"lava", "slime", "water"}) {
      int n = 0;
      for (const std::string& l : r.deaths) {
        size_t from = 0;
        for (int field = 0; field < 3 && from != std::string::npos; field++) {
          from = l.find('\t', from);
          if (from != std::string::npos) from++;
        }
        if (from == std::string::npos) continue;
        const size_t to = l.find('\t', from);
        if (std::string_view(l).substr(from, to - from) == liquid) n++;
      }
      lab.metric("team.deaths-in." + std::string(liquid), n, "count");
    }
    std::vector<std::pair<int, std::string>> by;
    by.reserve(how.size());
    for (const auto& [k, v] : how) by.push_back({-v, k});
    std::sort(by.begin(), by.end());
    gl::LabTable dt{
        "the deaths by how (the server's obituaries, * a player)", {"how", "count"}, {}};
    for (size_t k = 0; k < by.size() && k < 16; k++)
      dt.rows.push_back({by[k].second, std::to_string(-by[k].first)});
    lab.table(dt);
  }
  lab.metric("team.frags-per-minute", (r.teams[0].frags + r.teams[1].frags) / (secs / 60),
             "per-min");
  // The dodge (shooterbots/dodge.hpp): the share of the fight spent side-stepping, its turns a
  // minute, and every weapon's hits over its shots (what the dodge is for).
  {
    int64_t dodging = 0, turns = 0, fight = 0, fired = 0, hit = 0, watching = 0, alive = 0;
    int64_t reacted = 0, pre = 0, kept = 0, swipes = 0, item_glances = 0, item_offers = 0;
    for (const cn::TeamPlayer& p : r.players) {
      watching += p.watching;
      kept += p.target_kept;
      swipes += p.sound_swipes;
      item_glances += p.item_glances;
      item_offers += p.item_offers;
      reacted += p.reactions;
      pre += p.pre_aimed;
      for (int k = 0; k < 4; k++) alive += p.mode_commands[k];
      dodging += p.dodging;
      turns += p.dodge_turns;
      fight += p.mode_commands[static_cast<int>(bt::FightMode::fight)];
      for (const cn::HitCount& c : p.hits) {
        fired += c.fired;
        hit += c.hit;
      }
    }
    // The mind's modes: the share of the time alive roaming, fighting, chasing and retreating.
    {
      int64_t by[4] = {};
      for (const cn::TeamPlayer& p : r.players)
        for (int k = 0; k < 4; k++) by[k] += p.mode_commands[k];
      for (int k = 0; k < 4; k++)
        lab.metric(std::string("team.mode.") + bt::fight_mode_name(static_cast<bt::FightMode>(k)),
                   alive > 0 ? static_cast<double>(by[k]) / static_cast<double>(alive) : 0,
                   "share");
    }
    {
      // People's on dm2 (the se-rj lab): an expert rocket jumps 1.9 times in ten minutes.
      int64_t rj = 0, fl = 0;
      for (const cn::TeamPlayer& p : r.players) rj += p.rocket_jumps, fl += p.flips;
      lab.metric("team.rocket-jumps", static_cast<double>(rj), "count");
      lab.metric("team.flips", static_cast<double>(fl), "count");
      int64_t es = 0, eo = 0;
      for (const cn::TeamPlayer& p : r.players) es += p.escapes, eo += p.escapes_out;
      lab.metric("team.escapes", static_cast<double>(es), "count");
      lab.metric("team.escapes-out", static_cast<double>(eo), "count");
      // The gap tricks (shooterbots/nav_gaps.hpp): jumped out of a hop, landed across, given up.
      // People's on dm2 (the se-rj lab): the YA pit's about 6 a match, the RA pit's some 40.
      int64_t gj = 0, gl = 0, gr = 0, gn = 0;
      for (const cn::TeamPlayer& p : r.players)
        gj += p.gap_jumps, gl += p.gap_landed, gr += p.gap_refused, gn += p.gap_near;
      lab.metric("team.gap-jumps", static_cast<double>(gj), "count");
      lab.metric("team.gap-landed", static_cast<double>(gl), "count");
      lab.metric("team.gap-refused", static_cast<double>(gr), "count");
      lab.metric("team.gap-near", static_cast<double>(gn), "count");  // `gapnear`: planned round
      // The floor traps (shooterbots/floor_trap.hpp): the floor's openings (as the first player saw
      // them, a fighter's bridges read alike), the presses on purpose, and those that fired.
      int64_t tp = 0, tf = 0, to = 0, tk = 0, tl = 0;
      for (const cn::TeamPlayer& p : r.players) {
        tp += p.trap_presses, tf += p.trap_fired, tk += p.trap_kept, tl += p.trap_flees;
        to = p.trap_opens > to ? p.trap_opens : to;  // each saw them while alive: the most
      }
      lab.metric("team.trap.opens", static_cast<double>(to), "count");
      lab.metric("team.trap.kept", static_cast<double>(tk), "count");
      lab.metric("team.trap.presses", static_cast<double>(tp), "count");
      lab.metric("team.trap.fired", static_cast<double>(tf), "count");
      lab.metric("team.trap.flees", static_cast<double>(tl), "count");  // `trapflee`
      // The bores (shooterbots/packs.hpp): a carrier's launcher left in his pack for a mate.
      int64_t bores = 0;
      for (const cn::TeamPlayer& p : r.players) bores += p.bores;
      lab.metric("team.bores", static_cast<double>(bores), "count");
      int64_t bg = 0;
      for (const cn::TeamPlayer& p : r.players) bg += p.bridges_seen_gone;
      lab.metric("team.bridges-seen-gone", static_cast<double>(bg), "count");  // `bridgeseen`
      // (`noroute`) Goals the pilot found no route to, and the bridges' buttons gone to for them.
      int64_t nr = 0, be = 0;
      for (const cn::TeamPlayer& p : r.players) nr += p.noroute, be += p.bridge_errands;
      lab.metric("team.noroute", static_cast<double>(nr), "count");
      lab.metric("team.bridge-errands", static_cast<double>(be), "count");
      // (`locked`) The doors' errands: begun, and how they ended; (`errandworth`) gone round.
      int64_t ebeg = 0, eopen = 0, etime = 0, enoway = 0, eround = 0;
      for (const cn::TeamPlayer& p : r.players)
        ebeg += p.door_errands, eopen += p.errand_open, etime += p.errand_timeup,
            enoway += p.errand_noway, eround += p.errand_round;
      lab.metric("team.errand.begun", static_cast<double>(ebeg), "count");
      lab.metric("team.errand.open", static_cast<double>(eopen), "count");
      lab.metric("team.errand.time-up", static_cast<double>(etime), "count");
      lab.metric("team.errand.no-way", static_cast<double>(enoway), "count");
      lab.metric("team.errand.round", static_cast<double>(eround), "count");
      {  // (`rlhunt`) thinks going for an enemy launcher's holder
        int64_t h = 0;
        for (const cn::TeamPlayer& p : r.players) h += p.rl_hunts;
        lab.metric("team.rl-hunts", static_cast<double>(h), "count");
      }
      // (`spamshow`) The launcher carrier's commands by the first gate that kept a rocket at a
      // show-up spot off (`team.spamshow.<gate>`, a share; the last: turned to a spot).
      {
        int64_t all = 0, by[11] = {};
        for (const cn::TeamPlayer& p : r.players)
          for (size_t b = 0; b < 11; b++) all += p.show_gate[b], by[b] += p.show_gate[b];
        for (size_t b = 0; b < 11 && all > 0; b++) {
          std::string key = bt::kShowGates[b];
          for (char& c : key)
            if (c == ' ') c = '-';
          lab.metric("team.spamshow." + key, static_cast<double>(by[b]) / static_cast<double>(all),
                     "share");
        }
      }
      // (`rlgang`) A free or holding fighter's thinks by the first gate that held its call onto an
      // enemy launcher's holder off (`team.rlgang.<gate>`, a share; counted with the switch off).
      {
        int64_t all = 0, by[bt::kGangGates] = {};
        for (const cn::TeamPlayer& p : r.players)
          for (int b = 0; b < bt::kGangGates; b++) all += p.gang_gate[b], by[b] += p.gang_gate[b];
        for (int b = 0; b < bt::kGangGates && all > 0; b++) {
          std::string key = bt::kGangGateNames[b];
          for (char& c : key)
            if (c == ' ') c = '-';
          lab.metric("team.rlgang." + key, static_cast<double>(by[b]) / static_cast<double>(all),
                     "share");
        }
        lab.metric("team.rlgang.called-per-match", static_cast<double>(by[11]), "count");
      }
      // (P1(e)) What a push sets off: the deaths and frags of the players in it, by its kind (`rl`:
      // on an enemy launcher's holder, `base`: a lost base's) and phase (`gather`, `in`; `lapsed`:
      // the push still believed, its role another), a match.
      {
        int64_t d[2][3] = {}, fr[2][3] = {};
        for (const cn::TeamPlayer& p : r.players)
          for (int a = 0; a < 2; a++)
            for (int b = 0; b < 3; b++)
              d[a][b] += p.push_deaths[a][b], fr[a][b] += p.push_frags[a][b];
        static const char* kKind[2] = {"base", "rl"};
        static const char* kPhase[3] = {"gather", "in", "lapsed"};
        for (int a = 0; a < 2; a++)
          for (int b = 0; b < 3; b++) {
            const std::string key = std::string("team.push.") + kKind[a] + "." + kPhase[b];
            lab.metric(key + ".deaths", static_cast<double>(d[a][b]), "count");
            lab.metric(key + ".frags", static_cast<double>(fr[a][b]), "count");
          }
      }
      // (P1(e)) Who carries the launcher, known? Of the samples of a live enemy carrying a loaded
      // one, the share a bot believes so (`team.rl-known.carrier-believed`) and believes and has
      // placed within 3 s (`.carrier-placed`); of those not carrying one, the share it wrongly
      // believes does (`.false-belief`).
      {
        int64_t k[2][2] = {}, placed = 0;
        for (const cn::TeamPlayer& p : r.players) {
          for (int a = 0; a < 2; a++)
            for (int b = 0; b < 2; b++) k[a][b] += p.rl_known[a][b];
          placed += p.rl_placed;
        }
        const double carriers = static_cast<double>(k[1][0] + k[1][1]);
        const double others = static_cast<double>(k[0][0] + k[0][1]);
        lab.metric("team.rl-known.carrier-share",
                   carriers + others > 0 ? carriers / (carriers + others) : 0, "share");
        lab.metric("team.rl-known.carrier-believed",
                   carriers > 0 ? static_cast<double>(k[1][1]) / carriers : 0, "share");
        lab.metric("team.rl-known.carrier-placed",
                   carriers > 0 ? static_cast<double>(placed) / carriers : 0, "share");
        lab.metric("team.rl-known.false-belief",
                   others > 0 ? static_cast<double>(k[0][1]) / others : 0, "share");
      }
      // (`item_passed`) A key item there within 256 and not taken on the way: the share of those
      // thinks by why (`team.passed.<item>.<reason>`), and how many thinks (`.thinks`).
      for (size_t a = 0; a < 5; a++) {
        int64_t all = 0, by[21] = {};
        for (const cn::TeamPlayer& p : r.players)
          for (size_t b = 0; b < 21; b++) all += p.passed[a][b], by[b] += p.passed[a][b];
        const std::string at = std::string("team.passed.") + bt::kPassItems[a] + ".";
        lab.metric(at + "thinks", static_cast<double>(all), "count");
        for (size_t b = 0; b < 21 && all > 0; b++) {
          std::string key = bt::kPassReasons[b];
          for (char& c : key)
            if (c == ' ' || c == '\'') c = '-';
          lab.metric(at + key, static_cast<double>(by[b]) / static_cast<double>(all), "share");
        }
      }
      int64_t itf = 0;
      for (const cn::TeamPlayer& p : r.players) itf += p.item_first;
      lab.metric("team.item-first", static_cast<double>(itf), "count");  // `itemfirst`
      int64_t chh = 0;
      for (const cn::TeamPlayer& p : r.players) chh += p.chase_held;
      lab.metric("team.chase-held", static_cast<double>(chh), "count");  // `chasekill`
      // A fight's end with the enemy gone from sight alive (labs/chase_read.hpp, se-people's
      // `chase.*` by the same rule), each gone put down to the bot's mind then.
      {
        const shooters_edge::labs::ChaseRead& c = r.chase;
        const auto share = [](int64_t k, int64_t m) {
          return m > 0 ? static_cast<double>(k) / static_cast<double>(m) : 0;
        };
        const int64_t read = c.gone - c.near_already;
        lab.metric("team.chase.gone", share(c.gone, c.fights), "share");
        lab.metric("team.chase.followed", share(c.followed, read), "share");
        lab.metric("team.chase.followed-low", share(c.by_followed[1], c.by_n[1]), "share");
        lab.metric("team.chase.kill-followed", share(c.kill_followed, c.followed), "share");
        lab.metric("team.chase.kill-left", share(c.kill_left, read - c.followed), "share");
        int64_t all = 0;
        for (int k = 0; k < shooters_edge::labs::kCauses; k++) all += c.cause_n[k];
        for (int k = 0; k < shooters_edge::labs::kCauses; k++) {
          const std::string cause = shooters_edge::labs::chase_cause_name(k);
          lab.metric("team.chase.cause." + cause + ".share", share(c.cause_n[k], all), "share");
          lab.metric("team.chase.cause." + cause + ".followed",
                     share(c.cause_followed[k], c.cause_n[k]), "share");
        }
      }
      int64_t gfa = 0, gfh = 0, gfb = 0;
      for (const cn::TeamPlayer& p : r.players)
        gfa += p.goal_across, gfh += p.goal_ahead, gfb += p.goal_behind;
      lab.metric("team.goalfeet.across", static_cast<double>(gfa), "count");  // `goalfeet`
      lab.metric("team.goalfeet.ahead", static_cast<double>(gfh), "count");
      lab.metric("team.goalfeet.behind", static_cast<double>(gfb), "count");
      // The hops (shooterbots/pilot.hpp): stretches entered, and jumps pressed on their landings.
      int64_t hs = 0, hj = 0;
      for (const cn::TeamPlayer& p : r.players) hs += p.hops, hj += p.hop_jumps;
      lab.metric("team.hops", static_cast<double>(hs), "count");
      lab.metric("team.hop-jumps", static_cast<double>(hj), "count");
      // The circle jumps (`circlejump`): hops started out of a curve, and their takeoff speed
      // (people's standing jumps: 433 at the median on dm2).
      int64_t cj = 0;
      double cs = 0;
      for (const cn::TeamPlayer& p : r.players) cj += p.circles, cs += p.circle_speed;
      lab.metric("team.circle-jumps", static_cast<double>(cj), "count");
      lab.metric("team.circle-speed", cj > 0 ? cs / static_cast<double>(cj) : 0, "u/s");
      // People's hop starts played (`recipes`): looked for, proven and begun, aborted off the
      // proof's way, and those that left the ground (their takeoff speed: people's ~437).
      int64_t ra = 0, rc = 0, rb = 0, rto = 0, rcu = 0, rro = 0;
      double rs = 0;
      for (const cn::TeamPlayer& p : r.players)
        ra += p.recipe_asks, rc += p.recipe_commits, rb += p.recipe_aborts,
            rto += p.recipe_takeoffs, rs += p.recipe_speed, rcu += p.recipe_cuts,
            rro += p.recipe_ranouts;
      // (Ended on the ground otherwise: by the hop left, `cuts`, or its frames run out, `ranouts`.)
      lab.metric("team.recipe.cuts", static_cast<double>(rcu), "count");
      lab.metric("team.recipe.ranouts", static_cast<double>(rro), "count");
      for (size_t e = 0; e < static_cast<size_t>(sb::RecipeEnd::count); e++) {
        int64_t n = 0;
        for (const cn::TeamPlayer& p : r.players) n += p.recipe_ends[e];
        lab.metric(std::string("team.recipe.ended.") + sb::kRecipeEndNames[e],
                   static_cast<double>(n), "count");
      }
      lab.metric("team.recipe.asks", static_cast<double>(ra), "count");
      lab.metric("team.recipe.commits", static_cast<double>(rc), "count");
      lab.metric("team.recipe.aborts", static_cast<double>(rb), "count");
      lab.metric("team.recipe.takeoffs", static_cast<double>(rto), "count");
      lab.metric("team.recipe.speed", rto > 0 ? rs / static_cast<double>(rto) : 0, "u/s");
      // Goals chained on past a pickup (`chains`): asked, planned, the pickups run through (and
      // the speed through them) and run past.
      int64_t ch = 0, cv = 0, ct = 0, cm = 0;
      double cvs = 0;
      for (const cn::TeamPlayer& p : r.players)
        ch += p.chained, cv += p.vias, ct += p.via_touched, cm += p.via_missed, cvs += p.via_speed;
      lab.metric("team.chain.asked", static_cast<double>(ch), "count");
      lab.metric("team.chain.planned", static_cast<double>(cv), "count");
      lab.metric("team.chain.through", static_cast<double>(ct), "count");
      lab.metric("team.chain.missed", static_cast<double>(cm), "count");
      lab.metric("team.chain.speed", ct > 0 ? cvs / static_cast<double>(ct) : 0, "u/s");
      // New goals run on to from the route under way (`retarget`), a match.
      int64_t aims = 0;
      for (const cn::TeamPlayer& p : r.players) aims += p.retargets;
      lab.metric("team.retargets", static_cast<double>(aims), "count");
      int64_t rounds = 0;
      for (const cn::TeamPlayer& p : r.players) rounds += p.turned_round;
      lab.metric("team.turned-round", static_cast<double>(rounds), "count");
      // The jumps of the route (not the hop's): run-ups begun again (a run at a jump given up and
      // lined up behind it once more), the jumps pressed, and of them those flown from off the
      // line or the speed (`jumpfly`), a match.
      int64_t ups = 0, jumps = 0, flown = 0;
      for (const cn::TeamPlayer& p : r.players)
        ups += p.run_ups, jumps += p.jumps, flown += p.jumps_flown;
      lab.metric("team.jump.run-ups", static_cast<double>(ups), "count");
      lab.metric("team.jump.jumps", static_cast<double>(jumps), "count");
      lab.metric("team.jump.flown", static_cast<double>(flown), "count");
    }
    lab.metric("team.dodge-share",
               fight > 0 ? static_cast<double>(dodging) / static_cast<double>(fight) : 0, "share");
    // The press (footwork.hpp `press`): of the commands it was weighed, the shares pressed on at
    // him, back, and held off by his nearness or a step not clear.
    {
      int64_t w = 0, on = 0, back = 0, near = 0, blocked = 0;
      for (const cn::TeamPlayer& p : r.players) {
        w += p.press_weighed;
        on += p.press_on;
        back += p.press_back;
        near += p.press_near;
        blocked += p.press_blocked;
      }
      if (w > 0) {
        const auto of = [&](int64_t k) { return static_cast<double>(k) / static_cast<double>(w); };
        lab.metric("team.press.fight-share",
                   fight > 0 ? static_cast<double>(w) / static_cast<double>(fight) : 0, "share");
        lab.metric("team.press.on-share", of(on), "share");
        lab.metric("team.press.back-share", of(back), "share");
        lab.metric("team.press.near-share", of(near), "share");
        lab.metric("team.press.blocked-share", of(blocked), "share");
      }
    }
    lab.metric("team.dodge-turns-per-min",
               static_cast<double>(turns) / (secs / 60) / static_cast<double>(r.players.size()),
               "per-min");
    double speed = 0;
    for (const cn::TeamPlayer& p : r.players) speed += p.speed_sum;
    // People's 4on4 average on this kind of map: 284 units/s (KTX's match stats).
    lab.metric("team.speed-avg", alive > 0 ? speed / static_cast<double>(alive) : 0, "units/s");
    // Damage given a player-minute: people's 4on4 on e1m2, 398 (KTX's `given`).
    double given = 0;
    for (const cn::TeamPlayer& p : r.players) given += p.given;
    int64_t vn = 0, iv = 0, sn = 0, un = 0;
    for (const cn::TeamPlayer& p : r.players) {
      vn += p.view_n;
      iv += p.in_view;
      sn += p.seen_n;
      un += p.unnoticed;
    }
    const auto of_alive = [&](int64_t k) {
      return vn > 0 ? static_cast<double>(k) / static_cast<double>(vn) : 0;
    };
    int64_t rlp = 0, rls = 0, rll = 0, rockets = 0;
    for (const cn::TeamPlayer& p : r.players) {
      rlp += p.rl_pickups;
      rls += p.rl_samples;
      rll += p.rl_loaded;
      rockets += p.hits[static_cast<size_t>(cn::HitWeapon::rocket_direct)].fired;
    }
    // People's 4on4 on e1m2: about 30 launchers taken in 10 minutes, 3.4 rockets a player-minute.
    lab.metric("team.rl-pickups", static_cast<double>(rlp), "count");
    lab.metric("team.rl-had", of_alive(rls), "share");
    lab.metric("team.rl-loaded", of_alive(rll), "share");
    lab.metric("team.rockets-per-min",
               static_cast<double>(rockets) / (secs / 60) /
                   static_cast<double>(std::max<size_t>(r.players.size(), 1)),
               "per-min");
    shooters_edge::labs::report_finger(lab, r, rockets, secs);  // team_finger.hpp (18b, 0q)
    lab.metric("team.enemy-in-view", of_alive(iv), "share");
    lab.metric("team.enemy-seen", of_alive(sn), "share");
    lab.metric("team.roam-enemy-in-view", of_alive(un), "share");
    lab.metric("team.damage-per-min",
               given / (secs / 60) / static_cast<double>(std::max<size_t>(r.players.size(), 1)),
               "per-min");
    // Each side's fight apart, when the sides' features differ (an A/B by team): what one side
    // does better than the other in the same matches.
    bool differ = lab.arg("sides") == "1";
    for (const cn::TeamPlayer& p : r.players) differ |= p.features != r.players.front().features;
    for (int side = 0; side < 2 && differ; side++) {
      double dmg = 0, react = 0, s_fired = 0, s_hit = 0, s_speed = 0;
      int64_t n = 0, reactions = 0, s_pre = 0, view_n = 0, in_view = 0, seen = 0, checks = 0,
              off = 0, shots = 0, deaths = 0, lava = 0, s_wet = 0, s_alive = 0;
      for (const cn::TeamPlayer& p : r.players) {
        if (p.team != side) continue;
        n++;
        dmg += p.given;
        react += p.react_s;
        reactions += p.reactions;
        s_pre += p.pre_aimed;
        view_n += p.view_n;
        in_view += p.in_view;
        seen += p.in_view_seen;
        checks += p.trigger_checks;
        off += p.trigger_off;
        shots += p.shots;
        deaths += p.deaths;
        lava += p.lava_deaths;
        s_wet += p.wet;
        for (int m = 0; m < 4; m++) s_alive += p.mode_commands[m];
        s_speed += p.speed_sum;
        for (const cn::HitCount& h : p.hits) {
          s_fired += static_cast<double>(h.fired);
          s_hit += static_cast<double>(h.hit);
        }
      }
      const auto ratio = [](double a, double b) { return b > 0 ? a / b : 0; };
      const std::string k = std::string("team.side.") + (side == 0 ? "red." : "blue.");
      lab.metric(k + "deaths", static_cast<double>(deaths), "count");
      lab.metric(k + "deaths-in-lava", static_cast<double>(lava), "count");
      lab.metric(k + "speed-avg", ratio(s_speed, static_cast<double>(s_alive)), "units/s");
      lab.metric(k + "wet", ratio(static_cast<double>(s_wet), static_cast<double>(s_alive)),
                 "share");
      lab.metric(k + "damage-per-min", ratio(dmg, secs / 60 * static_cast<double>(n)), "per-min");
      lab.metric(k + "accuracy", 100 * ratio(s_hit, s_fired), "%");
      lab.metric(k + "sightings", static_cast<double>(reactions), "count");
      lab.metric(k + "pre-aimed", ratio(static_cast<double>(s_pre), static_cast<double>(reactions)),
                 "share");
      lab.metric(k + "reaction-mean-ms", 1000 * ratio(react, static_cast<double>(reactions)), "ms");
      lab.metric(k + "enemy-in-view",
                 ratio(static_cast<double>(in_view), static_cast<double>(view_n)), "share");
      lab.metric(k + "in-view.seen", ratio(static_cast<double>(seen), static_cast<double>(in_view)),
                 "share");
      lab.metric(k + "trigger.fired",
                 ratio(static_cast<double>(shots), static_cast<double>(checks)), "share");
      int64_t unseen[4] = {}, unseen_calm = 0, unseen_n = 0;
      for (const cn::TeamPlayer& p : r.players) {
        if (p.team != side) continue;
        for (int b = 0; b < 4; b++) unseen[b] += p.unseen_off[b];
        unseen_calm += p.unseen_calm;
      }
      for (int64_t u : unseen) unseen_n += u;
      const char* kBands[4] = {"under-60", "60-90", "90-135", "behind"};
      for (int b = 0; b < 4; b++)
        lab.metric(k + "unseen." + kBands[b],
                   ratio(static_cast<double>(unseen[b]), static_cast<double>(unseen_n)), "share");
      int64_t mv[6] = {}, mo[6] = {}, mn = 0, moff = 0;
      for (const cn::TeamPlayer& p : r.players) {
        if (p.team != side) continue;
        for (int h = 0; h < 6; h++) {
          mv[h] += p.moving_n[h];
          mo[h] += p.moving_off[h];
        }
      }
      for (int h = 0; h < 6; h++) {
        mn += mv[h];
        moff += mo[h];
      }
      const char* kHolders[6] = {"aim", "look", "calm", "walk", "fly", "other"};
      int64_t cro = 0;
      for (const cn::TeamPlayer& p : r.players)
        if (p.team == side) cro += p.calm_route_off;
      lab.metric(k + "moving.calm.route-off45",
                 ratio(static_cast<double>(cro), static_cast<double>(mv[2])), "share");
      lab.metric(k + "moving.off45", ratio(static_cast<double>(moff), static_cast<double>(mn)),
                 "share");
      for (int h = 0; h < 6; h++) {
        lab.metric(k + "moving." + kHolders[h],
                   ratio(static_cast<double>(mv[h]), static_cast<double>(mn)), "share");
        lab.metric(k + "moving." + kHolders[h] + ".off45",
                   ratio(static_cast<double>(mo[h]), static_cast<double>(mv[h])), "share");
      }
      lab.metric(k + "unseen.calm",
                 ratio(static_cast<double>(unseen_calm), static_cast<double>(unseen_n)), "share");
      lab.metric(k + "trigger.view-off",
                 ratio(static_cast<double>(off), static_cast<double>(checks)), "share");
    }
    // Where the speed goes: each pilot mode's share of the commands alive and its mean speed.
    gl::LabTable modes{
        "the pilot's modes (aiming apart): share of the time alive and mean speed (units/s)",
        {"mode", "share", "speed"},
        {}};
    for (int m = 0; m <= sb::kPilotModes; m++) {
      double sum = 0;
      int64_t n = 0;
      for (const cn::TeamPlayer& p : r.players) {
        sum += p.mode_speed[m];
        n += p.mode_n[m];
      }
      if (n == 0) continue;
      modes.rows.push_back(
          {m == sb::kPilotModes ? "aiming" : sb::pilot_mode_name(static_cast<sb::PilotMode>(m)),
           to_fixed(alive > 0 ? static_cast<double>(n) / static_cast<double>(alive) : 0, 2),
           to_fixed(sum / static_cast<double>(n), 0)});
    }
    lab.table(modes);
    lab.metric("team.watch-share",
               alive > 0 ? static_cast<double>(watching) / static_cast<double>(alive) : 0, "share");
    lab.metric("team.pre-aimed-share",
               reacted > 0 ? static_cast<double>(pre) / static_cast<double>(reacted) : 0, "share");
    lab.metric("team.target-kept", static_cast<double>(kept), "count");
    lab.metric("team.sound-swipes", static_cast<double>(swipes), "count");
    // (`itemglance`) the view's swipes at a key item's spot a bot-minute, and the commands a spot
    // was offered on with the calm view in hand (an offer the view never takes: held off by a hop)
    const double bot_min = secs / 60 * static_cast<double>(r.players.size());
    lab.metric("team.item-glances-per-min",
               bot_min > 0 ? static_cast<double>(item_glances) / bot_min : 0, "per-min");
    lab.metric("team.item-offers-per-min",
               bot_min > 0 ? static_cast<double>(item_offers) / bot_min : 0, "per-min");
    // What the match was fought with: each weapon's share of the commands holding one.
    int64_t held[9] = {}, all = 0;
    for (const cn::TeamPlayer& p : r.players)
      for (int w = 1; w <= 8; w++) {
        held[w] += p.weapon_commands[w];
        all += p.weapon_commands[w];
      }
    static const char* kHeld[9] = {"",      "blade",    "scattergun", "double", "spiker",
                                   "heavy", "grenades", "rockets",    "arc"};
    for (int w = 1; w <= 8; w++)
      lab.metric(std::string("team.held.") + kHeld[w],
                 all > 0 ? static_cast<double>(held[w]) / static_cast<double>(all) : 0, "share");
    lab.metric("team.accuracy",
               fired > 0 ? 100.0 * static_cast<double>(hit) / static_cast<double>(fired) : 0, "%");
  }
  lab.metric("team.faults", static_cast<double>(r.faults), "count");
  lab.metric("team.place-names", static_cast<double>(r.locs), "count");
  lab.note("place names: " + std::to_string(r.locs) + " from " + r.locs_from);
  lab.note("the map's team plan (shooterbots/map_plan.hpp):\n" + r.plan);
  lab.note("the map's goals (shooterbots/goals.hpp):\n" + r.goals);
  lab.metric("team.plan-areas", r.plan_areas, "count");
  lab.metric("team.lines-read", static_cast<double>(r.lines_read), "count");
  lab.metric("team.lines-missed", static_cast<double>(r.lines_missed), "count");
  lab.metric("team.nav-nodes", static_cast<double>(r.nav_nodes), "count");
  lab.metric("team.teleport-links", static_cast<double>(r.teleport_links), "count");
  lab.metric("team.movers", static_cast<double>(r.movers), "count");
  lab.metric("team.closed-links", static_cast<double>(r.closed_links), "count");
  lab.metric("team.swim-wet-cells", static_cast<double>(r.swim_wet), "count");
  lab.metric("team.swim-leading-cells", static_cast<double>(r.swim_leading), "count");
  lab.metric("team.dive-pockets", static_cast<double>(r.dives), "count");
  {
    int64_t begun = 0, given_up = 0;
    double wet_s = 0;
    for (const cn::TeamPlayer& p : r.players) {
      begun += p.dives;
      given_up += p.dives_given_up;
      wet_s += p.dive_wet_s;
    }
    lab.metric("team.dives", static_cast<double>(begun), "count");
    lab.metric("team.dives-given-up", static_cast<double>(given_up), "count");
    lab.metric("team.dive-wet-s", wet_s, "s");
  }
  {
    double lag = 0;
    int64_t n = 0;
    for (const cn::TeamPlayer& p : r.players) {
      lag += p.lag_s;
      n += p.lag_n;
    }
    if (n > 0) lab.metric("team.round-trip-ms", 1000 * lag / static_cast<double>(n), "ms");
  }
  lab.metric("team.nav-build-ms", r.nav_build_ms, "ms", gl::Det::measured);
  lab.metric("team.nav-brink-links", static_cast<double>(r.nav_brink_links), "links");
  lab.metric("team.nav-side-brink-links", static_cast<double>(r.nav_side_brink_links), "links");
  lab.metric("team.mvd-bytes", static_cast<double>(r.mvd.size()), "bytes");
  for (int key = 0; key < static_cast<int>(r.item_at.size()); key++) {
    if (key != r.hold_item && key != r.quad_item && lab.arg("items") != "all") continue;
    const sh::Vec3f a = r.item_at[static_cast<size_t>(key)],
                    b = r.item_node_at[static_cast<size_t>(key)];
    float nearest = 1e9f;
    for (const cn::TeamPlayer& pl : r.players)
      for (const sh::Vec3f& q : pl.path) {
        const sh::Vec3f d = q - a;
        nearest = std::min(nearest, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
      }
    lab.note(r.item_name[static_cast<size_t>(key)] + " at " + to_fixed(a.x, 0) + " " +
             to_fixed(a.y, 0) + " " + to_fixed(a.z, 0) + ", its node at " + to_fixed(b.x, 0) + " " +
             to_fixed(b.y, 0) + " " + to_fixed(b.z, 0) + ", the nearest a player came " +
             to_fixed(nearest, 0));
  }
  std::string unrouted;
  for (size_t i = 0; i < r.item_routed.size(); i++)
    if (!r.item_routed[i]) unrouted += (unrouted.empty() ? "" : ", ") + r.item_name[i];
  lab.note("items no route leads to from the map's main part: " +
           (unrouted.empty() ? "none" : unrouted));
  for (const cn::TeamPlayer& pl : r.players) lab.note(pl.name + ": " + pl.last);
  char hex[24];
  std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(r.digest));
  lab.note(std::string("digest ") + hex);
}

}  // namespace shooters_edge::labs::se_team
