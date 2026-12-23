// THE CO-OP COMPANION (bot/brain/companion.hpp, coop_run.hpp; genres/shooter/
// idle.hpp): our campaign in coop on the coop hall, a scripted leader walking his tour and an
// expert companion beside him. The companion keeps to him (near him most of the run, never left
// far behind), presses the button that opens the shut door he waits by (he never presses it), kills
// the monsters that come for him once he walks into their room and none before they wake, and
// while he stands still with nothing about it fidgets (several kinds of idle act) and stops when he
// moves on. With an exit in the hall it shows it (stands beside it and jumps) and never takes it.
// Co-op spares one player another's blows under teamplay, never his own. The run replays
// to the bit and matches its golden (tests/golden/shooters_edge_companion.txt, GE_GOLDEN_WRITE=1
// rewrites it; the PR says why).
//
// ge:summary Tests: the co-op companion follows, presses the button, defends, idles; replays
// ge:keywords test companion co-op coop follow defend button idle bored replay teamplay golden
// ge:skill shooter bots testing
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "bot/brain/idle.hpp"
#include "bot/q1/runs/q1_coop_episode.hpp"
#include "bot/q1/runs/q1_coop_run.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge_campaign_fixture.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace fb = shooters_edge::bots;

namespace {

constexpr const char* kGolden = "tests/golden/shooters_edge_companion.txt";
constexpr const char* kEpisodeGolden = "tests/golden/shooters_edge_coop_episode.txt";

bool env_set(const char* name) {
  const char* v = std::getenv(name);
  return v != nullptr && v[0] != '\0' && v[0] != '0';
}

fb::CoopOptions options(uint32_t seed) {
  fb::CoopOptions o;
  o.root = GE_SOURCE_DIR;
  o.seed = seed;
  o.seconds = 60;
  return o;
}

fb::EpisodeOptions episode_options() {
  fb::EpisodeOptions o;
  o.root = GE_SOURCE_DIR;
  o.load = &fb::coop_hall_exit_map;
  o.first = "hall";
  o.maps = 2;
  o.map_seconds = 90;
  return o;
}

const fb::EpisodeReport& episode_once() {
  static const fb::EpisodeReport r = fb::run_coop_episode(episode_options());
  return r;
}

const fb::CoopReport& run_once() {
  static const fb::CoopReport r = fb::run_coop(options(1));
  return r;
}

int64_t in_mode(const fb::CoopMate& m, fb::EscortMode mode) {
  return m.escort.commands[static_cast<int>(mode)];
}

// The first time from `from` the leader's leg is `leg`, s (-1: never).
double leg_starts(const fb::CoopReport& r, int leg) {
  for (size_t i = 0; i < r.leg.size(); i++)
    if (r.leg[i] == leg) return r.t[i];
  return -1;
}

}  // namespace

TEST(the_run_plays_with_no_fault) {
  const fb::CoopReport& r = run_once();
  CHECK_MSG(r.ok, r.error);
  CHECK(r.faults == 0);
  CHECK(r.mates.size() == 1);
  CHECK(r.monsters_total == 3);
}

TEST(the_companion_keeps_to_the_leader) {
  const fb::CoopReport& r = run_once();
  if (!r.ok) return;
  const fb::CoopMate& m = r.mates[0];
  int near = 0;
  float farthest = 0;
  for (float d : m.dist) {
    near += d < fb::kEscortFar ? 1 : 0;
    farthest = d > farthest ? d : farthest;
  }
  const double share = static_cast<double>(near) / static_cast<double>(m.dist.size());
  std::printf("near share %.3f, farthest %.0f\n", share, farthest);
  CHECK_MSG(share > 0.8, "the companion was near the leader less than four fifths of the run");
  CHECK_MSG(farthest < fb::kEscortCatchUp, "the companion fell further behind than its catch-up");
  CHECK(m.deaths == 0);
}

