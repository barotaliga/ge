// The hub's Rivals page and its JSON (rivals_page.hpp).
//
// ge:summary The hub's Rivals page defined: the pairs by damage, every player's given and taken
// ge:keywords hub rivals-page damage-pairs rivals_answer
// ge:skill net
// ge:test tests/hub_stats_page_test.cpp
#include "hub/rivals_page.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "account/matches.hpp"
#include "account/store.hpp"
#include "core/json_write.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/stats_page.hpp"

namespace ge::hub {

namespace ga = ge::account;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;

namespace {

constexpr int64_t kDay_s = 86400;

// A player's name, whether it is an account's, and as the page shows it (an account links).
struct Named {
  std::string text, html;
  bool account = false;
};

Named named(const ga::Service& svc, const ga::RivalKey& k) {
  if (k.account == 0) return {k.name, html_escape(k.name), false};
  const ga::Account* a = ga::find(svc.store, k.account);
  if (!a || a->removed_s != 0) return {"", "<i>a removed account</i>", true};
  return {a->name, "<a href=\"/player/" + url_text(a->name) + "\">" + html_escape(a->name) + "</a>",
          true};
}

// One pair: the damage each way, the bigger first.
struct Pair {
  ga::RivalKey a, b;
  int64_t a_to_b = 0, b_to_a = 0;
};

struct View {
  ga::TotalsFilter filter;
  long long days = 0;
  std::vector<Pair> pairs;                                         // most damage traded first
  std::vector<std::pair<ga::RivalKey, ga::PlayerDamage>> players;  // most damage given first
};

View view_of(const ga::Service& svc, std::string_view target, int64_t unix_s) {
  View v;
  v.filter = stats_filter(target);
  v.days = std::clamp(std::atoll(query_param(target, "days").c_str()), 0LL, 3650LL);
  const ga::DamagePairs sums =
      ga::pairs_sum(svc.matches, v.filter, v.days > 0 ? unix_s - v.days * kDay_s : 0);
  for (const auto& [who, n] : sums) {
    if (who.second < who.first && sums.count({who.second, who.first}) != 0) continue;  // met
    Pair p{who.first, who.second, n, 0};
    if (auto back = sums.find({who.second, who.first}); back != sums.end()) p.b_to_a = back->second;
    if (p.b_to_a > p.a_to_b) {
      std::swap(p.a, p.b);
      std::swap(p.a_to_b, p.b_to_a);
    }
    v.pairs.push_back(p);
  }
  std::stable_sort(v.pairs.begin(), v.pairs.end(), [](const Pair& x, const Pair& y) {
    return x.a_to_b + x.b_to_a > y.a_to_b + y.b_to_a;
  });
  if (v.pairs.size() > static_cast<size_t>(kRivalPairsShown)) v.pairs.resize(kRivalPairsShown);
  const std::map<ga::RivalKey, ga::PlayerDamage> each = ga::damage_by_player(sums);
  v.players.assign(each.begin(), each.end());
  std::stable_sort(v.players.begin(), v.players.end(),
                   [](const auto& x, const auto& y) { return x.second.given > y.second.given; });
  if (v.players.size() > static_cast<size_t>(kRivalPlayersShown))
    v.players.resize(kRivalPlayersShown);
  return v;
}

std::string html_of(const HubSpec& spec, const ga::Service& svc, const View& v) {
  std::string extra = "<select name=\"days\">";
  for (long long d : {0LL, 1LL, 7LL, 30LL})
    extra += "<option value=\"" + std::string(d ? std::to_string(d) : "") + "\"" +
             (d == v.days ? " selected" : "") + ">" +
             (d == 0 ? std::string("all time") : "the last " + std::to_string(d) + " d") +
             "</option>";
  extra += "</select>";
  std::string m =
      "<h2>Rivals: who damaged whom</h2><p class=\"sum\">Every player of every match "
      "counted, logged in or not, bots too: a logged-in player by account, a guest or "
      "a bot by name. Every game together unless one is chosen.</p>";
  m += stats_filter_form("/rivals", v.filter, svc.matches, extra);
  if (v.pairs.empty()) {
    m += "<p class=\"none\">No damage counted under this filter yet.</p>";
    return stats_page_html(spec, "Rivals", "Rivals", m);
  }
  m += "<h3>The fiercest pairs</h3><table class=\"num rank\"><tr><th>#</th><th>player</th>"
       "<th>damage to them</th><th>rival</th><th>damage back</th><th>in all</th></tr>";
  for (size_t i = 0; i < v.pairs.size(); i++) {
    const Pair& p = v.pairs[i];
    m += "<tr><td>" + std::to_string(i + 1) + "</td><td>" + named(svc, p.a).html + "</td><td>" +
         std::to_string(p.a_to_b) + "</td><td>" + named(svc, p.b).html + "</td><td>" +
         std::to_string(p.b_to_a) + "</td><td>" + std::to_string(p.a_to_b + p.b_to_a) +
         "</td></tr>";
  }
  m += "</table><h3>Every player</h3><table class=\"num rank\"><tr><th>player</th>"
       "<th>damage given</th><th>damage taken</th><th>damaged most</th><th>damaged by most</th>"
       "</tr>";
  for (const auto& [who, d] : v.players)
    m +=
        "<tr><td>" + named(svc, who).html + "</td><td>" + std::to_string(d.given) + "</td><td>" +
        std::to_string(d.taken) + "</td><td>" +
        (d.most_n > 0 ? named(svc, d.most).html + " <small>" + std::to_string(d.most_n) + "</small>"
                      : std::string("-")) +
        "</td><td>" +
        (d.most_by_n > 0
             ? named(svc, d.most_by).html + " <small>" + std::to_string(d.most_by_n) + "</small>"
             : std::string("-")) +
        "</td></tr>";
  m += "</table>";
  if (v.days > 0)
    m += "<p class=\"sum\">Over the last " + std::to_string(v.days) +
         " days of the matches this hub still holds.</p>";
  return stats_page_html(spec, "Rivals", "Rivals", m);
}

std::string json_of(const ga::Service& svc, const View& v) {
  const auto who = [&](const ga::RivalKey& k) {
    const Named n = named(svc, k);
    return json_obj({{"name", json_str(n.text)}, {"account", json_bool(n.account)}});
  };
  std::vector<std::string> pairs, players;
  for (const Pair& p : v.pairs)
    pairs.push_back(json_obj({{"a", who(p.a)},
                              {"b", who(p.b)},
                              {"a_to_b", json_num(p.a_to_b)},
                              {"b_to_a", json_num(p.b_to_a)}}));
  for (const auto& [k, d] : v.players)
    players.push_back(
        json_obj({{"player", who(k)},
                  {"given", json_num(d.given)},
                  {"taken", json_num(d.taken)},
                  {"most_damaged", d.most_n > 0 ? who(d.most) : std::string("null")},
                  {"most_damaged_n", json_num(d.most_n)},
                  {"most_damaged_by", d.most_by_n > 0 ? who(d.most_by) : std::string("null")},
                  {"most_damaged_by_n", json_num(d.most_by_n)}}));
  return json_obj(
      {{"days", json_num(v.days)}, {"pairs", json_arr(pairs)}, {"players", json_arr(players)}});
}

}  // namespace

Answer rivals_answer(const HubSpec& spec, const account::Service& svc, std::string_view target,
                     int64_t unix_s, bool api) {
  const View v = view_of(svc, target, unix_s);
  if (!api) return html(200, html_of(spec, svc, v), 30);
  Answer a;
  a.max_age_s = 30;
  a.body = json_of(svc, v);
  return a;
}

}  // namespace ge::hub
