// engine/net/demo_upload.hpp: a demo master's upload words. The headers a server writes read back
// into the same claim and signature, the signature holds for that claim and fails for any change
// to it (time, size, hash, sender), and a header that is missing or malformed is refused with
// what is wrong.
//
// ge:summary Test: the demo master's upload words: headers written and read, the signature checked
// ge:keywords test demo-upload claim signature headers
// ge:skill net testing
#include "net/demo_upload.hpp"

#include <string>

#include "check.hpp"

using namespace ge::net;

namespace {

SignKeys test_keys(uint8_t fill) {
  Key seed{};
  seed.fill(fill);
  return sign_keys(seed);
}

// A header's value from the block `upload_headers` wrote.
std::string value(const std::string& headers, const std::string& name) {
  const size_t at = headers.find(name + ": ");
  if (at == std::string::npos) return {};
  const size_t from = at + name.size() + 2;
  return headers.substr(from, headers.find("\r\n", from) - from);
}

}  // namespace

TEST(upload_headers_read_back_and_the_signature_holds) {
  const SignKeys k = test_keys(7);
  UploadClaim c{k.pub, 1796500000, 4242, std::string(64, 'a')};
  const std::string h = upload_headers(c, k);
  UploadClaim got;
  Signature sig{};
  std::string err;
  CHECK(upload_read(value(h, "X-Ge-Server"), value(h, "X-Ge-Claim"), value(h, "X-Ge-Signature"),
                    got, sig, err));
  CHECK(got.server == k.pub && got.unix_s == c.unix_s && got.size == 4242 && got.sha == c.sha);
  CHECK(upload_signed(got, sig));
  UploadClaim changed = got;
  changed.size = 4243;
  CHECK(!upload_signed(changed, sig));
  changed = got;
  changed.unix_s++;
  CHECK(!upload_signed(changed, sig));
  changed = got;
  changed.sha[0] = 'b';
  CHECK(!upload_signed(changed, sig));
  changed = got;
  changed.server = test_keys(8).pub;  // another server cannot claim this signature
  CHECK(!upload_signed(changed, sig));
}

TEST(upload_read_refuses_malformed_headers) {
  const SignKeys k = test_keys(3);
  const std::string key = key_to_hex(k.pub);
  const std::string sig(128, '0');
  const std::string sha(64, 'c');
  UploadClaim c;
  Signature s{};
  std::string err;
  CHECK(!upload_read("", "1 2 " + sha, sig, c, s, err) &&
        err.find("X-Ge-Server") != std::string::npos);
  CHECK(!upload_read("zz", "1 2 " + sha, sig, c, s, err) &&
        err.find("X-Ge-Server") != std::string::npos);
  CHECK(!upload_read(key, "1 0 " + sha, sig, c, s, err));                   // no bytes
  CHECK(!upload_read(key, "1 x " + sha, sig, c, s, err));                   // not a number
  CHECK(!upload_read(key, "1 2 " + std::string(64, 'C'), sig, c, s, err));  // upper case
  CHECK(!upload_read(key, "1 2 ../../etc/passwd", sig, c, s, err));         // not a hash
  CHECK(!upload_read(key, "1 2 " + sha, "abc", c, s, err) && err.find("128") != std::string::npos);
  CHECK(upload_read(key, " 1 2 " + sha + " ", sig, c, s, err) && c.size == 2);
}