// The hall with its exit in the east room's corner: the leader stands among the monsters within
// sight of it. The companion stands beside it and jumps to show it, and never takes it (the map
// would change: only the leader may leave).
TEST(the_companion_shows_the_exit_and_leaves_it_to_the_leader) {
  fb::CoopOptions o = options(1);
  o.exit = true;
  const fb::CoopReport r = fb::run_coop(o);
  CHECK_MSG(r.ok, r.error);
  if (!r.ok) return;
  const fb::CoopMate& m = r.mates[0];
  std::printf("signal %lld commands, %lld jumps, turned back %lld, exited %d\n",
              static_cast<long long>(in_mode(m, fb::EscortMode::signal)),
              static_cast<long long>(m.escort.signal_jumps),
              static_cast<long long>(m.escort.exit_turned), r.exited ? 1 : 0);
  CHECK_MSG(!r.exited, "the companion took the exit: the leader's to take");
  CHECK_MSG(in_mode(m, fb::EscortMode::signal) > 0, "the companion never showed the exit");
  CHECK_MSG(m.escort.signal_jumps >= 3, "the companion showed the exit without jumping by it");
}

TEST(the_companion_presses_the_button_the_leader_waits_by) {
  const fb::CoopReport& r = run_once();
  if (!r.ok) return;
  const double waits = leg_starts(r, 2);  // "waits by the door"
  std::printf("waits by the door at %.2f s, button %.2f s, door %.2f s\n", waits,
              r.button_pressed_at, r.door_open_at);
  CHECK_MSG(r.button_pressed_at > 0, "nobody pressed the button");
  CHECK_MSG(r.button_pressed_at >= waits, "the button went before the leader stopped by it");
  CHECK_MSG(r.button_pressed_at < waits + 5, "the leader waited 5 s and more on the button");
  CHECK(r.door_open_at >= r.button_pressed_at);
  CHECK(r.mates[0].escort.buttons == 1);
}

TEST(the_companion_kills_what_comes_for_the_leader_and_nothing_before) {
  const fb::CoopReport& r = run_once();
  if (!r.ok) return;
  const fb::CoopMate& m = r.mates[0];
  CHECK_MSG(static_cast<int>(r.kills.size()) == r.monsters_total, "a monster outlived the run");
  CHECK_MSG(m.kills == r.monsters_total, "a monster fell outside the companion's sight");
  for (const fb::CoopKill& k : r.kills) {
    std::printf("killed %d at %.2f s\n", k.ent, k.t);
    CHECK_MSG(k.t > r.door_open_at, "a monster fell before the door to its room opened");
  }
  CHECK(in_mode(m, fb::EscortMode::defend) > 0);
  CHECK(r.leader_deaths == 0);
}

TEST(the_companion_idles_like_a_person_while_he_waits) {
  const fb::CoopReport& r = run_once();
  if (!r.ok) return;
  const fb::CoopMate& m = r.mates[0];
  int kinds = 0;
  for (int k = 1; k < sb::kIdleActs; k++) {
    std::printf("  %s %lld\n", sb::idle_act_name(static_cast<sb::IdleAct>(k)),
                static_cast<long long>(m.idle.acts[k]));
    kinds += m.idle.acts[k] > 0 ? 1 : 0;
  }
  CHECK_MSG(kinds >= 3, "fewer than three kinds of idle act");
  CHECK(m.escort.idle_breaks >= 1);
  // Bored only while he stands: never a second after his tour has him walking on.
  size_t walking_since = 0;
  for (size_t i = 0; i < r.t.size(); i++) {
    const bool walking = fb::kCoopTour[r.leg[i]].walk;
    if (!walking) walking_since = i + 1;
    if (walking && i >= walking_since + 72 &&
        m.mode[i] == static_cast<uint8_t>(fb::EscortMode::bored)) {
      CHECK_MSG(false, "still bored a second after the leader walked on, at " +
                           std::to_string(r.t[i]) + " s");
      break;
    }
  }
}

TEST(coop_under_teamplay_spares_the_other_player_but_not_oneself) {
  campfix::Game g(R"({
"classname" "info_player_coop"
"origin" "-416 96 24"
}
)",
                  {"deathmatch 0", "coop 1", "teamplay 1"});
  shooters_edge::server::campaign_join(g.c, 1, "mate");
  const float before = g.field(2, g.f().health);
  CHECK(g.hit(2, 1, 30));
  CHECK_MSG(g.field(2, g.f().health) == before, "a coop player's blow harmed the other");
  const float own = g.field(1, g.f().health);
  CHECK(g.hit(1, 1, 30));
  CHECK_MSG(g.field(1, g.f().health) < own, "a coop player's own blow spared him");
}

