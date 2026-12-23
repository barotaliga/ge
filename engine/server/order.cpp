// The features that keep order (order.hpp).
//
// ge:summary The order features defined: settings bound and read, each hook, the game's asks
// ge:keywords order_features order_join_side order_spawn order_moved idle talk-debt lives caps
// ge:skill net
// ge:test tests/server_order_test.cpp
#include "server/order.hpp"

#include <limits>

namespace ge::server {

namespace gn = ge::net;
namespace cn = ge::console;

namespace {

OrderFeatures& of(void* self) { return *static_cast<OrderFeatures*>(self); }

bool on_session(const Features& f) {
  return f.server != nullptr && f.server->networked && !f.server->own_protocol;
}

bool seat_ok(int player) { return player >= 0 && player < kMaxClients; }

// `rule`'s setting bound to `text`, unless the game's rules or another feature have it.
void bind_rule(Features& f, const GameRule& rule, std::string& text) {
  cn::Cvars& cv = f.console->cvars();
  if (cv.find(rule.name) != nullptr) return;
  constexpr double kAny = std::numeric_limits<double>::infinity();
  cv.bind({.name = rule.name,
           .fallback = text,
           .flags = cn::kServer,
           .help = rule.help,
           .kind = cn::CvarKind::text,
           .min = -kAny,
           .max = kAny,
           .values = rule.values},
          &text);
}

// A setting that changed read into `rule` (emptied: the rule's own default); one that does not read
// is said once and the rule stays as it was.
template <class Rule>
void read_rule(Features& f, const std::string& text, std::string& read, Rule& rule,
               bool (*parse)(std::string_view, Rule&, std::string&)) {
  if (text == read) return;
  read = text;
  Rule next;
  std::string error;
  if (parse(text, next, error))
    rule = next;
  else if (f.console != nullptr)
    f.console->print(error);
}

// IDLE.
void idle_attach(void* self, Features& f) { bind_rule(f, kIdleRules[0], of(self).idle_text); }

void idle_connect(void* self, Features& f, int player) {
  if (seat_ok(player)) idle_start(of(self).seats[player].idle, server_time(*f.server));
}

bool idle_said(void* self, Features& f, int player, gn::ChatScope, std::string_view) {
  if (seat_ok(player)) idle_chat(of(self).seats[player].idle, server_time(*f.server));
  return false;
}

void idle_frame(void* self, Features& f) {
  OrderFeatures& o = of(self);
  read_rule(f, o.idle_text, o.idle_read, o.idle, parse_idle_rule);
  if (!on_session(f) || o.idle.limit_s <= 0) return;
  gn::SessionHost& h = f.server->session;
  for (int p = 0; p < h.config.max_players && p < kMaxClients; p++) {
    if (!h.players[p].used || !h.players[p].present) continue;
    OrderSeat& seat = o.seats[p];
    const IdleVerdict v =
        idle_check(seat.idle, server_time(*f.server), o.idle, seat.side == kWatching);
    if (v == IdleVerdict::none) continue;
    feature_answer(f, p, idle_words(v, o.idle));
    if (v == IdleVerdict::warn) {
      o.warned++;
      continue;
    }
    const std::string notice = idle_notice(h.players[p].name, o.idle);
    if (o.idle.watch)
      order_watch(o, p);
    else if (!gn::session_host_remove(h, p, gn::SessionWhy::kicked, false, f.server->now_us))
      continue;  // the host's own player
    o.removed++;
    for (int q = 0; q < h.config.max_players; q++)
      if (q != p && h.players[q].used) feature_answer(f, q, notice);
  }
}

// TALK.
void talk_attach(void* self, Features& f) { bind_rule(f, kTalkRules[0], of(self).talk_text); }

void talk_connect(void* self, Features&, int player) {
  if (seat_ok(player)) of(self).seats[player].talk = {};
}

bool talk_held(void* self, Features& f, int player, gn::ChatScope scope, std::string_view) {
  OrderFeatures& o = of(self);
  if (!seat_ok(player)) return false;
  const TalkKind kind = scope == gn::ChatScope::team     ? TalkKind::side
                        : scope == gn::ChatScope::direct ? TalkKind::direct
                                                         : TalkKind::all;
  TalkDebt& debt = o.seats[player].talk;
  const double now = server_time(*f.server);
  if (talk_say(debt, o.talk, kind, now)) return false;
  o.refused_lines++;
  feature_answer(f, player, talk_refusal(debt, o.talk, kind, now));
  return true;
}

void talk_frame(void* self, Features& f) {
  OrderFeatures& o = of(self);
  read_rule(f, o.talk_text, o.talk_read, o.talk, parse_talk_rule);
}

// LIVES. The setting is the next round's: a round goes by what it began with.
void lives_attach(void* self, Features& f) { bind_rule(f, kLivesRules[0], of(self).lives_text); }

void lives_connect(void* self, Features& f, int player) {
  OrderFeatures& o = of(self);
  if (!seat_ok(player)) return;
  lives_leave(o.book, o.seats[player].lives);  // a seat come back to: its own count again
  gn::Address from;
  gn::session_host_address(f.server->session, player, from);
  o.seats[player].lives = lives_enter(o.book, lives_key("", from));
}

void lives_disconnect(void* self, Features&, int player, gn::SessionWhy) {
  if (!seat_ok(player)) return;
  lives_leave(of(self).book, of(self).seats[player].lives);
  of(self).seats[player].lives = -1;
}

void lives_frame(void* self, Features& f) {
  OrderFeatures& o = of(self);
  read_rule(f, o.lives_text, o.lives_read, o.lives, parse_lives_rule);
}

// CAPS.
void caps_attach(void* self, Features& f) { bind_rule(f, kCapRules[0], of(self).caps_text); }

void caps_leave(void* self, Features&, int player, gn::SessionWhy) {
  order_watch(of(self), player);
}

void caps_frame(void* self, Features& f) {
  OrderFeatures& o = of(self);
  read_rule(f, o.caps_text, o.caps_read, o.caps, parse_cap_rule);
}

}  // namespace

Feature order_talk_feature(OrderFeatures& o) {
  Feature talk;
  talk.name = "talk";
  talk.self = &o;
  talk.attach = talk_attach;
  talk.connect = talk_connect;
  talk.chat = talk_held;
  talk.frame = talk_frame;
  return talk;
}

std::vector<Feature> order_features(OrderFeatures& o) {
  Feature idle;
  idle.name = "idle";
  idle.self = &o;
  idle.attach = idle_attach;
  idle.connect = idle_connect;
  idle.chat = idle_said;
  idle.frame = idle_frame;
  Feature lives;
  lives.name = "lives";
  lives.self = &o;
  lives.attach = lives_attach;
  lives.connect = lives_connect;
  lives.disconnect = lives_disconnect;
  lives.frame = lives_frame;
  Feature caps;
  caps.name = "caps";
  caps.self = &o;
  caps.attach = caps_attach;
  caps.disconnect = caps_leave;
  caps.frame = caps_frame;
  // Idle before talk: a line held for its debt is still a sign of life.
  return {idle, order_talk_feature(o), lives, caps};
}

void order_moved(OrderFeatures& o, const Features& f, int player, uint32_t buttons, int forward,
                 int side, int up) {
  if (seat_ok(player) && f.server != nullptr)
    idle_move(o.seats[player].idle, server_time(*f.server), buttons, forward, side, up);
}

bool order_join_side(OrderFeatures& o, Features& f, int player, int side) {
  if (!seat_ok(player) || side < 0 || side >= static_cast<int>(o.sides.size())) return false;
  std::vector<int> on(o.sides.size(), 0);
  for (const OrderSeat& s : o.seats)
    if (s.side >= 0 && s.side < static_cast<int>(on.size())) on[static_cast<size_t>(s.side)]++;
  const CapWhy why = caps_refuse(o.caps, on, side, o.seats[player].side);
  if (why == CapWhy::none) {
    o.seats[player].side = side;
    return true;
  }
  o.refused_sides++;
  feature_answer(f, player, caps_words(why, o.sides[static_cast<size_t>(side)]));
  return false;
}

void order_watch(OrderFeatures& o, int player) {
  if (seat_ok(player)) o.seats[player].side = kWatching;
}

void order_round(OrderFeatures& o) {
  lives_round(o.book, o.lives, static_cast<int>(o.sides.size()));
}

bool order_spawn(OrderFeatures& o, Features& f, int player) {
  if (!seat_ok(player) || o.seats[player].side == kWatching) return false;
  if (lives_spend(o.book, o.seats[player].lives, o.seats[player].side)) return true;
  feature_answer(f, player, "You have no lives left this round.\n");
  return false;
}

}  // namespace ge::server
