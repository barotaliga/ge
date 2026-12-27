// The stream key and the ingest's address: a key pasted with an address comes off it, no text made
// of either shows the key, and a store hands back what it was given.
//
// ge:summary The stream key hidden everywhere, addresses read, the key store
// ge:keywords broadcast stream-key redact ingest url key-store test
// ge:skill replay net
#include <string>
#include <utility>

#include "broadcast/key_store.hpp"
#include "broadcast/stream_key.hpp"
#include "check.hpp"

using namespace ge::broadcast;

TEST(broadcast_key_reads_addresses) {
  Ingest i;
  StreamKey key;
  std::string error;
  CHECK(read_ingest(" rtmps://live.example.test/app\n", i, key, error));
  CHECK(i.tls && i.port == 443);
  CHECK((i.host) == (std::string("live.example.test")));
  CHECK((i.app) == (std::string("app")));
  CHECK(key.empty());
  CHECK((shown(i)) == (std::string("rtmps://live.example.test/app/<key hidden>")));

  // The key pasted with it is taken off, its query too, and never shown.
  CHECK(read_ingest("RTMP://127.0.0.1:1936/live2/abcd-efgh?bandwidthtest=true", i, key, error));
  CHECK(!i.tls && i.port == 1936);
  CHECK(key == StreamKey("abcd-efgh?bandwidthtest=true"));
  CHECK((i.url()) == (std::string("rtmp://127.0.0.1:1936/live2")));
  CHECK(shown(i).find("abcd") == std::string::npos);

  for (const char* bad :
       {"", "http://a/b", "rtmps://", "rtmps://host", "rtmps://host/", "rtmps:///app/secret-key",
        "rtmps://host:0/app", "rtmps://host:99999/app", "rtmps://me:secret-key@host/app"}) {
    error.clear();
    CHECK(!read_ingest(bad, i, key, error));
    CHECK(!error.empty() && error.find("secret-key") == std::string::npos);
  }
  for (const Service& s : services()) {
    CHECK(read_ingest(s.address, i, key, error));
    CHECK(i.tls && key.empty());
    CHECK(service(s.word) == &s);
  }
}

TEST(broadcast_key_is_hidden_in_any_text) {
  const StreamKey key("  live_12345_AbCdEf?bandwidthtest=true\r\n");
  CHECK((std::string(key.secret())) == (std::string("live_12345_AbCdEf?bandwidthtest=true")));
  const std::string said =
      redact("stream live_12345_AbCdEf refused (live_12345_AbCdEf?bandwidthtest=true)", key);
  CHECK((said) == (std::string("stream <key hidden> refused (<key hidden>)")));
  CHECK((redact("nothing to hide", StreamKey())) == (std::string("nothing to hide")));
  StreamKey a = key;
  const StreamKey b = std::move(a);
  CHECK(b == key);
}

TEST(broadcast_key_store_keeps_a_key_for_each_service) {
  const std::unique_ptr<KeyStore> store = memory_key_store();
  std::string error;
  StreamKey out;
  CHECK(!store->load("twitch", out, error) && error.empty());
  CHECK(store->save("twitch", StreamKey("one-key"), error));
  CHECK(store->save("youtube", StreamKey("another"), error));
  CHECK(store->load("twitch", out, error) && out == StreamKey("one-key"));
  CHECK(store->erase("twitch", error));
  CHECK(!store->load("twitch", out, error));
  CHECK(store->load("youtube", out, error) && out == StreamKey("another"));
}
