// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// WHAT PLAYERS AND THE SERVER'S CONSOLE TYPE AT QUAKE III ARENA'S RULES. A server splits a
// line into words as its console does and hands them over: `q3_client_typed` for a client's,
// `q3_console_typed` for its own.
//
// - **A client's command** is looked up by its first word, any case (`kCommands`). Chat, voice
//   and the scoreboard work at any time; during an intermission everything else typed is said
//   to everyone, command word and all. An unknown word is answered `unknown cmd`.
// - **Chat** (`say`, `say_team`, `tell`, `gc`): a line of at most 149 bytes behind the
//   speaker's name of at most 63; a team's and a mate's carry the speaker's place. A
//   tournament's players never hear its spectators. Voice lines go the same ways.
// - **Seats** (`team`, `follow`, `follownext`, `followprev`): `q3_set_team` reads the word
//   (a side, `s` to watch, `follow1`, `scoreboard`; anything else joins), holds a tournament to
//   two players and any game to its player limit, kills whoever leaves a side, finds a side a
//   leader, and has the player begin again. Sides may be changed once in five seconds.
// - **Votes** (`callvote`, `vote`, `callteamvote`, `teamvote`): a caller's vote counts for
//   yes; the match's frame decides them.
// - **Cheats** (`give`, `god`, `notarget`, `noclip`, `setviewpos`, `levelshot`) need the
//   server's leave and, but for the view's place, a living player.
// - **The scoreboard** (`q3_send_scores`): a row a connected client in rank order, as many as
//   fit 1024 bytes.
// - **The console's**: `forceteam`, the address filters (`addip`, `removeip`, `listip`; kept as
//   the server's ban list text, at most what 255 bytes hold), `entitylist` and `abort_podium`
//   (q3_podium.cpp); a dedicated server says whatever else is typed to everyone.
//
// ge:summary Quake III Arena's rules: typed commands, chat, seats, votes, cheats, scores, bans
// ge:keywords q3 q3-commands client-command console-command say say-team tell voice-chat
// ge:keywords set-team follow follow-cycle stop-following callvote vote team-vote give god noclip
// ge:keywords setviewpos scoreboard scores forceteam addip removeip ip-filter ban
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include "shooters_edge/games/q3/server/q3_commands_internal.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"

#include <optional>

