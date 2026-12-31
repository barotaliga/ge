// The scripted QuakeWorld client, the parts its files share (qw_client.hpp): the names its files
// use and the calls one file makes into another. Not part of the public API.
//
// ge:summary The scripted QuakeWorld client: the calls qw_client*.cpp make into each other
// ge:keywords qw-client client-steps
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_framemove.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "net/voice_trial.hpp"
#include "quakec/text.hpp"
#include "shooter/settings.hpp"
#include "shooter/usercmd.hpp"
#include "shooters_edge/classic/protocol/lag_turn.hpp"
#include "shooters_edge/classic/protocol/stuff_filter.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q1/net/qw_mapsum.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "vfs/map_pack.hpp"

namespace shooters_edge::net {
// Through the node, the classic packet with nothing to carry goes at most this often (s).
constexpr double kQuietClassicS = 0.05;

namespace pg = ge::quakec;

namespace wd = ge::classic::content;

namespace cp = ge::classic::protocol;

namespace detail::qw_client {
constexpr double kRetry = 1.0;       // s between connectionless retries
constexpr double kChunkRetry = 0.5;  // s before a chunk is asked for again
constexpr int kChunksPerTick = 30;   // chunks asked for in one packet (a stock client's default)
constexpr size_t kChunkAsksBytes = 1024;  // the most a packet's chunk asks fill
constexpr size_t kChunkOobMin = 100;      // an out-of-band chunk is longer (1044 bytes)

uint32_t version_sum(const std::string& map, const std::vector<uint8_t>& bsp);
// The map's version (qw_client_maps.cpp): the one the first `prespawn` sends chosen; a version
// fetched taken (false: not the one the server wants); the player's map sites asked for the map
// (`version`: for the server's version of one he has; false: none to ask, or asked before); what
// they gave taken.
void choose_map_version(QwClientEnd& c);
bool take_version(QwClientEnd& c, const std::vector<uint8_t>& bsp);
bool ask_map_sources(QwClientEnd& c, bool version);
void take_source_version(QwClientEnd& c, const ge::shooter::MapRepoFetch& done);
void next_content_or_prespawn(QwClientEnd& c);
std::vector<uint8_t> game_file(const QwClientEnd& c, const std::string& path);
bool has_file(const QwClientEnd& c, const std::string& path);
bool plain_name(const std::string& n, bool slash = false);
wd::WebConfig web_config(const QwClientEnd& c);
void start_skins(QwClientEnd& c);
void take_map_repo(QwClientEnd& c);
void step_web(QwClientEnd& c);
void download_chunk(QwClientEnd& c, int chunk, const uint8_t* data);
void on_download(QwClientEnd& c, const SvcMsg& m);
void send_upload_block(QwClientEnd& c);
// A stuffed text: its whole lines run, the rest held for the next piece in the packet;
// `end_stufftext` runs what is held when the packet ends.
void on_stufftext(QwClientEnd& c, const std::string& text);
void end_stufftext(QwClientEnd& c);
void run_stuffed(QwClientEnd& c);
std::string refusal_words(const QwClientEnd& c, const std::string& why);
void on_list(QwClientEnd& c, const SvcMsg& m, bool models);
void on_entities(QwClientEnd& c, gn::Reader& r, bool delta);
bool native_frame(QwClientEnd& c);
sh::MoveType move_type_of(const PlayerState& p);
void read_payload(QwClientEnd& c, const uint8_t* data, size_t size, size_t at);
void speak(QwClientEnd& c, int samples);
void command_packet(QwClientEnd& c, const gn::Address& from, const uint8_t* data, size_t size);
void read_oob(QwClientEnd& c, const uint8_t* data, size_t size);
void read_told_move(QwClientEnd& c);
std::string hex32(uint32_t v);
void send_connect(QwClientEnd& c);

}  // namespace detail::qw_client

}  // namespace shooters_edge::net
