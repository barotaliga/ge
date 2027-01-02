// A test's server told that it stands behind a front (net/front_link.hpp), for as long as this
// lives.
//
// ge:summary Test helper: the environment of a server that a sleeping port woke
// ge:keywords behind-front front-env front-place scale sleep test fixture
// ge:skill testing net shooter
#pragma once

#include <cstdlib>
#include <string>

#include "shooters_edge/net/native.hpp"

struct BehindFront {
  ge::net::FrontPlace place;
  explicit BehindFront(bool on = true) {
    place.front = ge::net::loopback_v4(4000);
    place.key = 0x1234567890abcdefull;
    place.slot = 1;
    told(on ? ge::net::front_place_text(place) : "");
  }
  ~BehindFront() { told(""); }
  BehindFront(const BehindFront&) = delete;
  BehindFront& operator=(const BehindFront&) = delete;

 private:
  static void told(const std::string& value) {
#ifdef _WIN32
    _putenv_s(ge::net::kFrontEnv, value.c_str());
#else
    setenv(ge::net::kFrontEnv, value.c_str(), 1);
#endif
  }
};
