// A server the player chose, joined: `servers join <address>` asks it once more, says what stands
// in the way (no answer, a password, no free slot, files or a game the player lacks, a game window
// already open) with the way round it, and only then starts the window on it. `join` starts the
// window without asking (launch.cpp).
//
// ge:summary Joins a chosen server after asking it: password, slots, map and game checked first
// ge:keywords gamecli servers-join join-checks full-server wait-for-slot when-free spectate
// ge:keywords password map-missing already-running
// ge:skill agent-interface net
// ge:test tests/gamecli_servers_test.cpp
#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cli/game/commands.hpp"
#include "cli/game/server_finder.hpp"
#include "core/json_write.hpp"

namespace ge::gamecli {

namespace {

// The entry of the address asked, answered; -1 while there is none.
int answered(const GameSearch& s) {
  const auto& all = s.page->list().entries;
  for (size_t i = 0; i < all.size(); i++)
    if (all[i].answered) return static_cast<int>(i);
  return -1;
}

int start(Ctx& ctx, GameSearch& s, const std::string& address, const std::string& note) {
  const Spec& spec = ctx.spec;
  const bool watch = ctx.has("spectate");
  if (!s.unplayable.empty())
    return refuse(ctx, 1, s.title + " can't be started: " + s.unplayable,
                  "add the game's files (" + std::string(spec.cli) +
                      " help lists what finds them), or choose a server of a game that is here");
  if (spec.window[0] == '\0' || (watch ? spec.spectate_words : spec.join_words) == nullptr)
    return refuse(ctx, 1,
                  s.title + (watch ? " can't watch a server" : " has no window to join with"),
                  std::string(spec.cli) + " help");
  if (game_runs(s.ctx) && !ctx.has("anyway") && !ctx.has("dry-run"))
    return refuse(ctx, 1, std::string(spec.title) + " is already open",
                  "type " + std::string(watch ? "observe " : "connect ") + address +
                      " in its console, or quit it and run this again (--anyway opens a second)");
  std::vector<std::string> argv = {window_path(s.ctx)};
  (watch ? spec.spectate_words : spec.join_words)(s.ctx, address, argv);
  s.ctx.out.clear();
  s.ctx.command = ctx.command;
  const int exit =
      start_window(s.ctx, argv, "join", (watch ? "watching " : "on ") + address + note, address);
  ctx.out += s.ctx.out;
  return exit;
}

// Waits with the page's own patience for a place; true when there is one.
bool place_came(GameSearch& s, int entry, double minutes) {
  using Clock = std::chrono::steady_clock;
  s.page->wait_for(entry);
  const Clock::time_point start = Clock::now();
  for (Clock::time_point last = start; s.page->waiting();) {
    const Clock::time_point now = Clock::now();
    if (std::chrono::duration<double>(now - start).count() > minutes * 60) break;
    s.page->frame(std::chrono::duration<double>(now - last).count());
    last = now;
    if (s.page->take_opened()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  return false;
}

}  // namespace

int cmd_servers_join(Ctx& ctx) {
  const std::string cli = ctx.spec.cli;
  if (ctx.words.size() != 1)
    return refuse(ctx, 2, "servers join takes one address, host[:port]",
                  cli + " servers find, then its `join` line");
  const std::string address = ctx.words[0];
  SearchAsk ask;
  ask.every = true;
  ask.only_these = true;
  ask.servers = {address};
  int exit = 0;
  std::vector<GameSearch> all = open_searches(ctx, ask, exit);
  if (all.empty()) return exit;
  const bool anyway = ctx.has("anyway");
  // A listed match answers nobody before its rendezvous has brought the two together.
  if (ctx.has("reach")) {
    if (asks(all[0].ctx).query.listing == 0)
      return refuse(ctx, 2, all[0].title + " lists no games at a rendezvous",
                    cli + " servers join " + address);
    return start(ctx, all[0], address, "");
  }
  if (!all[0].unresolved.empty())
    return refuse(ctx, 1, address + " has no address", "check how it is written");

  GameSearch* here = nullptr;
  int entry = -1;
  const double patience = seconds_flag(ctx, "wait", 3);
  const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(patience);
  while (here == nullptr) {
    const bool settled = run_searches(all, 0.05);
    for (GameSearch& s : all)
      if (const int at = answered(s); at >= 0 && here == nullptr) here = &s, entry = at;
    if (settled || std::chrono::steady_clock::now() >= until) break;
  }
  if (here == nullptr) {
    if (!anyway)
      return refuse(ctx, 1, address + " did not answer",
                    "choose another (" + cli +
                        " servers find), or --anyway starts the game on it "
                        "all the same");
    return start(ctx, all[0], address, "");
  }

  GameSearch& s = *here;
  const net::ServerInfo info = s.page->list().entries[static_cast<size_t>(entry)].info;
  const serverlist::ServerFacts f = s.page->facts(entry);
  const std::string again = cli + " " + join_command(s, entry);
  const std::string name = plain_word(*s.page, info.name);
  const std::string called = name.empty() ? address : name;
  const bool watch = ctx.has("spectate");
  if (!anyway) {
    const console::Cvar* kept = s.player.console->cvars().find("password");
    const bool has_password =
        ctx.has("password") || (kept != nullptr && !kept->value.empty() && kept->value != "none");
    if (f.locked && !has_password && !watch)
      return refuse(ctx, 1, called + " takes a password",
                    "ask the player for it, then " + again + " --password=<it>");
    std::string needs;
    for (const std::string& n : f.needs)
      if (!(f.locked && n == "PASSWORD")) needs += (needs.empty() ? "" : ", ") + n;
    if (!needs.empty())
      return refuse(ctx, 1, called + " needs what the player doesn't have: " + needs,
                    "choose another, or " + again + " --anyway");
    if (f.full && !watch) {
      const double minutes = std::min(30.0, seconds_flag(ctx, "when-free", 10));
      if (!ctx.has("when-free"))
        return refuse(ctx, 1,
                      called + " is full (" + std::to_string(net::people(info)) + "/" +
                          std::to_string(info.max_players) + ")",
                      again + " --when-free=10 waits for a slot" +
                          (f.watchable ? "; --spectate watches meanwhile" : ""));
      if (!ctx.has("dry-run") && !place_came(s, entry, minutes))
        return refuse(ctx, 1, called + " stayed full", again + " --when-free waits again");
    }
  }
  std::string note = name.empty() ? "" : " (" + name + ", " + s.title + ")";
  if (f.map_missing)
    note += "; the map " + plain_word(*s.page, info.map, 32) +
            " is not here, so the game fetches it from the server first";
  return start(ctx, s, address, note);
}

}  // namespace ge::gamecli
