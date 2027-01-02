// A game with no server running, defined.
//
// ge:summary The sleeper defined: learned answers, challenges given, joins held and handed over
// ge:keywords server scaling sleep wake challenge learned-answers
// ge:skill net
// ge:test tests/server_scale_sleep_test.cpp
#include "server/scale_sleep.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string_view>

#include "net/crypto.hpp"
#include "net/node.hpp"
#include "net/packet.hpp"

namespace ge::server {

namespace gn = ge::net;

namespace {

constexpr std::string_view kEcho = "geq7x2k9";  // what stands where a question's own word goes
constexpr int64_t kAskUs = 250'000;             // how long an answer is waited for
constexpr int kWakes = 3;                       // one address may wake in kWakeUs
constexpr int kSaidPerHost = 8;                 // answers a second to one host
constexpr size_t kMostWaiting = 64, kMostHanded = 64, kMostBeats = 16, kMostParts = 8;
constexpr uint64_t kNumberOf = 0x736c6570;  // secret_hash's label
constexpr uint64_t kNonce = 0x6765736c65657021ull;

std::string_view view(const uint8_t* data, size_t size) {
  return {reinterpret_cast<const char*>(data), size};
}
std::string_view trimmed(std::string_view v) {
  while (!v.empty() && (v.back() == '\n' || v.back() == '\0' || v.back() == ' '))
    v.remove_suffix(1);
  return v;
}
bool digit(char c) { return c >= '0' && c <= '9'; }

// The first number in `v` from `from` on, a sign with it: where it starts and ends.
bool number_at(std::string_view v, size_t from, size_t& begin, size_t& end) {
  for (size_t i = from; i < v.size(); i++) {
    if (!digit(v[i])) continue;
    begin = i > 0 && v[i - 1] == '-' ? i - 1 : i;
    end = i;
    while (end < v.size() && digit(v[end])) end++;
    return true;
  }
  return false;
}

// `number` as a word of its own in `v`; npos when it is not there.
size_t find_number(std::string_view v, const std::string& number) {
  for (size_t at = v.find(number); at != std::string_view::npos; at = v.find(number, at + 1)) {
    const bool before = at == 0 || (!digit(v[at - 1]) && v[at - 1] != '-');
    const bool after = at + number.size() == v.size() || !digit(v[at + number.size()]);
    if (before && after) return at;
  }
  return std::string_view::npos;
}

std::string replaced(std::string v, std::string_view what, std::string_view with) {
  for (size_t at = v.find(what); at != std::string::npos; at = v.find(what, at + with.size()))
    v.replace(at, what.size(), with);
  return v;
}

// The number this address is given: nothing is kept, and only its owner sees it.
uint32_t number_for(const Sleeper& s, const gn::Address& peer) {
  const uint64_t h = gn::secret_hash(s.secret, kNumberOf, gn::address_hash(peer), 0);
  return static_cast<uint32_t>(h % 2'000'000'000u) + 1'000'000u;
}

// A control packet's own length, where the oldest games keep it.
void fix_length(std::string& b) {
  if (b.size() < 4 || static_cast<uint8_t>(b[0]) != 0x80 || b[1] != 0) return;
  b[2] = static_cast<char>(b.size() >> 8);
  b[3] = static_cast<char>(b.size() & 0xff);
}

std::string turned_away(const SleepTalk& t, const std::string& sentence) {
  std::string b(t.refuse_head);
  b += sentence;
  b += t.refuse_tail;
  fix_length(b);
  return b;
}

// From this machine, where a forwarder or a proxy brings many players from one address. Nobody
// outside can write such an address: it never comes in from a network.
bool near_by(const gn::Address& a) { return a.family == gn::Family::ipv4 && a.bytes[0] == 127; }

// Whether one more answer may go to `peer` now.
bool may_say(Sleeper& s, const gn::Address& peer, int64_t now_us) {
  if (now_us - s.second_us >= 1'000'000) {
    s.second_us = now_us;
    s.said_now = 0;
  }
  gn::Address host = peer;
  host.port = 0;
  Sleeper::Recent& r = s.recent[gn::address_hash(host) % s.recent.size()];
  if (!(r.host == host) || now_us - r.at_us >= 1'000'000) r = {host, now_us, 0};
  if (s.said_now >= kSaidPerS || (r.said >= kSaidPerHost && !near_by(peer))) {
    s.throttled++;
    return false;
  }
  s.said_now++;
  r.said++;
  s.answered++;
  return true;
}

// A join whose owner is proven, held for a server.
void wake(Sleeper& s, Joiner j, int64_t now_us) {
  for (Joiner& w : s.waiting)
    if (w.peer == j.peer) {  // said again: the newest words, the same wait
      w.words = std::move(j.words);
      w.number = j.number;
      w.packed = j.packed;
      w.heard_us = now_us;
      return;
    }
  gn::Address host = j.peer;
  host.port = 0;
  Sleeper::Recent& r = s.woke[gn::address_hash(host) % s.woke.size()];
  if (!(r.host == host) || now_us - r.at_us >= kWakeUs) r = {host, now_us, 0};
  if ((r.said >= kWakes && !near_by(j.peer)) || s.waiting.size() >= kMostWaiting) {
    s.throttled++;
    return;
  }
  r.said++;
  j.since_us = now_us;
  j.heard_us = now_us;
  s.waiting.push_back(std::move(j));
}

// A player turned away with the sentence in `refusal`, as his game shows one.
void turn_away(Sleeper& s, const Joiner& j, std::vector<SleepOut>& out) {
  if (!j.own) {
    out.push_back({j.peer, turned_away(*s.talk, s.refusal)});
    return;
  }
  gn::Reader r = gn::make_reader(reinterpret_cast<const uint8_t*>(j.words.data()), j.words.size());
  uint32_t protocol = 0;
  gn::PacketType type{};
  gn::Handshake h;
  if (!gn::read_packet_start(r, protocol, type) || !gn::read_handshake(r, type, h)) return;
  uint8_t b[gn::kMaxPacket];
  gn::Writer w = gn::make_writer(b, sizeof b);
  gn::write_handshake(w, protocol, gn::PacketType::deny,
                      {h.salt, 0, 0, 0, static_cast<uint8_t>(gn::DenyReason::no_room)});
  out.push_back({j.peer, std::string(view(b, w.size))});
}

// The join `j.words` read for the number we gave its sender: unpacked when it is packed, with
// `j.number` 0 when it brings none of ours.
void read_join(const Sleeper& s, Joiner& j) {
  const uint32_t n = number_for(s, j.peer);
  const std::string text = std::to_string(n);
  // A game that has its own way with a join gets every one, also when our number shows as it is.
  if (std::string plain; s.talk->recode != nullptr && s.talk->recode(false, j.words, plain) &&
                         find_number(plain, text) != std::string_view::npos) {
    j.words = std::move(plain);
    j.packed = true;
  } else if (find_number(j.words, text) == std::string_view::npos) {
    return;
  }
  j.number = n;
}

// `j`'s join with its number become `theirs`, packed again if it was; "" when it cannot be.
std::string with_number(const Sleeper& s, const Joiner& j, std::string_view theirs) {
  std::string plain = j.words;
  const std::string was = std::to_string(j.number);
  const size_t at = find_number(plain, was);
  if (at != std::string::npos) plain.replace(at, was.size(), theirs);
  if (!j.packed) return plain;
  std::string packed;
  if (!s.talk->recode(true, plain, packed)) packed.clear();
  return packed;
}

// Whether `v` asks `a`; `word` is the asker's own that is to come back.
bool asks(std::string_view v, const SleepAsk& a, std::string_view& word) {
  word = {};
  if (!a.echo && !a.any) return trimmed(v) == trimmed(a.words);
  if (!v.starts_with(trimmed(a.words))) return false;
  if (!a.echo) return true;
  word = trimmed(v.substr(trimmed(a.words).size()));
  while (!word.empty() && word.front() == ' ') word.remove_prefix(1);
  return true;
}
constexpr size_t kMostWord = 64;  // never an answer swelled by the question

// `a` as the server is asked it while learning.
std::string question(const SleepAsk& a) {
  std::string b(a.words);
  if (a.echo) b += (b.ends_with(' ') ? "" : " ") + std::string(kEcho);
  return b;
}

uint32_t status_number(const Sleeper& s) {
  return s.status_protocol != 0 ? s.status_protocol : s.talk->protocol;
}

// The engine's own protocol: its handshake and its status question.
bool hear_own(Sleeper& s, SleepTakes takes, const uint8_t* data, size_t size,
              const gn::Address& from, int64_t now_us, std::vector<SleepOut>& out) {
  if (gn::is_status_ask(data, size)) {
    const uint32_t number = status_number(s);
    if (number == 0 || takes != SleepTakes::all) return false;
    uint8_t b[gn::kMaxPacket];
    if (!s.known.has_status || !may_say(s, from, now_us)) return true;
    const size_t n =
        gn::status_answer(data, size, from, number, s.secret, now_us, s.known.status, b, sizeof b);
    if (n > 0) out.push_back({from, std::string(view(b, n))});
    return true;
  }
  const uint32_t own = s.talk->protocol;
  if (own == 0) return false;
  gn::Reader r = gn::make_reader(data, size);
  uint32_t protocol = 0;
  gn::PacketType type{};
  gn::Handshake h;
  if (!gn::read_packet_start(r, protocol, type) || protocol != own) return false;
  // Padded to a packet's whole size, so an answer is never larger than what asked for it.
  if (size != gn::kMaxPacket ||
      (type != gn::PacketType::request && type != gn::PacketType::response) ||
      !gn::read_handshake(r, type, h))
    return false;
  const auto say = [&](gn::PacketType t, const gn::Handshake& of) {
    uint8_t b[gn::kMaxPacket];
    gn::Writer w = gn::make_writer(b, sizeof b);
    gn::write_handshake(w, own, t, of);
    out.push_back({from, std::string(view(b, w.size))});
  };
  const uint64_t cookie = gn::node_cookie(s.secret, from, data, type, h.salt);
  if (type == gn::PacketType::request) {
    if (may_say(s, from, now_us)) say(gn::PacketType::challenge, {h.salt, cookie, 0, 0, 0});
    return true;
  }
  if (h.value != cookie) return true;
  Joiner j;
  j.peer = from;
  j.words = std::string(view(data, size));
  j.plain = true;
  j.own = true;
  wake(s, std::move(j), now_us);
  return true;
}

// The questions asked while learning, in order: the game's, its challenge's forms, the engine's
// status twice (the first is answered with a cookie to bring back).
size_t steps(const Sleeper& s) { return s.talk->asks.size() + s.talk->challenges.size() + 2; }

// What was just learned put in use. A question that went unanswered this time keeps its old answer:
// a server on its way out answers none.
void sleep_take_fresh(Sleeper& s) {
  const auto keep = [](auto& now, auto& was) {
    for (size_t i = 0; i < now.size() && i < was.size(); i++)
      if (now[i].empty()) now[i] = std::move(was[i]);
  };
  keep(s.fresh.said, s.known.said);
  keep(s.fresh.challenge_said, s.known.challenge_said);
  if (!s.fresh.has_status && s.known.has_status) {
    s.fresh.has_status = true;
    s.fresh.status = std::move(s.known.status);
  }
  s.known = std::move(s.fresh);
  s.fresh = {};
}

std::string numbered(const std::string& name, int slot) {
  return slot > 1 ? name + " #" + std::to_string(slot) : name;
}

// The first `was` in `text` that is no part of a longer word become `is`.
void rename_in(std::string& text, const std::string& was, const std::string& is) {
  const auto letter = [&](size_t i) {
    return i < text.size() && std::isalnum(static_cast<unsigned char>(text[i])) != 0;
  };
  for (size_t at = text.find(was); at != std::string::npos; at = text.find(was, at + 1)) {
    if ((at > 0 && letter(at - 1)) || letter(at + was.size())) continue;
    text.replace(at, was.size(), is);
    fix_length(text);
    return;
  }
}

}  // namespace

gn::Address sleep_probe_address() {
  gn::Address a = gn::loopback_v4(1);
  a.bytes[3] = 250;
  return a;
}

bool sleep_wanted(const Sleeper& s) { return !s.waiting.empty(); }

bool sleep_join(const Sleeper& s, const uint8_t* data, size_t size) {
  if (s.talk == nullptr) return false;
  if (!s.talk->join.empty() && view(data, size).starts_with(s.talk->join)) return true;
  return s.talk->protocol != 0 && size == gn::kMaxPacket &&
         static_cast<gn::PacketType>(data[4]) == gn::PacketType::response;
}

bool sleep_asks(const Sleeper& s, const uint8_t* data, size_t size) {
  if (s.talk == nullptr) return false;
  if (gn::is_status_ask(data, size)) return true;
  std::string_view word;
  return std::any_of(s.talk->asks.begin(), s.talk->asks.end(),
                     [&](const SleepAsk& a) { return asks(view(data, size), a, word); });
}

void sleep_borrow(Sleeper& s, int slot, const Sleeper& from, int from_slot) {
  s.known = from.known;
  s.beats = from.beats;
  s.farewell = from.farewell;
  s.learned = true;
  for (Sleeper::Beat& b : s.beats) b.sent_us = -kBeatUs;
  std::string name = from.known.status.name;
  const std::string end = numbered("", from_slot);
  if (!name.ends_with(end) || name.size() < end.size() + 2) return;  // no name to tell apart
  name.resize(name.size() - end.size());
  const std::string was = numbered(name, from_slot), is = numbered(name, slot);
  s.known.status.name = is;
  for (auto& answer : s.known.said)
    for (std::string& part : answer) rename_in(part, was, is);
  for (auto* list : {&s.beats, &s.farewell})
    for (Sleeper::Beat& b : *list) rename_in(b.bytes, was, is);
}

void sleep_forget(Sleeper& s) {
  s.known = {};
  s.learned = false;
  s.rounds = 0;
  s.step = 0;
  s.asked_us = 0;
  s.cookie = 0;
}

bool sleep_hear(Sleeper& s, SleepTakes takes, const uint8_t* data, size_t size,
                const gn::Address& from, int64_t now_us, std::vector<SleepOut>& out) {
  if (s.talk == nullptr) return false;
  const SleepTalk& t = *s.talk;
  const std::string_view v = view(data, size);
  if (!t.join.empty() && v.starts_with(t.join)) {
    Joiner j;
    j.peer = from;
    j.plain = t.challenges.empty();
    j.words = v;
    if (j.plain) {
      if (takes == SleepTakes::ours) return false;
    } else {
      read_join(s, j);
      // A number of a server that has ended since: nobody can take it, and his game asks again.
      if (j.number == 0) return takes == SleepTakes::all;
      for (const Sleeper::Handed& h : s.handed)
        if (h.peer == from && h.ours == j.number) {
          std::string again = with_number(s, j, h.theirs);
          if (!again.empty()) out.push_back({from, std::move(again), true});
          return true;
        }
    }
    wake(s, std::move(j), now_us);
    return true;
  }
  if (takes == SleepTakes::ours) return false;
  std::string_view word;
  for (size_t i = 0; i < t.challenges.size(); i++) {
    if (!asks(v, t.challenges[i], word)) continue;
    size_t begin = 0, end = 0;
    if (word.size() <= kMostWord && i < s.known.challenge_said.size() &&
        number_at(s.known.challenge_said[i], 0, begin, end) && may_say(s, from, now_us)) {
      std::string b = s.known.challenge_said[i];
      b.replace(begin, end - begin, std::to_string(number_for(s, from)));
      out.push_back({from, t.challenges[i].echo ? replaced(std::move(b), kEcho, word) : b});
    }
    return true;
  }
  if (takes == SleepTakes::joins) return hear_own(s, takes, data, size, from, now_us, out);
  for (size_t i = 0; i < t.asks.size() && i < s.known.said.size(); i++) {
    const SleepAsk& a = t.asks[i];
    if (!asks(v, a, word)) continue;
    if (word.size() > kMostWord || s.known.said[i].empty() || !may_say(s, from, now_us))
      return true;
    for (const std::string& part : s.known.said[i])
      out.push_back({from, a.echo ? replaced(part, kEcho, word) : part});
    return true;
  }
  return hear_own(s, takes, data, size, from, now_us, out);
}

bool sleep_probe(Sleeper& s, int64_t now_us, std::vector<SleepOut>& out) {
  if (s.talk == nullptr) return false;
  if (s.learned && s.asked_us == 0 && s.rounds > 1 && now_us - s.learned_us < kLearnAgainUs)
    return true;
  const SleepTalk& t = *s.talk;
  const gn::Address as = sleep_probe_address();
  const auto ask = [&](std::string bytes) { out.push_back({as, std::move(bytes), true}); };
  if (s.asked_us != 0) {
    if (now_us - s.asked_us < kAskUs) return false;
    s.step++;
  } else {
    s.fresh = {};
    s.fresh.said.resize(t.asks.size());
    s.fresh.challenge_said.resize(t.challenges.size());
    s.cookie = 0;
    s.step = 0;
  }
  const size_t first = t.asks.size(), own = first + t.challenges.size();
  if (s.step == own && status_number(s) == 0) s.step += 2;
  s.asked_us = now_us;
  if (s.step >= steps(s)) {
    sleep_take_fresh(s);
    s.asked_us = 0;
    s.learned = true;
    s.learned_us = now_us;
    s.rounds++;
    return true;
  }
  if (s.step < first) {
    ask(question(t.asks[s.step]));
  } else if (s.step < own) {
    ask(question(t.challenges[s.step - first]));
  } else {
    uint8_t b[gn::kStatusAskSize];
    ask(std::string(view(b, gn::status_ask(status_number(s), kNonce, s.cookie, b))));
  }
  return false;
}

void sleep_learn(Sleeper& s, const uint8_t* data, size_t size) {
  if (s.talk == nullptr || s.asked_us == 0) return;
  const std::string_view v = view(data, size);
  if (s.step < s.fresh.said.size()) {
    if (s.fresh.said[s.step].size() < kMostParts) s.fresh.said[s.step].emplace_back(v);
  } else if (const size_t form = s.step - s.fresh.said.size();
             form < s.fresh.challenge_said.size()) {
    if (s.fresh.challenge_said[form].empty()) s.fresh.challenge_said[form] = v;
  } else {
    gn::Status read;
    const gn::StatusReply r = gn::status_read_reply(data, size, kNonce, s.cookie, read);
    if (r != gn::StatusReply::status) return;
    s.fresh.status = std::move(read);
    s.fresh.has_status = true;
  }
}

bool sleep_beat(Sleeper& s, const gn::Address& to, const uint8_t* data, size_t size, int64_t now_us,
                bool last) {
  const auto put = [&](std::vector<Sleeper::Beat>& list) {
    for (Sleeper::Beat& b : list)
      if (b.to == to) {
        b.bytes = view(data, size);
        b.sent_us = now_us;
        return;
      }
    if (list.size() < kMostBeats) list.push_back({to, std::string(view(data, size)), now_us});
  };
  if (!last) {
    put(s.beats);
    return true;
  }
  if (std::none_of(s.beats.begin(), s.beats.end(), [&](const auto& b) { return b.to == to; }))
    return false;
  put(s.farewell);
  return true;
}

void sleep_step(Sleeper& s, bool up, bool room, int64_t now_us, std::vector<SleepOut>& out) {
  std::erase_if(s.waiting, [now_us](const Joiner& j) { return now_us - j.heard_us > kJoinHeldUs; });
  std::erase_if(s.handed,
                [now_us](const Sleeper::Handed& h) { return now_us - h.at_us > kJoinHeldUs; });
  if (!up)
    for (Sleeper::Beat& b : s.beats) {
      if (now_us - b.sent_us < kBeatUs) continue;
      b.sent_us = now_us;
      out.push_back({b.to, b.bytes});
    }
  if (!room) {
    for (Joiner& j : s.waiting) {
      j.asked_us = 0;
      if (!s.refusal.empty()) turn_away(s, j, out);
    }
    if (!s.refusal.empty()) s.waiting.clear();
    return;
  }
  for (size_t i = 0; i < s.waiting.size();) {
    Joiner& j = s.waiting[i];
    if (j.plain) {
      out.push_back({j.peer, std::move(j.words), true});
      s.waiting.erase(s.waiting.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }
    if (j.asked_us == 0 || now_us - j.asked_us > 1'000'000) {
      j.asked_us = now_us;
      out.push_back({j.peer, question(s.talk->challenges[0]), true});
    }
    i++;
  }
}

bool sleep_number(Sleeper& s, const gn::Address& peer, const uint8_t* data, size_t size,
                  int64_t now_us, std::vector<SleepOut>& out) {
  const auto it = std::find_if(s.waiting.begin(), s.waiting.end(),
                               [&](const Joiner& j) { return j.peer == peer; });
  if (it == s.waiting.end() || it->asked_us == 0) return false;
  const std::string_view v = view(data, size);
  size_t begin = 0, end = 0;
  // Its words up to the number are those of the answer learned.
  size_t known = 0, known_end = 0;
  if (s.known.challenge_said.empty() || !number_at(v, 0, begin, end) ||
      !number_at(s.known.challenge_said[0], 0, known, known_end) ||
      v.substr(0, begin) != std::string_view(s.known.challenge_said[0]).substr(0, known))
    return false;
  std::string theirs(v.substr(begin, end - begin));
  std::string join = with_number(s, *it, theirs);
  if (!join.empty()) out.push_back({peer, std::move(join), true});
  if (s.handed.size() < kMostHanded)
    s.handed.push_back({peer, it->number, std::move(theirs), now_us});
  s.waiting.erase(it);
  return true;
}

}  // namespace ge::server
