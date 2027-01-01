// THE PROXY TRIAL (proxy.hpp): a game's client and server through a near and a far proxy on the
// simulated network, the loss and the delay on the proxies' link only. The client sends a 24-byte
// command at 60 Hz and the server a 400-byte snapshot at 20 Hz, each much like the last (most of a
// real game's datagrams are); the trial counts what each end sent and got and the link's bytes
// each way. The first second sets the session up and is not counted. With `record`, both proxies
// record what they pass and the game's ends keep what they got, to hold the files against.
//
// THE JOINS TRIAL: several players behind one near proxy join a server a little after each other,
// the way the classic games do it: the server has a list of large things to say, and says the next
// one only when the player has answered the last, each side saying its last word again until it
// hears back. So one datagram that can never pass holds a player for good. The things' sizes go
// down from the largest datagram there is, a byte at a time.
//
// ge:summary The proxy trial: a client and server through a near and far proxy over a lossy link
// ge:keywords join joining signon players stuck largest-datagram
// ge:keywords proxy trial loss repeat pack link bytes simulated-network
// ge:skill net
// ge:test tests/proxy_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ge::proxy {

struct TrialConfig {
  double loss = 0;         // on the proxies' link, each way
  double latency_ms = 40;  // the proxies' link, one way
  double burst = 1;        // the loss's mean run (1: independent)
  int repeat = 1;          // both proxies' copies
  bool pack = false;       // both proxies pack
  bool code = false;       // both proxies code (link_code.hpp), packing when coding does not pay
  int seconds = 20;        // counted
  uint32_t seed = 5;
  bool allowed = true;  // the server on the far proxy's allow list
  bool record = false;  // both proxies record what they pass (record.hpp)
};

struct TrialResult {
  int sent_up = 0, got_up = 0, sent_down = 0, got_down = 0;
  uint64_t payload_up = 0, payload_down = 0;  // the game's bytes sent
  uint64_t link_up = 0, link_down = 0;        // the proxies' link's bytes, every frame
  std::string refused;                        // the far proxy's words, when it refused
  // With `record`: each proxy's file, and every datagram the game's two ends got, in order.
  std::vector<uint8_t> near_file, far_file;
  std::vector<std::vector<uint8_t>> client_got, server_got;
  int server_sent = 0;  // every snapshot, counted or not
};

TrialResult run_proxy_trial(const TrialConfig& c);

struct JoinsConfig {
  int players = 6;
  int apart_ms = 700;  // between one player's start and the next
  int things = 48;     // what the server says to each, one answered before the next
  double loss = 0;     // on the proxies' link, each way
  double latency_ms = 20;
  int repeat = 1;
  bool pack = false;
  bool code = false;
  int seconds = 30;
  uint32_t seed = 5;
};

struct JoinsResult {
  int joined = 0;              // players who heard everything, each byte as it was said
  int wrong = 0;               // datagrams that arrived other than they were sent
  std::vector<int> heard;      // how many things each player got to
  std::vector<double> took_s;  // how long each took to join, 0 when they never did
};

JoinsResult run_proxy_joins(const JoinsConfig& c);
// The share of the game's datagrams lost, both ways.
double trial_lost(const TrialResult& r);

}  // namespace ge::proxy
