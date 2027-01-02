// The UDP sockets over each OS's API (os_socket.hpp).
//
// ge:summary UDP sockets over BSD sockets and Winsock; the OS's entropy
// ge:keywords net udp socket winsock sendto recvfrom limited-broadcast directed-broadcast
// ge:keywords getifaddrs lan-broadcast ehostunreach
// ge:skill net
// ge:test tests/net_udp_socket_test.cpp
#include "net/udp_socket.hpp"

#include <cstdlib>
#include <cstring>
#include <future>
#include <random>
#include <vector>

#include "net/os_socket.hpp"

#if !defined(_WIN32)
#include <ifaddrs.h>
#include <net/if.h>
#endif

namespace ge::net {

using namespace os;

bool udp_open(UdpSocket& s, const Address& bind, std::string* error) {
  udp_close(s);
  sockaddr_storage sa;
  SockLen len = 0;
  if (!startup()) {
    if (error) *error = "WSAStartup failed: Winsock 2.2 is not available";
    return false;
  }
  if (!to_sockaddr(bind, sa, len)) {
    if (error) *error = "udp_open: " + to_string(bind) + " is not an IPv4 or IPv6 address";
    return false;
  }
  const Handle h = ::socket(sa.ss_family, SOCK_DGRAM, IPPROTO_UDP);
  if (!valid(h)) {
    if (error) *error = os_error("socket()", last_error());
    return false;
  }
  const auto handle = static_cast<intptr_t>(h);
  keep_from_children(h);
  v6_only(h, sa);
  allow_broadcast(h, sa);
  const bool nonblocking = set_nonblocking(h);
  if (!nonblocking || ::bind(h, reinterpret_cast<const sockaddr*>(&sa), len) != 0) {
    if (error)
      *error = os_error(nonblocking ? "bind() to " : "set non-blocking", last_error()) +
               (nonblocking ? " at " + to_string(bind) : "");
    close_handle(handle);
    return false;
  }
  s.handle = handle;
  s.local = local_of(h);
  return true;
}

void udp_close(UdpSocket& s) {
  if (s.handle != -1) close_handle(s.handle);
  s.handle = -1;
  s.local = Address{};
}

bool udp_route(const Address& to, Address& own) {
  sockaddr_storage sa;
  SockLen len = 0;
  Address at = to;
  if (at.port == 0) at.port = 9;
  if (!startup() || !to_sockaddr(at, sa, len)) return false;
  const Handle h = ::socket(sa.ss_family, SOCK_DGRAM, IPPROTO_UDP);
  if (!valid(h)) return false;
  const bool ok = ::connect(h, reinterpret_cast<const sockaddr*>(&sa), len) == 0;
  if (ok) own = local_of(h);
  own.port = 0;
  close_handle(static_cast<intptr_t>(h));
  return ok;
}

bool udp_wait(std::span<const UdpSocket* const> sockets, int wait_ms, std::vector<uint8_t>* ready) {
  std::vector<pollfd> fds;
  fds.reserve(sockets.size());
  for (const UdpSocket* s : sockets) {
    if (s->handle == -1) continue;
    pollfd p{};
    p.fd = handle_of(s->handle);
    p.events = POLLIN;
    fds.push_back(p);
  }
#if defined(_WIN32)
  if (fds.empty()) Sleep(static_cast<DWORD>(wait_ms));
  const bool any = !fds.empty() && WSAPoll(fds.data(), static_cast<ULONG>(fds.size()), wait_ms) > 0;
#else
  const bool any = ::poll(fds.data(), static_cast<nfds_t>(fds.size()), wait_ms) > 0;
#endif
  if (ready != nullptr) {
    ready->assign(sockets.size(), 0);
    size_t n = 0;
    for (size_t i = 0; i < sockets.size(); i++)
      if (sockets[i]->handle != -1) (*ready)[i] = any && fds[n++].revents != 0 ? 1 : 0;
  }
  return any;
}

namespace {

bool limited_broadcast(const Address& a) {
  return a.family == Family::ipv4 && a.bytes[0] == 255 && a.bytes[1] == 255 && a.bytes[2] == 255 &&
         a.bytes[3] == 255;
}

// Each up IPv4 interface's own broadcast (its subnet's, as 192.168.0.255), loopback left out.
std::vector<Address> directed_broadcasts(uint16_t port) {
  std::vector<Address> out;
#if !defined(_WIN32)
  ifaddrs* list = nullptr;
  if (::getifaddrs(&list) != 0) return out;
  for (const ifaddrs* i = list; i != nullptr; i = i->ifa_next) {
    if (i->ifa_addr == nullptr || i->ifa_addr->sa_family != AF_INET) continue;
    if ((i->ifa_flags & IFF_UP) == 0 || (i->ifa_flags & IFF_LOOPBACK) != 0 ||
        (i->ifa_flags & IFF_BROADCAST) == 0 || i->ifa_broadaddr == nullptr ||
        i->ifa_broadaddr->sa_family != AF_INET)
      continue;
    sockaddr_storage b{};
    std::memcpy(&b, i->ifa_broadaddr, sizeof(sockaddr_in));
    Address a = from_sockaddr(b);
    a.port = port;
    bool known = false;
    for (const Address& k : out) known = known || k == a;
    if (!known && !limited_broadcast(a)) out.push_back(a);
  }
  ::freeifaddrs(list);
#else
  (void)port;  // Windows sends the limited broadcast out of every interface itself
#endif
  return out;
}

bool send_one(UdpSocket& s, const Address& to, const uint8_t* data, size_t size,
              std::string* error);

}  // namespace

// THE LIMITED BROADCAST (255.255.255.255): macOS refuses it on a socket bound to no interface
// (EHOSTUNREACH), and other systems send it out of one interface alone. Sent instead to each
// interface's own broadcast, so a LAN probe reaches every subnet the machine is on; the limited
// one only when the machine has none (no network, or Windows, which sends it everywhere itself).
bool udp_send(UdpSocket& s, const Address& to, const uint8_t* data, size_t size,
              std::string* error) {
  if (limited_broadcast(to)) {
    const std::vector<Address> each = directed_broadcasts(to.port);
    bool any = false;
    for (const Address& b : each) any = send_one(s, b, data, size, error) || any;
    if (any) return true;
  }
  return send_one(s, to, data, size, error);
}

namespace {

bool send_one(UdpSocket& s, const Address& to, const uint8_t* data, size_t size,
              std::string* error) {
  sockaddr_storage sa;
  SockLen len = 0;
  if (s.handle == -1 || !to_sockaddr(to, sa, len)) {
    if (error)
      *error = "udp_send to " + to_string(to) + ": the socket is closed or the family wrong";
    return false;
  }
#if defined(_WIN32)
  const int sent = ::sendto(static_cast<SOCKET>(s.handle), reinterpret_cast<const char*>(data),
                            static_cast<int>(size), 0, reinterpret_cast<const sockaddr*>(&sa), len);
#else
  const auto sent = ::sendto(static_cast<int>(s.handle), data, size, 0,
                             reinterpret_cast<const sockaddr*>(&sa), len);
#endif
  if (sent < 0 || static_cast<size_t>(sent) != size) {
    if (error) *error = os_error("sendto()", last_error());
    return false;
  }
  return true;
}

}  // namespace

int udp_receive(UdpSocket& s, uint8_t* buffer, size_t capacity, Address& from) {
  if (s.handle == -1) return -1;
  while (true) {
    sockaddr_storage sa;
    SockLen len = sizeof sa;
#if defined(_WIN32)
    const int got =
        ::recvfrom(static_cast<SOCKET>(s.handle), reinterpret_cast<char*>(buffer),
                   static_cast<int>(capacity), 0, reinterpret_cast<sockaddr*>(&sa), &len);
#else
    const auto got = ::recvfrom(static_cast<int>(s.handle), buffer, capacity, 0,
                                reinterpret_cast<sockaddr*>(&sa), &len);
#endif
    if (got >= 0) {
      from = from_sockaddr(sa);
      return static_cast<int>(got);
    }
    if (unreachable(last_error())) continue;
    return -1;  // nothing waiting (or an error a retry next frame meets again)
  }
}

uint64_t os_entropy() {
  std::random_device rd;
  return static_cast<uint64_t>(rd()) << 32 | rd();
}

bool resolve_ipv4(std::string_view text, uint16_t port, Address& out, std::string* error) {
  std::string host(text);
  const size_t colon = host.rfind(':');
  if (colon != std::string::npos) {
    const std::string digits = host.substr(colon + 1);
    char* end = nullptr;
    const unsigned long p = std::strtoul(digits.c_str(), &end, 10);
    if (digits.empty() || *end != 0 || p == 0 || p > 65535) {
      if (error) *error = "'" + std::string(text) + "' has no port a resolver reads (1..65535)";
      return false;
    }
    port = static_cast<uint16_t>(p);
    host.resize(colon);
  }
  if (!startup()) {
    if (error) *error = "WSAStartup failed: Winsock 2.2 is not available";
    return false;
  }
  addrinfo hints;
  std::memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  addrinfo* found = nullptr;
  const int r = getaddrinfo(host.c_str(), nullptr, &hints, &found);
  if (r != 0 || found == nullptr) {
    if (error) *error = "'" + host + "' does not resolve to an IPv4 address";
    return false;
  }
  sockaddr_storage sa;
  std::memset(&sa, 0, sizeof sa);
  std::memcpy(&sa, found->ai_addr, found->ai_addrlen < sizeof sa ? found->ai_addrlen : sizeof sa);
  freeaddrinfo(found);
  out = from_sockaddr(sa);
  out.port = port;
  return true;
}

std::vector<Resolved> resolve_ipv4_all(const std::vector<std::string>& words, uint16_t port) {
  std::vector<Resolved> out(words.size());
  std::vector<std::future<void>> asking;
  for (size_t i = 0; i < words.size(); i++) {
    Resolved& r = out[i];
    r.ok = parse_address(words[i], r.address);
    if (r.ok) continue;
    const std::string& word = words[i];
    asking.push_back(std::async(std::launch::async, [&r, &word, port] {
      r.ok = resolve_ipv4(word, port, r.address, &r.error);
    }));
  }
  for (std::future<void>& a : asking) a.get();
  return out;
}

bool host_addresses(std::string& name, std::string& canonical, std::vector<HostAddress>& out,
                    bool ipv6, std::string* error) {
  out.clear();
  canonical.clear();
  char host[256] = {};
  if (!startup() || gethostname(host, sizeof host - 1) != 0) {
    if (error) *error = "Couldn't get system host name";
    return false;
  }
  name = host;
  addrinfo hints;
  std::memset(&hints, 0, sizeof hints);
  hints.ai_family = ipv6 ? AF_UNSPEC : AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  hints.ai_flags = AI_CANONNAME;
  addrinfo* found = nullptr;
  const int r = getaddrinfo(host, nullptr, &hints, &found);
  if (r != 0 || found == nullptr) {
    if (error) *error = "Couldn't resolve " + name + ": " + gai_strerror(r);
    return false;
  }
  if (found->ai_canonname != nullptr) canonical = found->ai_canonname;
  for (const addrinfo* a = found; a != nullptr; a = a->ai_next) {
    sockaddr_storage sa;
    std::memset(&sa, 0, sizeof sa);
    std::memcpy(&sa, a->ai_addr, a->ai_addrlen < sizeof sa ? a->ai_addrlen : sizeof sa);
    HostAddress h;
    h.address = from_sockaddr(sa);
    char back[NI_MAXHOST] = {};
    if (getnameinfo(a->ai_addr, static_cast<SockLen>(a->ai_addrlen), back, sizeof back, nullptr, 0,
                    NI_NAMEREQD) == 0)
      h.reverse = back;
    out.push_back(std::move(h));
  }
  freeaddrinfo(found);
  return true;
}

std::string showip_text(const std::string& canonical, const std::vector<HostAddress>& addresses,
                        const std::vector<std::pair<std::string, Address>>& sockets) {
  std::string out;
  if (!canonical.empty()) out += "Hostname: " + canonical + "\n";
  for (const HostAddress& h : addresses) {
    Address bare = h.address;
    bare.port = 0;
    std::string text = to_string(bare);
    if (const size_t colon = text.rfind(":0");
        colon != std::string::npos && colon + 2 == text.size())
      text.resize(colon);  // the address alone
    if (bare.family == Family::ipv6 && text.size() > 1 && text.front() == '[')
      text = text.substr(1, text.find(']') - 1);
    out += (bare.family == Family::ipv6 ? "IP6     : " : "IP      : ") + text;
    if (!h.reverse.empty()) out += " (" + h.reverse + ")";
    out += "\n";
  }
  for (const auto& [what, at] : sockets) out += what + " socket bound to " + to_string(at) + "\n";
  return out;
}

}  // namespace ge::net
