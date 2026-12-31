// The sounds a hosted client game starts, handed from the screen to the stream's reader
// (q3_hosted_sounds.hpp).
//
// ge:summary The sounds a hosted Quake III Arena client game starts, by stream, kept a second
// ge:keywords q3 hosted-sounds mod-sounds cgame-sounds
// ge:skill audio shooter
// ge:test tests/shooters_edge_q3_hosted_sounds_test.cpp
#include "shooters_edge/games/q3/client/q3_hosted_sounds.hpp"

#include <algorithm>
#include <mutex>

namespace shooters_edge::client {

namespace {

constexpr auto kHeldFor = std::chrono::seconds(1);

struct Hosted {
  const net::Q3ServerStream* stream = nullptr;
  Q3HostedClock::time_point drawn;
  std::vector<Q3HostedSound> waiting;
};

struct Book {
  std::mutex lock;
  std::vector<Hosted> streams;
};

Book& book() {
  static Book b;
  return b;
}

Hosted* find(Book& b, const net::Q3ServerStream* stream) {
  for (Hosted& h : b.streams)
    if (h.stream == stream) return &h;
  return nullptr;
}

}  // namespace

void q3_hosted_sounds_give(const net::Q3ServerStream* stream, std::span<const Q3HostedSound> sounds,
                           Q3HostedClock::time_point now) {
  Book& b = book();
  const std::lock_guard<std::mutex> hold(b.lock);
  // A stream not drawn for a while is forgotten (its reader may be gone, its address reused).
  std::erase_if(b.streams, [&](const Hosted& h) { return now - h.drawn > kHeldFor; });
  Hosted* h = find(b, stream);
  if (h == nullptr) {
    h = &b.streams.emplace_back();
    h->stream = stream;
  }
  h->drawn = now;
  h->waiting.insert(h->waiting.end(), sounds.begin(), sounds.end());
  // A reader that stopped reading leaves no pile behind: a second of a busy match at most.
  constexpr size_t kMost = 256;
  if (h->waiting.size() > kMost)
    h->waiting.erase(h->waiting.begin(),
                     h->waiting.begin() + static_cast<std::ptrdiff_t>(h->waiting.size() - kMost));
}

void q3_hosted_sounds_end(const net::Q3ServerStream* stream) {
  Book& b = book();
  const std::lock_guard<std::mutex> hold(b.lock);
  std::erase_if(b.streams, [&](const Hosted& h) { return h.stream == stream; });
}

bool q3_hosted_sounds_on(const net::Q3ServerStream* stream, Q3HostedClock::time_point now) {
  Book& b = book();
  const std::lock_guard<std::mutex> hold(b.lock);
  const Hosted* h = find(b, stream);
  return h != nullptr && now - h->drawn <= kHeldFor;
}

std::vector<Q3HostedSound> q3_hosted_sounds_take(const net::Q3ServerStream* stream) {
  Book& b = book();
  const std::lock_guard<std::mutex> hold(b.lock);
  Hosted* h = find(b, stream);
  if (h == nullptr) return {};
  std::vector<Q3HostedSound> out = std::move(h->waiting);
  h->waiting.clear();
  return out;
}

}  // namespace shooters_edge::client