namespace shooters_edge::server {

using namespace detail::q3_commands;

namespace detail::q3_commands {

// CHEATS AND THE REST.

bool may_cheat(const Typed& t, bool alive_only = true) {
  const char* why = nullptr;
  if (!t.g.set.cheats)
    why = "Cheats are not enabled on this server.\n";
  else if (alive_only && t.e.health <= 0)
    why = "You must be alive to use this command.\n";
  if (why) t.answer(why);
  return !why;
}

// An item made where the player stands, taken at once.
void give_item(const Typed& t, std::string_view pickup_name) {
  const auto items = gc::q3_items(t.g.set.team_arena);
  size_t item = 1;
  while (item < items.size() && !ge::gen3::same_text(items[item].pickup_name, pickup_name)) ++item;
  if (item >= items.size()) return;
  Q3Game& g = t.g;
  Q3Ent& made = q3_spawn(g);
  made.class_name = items[item].class_name;
  gc::q3_put(made.s.origin, t.e.r.origin);
  q3_spawn_item(g, made, static_cast<int32_t>(item));
  if (made.item) {  // not one the server keeps out
    q3_think_item_finish(g, made);
    q3_touch_item(g, made, t.e);
  }
  if (made.in_use) q3_free(g, made);
}

void give(const Typed& t) {
  if (!may_cheat(t)) return;
  const std::string what = t.from(1);
  const bool all = ge::gen3::same_text(what, "all");
  gc::Q3PlayerState& ps = t.c.ps;

  struct Stock {
    std::string_view name;
    void (*fill)(Q3Ent&, gc::Q3PlayerState&);
  };
  static constexpr Stock kStocks[] = {
      {"health", [](Q3Ent& e, gc::Q3PlayerState& p) { e.health = p.stats[gc::kQ3StatMaxHealth]; }},
      {"weapons",
       [](Q3Ent&, gc::Q3PlayerState& p) {
         // Every weapon but the hook.
         const int32_t every = (1 << gc::kQ3WeaponCount) - 1 - (1 << gc::kQ3WeaponNone);
         p.stats[gc::kQ3StatWeapons] = every - (1 << gc::kQ3GrapplingHook);
       }},
      {"ammo", [](Q3Ent&, gc::Q3PlayerState& p) { std::ranges::fill(p.ammo, 999); }},
      {"armor", [](Q3Ent&, gc::Q3PlayerState& p) { p.stats[gc::kQ3StatArmor] = 200; }},
  };
  for (const Stock& stock : kStocks) {
    if (!all && !ge::gen3::same_text(what, stock.name)) continue;
    stock.fill(t.e, ps);
    if (stock.name == "weapons" && t.g.set.team_arena)  // Team Arena's weapons too
      ps.stats[gc::kQ3StatWeapons] |=
          (1 << gc::kQ3TeamArenaWeaponCount) - (1 << gc::kQ3WeaponCount);
    if (!all) return;
  }
  if (all) return;

  struct Award {
    std::string_view name;
    int32_t counter;
  };
  static constexpr Award kAwards[] = {{"excellent", gc::kQ3PersExcellent},
                                      {"impressive", gc::kQ3PersImpressive},
                                      {"gauntletaward", gc::kQ3PersGauntletFrag},
                                      {"defend", gc::kQ3PersDefend},
                                      {"assist", gc::kQ3PersAssist}};
  for (const Award& award : kAwards)
    if (ge::gen3::same_text(what, award.name)) {
      ++ps.persistant[award.counter];
      return;
    }
  give_item(t, what);
}

void toggled(const Typed& t, std::string_view what, bool on) {
  t.answer(std::string(what) + (on ? " ON\n" : " OFF\n"));
}

void flip_flag(const Typed& t, int32_t flag, std::string_view what) {
  if (!may_cheat(t)) return;
  t.e.flags ^= flag;
  toggled(t, what, (t.e.flags & flag) != 0);
}

void noclip(const Typed& t) {
  if (!may_cheat(t)) return;
  t.c.noclip = !t.c.noclip;
  toggled(t, "noclip", t.c.noclip);
}

void level_shot(const Typed& t) {
  if (!may_cheat(t)) return;
  if (t.g.set.game_type != gc::kQ3GameFreeForAll)
    return t.answer("Must be in g_gametype 0 for levelshot\n");
  q3_begin_intermission(t.g);
  q3_send(t.g, t.n, "clientLevelShot");
}

void team_task(const Typed& t) {
  if (t.words.size() != 2) return;
  ge::gen3::info_set(t.g.user_info[t.n], "teamtask", std::to_string(ge::gen3::read_int(t.word(1))));
  q3_client_userinfo_changed(t.g, t.n);
}

void kill(const Typed& t) {
  if (t.c.sess.team == kSpectators || t.e.health <= 0) return;
  kill_self(t.g, t.e, -999);
}

void where(const Typed& t) {
  std::string at = "(";
  for (int axis = 0; axis < 3; ++axis)
    at += std::to_string(static_cast<int32_t>(t.e.s.origin[axis])) + (axis < 2 ? " " : ")\n");
  t.answer(at);
}

void set_view_place(const Typed& t) {
  if (!may_cheat(t, false)) return;
  if (t.words.size() != 5) return t.answer("usage: setviewpos x y z yaw\n");
  float number[4];
  for (size_t i = 0; i < 4; ++i) number[i] = ge::gen3::read_float(t.word(i + 1));
  q3_teleport_player(t.g, t.e, {number[0], number[1], number[2]}, {0, number[3], 0});
}

struct Command {
  std::string_view name;
  void (*run)(const Typed&);
  bool at_intermission = false;                   // also heard between maps
  std::optional<ge::server::TalkKind> talk = {};  // a line said, held to sv_talkdebt
};
using ge::server::TalkKind;
constexpr Command kCommands[] = {
    {"say", [](const Typed& t) { chat(t, Say::all); }, true, TalkKind::all},
    {"say_team", [](const Typed& t) { chat(t, Say::team); }, true, TalkKind::side},
    {"tell", tell, true, TalkKind::direct},
    {"vsay", [](const Typed& t) { voice_chat(t, Say::all, false); }, true, TalkKind::callout},
    {"vsay_team", [](const Typed& t) { voice_chat(t, Say::team, false); }, true, TalkKind::callout},
    {"vtell", [](const Typed& t) { voice_tell(t, false); }, true, TalkKind::callout},
    {"vosay", [](const Typed& t) { voice_chat(t, Say::all, true); }, true, TalkKind::callout},
    {"vosay_team", [](const Typed& t) { voice_chat(t, Say::team, true); }, true, TalkKind::callout},
    {"votell", [](const Typed& t) { voice_tell(t, true); }, true, TalkKind::callout},
    {"vtaunt", voice_taunt, true, TalkKind::callout},
    {"score", [](const Typed& t) { q3_send_scores(t.g, t.e); }, true},
    {"give", give},
    {"god", [](const Typed& t) { flip_flag(t, kQ3FlGodMode, "godmode"); }},
    {"notarget", [](const Typed& t) { flip_flag(t, kQ3FlNoTarget, "notarget"); }},
    {"noclip", noclip},
    {"kill", kill},
    {"teamtask", team_task},
    {"levelshot", level_shot},
    {"hook", [](const Typed& t) { q3_hook_throw(t.g, t.e); }},
    {"unhook", [](const Typed& t) { q3_hook_let_go(t.g, t.e); }},
    {"drop",
     [](const Typed& t) {
       if (t.word(1) == "tech") q3_tech_drop(t.g, t.e);
     }},
    {"follow", follow},
    {"follownext", [](const Typed& t) { q3_follow_cycle(t.g, t.e, 1); }},
    {"followprev", [](const Typed& t) { q3_follow_cycle(t.g, t.e, -1); }},
    {"team", change_team},
    {"where", where},
    {"callvote", call_vote},
    {"vote", vote},
    {"callteamvote", call_team_vote},
    {"teamvote", team_vote},
    {"gc", order},
    {"setviewpos", set_view_place},
    {"stats", [](const Typed&) {}},
};

// Whether a line of `kind` may be said now (sv_talkdebt); he is told how long to wait when not.
bool may_talk(const Typed& t, TalkKind kind) {
  if (q3_is_bot(t.e)) return true;
  const double now = t.g.level.time / 1000.0;
  if (ge::server::talk_say(t.c.talk_debt, t.g.set.talk, kind, now)) return true;
  t.answer(ge::server::talk_refusal(t.c.talk_debt, t.g.set.talk, kind, now));
  return false;
}

// ADDRESS FILTERS.

bool spare(const Q3Ban& ban) {
  return std::ranges::all_of(ban.want, [](uint8_t b) { return b == 255; });
}

// Reads "192.168.*.7" into a filter: a number is a byte that must match, a star any byte, and
// fewer than four parts leave the rest any. False (and the console is told) for anything else.
bool read_filter(Q3Game& g, std::string_view text, Q3Ban& out) {
  Q3Ban filter;
  size_t i = 0;
  for (int part = 0; part < 4; ++part) {
    const int c = i < text.size() ? text[i] : 0;
    if (digit(c)) {
      uint32_t value = 0;
      for (; i < text.size() && digit(text[i]); ++i)
        value = value * 10 + static_cast<uint32_t>(text[i] - '0');
      filter.want[part] = static_cast<uint8_t>(value);
      filter.mask[part] = 255;
    } else if (c == '*') {
      ++i;
    } else {
      q3_print(g,
               "Bad filter address: " + std::string(text.substr(std::min(i, text.size()))) + "\n");
      return false;
    }
    if (i >= text.size()) break;
    ++i;  // whatever parts them
  }
  out = filter;
  return true;
}

// The filters as the server keeps them between maps: as many as its setting's text holds.
void keep_filters(Q3Game& g) {
  constexpr size_t kSettingBytes = 256;
  std::string list;
  for (const Q3Ban& ban : g.bans) {
    if (spare(ban)) continue;
    std::string one;
    for (int part = 0; part < 4; ++part) {
      one += ban.mask[part] == 255 ? std::to_string(ban.want[part]) : "*";
      one += part < 3 ? '.' : ' ';
    }
    if (list.size() + one.size() >= kSettingBytes) {
      q3_print(g, "The ban list is full: the filters after " + one + "are not kept.\n");
      break;
    }
    list += one;
  }
  g.set.ban_ips = std::move(list);
}

void add_filter(Q3Game& g, std::string_view text) {
  constexpr size_t kMost = 1024;
  auto slot = std::ranges::find_if(g.bans, spare);
  if (slot == g.bans.end()) {
    if (g.bans.size() == kMost) return q3_print(g, "IP filter list is full\n");
    slot = g.bans.insert(slot, Q3Ban{});
  }
  if (!read_filter(g, text, *slot)) std::ranges::fill(slot->want, uint8_t{255});
  keep_filters(g);
}

void remove_filter(Q3Game& g, std::string_view text) {
  Q3Ban gone;
  if (!read_filter(g, text, gone)) return;
  const auto same = [&](const Q3Ban& ban) {
    return std::ranges::equal(ban.mask, gone.mask) && std::ranges::equal(ban.want, gone.want);
  };
  const auto found = std::ranges::find_if(g.bans, same);
  if (found == g.bans.end()) return q3_print(g, "Didn't find " + std::string(text) + ".\n");
  std::ranges::fill(found->want, uint8_t{255});
  q3_print(g, "Removed.\n");
  keep_filters(g);
}

// The connected client the console names, by slot or by his name as it stands: -1 when none.
int32_t console_named(Q3Game& g, std::string_view who) {
  const auto connected = [&](int32_t n) { return g.clients[n].pers.connected != Q3Connected::no; };
  if (digit(who.empty() ? 0 : who[0])) {
    const int32_t n = ge::gen3::read_int(who);
    const bool in_range = n >= 0 && n < g.level.max_clients;
    if (in_range && connected(n)) return n;
    q3_print(g, in_range ? "Client " + std::to_string(n) + " is not connected\n"
                         : "Bad client slot: " + std::to_string(n) + "\n");
    return -1;
  }
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (connected(n) && ge::gen3::same_text(g.clients[n].pers.name, who)) return n;
  q3_print(g, "User " + std::string(who) + " is not on the server\n");
  return -1;
}

// An entity's kind in words; past the named kinds (an event's), its number.
std::string kind_name(int32_t kind) {
  static constexpr std::string_view kNames[] = {
      "general", "player",  "item",         "missile",          "mover",     "beam",
      "portal",  "speaker", "push trigger", "teleport trigger", "invisible", "grapple",
  };
  if (kind >= 0 && kind < static_cast<int32_t>(std::size(kNames))) return std::string(kNames[kind]);
  return std::to_string(kind);
}

void list_entities(Q3Game& g) {
  for (int32_t n = 1; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!e.in_use) continue;
    q3_print(
        g, std::to_string(n) + ": " + kind_name(e.s.type) + " " + std::string(e.class_name) + "\n");
  }
}

}  // namespace detail::q3_commands

