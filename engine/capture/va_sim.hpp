// A SIMULATED GRAPHICS CARD FOR LINUX'S ENCODER (docs/replays.md § The platform's encoders): a
// VA-API driver in software, put behind va_api.hpp's table, so the whole of vaapi.cpp (the card
// found, its attributes read, the buffers, the headers, the coded picture taken back) runs and is
// tested on a machine with no graphics card. The driver holds the encoder to VA-API's rules (a
// picture begun and ended, every buffer let go, the reference picture the one coded before) and
// codes real H.264: the headers it was handed, then every macroblock uncompressed (I_PCM), so any
// decoder gives back the picture bit for bit. The files are large and nothing is predicted; what is
// proved is the encoder's half, never a real card's.
//
// `VaSimOptions` are the drivers a player may have: one that writes its own parameter sets, one
// with only the low-power encoder, one without High profile (CAVLC), one without rate control, one
// that lists an encoder and fails to run it.
//
// ge:summary A simulated VA-API driver coding lossless H.264, for tests and labs with no graphics
// ge:keywords va-sim simulated-driver simulated-device vaapi i-pcm lossless h264 cabac cavlc fake
// ge:skill replay
// ge:test tests/capture_vaapi_test.cpp
#pragma once

#include <cstdint>

namespace ge::capture {

struct VaSimOptions {
  bool high = true;          // High and Main profile (CABAC); else Constrained Baseline alone
  bool low_power = false;    // only the low-power entry point
  bool packed = true;        // takes the stream's headers; else it writes its own
  bool rate_control = true;  // VBR and CBR; else a constant quantiser alone
  int fail_at = -1;          // >= 0: the picture (the probe is 0) from which on coding fails
  int cards = 1;             // the cards on the machine: 0 none; with 2 the first has no encoder
};

struct VaSimStats {
  int pictures = 0;     // coded, the probe included
  int keys = 0;         // of them IDR pictures
  int rates = 0;        // rate control parameters received
  int64_t bitrate = 0;  // the last target received, bits a second
  int alive = 0;        // buffers, surfaces, images, contexts and configurations not let go
  int broken = 0;       // VA-API rules broken by the caller
};

// The simulated driver in the place of the machine's own until `va_simulate_end`; false when this
// build has no VA-API (not Linux, or GE_ENCODERS off).
bool va_simulate(const VaSimOptions& o);
void va_simulate_end();
VaSimStats va_sim_stats();

// The simulated driver for a scope.
struct VaSimulated {
  bool on;
  explicit VaSimulated(const VaSimOptions& o = {}) : on(va_simulate(o)) {}
  ~VaSimulated() { va_simulate_end(); }
  VaSimulated(const VaSimulated&) = delete;
  VaSimulated& operator=(const VaSimulated&) = delete;
};

}  // namespace ge::capture
