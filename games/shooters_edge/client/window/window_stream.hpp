// THE WINDOW'S STREAM: the game as it is played, its picture and its sound, sent live to the video
// service the player chose (engine/broadcast; docs/replays.md § Broadcasting to a video service).
// This half has no GPU: the settings, the key store, starting and stopping, the sound's tap and
// what the player is told. The picture comes from client/window/stream_picture.hpp, the page the
// player starts it on is the menu's (menu/stream_page.hpp), and client/window/main_stream.cpp ties
// them to the window.
//
// - ONLY THE PLAYER STARTS ONE: `start` is called from the page's START row alone. No command,
//   setting, cfg or server can call it.
// - THE KEY goes from the page to the system's key store and from there to the stream, never into a
//   setting, a command, a line of the console or a file. A key that came with `stream_server` (a
//   whole address pasted) is taken out of the settings by the engine and kept here.
// - NO FRAME WAITS: the sound is tapped on the audio thread, a picture is asked for `stream_fps`
//   times a second at most and handed over by swapping buffers, and the end of a stream (up to
//   three seconds, while what waits is sent) runs on a thread of its own.
// - THE CAPTURE CODES WHAT IT IS GIVEN at the plan's size, so what it is given has that size.
//
// ge:summary The window streamed live: settings, key store, start and stop, the sound's tap
// ge:keywords window-stream streaming live broadcast twitch youtube stream-key key-store
// ge:keywords stream_service stream_stop live-stream stream-light sound-tap capture
// ge:skill replay shooter
// ge:test tests/shooters_edge_window_stream_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "broadcast/broadcast_cfg.hpp"
#include "broadcast/key_store.hpp"
#include "broadcast/live_stream.hpp"
#include "capture/live.hpp"
#include "console/console.hpp"
#include "gpu/target.hpp"
#include "lab/raster.hpp"
#include "net/tls_stream.hpp"
#include "shooters_edge/menu/stream_page.hpp"

namespace shooters_edge::client {

// The light the player sees and viewers do not: "" no light.
struct StreamLight {
  enum class Hue : uint8_t { none, waiting, live, stopped };
  Hue hue = Hue::none;
  std::string_view words = {};
};

class WindowStream {
 public:
  using State = menu::StreamView::State;

  WindowStream();
  // `store`: where keys are kept (a test's own); null: the system's, opened when first asked.
  explicit WindowStream(std::unique_ptr<ge::broadcast::KeyStore> store);
  ~WindowStream();  // a stream on the air is ended: up to three seconds
  WindowStream(const WindowStream&) = delete;
  WindowStream& operator=(const WindowStream&) = delete;

  // The stream_ settings and `stream_stop`; `con` must not outlive this.
  void add_settings(ge::console::Console& con);
  // The STREAMING page's calls.
  menu::StreamDesk desk();

  // The player's press. False when nothing started; `says` has the reason.
  bool start(uint64_t now_ns);
  void stop();

  // Once a frame: the stream's state followed, a key that came with an address kept. Lines for the
  // console, never a key among them.
  std::vector<std::string> frame(uint64_t now_ns);

  State state() const { return state_; }
  const std::string& says() const { return says_; }
  StreamLight light(uint64_t now_ns) const;
  // "" while nothing streams, else what codes the pictures (capture/video.hpp).
  std::string encoder() const { return live_ ? live_->encoder() : std::string(); }
  ge::broadcast::LiveStatus status() const;

  // THE AUDIO THREAD: what the synth just rendered. Never blocks.
  void heard(const float* stereo, int frames, uint64_t now_ns);

  // THE GAME'S THREAD, for each presented frame: whether this one is to be sent, at which size, its
  // time; then the picture once it has been read back (its buffer swapped for a spare).
  bool wants_picture(uint64_t now_ns);
  int width() const { return width_; }
  int height() const { return height_; }
  uint64_t stamp(uint64_t now_ns);
  void picture(ge::gpu::Image& img, uint64_t stamp);

  // A test's ingest on loopback: the certificate to trust in the system's place.
  void trust(ge::net::TlsOptions options) { trust_ = std::move(options); }

 private:
  ge::broadcast::KeyStore& store();
  void look_for_key();
  std::string keep(const ge::broadcast::StreamKey& key);
  std::string forget();
  void end(State next, std::string says);
  std::string service_name() const;

  ge::broadcast::StreamSettings settings_;
  std::unique_ptr<ge::broadcast::KeyStore> store_;
  ge::net::TlsOptions trust_;
  bool key_kept_ = false;

  State state_ = State::off;
  bool was_live_ = false;  // this stream reached its service once
  std::string says_;
  std::vector<std::string> lines_;  // for the console, not yet given
  uint64_t ended_ns_ = 0;           // when a stream stopped by itself (0: none did)
  uint64_t now_ns_ = 0;             // the last frame's

  std::unique_ptr<ge::broadcast::LiveStream> stream_;  // before the capture, which feeds it
  std::unique_ptr<ge::capture::Live> live_;
  std::future<void> ending_;
  std::atomic<ge::capture::Live*> tap_{nullptr};
  std::atomic<int> tapping_{0};

  int width_ = 0, height_ = 0;
  uint64_t period_ns_ = 0, next_ns_ = 0;
  ge::lab::Picture handed_;
};

}  // namespace shooters_edge::client