TEST(coop_with_friendly_fire_lets_players_harm_each_other) {
  campfix::Game g(R"({
"classname" "info_player_coop"
"origin" "-416 96 24"
}
)",
                  {"deathmatch 0", "coop 1", "sv_friendlyfire 1"});
  shooters_edge::server::campaign_join(g.c, 1, "mate");
  const float before = g.field(2, g.f().health);
  CHECK(g.hit(2, 1, 30));
  CHECK(g.field(2, g.f().health) < before);
}

TEST(a_coop_run_replays_to_the_bit_and_matches_its_golden) {
  const fb::CoopReport& a = run_once();
  const fb::CoopReport b = fb::run_coop(options(1));
  CHECK_MSG(a.ok && b.ok, a.error + b.error);
  CHECK_MSG(a.final_digest == b.final_digest, "two coop runs on one seed differ");
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# games/bot/q1/runs/q1_coop_run.hpp: the leader's tour of the coop hall with "
           "an "
           "expert companion, seed 1, 60 s: the last frame's digest "
           "(tests/shooters_edge_companion_test.cpp)\n";
    char line[32];
    std::snprintf(line, sizeof line, "%016llx\n", static_cast<unsigned long long>(a.final_digest));
    out << line;
    std::printf("wrote %s\n", kGolden);
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == 1 && rows[0].size() == 1,
            std::string(kGolden) + " is missing or malformed: write it with GE_GOLDEN_WRITE=1");
  if (rows.size() == 1 && rows[0].size() == 1)
    CHECK_MSG(rows[0][0] == a.final_digest,
              "the coop run moved off its golden bits: if the companion, the fighter, the bot, the "
              "campaign mod or the move changed on purpose, rewrite with GE_GOLDEN_WRITE=1 and say "
              "why in the PR");
}

TEST(a_leader_finds_the_way_out_and_the_party_follows_him_through_two_maps) {
  const fb::EpisodeReport& r = episode_once();
  CHECK_MSG(r.ok, r.error);
  if (!r.ok) return;
  CHECK(r.faults == 0);
  CHECK_MSG(r.maps.size() == 2, "the episode did not reach its second map");
  for (const fb::EpisodeMap& m : r.maps) {
    std::printf(
        "%s: out %d in %.1f s (%s), monsters %d: leader %d mates %d unseen %d, near %.3f, "
        "farthest %.0f, mate buttons %lld, plans exit %lld button %lld explore %lld\n",
        m.name.c_str(), m.finished ? 1 : 0, m.seconds, m.end.c_str(), m.monsters,
        m.killed_by_leader, m.killed_by_mates, m.killed_unseen, m.near_share, m.farthest,
        static_cast<long long>(m.mate_buttons),
        static_cast<long long>(m.way.by_kind[static_cast<int>(fb::WayKind::exit)]),
        static_cast<long long>(m.way.by_kind[static_cast<int>(fb::WayKind::button)]),
        static_cast<long long>(m.way.by_kind[static_cast<int>(fb::WayKind::explore)]));
    CHECK_MSG(m.finished, m.name + ": the leader did not get out: " + m.end);
    CHECK_MSG(m.way.by_kind[static_cast<int>(fb::WayKind::button)] > 0,
              "the exit was behind a shut door, yet the plan never went for the button");
    CHECK(m.mate_deaths == 0);
  }
}

// One map of the hall is a dozen seconds, and his share of it near the leader anything from 0.31 to
// 0.87 by how the fights fall (two builds, 24 maps each: means 0.59 and 0.61, eight of them as low
// as 0.55): the mean of eight is held over half.
TEST(a_companion_keeps_near_his_leader_most_of_the_way) {
  double sum = 0;
  int maps = 0;
  for (const uint32_t seed : {1u, 2u, 3u, 4u}) {
    fb::EpisodeOptions o = episode_options();
    o.seed = seed;
    const fb::EpisodeReport r = seed == 1 ? episode_once() : fb::run_coop_episode(o);
    CHECK_MSG(r.ok, r.error);
    for (const fb::EpisodeMap& m : r.maps) sum += m.near_share, maps++;
  }
  CHECK(maps == 8);
  std::printf("near his leader %.3f of %d maps\n", sum / maps, maps);
  CHECK_MSG(sum / maps > 0.5, "the companion kept near his leader less than half of the way");
}

