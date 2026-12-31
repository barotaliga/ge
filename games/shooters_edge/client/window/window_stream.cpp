// The window's stream (window_stream.hpp).
//
// ge:summary A stream started, followed, told and ended; the key kept; the sound tapped
// ge:keywords window-stream streaming live broadcast stream-key key-store sound-tap ending
// ge:skill replay shooter
// ge:test tests/shooters_edge_window_stream_test.cpp
#include "shooters_edge/client/window/window_stream.hpp"

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

namespace shooters_edge::client {

namespace gb = ge::broadcast;

namespace {

constexpr uint64_t kSecond = 1'000'000'000;
constexpr uint64_t kStoppedShown = 12 * kSecond;  // how long the light says a stream was lost
constexpr uint64_t kEarly = 2'000'000;            // a frame this near its time is not passed over

}  // namespace

WindowStream::WindowStream() = default;
WindowStream::WindowStream(std::unique_ptr<gb::KeyStore> store) : store_(std::move(store)) {}

WindowStream::~WindowStream() {
  end(State::off, {});
  if (ending_.valid()) ending_.wait();
}

void WindowStream::add_settings(ge::console::Console& con) {
  gb::add_stream_cvars(con, &settings_);
  con.add_command("stream_stop", "stream_stop: Ends your stream. It is started from the menu.",
                  [this](ge::console::Console& c, const ge::console::Args&) {
                    if (state_ == State::off || state_ == State::ending)
                      c.print("You are not streaming.");
                    else
                      stop();
                  });
  con.set_command_related("stream_stop", "menu_stream stream_service");
}

menu::StreamDesk WindowStream::desk() {
  return {.view =
              [this] {
                return menu::StreamView{.state = state_, .key_kept = key_kept_, .says = says_};
              },
          .look = [this] { look_for_key(); },
          .keep = [this](std::string_view key) { return keep(gb::StreamKey(key)); },
          .forget = [this] { return forget(); },
          .start = [this] { start(now_ns_); },
          .stop = [this] { stop(); }};
}

gb::KeyStore& WindowStream::store() {
  if (!store_) store_ = gb::system_key_store("Shooter's Edge");
  return *store_;
}

std::string WindowStream::service_name() const {
  const gb::Service* s = gb::service(settings_.service);
  return s != nullptr ? std::string(s->name) : std::string("your server");
}

void WindowStream::look_for_key() {
  gb::StreamKey key;
  std::string error;
  key_kept_ = store().load(gb::stream_key_name(settings_), key, error) && !key.empty();
}

std::string WindowStream::keep(const gb::StreamKey& key) {
  if (key.empty()) return {};
  std::string error;
  if (!store().save(gb::stream_key_name(settings_), key, error))
    return "The key could not be kept: " + gb::redact(error, key);
  key_kept_ = true;
  return store().lasting() ? "The key is kept in " + std::string(store().name()) + "."
                           : "The key is kept until you close the game. This computer has no "
                             "place for keys.";
}

std::string WindowStream::forget() {
  std::string error;
  if (!store().erase(gb::stream_key_name(settings_), error))
    return "The key could not be taken away: " + error;
  key_kept_ = false;
  return "The key is gone from this computer.";
}

bool WindowStream::start(uint64_t now_ns) {
  if (state_ != State::off) return false;
  says_.clear();
  ended_ns_ = 0;
  const auto refuse = [this](std::string why) {
    says_ = std::move(why);
    return false;
  };
  if (settings_.service == "custom" && settings_.server.empty())
    return refuse("Type the address of your server first.");
  if (!settings_.pasted.empty()) keep(std::exchange(settings_.pasted, {}));
  gb::StreamKey key;
  std::string error;
  store().load(gb::stream_key_name(settings_), key, error);
  key_kept_ = !key.empty();
  if (key.empty())
    return refuse(error.empty() ? "Paste your stream key first. Your service's page has it."
                                : "The key could not be read: " + error);
  gb::StreamPlan plan;
  if (!gb::stream_plan(settings_, key, plan, error)) return refuse(error + ".");
  plan.stream.trust = trust_;
  stream_ = std::make_unique<gb::LiveStream>(plan.stream);
  plan.live.sink = stream_.get();
  plan.live.keep = false;
  live_ = std::make_unique<ge::capture::Live>();
  if (!live_->open(plan.live, now_ns, error)) {
    live_.reset();
    stream_.reset();
    return refuse("The stream could not start: " + gb::redact(error, key) + ".");
  }
  width_ = plan.live.width / 2 * 2;
  height_ = plan.live.height / 2 * 2;
  period_ns_ = static_cast<uint64_t>(1e9 / std::max(1.0, plan.live.fps));
  next_ns_ = 0;
  was_live_ = false;
  tap_ = live_.get();
  state_ = State::connecting;
  says_ = "Reaching " + service_name() + "...";
  return true;
}

void WindowStream::stop() {
  if (state_ == State::off || state_ == State::ending) return;
  end(State::ending, "Ending the stream...");
}

void WindowStream::end(State next, std::string says) {
  says_ = std::move(says);
  state_ = live_ ? next : State::off;
  if (!live_) return;
  tap_ = nullptr;
  while (tapping_ != 0) std::this_thread::yield();  // the audio thread is out of it
  ending_ = std::async(std::launch::async, [live = std::move(live_), stream = std::move(stream_)] {
    std::string ignored;  // the stream's own state says what went wrong
    live->close(ignored);
    stream->close();
  });
}

gb::LiveStatus WindowStream::status() const {
  return stream_ ? stream_->status() : gb::LiveStatus{};
}

std::vector<std::string> WindowStream::frame(uint64_t now_ns) {
  now_ns_ = now_ns;
  if (!settings_.pasted.empty()) {  // a key pasted with the server's address
    says_ = keep(std::exchange(settings_.pasted, {}));
  }
  if (ending_.valid() && ending_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    ending_.get();
    if (state_ == State::ending) {
      state_ = State::off;
      if (ended_ns_ == 0) {
        says_ = "The stream has ended.";
        lines_.push_back(says_);
      }
    }
  }
  if (stream_) {
    const gb::LiveStatus s = stream_->status();
    const State was = state_;
    switch (s.state) {
      case gb::StreamState::kLive:
        state_ = State::live;
        was_live_ = true;
        if (was != state_) says_ = "You are live on " + service_name() + ".";
        break;
      case gb::StreamState::kWaiting:
        if (!was_live_) {  // not reached yet: tried again until it answers or is given up
          if (!s.why.empty())
            says_ = "Reaching " + service_name() + ". The last try: " + s.why +
                    (s.why.ends_with('.') ? "" : ".");
          break;
        }
        state_ = State::waiting;
        if (was != state_)
          says_ = "The connection to " + service_name() + " was lost. Trying again.";
        break;
      case gb::StreamState::kFailed: {
        ended_ns_ = now_ns;
        std::string why = s.why.empty() ? std::string("no reason was given") : s.why;
        end(State::ending, "The stream stopped: " + why + (why.ends_with('.') ? "" : "."));
        lines_.push_back(says_);
        return std::exchange(lines_, {});
      }
      default:
        break;
    }
    if (was != state_) lines_.push_back(says_);
  }
  return std::exchange(lines_, {});
}

StreamLight WindowStream::light(uint64_t now_ns) const {
  using Hue = StreamLight::Hue;
  if (ended_ns_ != 0 && now_ns < ended_ns_ + kStoppedShown) return {Hue::stopped, "STREAM STOPPED"};
  switch (state_) {
    case State::connecting:
      return {Hue::waiting, "GOING LIVE"};
    case State::live:
      return {Hue::live, "LIVE"};
    case State::waiting:
      return {Hue::waiting, "RECONNECTING"};
    case State::ending:
      return {Hue::waiting, "ENDING STREAM"};
    case State::off:
      break;
  }
  return {};
}

void WindowStream::heard(const float* stereo, int frames, uint64_t now_ns) {
  ++tapping_;
  if (ge::capture::Live* live = tap_) live->audio(stereo, frames, now_ns);
  --tapping_;
}

bool WindowStream::wants_picture(uint64_t now_ns) {
  if (!live_ || now_ns + kEarly < next_ns_) return false;
  next_ns_ = std::max(next_ns_ + period_ns_, now_ns + period_ns_ / 2);
  return true;
}

uint64_t WindowStream::stamp(uint64_t now_ns) {
  return live_ ? static_cast<uint64_t>(std::max<int64_t>(0, live_->stamp(now_ns))) : 0;
}

void WindowStream::picture(ge::gpu::Image& img, uint64_t stamp) {
  if (!live_ || img.width != static_cast<uint32_t>(width_) ||
      img.height != static_cast<uint32_t>(height_))
    return;  // a stream before this one's
  handed_.width = width_;
  handed_.height = height_;
  handed_.rgba.swap(img.rgba);
  live_->picture(handed_, static_cast<int64_t>(stamp));
  img.rgba.swap(handed_.rgba);
}

}  // namespace shooters_edge::client
