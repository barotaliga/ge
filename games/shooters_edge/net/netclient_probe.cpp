// THE NETWORK CLIENTS LINKED ALONE (`se_netclient_probe`, games/shooters_edge/CMakeLists.txt): a
// program built against each game's network client library and the engine's libraries only, as
// the standalone bots (`sebot`) are, so a client that reaches past its library (a window, a HUD,
// a recording, a server) fails the build. It runs as a test: Quake III Arena's client end asks a
// server for a challenge through the send it was started with; Quake's names its calls.
// voice: agent (a test program: its errors land in the test's log, read by agents)
//
// ge:summary Links each game's network client alone and drives its handshake's first step
// ge:keywords netclient network-client sebot headless link-check probe client-end handshake
// ge:skill net shooter
#include <cstdio>
#include <span>
#include <string>
#include <vector>

#include "net/address.hpp"

#if SE_PROBE_Q1
#include "shooters_edge/q1/net/qw_client.hpp"
#endif
#if SE_PROBE_Q2
#include "shooters_edge/q2/net/q2_client.hpp"
#endif
#if SE_PROBE_Q3
#include "shooters_edge/q3/net/q3_net_client.hpp"
#endif

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
  if (ok) return;
  std::fprintf(stderr,
               "se_netclient_probe: %s failed; next: read the client's file named in "
               "games/shooters_edge/CMakeLists.txt's se_netclient lists\n",
               what);
  failures++;
}

}  // namespace

int main() {
  int games = 0;
#if SE_PROBE_Q1
  {
    namespace sn = shooters_edge::net;
    // Every call a joining program makes, linked from the library alone.
    void (*start)(sn::QwClientEnd&, ge::net::Transport&, const ge::net::Address&,
                  const sn::ClientConfig&, double) = &sn::client_start;
    void (*tick)(sn::QwClientEnd&, int64_t) = &sn::client_tick;
    void (*command)(sn::QwClientEnd&, const std::string&) = &sn::client_command;
    expect(start != nullptr && tick != nullptr && command != nullptr, "Quake's client calls");
    sn::QwClientEnd end;
    expect(end.record == nullptr, "Quake's client end starts with no recording");
    games++;
  }
#endif
#if SE_PROBE_Q2
  {
    namespace sn = shooters_edge::net;
    void (*start)(sn::Q2ClientEnd&, ge::net::Transport&, const ge::net::Address&,
                  const sn::Q2ClientConfig&, double) = &sn::q2_client_start;
    void (*tick)(sn::Q2ClientEnd&, int64_t) = &sn::q2_client_tick;
    void (*command)(sn::Q2ClientEnd&, const std::string&) = &sn::q2_client_command;
    void (*stop)(sn::Q2ClientEnd&) = &sn::q2_client_stop;
    expect(start != nullptr && tick != nullptr && command != nullptr && stop != nullptr,
           "Quake II's client calls");
    sn::Q2ClientEnd end;
    expect(end.cfg.into == nullptr, "Quake II's client end reads into its own recording");
    games++;
  }
#endif
#if SE_PROBE_Q3
  {
    namespace sn = shooters_edge::net;
    sn::Q3ClientEnd end;
    std::vector<std::vector<uint8_t>> sent;
    sn::q3_client_start(end, {}, [&sent](const ge::net::Address&, std::span<const uint8_t> d) {
      sent.emplace_back(d.begin(), d.end());
    });
    ge::net::Address server;
    expect(ge::net::parse_address("127.0.0.1:27960", server), "an address parsed");
    sn::q3_client_connect(end, server, 0);
    sn::q3_client_frame(end, 0);
    const std::string first = sent.empty() ? "" : std::string(sent[0].begin(), sent[0].end());
    expect(first.find("getchallenge") != std::string::npos,
           "Quake III Arena's client asking for a challenge");
    games++;
  }
#endif
  std::printf("se_netclient_probe: %s (%d game clients linked alone)\n",
              failures == 0 ? "ok" : "FAILED", games);
  return failures == 0 ? 0 : 1;
}
