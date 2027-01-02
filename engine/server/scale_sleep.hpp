// A GAME ASLEEP (docs/servers.md § Nothing runs until somebody joins): no server of it runs, and
// the front (scale_front.hpp) answers on its port as if one did. Browsers, masters and hubs are
// answered with what a real server said; a join that has passed the game's challenge is a WAKE:
// the scaler starts a server, the join is held, and handed over when the server is up.
//
// WHAT IT KNOWS OF A GAME is data, the game's SleepTalk (server.hpp): the questions strangers ask,
// how a join begins and how a player is turned away. The answers are LEARNED: a server is run for
// a moment with nobody on it, asked each question, and its words kept (and its reports to the
// masters, sent again in its name while it sleeps). So a game writes no second set of answers,
// and they cannot drift from the server's own. The engine's own protocol needs no data at all.
//
// WHO MAY WAKE ONE. An address that got a number from us and brings it back: one that is forged
// never sees the number. A game whose join has no challenge wakes on the join alone, which starts
// one server at most, since nobody then fills it. One wake an address every kWakeUs.
//
// WHAT A FORGED ADDRESS GETS: answers no larger than the game's server would send, a few a second
// to one host and kSaidPerS to all.
//
// No socket here: every call is handed a datagram and says what to send. The clock is the caller's.
//
// ge:summary A game with no server running: questions answered, a join held until one is up
// ge:keywords server scaling sleep asleep wake on-demand facade learned-answers challenge refusal
// ge:keywords sleep_hear sleep_probe sleep_learn joiner heartbeat master spoof throttle
// ge:skill net
// ge:test tests/server_scale_sleep_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/status.hpp"
#include "server/server.hpp"

namespace ge::server {

constexpr int64_t kWakeUs = 10'000'000;      // between two wakes by one address
constexpr int64_t kJoinHeldUs = 20'000'000;  // a join held longer is let go
constexpr int64_t kBeatUs = 300'000'000;     // a master is told again this often
constexpr int64_t kLearnAgainUs = 60'000'000;
constexpr int kSaidPerS = 200;  // answers a second, every address together

// A datagram to send: to the public side (`to` a peer), or to the server as if from `to`.
struct SleepOut {
  net::Address to;
  std::string bytes;
  bool inward = false;
};

// A join that waits for a server.
struct Joiner {
  net::Address peer;
  std::string words;     // the join as it came
  uint32_t number = 0;   // the challenge we gave (`plain`: none)
  bool packed = false;   // `words` are unpacked: packed again for the server
  bool plain = false;    // handed over as it is
  bool own = false;      // the engine's own protocol's
  int64_t since_us = 0;  // when it was first held
  int64_t heard_us = 0;  // when it was last said
  int64_t asked_us = 0;  // when the new server was asked for its number (0: not yet)
};

struct Sleeper {
  const SleepTalk* talk = nullptr;  // null: this game cannot sleep
  // The protocol number a status question carries, the game's own (ServerGame::protocol), which
  // need not be the one its players join with (SleepTalk::protocol). 0: that one.
  uint32_t status_protocol = 0;
  uint64_t secret = 0;  // shared with the servers, so they take our challenges
  // Why no server can start now, as the player reads it: the joins that wait are turned away with
  // it. "": one may.
  std::string refusal;

  // Learned, and in use; learned again beside that while a server runs with nobody on it, since a
  // server may not know all of its answers in its first moments.
  struct Known {
    std::vector<std::vector<std::string>> said;  // by question, each answer's datagrams
    std::vector<std::string> challenge_said;     // by form of the question
    bool has_status = false;
    net::Status status;
  };
  Known known, fresh;
  bool learned = false;
  int64_t learned_us = 0;
  int rounds = 0;   // how often everything was asked
  size_t step = 0;  // the question being asked of the server
  int64_t asked_us = 0;
  uint64_t cookie = 0;
  struct Beat {
    net::Address to;
    std::string bytes;
    int64_t sent_us = 0;
  };
  std::vector<Beat> beats;     // what the server told each master, unasked
  std::vector<Beat> farewell;  // its last words to them, sent when the port goes

  std::vector<Joiner> waiting;
  // Joins handed over a moment ago: one said again still carries our number, not the server's.
  struct Handed {
    net::Address peer;
    uint32_t ours = 0;
    std::string theirs;
    int64_t at_us = 0;
  };
  std::vector<Handed> handed;
  struct Recent {
    net::Address host;
    int64_t at_us = 0;
    int said = 0;
  };
  std::array<Recent, 256> recent{};  // the answers one host had this second, by its hash
  std::array<Recent, 64> woke{};     // who woke one, and when
  int64_t second_us = 0;
  int said_now = 0;
  uint64_t answered = 0, throttled = 0;
};

// The address the questions come from as the server sees it; no peer has it.
net::Address sleep_probe_address();

// What the sleeper answers: everything while no server is up; only joins and what leads to one
// while the port is not on show; only a join that carries a number of ours while a server is up.
enum class SleepTakes : uint8_t { all, joins, ours };

// A stranger's datagram. True when it was the sleeper's to take (answered, held or dropped for
// cause); false: it is the server's, or no question of this game's.
bool sleep_hear(Sleeper& s, SleepTakes takes, const uint8_t* data, size_t size,
                const net::Address& from, int64_t now_us, std::vector<SleepOut>& out);
// Whether a datagram is a join, the game's or the engine's own.
bool sleep_join(const Sleeper& s, const uint8_t* data, size_t size);
// Whether a datagram is a question a browser or a master asks, the game's or the engine's own.
bool sleep_asks(const Sleeper& s, const uint8_t* data, size_t size);
// Whether a join waits for a server.
bool sleep_wanted(const Sleeper& s);

// LEARNING, with a server up and nobody on it: called a few times a second; the questions go to
// `out` inward, the answers come back through sleep_learn. True when everything is known. They
// are asked a second time at once and then every kLearnAgainUs, the old answers in use until the
// new ones are all there.
bool sleep_probe(Sleeper& s, int64_t now_us, std::vector<SleepOut>& out);
void sleep_learn(Sleeper& s, const uint8_t* data, size_t size);
// Everything forgotten, to be learned again (the settings changed).
void sleep_forget(Sleeper& s);
// What `from`'s server answers taken for this port's own until a server of its own has run: two of
// one game differ in the number that ends their name (" #2"; the first has none).
void sleep_borrow(Sleeper& s, int slot, const Sleeper& from, int from_slot);
// What the server said unasked to a master: kept to say again. `last`: a server that ends says it,
// so it is kept for when the whole port goes (true when `to` is a master it has told before).
bool sleep_beat(Sleeper& s, const net::Address& to, const uint8_t* data, size_t size,
                int64_t now_us, bool last);

// Called a few times a second. `room`: a server with room is up, and the waiting joins are handed
// to it. `up`: one is, and tells the masters itself; else they are told again here. Joins nobody
// repeats are let go.
void sleep_step(Sleeper& s, bool up, bool room, int64_t now_us, std::vector<SleepOut>& out);
// The server's answer to a waiting join's question for a number: the join goes in with it. False:
// it was not one.
bool sleep_number(Sleeper& s, const net::Address& peer, const uint8_t* data, size_t size,
                  int64_t now_us, std::vector<SleepOut>& out);

}  // namespace ge::server
