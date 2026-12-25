// The shooter's highlight rules (match_highlights.hpp).
//
// ge:summary The highlight rules over a match's kills and their kinds
// ge:keywords highlights rules multi-kill long-shot air-kill annihilation streak telefrag
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooter/match_highlights.hpp"

#include <cmath>
#include <cstdio>

namespace ge::shooter {

namespace {

namespace gr = ge::replay;

bool scored(const MatchKill& k) { return k.killer >= 0 && k.killer != k.victim && !k.mate; }

std::string fmt(const char* f, double a, double b = 0) {
  char buf[96];
  std::snprintf(buf, sizeof buf, f, a, b);
  return buf;
}

}  // namespace

const std::vector<gr::HighlightKind>& match_kinds() {
  // Each kind's last two: its worth to be shown again, and to have the camera on.
  static const std::vector<gr::HighlightKind> kinds{
      {"multi-kill", "multi kill", 0xffc83dffu, 3, 2, 1, 0, 1.5, 1},
      {"long-shot", "long rocket", 0x4fc3f7ffu, 3, 1.5, 1, 0, 1, 0.3},
      {"air-kill", "air kill", 0xb388ffffu, kStoryLeadS, 1.5, 1, 0, 1.4, 0.3},
      {"annihilation", "annihilation", 0xff5252ffu, 4, 1.5, 1, 0, 0.4, 0.4},
      {"telefrag", "telefrag", 0xff9100ffu, 3, 1.5, 1, 0, 0.7, 0.3},
      {"streak", "streak", 0x69f0aeffu, 2, 2, 1, kHotGapS, 1, 2},
  };
  return kinds;
}

std::vector<MatchRule> match_rules(const std::function<std::string(int)>& who) {
  std::vector<MatchRule> rules;
  rules.push_back(
      {"multi-kill", [who](std::span<const MatchKill> ks, std::vector<gr::Highlight>& out) {
         for (size_t i = 0; i < ks.size(); i++) {
           if (!scored(ks[i])) continue;
           std::vector<size_t> in;
           for (size_t k = i; k < ks.size() && ks[k].t - ks[i].t <= kOneShotS; k++)
             if (scored(ks[k]) && ks[k].killer == ks[i].killer) in.push_back(k);
           if (in.size() < 2) continue;
           std::string text = in.size() == 2   ? "double kill: "
                              : in.size() == 3 ? "triple kill: "
                                               : std::to_string(in.size()) + " kills: ";
           for (size_t n = 0; n < in.size(); n++) text += (n ? ", " : "") + who(ks[in[n]].victim);
           out.push_back(gr::highlight_at(ks[in.back()].t, 3.0 * static_cast<double>(in.size() - 1),
                                          ks[i].killer, text));
           i = in.back();
         }
       }});
  rules.push_back(
      {"long-shot", [who](std::span<const MatchKill> ks, std::vector<gr::Highlight>& out) {
         for (const MatchKill& k : ks) {
           if (!scored(k) || k.launch != Launch::rocket) continue;
           const float reach = k.rocket_flight > 0 ? k.rocket_flight : k.distance;
           if (reach < kLongRocket) continue;
           out.push_back(gr::highlight_at(k.t, reach / 500.0, k.killer,
                                          fmt("long rocket, %.0f units: ", reach) + who(k.victim)));
         }
       }});
  rules.push_back(
      {"air-kill", [who](std::span<const MatchKill> ks, std::vector<gr::Highlight>& out) {
         for (const MatchKill& k : ks) {
           if (!scored(k) || !k.airborne || k.telefrag) continue;
           // A slug finishes only a player another shot threw up: a duel's every jump is no moment.
           if (k.launch == Launch::none || (k.launch == Launch::slug && !k.launched)) continue;
           const double up = k.launched_at >= 0 ? k.t - k.launched_at : 0;
           std::string text = std::string(k.gib ? "air gib: " : "air kill: ") + who(k.victim);
           if (k.launched) text += fmt(", thrown up %.1f s before", up);
           gr::Highlight h = gr::highlight_at(k.t, (k.gib ? 3.0 : 2.0) + (k.launched ? 1.0 : 0.0),
                                              k.killer, text);
           // The story: the shot that threw him up, else the ground he left.
           h.beats = {k.t};
           if (k.launched) {
             h.since_s = k.launch_fired;
             h.beats.insert(h.beats.begin(), k.launched_at);
           } else if (k.took_off >= 0) {
             h.since_s = k.took_off;
           }
           out.push_back(std::move(h));
         }
       }});
  rules.push_back(
      {"annihilation", [who](std::span<const MatchKill> ks, std::vector<gr::Highlight>& out) {
         for (const MatchKill& k : ks) {
           if (!scored(k) || k.stack < kBigStack || k.stack_s > kQuickS) continue;
           const double quick = 1 + (kQuickS - k.stack_s) / kQuickS;  // 1..2, quicker more
           const std::string how = k.stack_s < 0.05
                                       ? fmt(" annihilated: %.0f health and armour at once",
                                             static_cast<double>(k.stack))
                                       : fmt(" annihilated: %.0f health and armour in %.1f s",
                                             static_cast<double>(k.stack), k.stack_s);
           out.push_back(
               gr::highlight_at(k.t, k.stack / 100.0 * quick, k.killer, who(k.victim) + how));
         }
       }});
  rules.push_back(
      {"telefrag", [who](std::span<const MatchKill> ks, std::vector<gr::Highlight>& out) {
         for (const MatchKill& k : ks)
           if (scored(k) && k.telefrag)
             out.push_back(gr::highlight_at(k.t, 3, k.killer, "telefrag: " + who(k.victim)));
       }});
  rules.push_back({"streak", [who](std::span<const MatchKill> ks, std::vector<gr::Highlight>& out) {
                     std::vector<bool> used(ks.size(), false);
                     for (size_t i = 0; i < ks.size(); i++) {
                       if (!scored(ks[i]) || used[i]) continue;
                       // On while the next one comes soon enough, and until his own death.
                       const int hot = ks[i].killer;
                       gr::Highlight h = gr::highlight_at(ks[i].t, 0, hot, "");
                       h.since_s = ks[i].t;
                       for (size_t k = i; k < ks.size() && ks[k].t - h.at_s <= kHotGapS; k++) {
                         if (ks[k].victim == hot) break;
                         if (!scored(ks[k]) || ks[k].killer != hot) continue;
                         used[k] = true;
                         h.at_s = ks[k].t;
                         h.beats.push_back(ks[k].t);
                       }
                       const auto n = static_cast<double>(h.beats.size());
                       if (n < kHotKills) continue;
                       h.weight = 1.5 * (n - 2);
                       h.text = fmt("%.0f kills in %.0f s", n, std::round(h.at_s - h.since_s));
                       out.push_back(std::move(h));
                     }
                   }});
  return rules;
}

void keep_big_replays(std::vector<gr::Highlight>& list) {
  for (gr::Highlight& h : list)
    if (h.replay_worth < kReplayLeast) h.replay_worth = 0;
}

}  // namespace ge::shooter
