// Quake II's multiview relay, the viewers' half, the parts its files share: the message
// codes, a viewer's prints and stuffs, and the calls one file makes into another. Not part of
// the public API (q2_mvd_relay.hpp).
//
// ge:summary Quake II relay's viewers: the codes and cross-file calls of q2_mvd_relay_viewers*.cpp
// ge:keywords mvd relay viewers relay-viewer-helpers
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_mvd_relay_test.cpp
#pragma once

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>

#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/q2/net/q2_mvd_relay.hpp"
#include "shooters_edge/q2/net/q2_mvd_server.hpp"
#include "shooters_edge/q2/net/q2_net.hpp"
#include "shooters_edge/q2/server/q2_mvd2.hpp"
#include "shooters_edge/q2/server/q2_wire.hpp"

namespace shooters_edge::net {
namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace detail::q2_mvd_relay_viewers {
constexpr uint8_t kSvcLayout = 4, kSvcPrint = 10, kSvcStuffText = 11, kSvcServerData = 12,
                  kSvcConfigString = 13, kSvcFrame = 20, kSvcPacketEntities = 18;
constexpr int kPrintLow = 0, kPrintMedium = 1, kPrintHigh = 2, kPrintChat = 3;
constexpr int kStatLayouts = 13, kStatFrags = 14;
constexpr int kCsPlayerSkins = 1312;
constexpr uint8_t kPmFreeze = 4, kPmfNoPrediction = 64;
constexpr uint32_t kEfQuad = 0x8000, kEfPent = 0x10000, kEfFlag1 = 0x40000, kEfFlag2 = 0x80000;
constexpr int kUfOwnFov = 4, kUfMutePlayers = 8, kUfMuteObservers = 16, kUfMuteMisc = 32,
              kUfPlayerFov = 64;

inline uint64_t key_of(gn::Address a, uint16_t qport) {
  a.port = 0;
  return gn::address_hash(a) * 65537u + qport;
}

inline std::string hi(std::string s) {
  for (char& ch : s) ch = static_cast<char>(static_cast<uint8_t>(ch) | 0x80);
  return s;
}

inline void print(Q2Viewer& q, int level, const std::string& text) {
  std::vector<uint8_t> m = {kSvcPrint, static_cast<uint8_t>(level)};
  m.insert(m.end(), text.begin(), text.end());
  m.push_back(0);
  q2_tv_send(q, m);
}

inline void mvd(Q2Viewer& q, const std::string& text, int level = kPrintHigh) {
  print(q, level, "[MVD] " + text + "\n");
}

inline void stuff(Q2Viewer& q, const std::string& text) {
  std::vector<uint8_t> m = {kSvcStuffText};
  m.insert(m.end(), text.begin(), text.end());
  m.push_back(0);
  q2_tv_send(q, m);
}

inline void send_layout(Q2Viewer& q, const std::string& text) {
  std::vector<uint8_t> m = {kSvcLayout};
  m.insert(m.end(), text.begin(), text.end());
  m.push_back(0);
  q2_tv_send(q, m);
}

void command(Q2Relay& r, Q2RelayView& view, Q2Viewer& q, const std::string& line);
void begun(Q2Relay& r, Q2RelayView& view, Q2Viewer& q);
bool pipe_send(void* ctx, const gn::Address& to, const uint8_t* data, size_t size);
int pipe_receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from);
std::unique_ptr<Q2RelayView> make_view(Q2Relay& r, int max_viewers);
void to_face(Q2RelayView& v, const std::vector<uint8_t>& out);
Q2RelayViewer* record_of(Q2Relay& r, const Q2Viewer& q);
Q2TvFace& face_of(Q2Relay& r, Q2RelayViewer& rec);
Q2Viewer* viewer_of(Q2Relay& r, Q2RelayViewer& rec);
bool level_of(const Q2Channel& c, sv::Mvd2Level& level);
std::string player_name(const sv::Mvd2Level& level, int slot);
bool playing(const sv::Mvd2Level& level, int slot);
int players_in(const sv::Mvd2Level& level);
std::vector<const Q2Channel*> listed_channels(const Q2Relay& r);
int spectators_on(const Q2Relay& r, int chan);
int most_followed(const Q2Relay& r, int chan);
std::string chooser(const Q2Relay& r, const Q2RelayViewer& rec);
const char* yes_no(bool b);
std::string menu(const Q2Relay& r, const Q2RelayViewer& rec);
std::string clients(Q2Relay& r, const Q2RelayViewer& rec);
std::string scoreboard(const Q2Channel& c);
void draw(Q2Relay& r, Q2RelayViewer& rec);
void touch(const Q2Relay& r, uint64_t key, int chan, uint8_t& type, uint16_t& flags,
           int16_t* stats);
void stats_hack(const Q2Relay& r, int pov, int observer, const sv::Q2PlayerState& seen,
                sv::Q2PlayerState& p);
void filter_version(const Q2Relay& r, int level, std::string& text);
std::unique_ptr<Q2RelayView> view_of(Q2Relay& r, Q2Channel& c, uint64_t key, int target);
void announce(Q2Relay& r, const Q2RelayViewer& who, int chan, const std::string& text);
void enter(Q2Relay& r, uint64_t key, int chan, int target);
void retarget(Q2RelayViewer& rec, int target);
void ask_move(Q2Relay& r, uint64_t key, int chan, int target, bool same);
void chase(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, int slot, const sv::Mvd2Level& level);
int step_player(const sv::Mvd2Level& level, int from, int dir, const std::vector<int>* only);
void follow(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, const std::vector<std::string>& w);
bool wildcard(const std::string& pat, const std::string& s, size_t p = 0, size_t i = 0);
void autofollow(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, const std::vector<std::string>& w);
void talk(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, std::string text);
void fwd(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, const std::string& line);
void set_uf(Q2RelayViewer& rec, Q2Viewer& q);
void cursor(Q2Relay& r, Q2RelayViewer& rec, int dir);
void join(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q, int chan);
void step_fov(Q2RelayViewer& rec);
void use(Q2Relay& r, Q2RelayViewer& rec, Q2Viewer& q);
void room_start(Q2Relay& r);
void room_tick(Q2Relay& r);

}  // namespace detail::q2_mvd_relay_viewers

}  // namespace shooters_edge::net
