// The ruleset on a server joined (remote_rulesets.hpp).
//
// ge:summary The ruleset on a server joined: the book, the lock, f_ruleset answers said in chat
// ge:keywords ruleset f_ruleset fair-play playing standby status
// ge:skill classic net console
// ge:test tests/shooters_edge_remote_rulesets_test.cpp
#include "shooters_edge/net/remote_rulesets.hpp"

#include <cstdlib>
#include <memory>
#include <string>

#include "console/ruleset.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::console;

bool on(gc::Console& con, const char* name) {
  const gc::Cvar* v = con.cvars().find(name);
  return v != nullptr && v->on();
}

bool watching(const Remote& r) { return r.joined != nullptr && r.joined->remote_spectator(r); }

// The rulesets of the window's game (the home game's when it names none), every game's common ones
// where it has none of its own; none without a game.
std::span<const gc::Ruleset> rulesets_book(const Remote& r) {
  const NetModule* module = window_module(r);
  if (module == nullptr) module = home_net_module();
  if (module == nullptr) return {};
  const auto own =
      module->rulesets != nullptr ? module->rulesets() : std::span<const gc::Ruleset>();
  return own.empty() ? ge::classic::competition_rulesets() : own;
}

}  // namespace

bool remote_watching(const Remote& r) { return watching(r); }

bool remote_only_watching(const Remote& r) {
  return r.active ? r.watch != nullptr : r.recording_shown;
}

bool remote_playing(const Remote& r) {
  if (!r.active || watching(r)) return false;
  for (const auto& [key, value] : r.demo.state.serverinfo)
    if (gc::lower(key) == "status") return gc::lower(value) != "standby";
  return true;
}

bool remote_team_overlay_allowed(const Remote& r) {
  const gc::Ruleset* now = r.rulesets != nullptr ? r.rulesets->current() : nullptr;
  return now == nullptr || now->name == "default" || !remote_playing(r);
}

void add_remote_rulesets(gc::Console& con, Remote& r) {
  r.rulesets = std::make_unique<gc::Rulesets>(con, [&r] { return remote_playing(r); });
  r.rulesets->set_book(rulesets_book(r));
  con.add_command(
      "f_ruleset",
      "f_ruleset [check]: Says what the players' rulesets are, or asks everyone again now.",
      [&r](gc::Console& c, const gc::Args& a) {
        if (a.size() >= 2 && gc::lower(a[1]) == "check") {
          if (!r.active) {
            c.print("You are not connected to a server.");
            return;
          }
          remote_command(r, "say f_ruleset");
          return;
        }
        c.print(ge::classic::fair_help());
      });
  con.set_command_related("f_ruleset", "ruleset rulesets");
}

void remote_rulesets_frame(Remote& r, gc::Console& con) {
  if (!r.rulesets) return;
  auto want = rulesets_book(r);
  if (remote_only_watching(r)) want = ge::classic::watching_rulesets(want);
  if (r.rulesets->book().data() != want.data()) r.rulesets->set_book(want);
  r.rulesets->set_connected(r.active);
  r.rulesets->update();
  ge::classic::FairFacts& f = r.fair_facts;
  f.server = r.server_name;
  f.version = kProgramVersion;
  f.ruleset = std::string(r.rulesets->current() ? r.rulesets->current()->name : "default");
  f.modified = on(con, "r_enhance") || on(con, "cr_enabled");
  f.scripts = on(con, "allow_scripts");
  f.forced_skins = on(con, "enemyforceskins");
  f.side_step = on(con, "cl_idrive");
  // The beam's smoothing is said to everyone when a player changes it in a match, as the leagues
  // expect: the others know how the player sees the lightning.
  if (const gc::Cvar* shaft = con.cvars().find("cl_fakeshaft"); shaft != nullptr) {
    if (shaft->value != r.fakeshaft_seen && !r.fakeshaft_seen.empty() && remote_playing(r))
      con.append("say \"" + ge::classic::fakeshaft_words(std::atof(shaft->value.c_str())) + "\"");
    r.fakeshaft_seen = shaft->value;
  }
}

void remote_fair_step(Remote& r, const std::vector<client::DemoPrint>& prints, double now_s) {
  if (!r.active || watching(r)) return;
  for (const client::DemoPrint& p : prints) {
    if (p.level != 3 || !ge::classic::fair_query(p.text, "f_ruleset")) continue;
    if (!r.fair.may_answer(now_s)) return;
    remote_command(r, "say \"" + ge::classic::ruleset_reply(r.fair_facts) + "\"");
    return;
  }
}

}  // namespace shooters_edge::net