TEST(a_coop_episode_replays_to_the_bit_and_matches_its_golden) {
  const fb::EpisodeReport& a = episode_once();
  const fb::EpisodeReport b = fb::run_coop_episode(episode_options());
  CHECK_MSG(a.ok && b.ok, a.error + b.error);
  CHECK_MSG(a.digest == b.digest, "two coop episodes on one seed differ");
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kEpisodeGolden));
    out << "# games/bot/q1/runs/q1_coop_episode.hpp: the coop hall with an exit, twice, "
           "a "
           "leader "
           "and an expert companion, seed 1: the run's digest "
           "(tests/shooters_edge_companion_test.cpp)\n";
    char line[32];
    std::snprintf(line, sizeof line, "%016llx\n", static_cast<unsigned long long>(a.digest));
    out << line;
    std::printf("wrote %s\n", kEpisodeGolden);
    return;
  }
  const auto rows = ge::test::golden_rows(kEpisodeGolden);
  CHECK_MSG(
      rows.size() == 1 && rows[0].size() == 1,
      std::string(kEpisodeGolden) + " is missing or malformed: write it with GE_GOLDEN_WRITE=1");
  if (rows.size() == 1 && rows[0].size() == 1)
    CHECK_MSG(rows[0][0] == a.digest,
              "the coop episode moved off its golden bits: if the way through, the companion, the "
              "fighter or the campaign mod changed on purpose, rewrite with GE_GOLDEN_WRITE=1 and "
              "say why in the PR");
}

TEST(a_party_of_bots_splits_the_hall_and_clears_it_at_100_percent) {
  // Two and three bots in co-op, each running the way through (party.hpp): the work split among
  // them, what one saw told to the others, every monster down before anyone takes the exit.
  for (int size : {2, 3}) {
    fb::EpisodeOptions o = episode_options();
    o.skills.clear();
    o.partners.assign(static_cast<size_t>(size) - 1, sb::AimSkill::expert);
    o.complete = true;
    o.god = true;
    o.maps = 2;
    const fb::EpisodeReport r = fb::run_coop_episode(o);
    CHECK_MSG(r.ok, r.error);
    if (!r.ok) return;
    CHECK(r.faults == 0);
    CHECK(r.maps.size() == 1);
    for (const fb::EpisodeMap& m : r.maps) {
      std::printf(
          "party of %d, %s: out %d at %.1f s, kills %d/%d (leader %d, partners %d), "
          "shares %lld, seen told %lld, left to a mate %lld\n",
          size, m.name.c_str(), m.finished ? 1 : 0, m.exit_s, m.killed_monsters, m.total_monsters,
          m.killed_by_leader, m.killed_by_partners, static_cast<long long>(m.party.shares),
          static_cast<long long>(m.party.seen_told), static_cast<long long>(m.left_to_mates));
      CHECK_MSG(m.finished, m.name + ": the party did not get out: " + m.end);
      CHECK_MSG(m.monsters == static_cast<int>(m.kills.size()),
                "a monster was left alive at the exit of a 100% run");
      CHECK(m.party.shares > 0 && m.party.seen_told > 0);
      CHECK(m.mates.size() == static_cast<size_t>(size) - 1);
    }
  }
}

TEST(a_bot_alone_clears_the_hall_at_100_percent_and_then_leaves) {
  fb::EpisodeOptions o = episode_options();
  o.skills.clear();
  o.single = true;
  o.complete = true;
  o.god = true;
  o.maps = 2;
  const fb::EpisodeReport r = fb::run_coop_episode(o);
  CHECK_MSG(r.ok, r.error);
  if (!r.ok) return;
  CHECK(r.faults == 0);
  CHECK_MSG(r.maps.size() == 1, "an exit back to a map already played ends the run");
  for (const fb::EpisodeMap& m : r.maps) {
    std::printf("%s: out %d at %.1f s (%s), kills %d/%d, secrets %d/%d, given up %lld\n",
                m.name.c_str(), m.finished ? 1 : 0, m.exit_s, m.end.c_str(), m.killed_monsters,
                m.total_monsters, m.found_secrets, m.total_secrets,
                static_cast<long long>(m.way.given_up));
    CHECK_MSG(m.finished, m.name + ": he did not get out: " + m.end);
    CHECK_MSG(m.exit_s > 0, "the intermission never began");
    CHECK_MSG(m.monsters == static_cast<int>(m.kills.size()),
              "a monster was left alive at the exit of a 100% run");
    CHECK(m.leader_deaths == 0);
  }
}