void q3_client_typed(Q3Game& g, int32_t n, Words words) {
  if (g.module) return q3_mod_typed(g, n, words);
  if (n < 0 || n >= gc::kQ3MaxClients || !g.ents[n].is_client) return;
  const Typed t{g, n, g.ents[n], g.clients[n], words};
  const std::string_view name = t.word(0);
  const Command* const known = std::ranges::find_if(
      kCommands, [&](const Command& c) { return ge::gen3::same_text(c.name, name); });
  const bool found = known != std::end(kCommands);
  // Between maps anything but talk and the scores is said aloud, command word and all.
  if (g.level.intermission_time && !(found && known->at_intermission)) {
    if (may_talk(t, TalkKind::all)) chat(t, Say::all, 0);
    return;
  }
  if (!found) return t.answer("unknown cmd " + std::string(name) + "\n");
  if (known->talk && !may_talk(t, *known->talk)) return;
  known->run(t);
}

bool q3_console_typed(Q3Game& g, Words words) {
  if (g.module) return q3_mod_console(g, words);
  const std::string_view name = words.empty() ? std::string_view{} : words[0];
  const auto is = [&](std::string_view command) { return ge::gen3::same_text(name, command); };
  const auto word = [&](size_t i) { return i < words.size() ? words[i] : std::string_view{}; };
  if (is("entitylist")) {
    list_entities(g);
  } else if (is("forceteam")) {
    if (const int32_t n = console_named(g, word(1)); n >= 0) q3_set_team(g, g.ents[n], word(2));
  } else if (is("addip")) {
    if (words.size() < 2)
      q3_print(g, "Usage:  addip <ip-mask>\n");
    else
      add_filter(g, word(1));
  } else if (is("removeip")) {
    if (words.size() < 2)
      q3_print(g, "Usage:  sv removeip <ip-mask>\n");
    else
      remove_filter(g, word(1));
  } else if (is("listip")) {
    q3_print(g, "Filters: " + g.set.ban_ips + "\n");
  } else if (is("abort_podium")) {
    q3_podium_abort(g);
  } else if (g.set.dedicated) {
    // A dedicated server's console says whatever else is typed.
    q3_send(g, -1, "print \"server: " + joined(words, is("say") ? 1 : 0) + "\"");
  } else {
    return false;
  }
  return true;
}

