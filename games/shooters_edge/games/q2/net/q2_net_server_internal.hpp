// Quake II's net server, the parts its files share: the message codes, the limits, the
// sends, drops and rates (`q2sv`) and the calls one file makes into another. Not part of the
// public API (q2_net_server.hpp).
//
// ge:summary Quake II's net server: the codes, sends and cross-file calls of q2_net_server*.cpp
// ge:keywords q2-server net-server-helpers q2sv
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#pragma once

#include "shooters_edge/games/q2/net/q2_net_server.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <utility>

#include "core/deflate.hpp"
#include "core/num.hpp"
#include "core/num_text.hpp"
#include "server/admission.hpp"
#include "server/operator.hpp"
#include "server/rate.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_mvd_dummy.hpp"
#include "shooters_edge/games/q2/net/q2_net_download.hpp"
#include "shooters_edge/games/q2/net/q2_net_server_parts.hpp"
#include "shooters_edge/games/q2/net/q2_pov_record.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_team_info.hpp"
#include "shooters_edge/net/ge_ext.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {
using namespace q2sv;  // NOLINT(google-build-using-namespace): this file's own parts

namespace detail::q2_net_server {
namespace pg = ge::quakec;

constexpr size_t kSignonShare = 700;  // bytes of the signon one answer adds before its prompt
constexpr int kStringCmdsPerPacket = 7;
constexpr double kSignonAnswer_s = 0.1;  // a packet heard in the signon answered this soon
constexpr uint8_t kSvcZPacket = 21;      // a compressed block of messages (35 and 36)
constexpr uint8_t kSvcReconnect = 8;     // a full restart: connect again (`recycle`)
constexpr uint8_t kSvcDisconnect = 7, kSvcPrint = 10, kSvcStuffText = 11, kSvcDownload = 16;
constexpr uint8_t kSvcGeMoves = 124;       // the game's own: the other players' moves
constexpr uint8_t kSvcGeShare = 126;       // the game's own: the easy jump's share
constexpr uint8_t kSvcGeAccountKey = 127;  // the game's own: the logins' key tag
constexpr uint8_t kSvcGeFeel = 122;        // the game's own: the move's feel
constexpr uint8_t kSvcGeBack = 119;        // the game's own: an item taken and when it comes back
constexpr uint8_t kSvcGeArsenal = 118;     // the game's own: the weapons held, the ammunition
constexpr uint8_t kSvcGeMoved = 117;       // the game's own: the newest move through the node run
constexpr uint8_t kSvcGeMatch = 114;       // the game's own: the match's phase (net/ge_ext.hpp)
constexpr uint8_t kSvcGeScores = 115;      // the game's own: every player's frags (net/ge_ext.hpp)
// (112, `kSvcWatched`: the commands of the player a spectator follows: net/ge_ext.hpp)
constexpr size_t kVoiceTickBytes = 1200;  // the voices one client is sent a tick, at most
constexpr size_t kMovesBlockMost = 1200;  // the frame with the moves, at most (under a datagram)
constexpr size_t kLogKept = 512;
// Quake II's reading of a client's `rate`: none 5000 (held to no limit), 0 the least, and 100 up
// to the engine's most (sv_minrate and sv_maxrate, 15000 and 60000 by default, hold it nearer).
constexpr ge::server::RateBounds kRateBounds{
    .none = 5000, .zero = 100, .low = 100, .none_held = false};
constexpr int kRateFrames = 10;
// sv_nodelta 0: the whole frames a client may ask for before it is dropped.
constexpr int kNoDeltaMost = 64;  // the frames whose sizes are summed (a second at 10 Hz)
constexpr int kRateSlots = 60;    // the most: a second at `sv_fps` 60

// The move's feel as svc 122 carries it: a count of 32-bit floats (little-endian) and the floats
// (the top speed, the friction, the air acceleration, the swimmer's share, the water's friction,
// the water jump's speed), then a byte of flags (1 the landing pause, 2 the step climbed in the
// air, 4 no surfacing lift; 8 and 16 the collision set's number, 0 Quake II's own; 32, 64
// and 128 the body's boxes by number, 0 Quake II's own). A knob added
// later goes after the floats so far (and the count grows) or in a spare flag: a client reads the
// floats it knows and passes over the rest.
inline std::vector<uint8_t> q2_feel_message(const ge::classic::Q2Feel& f) {
  const float floats[] = {f.max_speed,  f.friction,       f.air_accelerate,
                          f.swim_scale, f.water_friction, f.water_jump};
  std::vector<uint8_t> b;
  b.push_back(static_cast<uint8_t>(std::size(floats)));
  for (float v : floats) {
    uint32_t u = 0;
    std::memcpy(&u, &v, 4);
    for (int k = 0; k < 4; k++) b.push_back(static_cast<uint8_t>(u >> (8 * k)));
  }
  b.push_back(static_cast<uint8_t>((f.land_pause ? 1 : 0) | (f.air_step ? 2 : 0) |
                                   (f.surface_lift ? 0 : 4) | ((f.collision & 3) << 3) |
                                   ((f.body & 7) << 5)));
  return b;
}

void frame_body(Q2NetServer& s, int64_t now_us);
bool act(Q2NetServer& s, int slot, ge::server::FilterDo action, const std::string& text,
         const std::string& said);
bool judge(Q2NetServer& s, int slot, const ge::server::SettingBans& bans, const std::string& name,
           const std::string& value);
bool judge_userinfo(Q2NetServer& s, int slot);
void ask_settings(Q2NetServer& s, Q2NetClient& c);
void start_signon(Q2NetServer& s, int slot);
std::vector<uint8_t> packed(const Q2NetClient& c, std::vector<uint8_t> msg);
std::string precache_text(const Q2NetServer& s, const Q2NetClient& c, const std::string& count);
void queue_signon(Q2NetServer& s, Q2NetClient& c);
void feed_signon(Q2NetClient& c);
bool same_team(const Q2NetServer& s, int a, int b);
bool hears(const Q2NetServer& s, int talker, int listener, VoiceTo to, int one);
void relay_voice(Q2NetServer& s, int slot, int gen, int seq, const std::vector<uint8_t>& frames);
bool talk_command(Q2NetServer& s, int slot, const std::string& line);
bool filtered(Q2NetServer& s, int slot, const std::string& line);
void answer(Q2NetServer& s, int slot, const std::string& text);
bool player_query(Q2NetServer& s, int slot, const std::vector<std::string>& w,
                  const std::string& line);
bool first_new(Q2NetServer& s, int slot);
void probe(Q2NetServer& s, int slot);
void string_command(Q2NetServer& s, int slot, const std::string& line);
void take_trip(Q2NetServer& s, int slot, double trip);
bool take_userinfo(Q2NetServer& s, int slot, std::string info);
bool took_frame(Q2NetServer& s, int slot, int32_t frame);
void run_command(Q2NetServer& s, int slot, const Q2Cmd& cmd, std::vector<sh::Packet>& packets);
void take_native_move(Q2NetServer& s, int slot, const Q2NativeMove& m,
                      std::vector<sh::Packet>& packets);
bool userinfo_delta(Q2NetServer& s, int slot, gn::Reader& r);
void read_messages(Q2NetServer& s, int slot, const uint8_t* data, size_t size,
                   std::vector<sh::Packet>& packets);
void lag_tick(const Q2NetServer& s, Q2NetClient& c);
int find_client(const Q2NetServer& s, const gn::Address& from, const uint8_t* data, size_t size);
int64_t frame_of(const Q2NetServer& s);
void write_items_back(const Q2NetServer& s, Q2NetClient& c, std::vector<uint8_t>& rel,
                      std::vector<size_t>& ends);
int64_t fast_of(const Q2NetServer& s);
int rate_slots(const Q2NetServer& s, const Q2NetClient& c);
void write_moves(const Q2NetServer& s, int i, std::vector<uint8_t>& b);
int sent_lately(const Q2NetClient& c);
bool moved_since(const Q2NetServer& s, int i, double since);
void send_frames(Q2NetServer& s);
bool lag_place(void* ctx, int shooter, int target, sh::Vec3f& at, sh::Vec3f& mins, sh::Vec3f& maxs);
void record_multiview(Q2NetServer& s);
std::string span_text(double seconds);
std::string padded(const char* label, const std::string& value);

}  // namespace detail::q2_net_server

}  // namespace shooters_edge::net
