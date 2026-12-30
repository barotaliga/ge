// The TV node that shows a watched server to browsers (tv_pages.hpp).
//
// ge:summary The pages' TV node opened, stepped and closed: ports, source, masters
// ge:keywords tv pages browser websocket watch hub source status masters
// ge:skill net replay
// ge:test tests/shooters_edge_q2_tv_face_test.cpp tests/shooters_edge_q3_tv_relay_test.cpp
#include "shooters_edge/net/tv_pages.hpp"

#include <algorithm>
#include <chrono>

#include "net/node.hpp"
#include "net/packet.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {
constexpr uint32_t kListedVersion = 1;
}

uint64_t tv_pages_seed() {
  return static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
}

bool tv_pages_open(TvPages& p, const gn::Address& bind, const TvPagesConfig& config,
                   std::string& error) {
  if (!gn::open_udp_transport(p.port, bind, &error)) return false;
  if (config.web_port != 0) {
    gn::Address at = bind;
    at.port = config.web_port;
    if (!ge::tv::tv_web_listen(p.web, at, error)) {
      gn::close_transport(p.port);
      return false;
    }
  }
  tv_pages_start(p, config);
  return true;
}

void tv_pages_start(TvPages& p, const TvPagesConfig& config) {
  ge::tv::Config c;
  c.name = config.name;
  c.delay_ms = static_cast<int64_t>(config.delay_s * 1000);
  ge::tv::tv_host_init(p.host, c, p.port, std::clamp(config.windows, 1, 32), config.seed);
  p.host.source = config.source;
  p.host.public_protocol = gn::protocol_id("shooters_edge", 1);
  if (p.web.listener.handle >= 0) p.host.web = &p.web;
  if (!config.masters.empty())
    ge::tv::tv_host_list(p.host, config.masters, kListedVersion, config.seed + 1);
}

void tv_pages_update(TvPages& p, int64_t now_us) { ge::tv::tv_host_update(p.host, now_us); }

std::string tv_pages_status(const TvPages& p) {
  return std::to_string(ge::tv::tv_viewer_count(p.host.tv)) + " on pages and in windows";
}

void tv_pages_close(TvPages& p, int64_t now_us) {
  ge::tv::tv_host_unlist(p.host, now_us);
  if (p.host.web != nullptr) ge::tv::tv_web_close(p.web);
  gn::close_transport(p.port);
}

}  // namespace shooters_edge::net