void q3_read_bans(Q3Game& g) {
  const std::string kept = g.set.ban_ips;
  g.bans.clear();
  // Each filter is followed by a space: one that is not is not read. The setting is written
  // anew with every filter read, and left as it was when none is.
  for (size_t at = 0, end; (end = kept.find(' ', at)) != std::string::npos;) {
    if (end > at) add_filter(g, std::string_view(kept).substr(at, end - at));
    at = kept.find_first_not_of(' ', end);
    if (at == std::string::npos) break;
  }
}

bool q3_address_banned(const Q3Game& g, std::string_view address) {
  // The address's first four numbers; a port ends it, and whatever is no number reads as 0.
  uint8_t in[4] = {};
  size_t i = 0;
  for (int part = 0; part < 4 && i < address.size(); ++part, ++i) {
    for (; i < address.size() && digit(address[i]); ++i)
      in[part] = static_cast<uint8_t>(in[part] * 10 + (address[i] - '0'));
    if (i >= address.size() || address[i] == ':') break;
  }
  const auto fits = [&](const Q3Ban& ban) {
    for (int part = 0; part < 4; ++part)
      if ((in[part] & ban.mask[part]) != ban.want[part]) return false;
    return true;
  };
  // The list bans whom it fits, or, turned round, everyone it does not.
  return std::ranges::any_of(g.bans, fits) == g.set.filter_ban;
}

void q3_broadcast_team_change(Q3Game& g, const Q3Client& c, int32_t old_team) {
  constexpr std::string_view kJoined[] = {"the battle", "the red team", "the blue team",
                                          "the spectators"};
  const int32_t team = c.sess.team;
  if (team < 0 || team >= gc::kQ3TeamCount) return;
  if (team == kSpectators && old_team == kSpectators) return;
  q3_send(g, -1, "cp \"" + c.pers.name + "^7 joined " + std::string(kJoined[team]) + ".\n\"");
}

void q3_stop_following(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  c.sess.team = kSpectators;
  c.sess.spectator = Q3Spectator::free;
  gc::Q3PlayerState& ps = c.ps;
  ps.persistant[gc::kQ3PersTeam] = kSpectators;
  ps.move_flags &= ~gc::kQ3MfFollow;
  ps.client = q3_num(g, e);
  e.r.sv_flags &= ~kQ3SvBot;
}

void q3_follow_cycle(Q3Game& g, Q3Ent& e, int32_t dir) {
  Q3Client& c = g.client_of(e);
  count_forfeit(g, c);
  if (c.sess.spectator == Q3Spectator::no) q3_set_team(g, e, "spectator");
  if (dir != 1 && dir != -1)
    return q3_fault(g, "a spectator steps to the next player or the last one, not by " +
                           std::to_string(dir) + ": the rules are broken");
  const int32_t seats = g.level.max_clients, from = c.sess.spectator_client;
  // Once round at most, back to whom he watched.
  int32_t at = from;
  for (int32_t tried = 0; tried < seats; ++tried) {
    at += dir;
    if (at >= seats) at = 0;
    if (at < 0) at = seats - 1;
    const Q3Client& other = g.clients[at];
    if (other.pers.connected == Q3Connected::yes && other.sess.team != kSpectators) {
      c.sess.spectator_client = at;
      c.sess.spectator = Q3Spectator::follow;
      return;
    }
    if (at == from) return;
  }
}

void q3_send_scores(Q3Game& g, Q3Ent& e) {
  constexpr size_t kRowsBytes = 1024;
  const Q3Level& level = g.level;
  std::string rows;
  int32_t listed = 0;
  for (; listed < level.connected_clients; ++listed) {
    const int32_t slot = level.sorted_clients[listed];
    const Q3Client& c = g.clients[slot];
    const int32_t* const kept = c.ps.persistant;
    const bool unbeaten = kept[gc::kQ3PersRank] == 0 && kept[gc::kQ3PersKilled] == 0;
    const int32_t shown[] = {
        slot,
        kept[gc::kQ3PersScore],
        c.pers.connected == Q3Connected::connecting ? -1 : std::min(c.ps.ping, 999),
        (level.time - c.pers.enter_time) / 60000,
        0,
        g.ents[slot].s.powerups,
        c.accuracy_shots ? c.accuracy_hits * 100 / c.accuracy_shots : 0,
        kept[gc::kQ3PersImpressive],
        kept[gc::kQ3PersExcellent],
        kept[gc::kQ3PersGauntletFrag],
        kept[gc::kQ3PersDefend],
        kept[gc::kQ3PersAssist],
        int32_t{unbeaten},
        kept[gc::kQ3PersCaptures],
    };
    std::string row;
    for (const int32_t number : shown) row += " " + std::to_string(number);
    if (rows.size() + row.size() > kRowsBytes) break;
    rows += row;
  }
  q3_send(g, q3_num(g, e),
          "scores " + std::to_string(listed) + " " +
              std::to_string(level.team_scores[gc::kQ3TeamRed]) + " " +
              std::to_string(level.team_scores[gc::kQ3TeamBlue]) + rows);
}

}  // namespace shooters_edge::server
