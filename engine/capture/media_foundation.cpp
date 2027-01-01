// The platform's encoders on Windows (platform_video.hpp): Media Foundation's transforms, the
// graphics card's own first and Windows' H.264 encoder on the processor after them. Built only on
// Windows with GE_ENCODERS on.
//
// THE CHOICE. Every transform of the machine that takes NV12 and gives the codec is tried in
// turn: opened with the stream's settings and given a black picture, and the first whose picture
// comes out with its parameter sets is taken. So a driver that lists an encoder and cannot run it
// (a card asleep in a laptop, too many recordings at once) costs a moment and never a recording.
//
// THE TWO KINDS. Windows' own transform is called and answers. A card's is asynchronous: it says
// by events when it wants a picture and when it has a packet, and those are read here without
// blocking, so a driver that stops answering is an error after kSilent and not a hang. A picture's
// packet comes with its picture, but a driver may hold one back until the next: once one has,
// it is not waited for again, and the packets come a call late (`flush` brings the last).
//
// ge:summary Media Foundation's H.264 and HEVC as Windows' platform encoder, and its H.264 decoder
// ge:keywords media-foundation mft imftransform hardware-encoder nvenc quicksync amf nv12 windows
// ge:keywords async-mft icodecapi force-keyframe low-latency software-encoder decoder
// ge:skill replay
// ge:test tests/capture_platform_video_test.cpp
#include "capture/platform_video.hpp"

#if defined(_WIN32) && GE_ENCODERS

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

#include "capture/mf_api.hpp"
#include "capture/yuv.hpp"

namespace ge::capture {

namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kSilent = std::chrono::seconds(5);       // a transform that has stopped answering
constexpr auto kLate = std::chrono::milliseconds(200);  // a picture held back for the next
constexpr int64_t kTicksPerMs = 10'000;                 // Media Foundation counts 100 ns

const GUID& subtype(PlatformCodec c) {
  return c == PlatformCodec::kHevc ? MFVideoFormat_HEVC : MFVideoFormat_H264;
}

// A transform on the machine and whether it is a card's.
struct Found {
  Com<IMFActivate> activate;
  bool card = false;
};

std::vector<Found> encoders(const MfApi& mf, PlatformCodec c) {
  const MFT_REGISTER_TYPE_INFO in{MFMediaType_Video, MFVideoFormat_NV12};
  const MFT_REGISTER_TYPE_INFO out{MFMediaType_Video, subtype(c)};
  std::vector<Found> all;
  const auto add = [&](UINT32 flags, bool card) {
    for (Com<IMFActivate>& a : mf_transforms(mf, MFT_CATEGORY_VIDEO_ENCODER,
                                             flags | MFT_ENUM_FLAG_SORTANDFILTER, &in, &out)) {
      all.push_back({std::move(a), card});
    }
  };
  add(MFT_ENUM_FLAG_HARDWARE, true);
  add(MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_ASYNCMFT, false);
  return all;
}

// A setting of the codec; false when the transform does not take it.
bool set(ICodecAPI* api, const GUID& key, uint32_t value) {
  if (!api) return false;
  VARIANT v{};
  v.vt = VT_UI4;
  v.ulVal = value;
  return SUCCEEDED(api->SetValue(&key, &v));
}
bool set(ICodecAPI* api, const GUID& key, bool value) {
  if (!api) return false;
  VARIANT v{};
  v.vt = VT_BOOL;
  v.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
  return SUCCEEDED(api->SetValue(&key, &v));
}

uint64_t pair(uint32_t high, uint32_t low) { return uint64_t{high} << 32 | low; }

HRESULT video_type(const MfApi& mf, const GUID& format, const PlatformVideoOptions& o,
                   Com<IMFMediaType>& t) {
  const HRESULT hr = mf.CreateMediaType(t.put());
  if (FAILED(hr)) return hr;
  const auto thousandths = static_cast<uint32_t>(std::llround(o.fps * 1000));
  const uint32_t whole = std::gcd(thousandths, 1000U);
  t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
  t->SetGUID(MF_MT_SUBTYPE, format);
  t->SetUINT64(MF_MT_FRAME_SIZE,
               pair(static_cast<uint32_t>(o.width), static_cast<uint32_t>(o.height)));
  t->SetUINT64(MF_MT_FRAME_RATE, pair(thousandths / whole, 1000 / whole));
  t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, pair(1, 1));
  t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
  // The pictures are BT.709 at limited range (capture/yuv.hpp).
  t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
  t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
  t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
  t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
  return S_OK;
}

// One transform running: pictures in, Annex B out.
class Session {
 public:
  ~Session() { close(); }
  Session() = default;
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  bool start(const MfApi& mf, const Found& f, PlatformCodec c, const PlatformVideoOptions& o,
             std::string& error) {
    mf_ = &mf;
    codec_ = c;
    options_ = o;
    f.activate->AddRef();
    activate_ = Com<IMFActivate>(f.activate.get());
    HRESULT hr = activate_->ActivateObject(__uuidof(IMFTransform),
                                           reinterpret_cast<void**>(transform_.put()));
    if (FAILED(hr)) return fail("the encoder's ActivateObject", hr, error);
    Com<IMFAttributes> attributes;
    if (SUCCEEDED(transform_->GetAttributes(attributes.put())) && attributes) {
      UINT32 async = 0;
      attributes->GetUINT32(MF_TRANSFORM_ASYNC, &async);
      if (async != 0) {
        attributes->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, TRUE);
        events_ = transform_.as<IMFMediaEventGenerator>();
        if (!events_) return fail("the asynchronous encoder's events", E_NOINTERFACE, error);
      }
      attributes->SetUINT32(MF_LOW_LATENCY, TRUE);
    }
    api_ = transform_.as<ICodecAPI>();
    const int64_t bitrate = o.bitrate > 0 ? o.bitrate : default_bitrate(o);
    const auto keys = static_cast<uint32_t>(std::max(1.0, std::round(o.fps * o.key_seconds)));
    if (o.quality > 0) {
      set(api_.get(), CODECAPI_AVEncCommonRateControlMode,
          uint32_t{eAVEncCommonRateControlMode_Quality});
      set(api_.get(), CODECAPI_AVEncCommonQuality,
          static_cast<uint32_t>(std::lround(100 * std::min(o.quality, 1.0))));
    } else {
      set(api_.get(), CODECAPI_AVEncCommonRateControlMode,
          uint32_t{eAVEncCommonRateControlMode_CBR});
      set(api_.get(), CODECAPI_AVEncCommonMeanBitRate, static_cast<uint32_t>(bitrate));
    }
    set(api_.get(), CODECAPI_AVLowLatencyMode, true);
    set(api_.get(), CODECAPI_AVEncMPVDefaultBPictureCount, uint32_t{0});
    set(api_.get(), CODECAPI_AVEncMPVGOPSize, keys);

    // The packets' type first (an encoder's rule), then the pictures'.
    std::vector<uint32_t> profiles = {eAVEncH264VProfile_High, eAVEncH264VProfile_Main,
                                      eAVEncH264VProfile_Base};
    if (c == PlatformCodec::kHevc) profiles = {eAVEncH265VProfile_Main_420_8};
    for (const uint32_t profile : profiles) {
      Com<IMFMediaType> type;
      hr = video_type(mf, subtype(c), o, type);
      if (FAILED(hr)) return fail("MFCreateMediaType", hr, error);
      type->SetUINT32(MF_MT_AVG_BITRATE, static_cast<uint32_t>(bitrate));
      type->SetUINT32(MF_MT_MPEG2_PROFILE, profile);
      hr = transform_->SetOutputType(0, type.get(), 0);
      if (SUCCEEDED(hr)) break;
    }
    if (FAILED(hr)) return fail("the encoder's SetOutputType", hr, error);
    Com<IMFMediaType> pictures;
    hr = video_type(mf, MFVideoFormat_NV12, o, pictures);
    if (SUCCEEDED(hr)) hr = transform_->SetInputType(0, pictures.get(), 0);
    if (FAILED(hr)) return fail("the encoder's SetInputType", hr, error);
    transform_->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
    hr = transform_->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
    if (FAILED(hr)) return fail("the encoder's start of stream", hr, error);
    take_sequence_header();
    return true;
  }

  bool encode(std::span<const uint8_t> i420, int64_t ms, std::vector<Packet>& out,
              std::string& error) {
    const int w = options_.width, h = options_.height;
    if (i420.size() != i420_bytes(w, h)) {
      error = platform_size_error(i420.size(), w, h);
      return false;
    }
    // A keyframe by the pictures' clock too: a game that draws slower than `fps` still gives a
    // viewer who joins one every `key_seconds`.
    if (ms - key_ms_ >= std::llround(options_.key_seconds * 1000)) {
      if (key_ms_ != kNever) set(api_.get(), CODECAPI_AVEncVideoForceKeyFrame, uint32_t{1});
      key_ms_ = ms;
    }
    Com<IMFSample> sample;
    HRESULT hr =
        mf_sample(*mf_, i420.size(), ms * kTicksPerMs, std::llround(1e7 / options_.fps), sample,
                  [&](BYTE* p) {
                    const auto width = static_cast<size_t>(w);
                    i420_to_nv12(i420, w, h, p, width, p + width * static_cast<size_t>(h), width);
                    return i420.size();
                  });
    if (FAILED(hr)) return fail("a picture's sample", hr, error);
    if (events_) {
      if (!wait([&] { return wanted_ > 0; }, kSilent, out, error)) {
        return error.empty()
                   ? fail("the encoder took no picture for 5 s: its driver", E_FAIL, error)
                   : false;
      }
      wanted_--;
      hr = transform_->ProcessInput(0, sample.get(), 0);
      if (FAILED(hr)) return fail("the encoder's ProcessInput", hr, error);
      inside_++;
      if (late_) return wait([] { return true; }, kSilent, out, error) || error.empty();
      if (wait([&] { return inside_ <= 0; }, kLate, out, error)) return true;
      late_ = true;
      return error.empty();
    }
    hr = transform_->ProcessInput(0, sample.get(), 0);
    if (hr == MF_E_NOTACCEPTING) {
      if (!drain(out, error)) return false;
      hr = transform_->ProcessInput(0, sample.get(), 0);
    }
    if (FAILED(hr)) return fail("the encoder's ProcessInput", hr, error);
    return drain(out, error);
  }

  bool flush(std::vector<Packet>& out, std::string& error) {
    transform_->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
    const HRESULT hr = transform_->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0);
    if (FAILED(hr)) return fail("the encoder's drain", hr, error);
    if (!events_) return drain(out, error);
    drained_ = false;
    if (wait([&] { return drained_; }, kSilent, out, error)) return true;
    return error.empty() ? fail("the encoder's last packets never came: its driver", E_FAIL, error)
                         : false;
  }

  bool set_bitrate(int64_t bits) {
    return options_.quality <= 0 &&
           set(api_.get(), CODECAPI_AVEncCommonMeanBitRate, static_cast<uint32_t>(bits));
  }

  // The parameter sets seen so far.
  const ParameterSets& sets() const { return sets_; }
  // The record every keyframe is held to; null while it is not known.
  void hold_to(const std::vector<uint8_t>* record) { record_ = record; }

 private:
  static constexpr int64_t kNever = INT64_MIN / 2;

  static bool fail(const char* what, HRESULT hr, std::string& error) {
    error = mf_failed(what, hr);
    return false;
  }

  void close() {
    if (transform_) {
      transform_->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0);
      transform_->ProcessMessage(MFT_MESSAGE_NOTIFY_END_STREAMING, 0);
    }
    api_.reset();
    events_.reset();
    transform_.reset();
    if (activate_) activate_->ShutdownObject();
  }

  // The parameter sets the packets' type names (an encoder may leave them out of the stream).
  void take_sequence_header() {
    Com<IMFMediaType> type;
    if (FAILED(transform_->GetOutputCurrentType(0, type.put())) || !type) return;
    UINT32 n = 0;
    if (FAILED(type->GetBlobSize(MF_MT_MPEG_SEQUENCE_HEADER, &n)) || n == 0) return;
    std::vector<uint8_t> b(n);
    if (SUCCEEDED(type->GetBlob(MF_MT_MPEG_SEQUENCE_HEADER, b.data(), n, &n)))
      sets_.take(codec_, b);
  }

  // One packet, if there is one: S_OK, MF_E_TRANSFORM_NEED_MORE_INPUT, or a failure.
  HRESULT take(std::vector<Packet>& out, std::string& error) {
    std::vector<uint8_t> annex_b;
    int64_t time = 0;
    HRESULT hr = mf_output(*mf_, *transform_.get(), annex_b, time);
    if (hr == MF_E_TRANSFORM_STREAM_CHANGE) {
      // The encoder has settled its packets' type: taken as it offers it.
      Com<IMFMediaType> type;
      hr = transform_->GetOutputAvailableType(0, 0, type.put());
      if (SUCCEEDED(hr)) hr = transform_->SetOutputType(0, type.get(), 0);
      if (FAILED(hr)) {
        fail("the encoder's new output type", hr, error);
        return hr;
      }
      take_sequence_header();
      return S_FALSE;
    }
    if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) return hr;
    if (FAILED(hr)) {
      fail("the encoder's ProcessOutput", hr, error);
      return hr;
    }
    sets_.take(codec_, annex_b);
    Packet p;
    p.ms = (time + kTicksPerMs / 2) / kTicksPerMs;
    p.key = to_track(codec_, annex_b, p.data);
    if (p.data.empty()) return S_FALSE;  // the parameter sets alone
    inside_--;
    if (p.key && record_ && !record_->empty() &&
        !platform_same_record(*record_, sets_.record(codec_), p.ms, error)) {
      return E_FAIL;
    }
    out.push_back(std::move(p));
    return S_OK;
  }

  // Everything a synchronous transform has ready.
  bool drain(std::vector<Packet>& out, std::string& error) {
    HRESULT hr = S_OK;
    while (SUCCEEDED(hr)) hr = take(out, error);
    return hr == MF_E_TRANSFORM_NEED_MORE_INPUT;
  }

  // An asynchronous transform's events read until `done`, or until nothing more is ready and
  // `patience` has passed (false, with `error` empty) or one fails.
  template <typename Done>
  bool wait(Done done, Clock::duration patience, std::vector<Packet>& out, std::string& error) {
    error.clear();
    const Clock::time_point start = Clock::now();
    while (true) {
      Com<IMFMediaEvent> event;
      const HRESULT hr = events_->GetEvent(MF_EVENT_FLAG_NO_WAIT, event.put());
      if (hr == MF_E_NO_EVENTS_AVAILABLE) {
        if (done()) return true;
        const Clock::duration waited = Clock::now() - start;
        if (waited > patience) return false;
        // A card codes a picture in a few milliseconds: watched closely first, then by the
        // millisecond.
        if (waited < std::chrono::milliseconds(2)) {
          std::this_thread::yield();
        } else {
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        continue;
      }
      if (FAILED(hr)) return fail("the encoder's GetEvent", hr, error);
      MediaEventType type = MEUnknown;
      HRESULT status = S_OK;
      event->GetType(&type);
      event->GetStatus(&status);
      if (FAILED(status)) return fail("the encoder", status, error);
      if (type == METransformNeedInput) wanted_++;
      if (type == METransformDrainComplete) drained_ = true;
      if (type == METransformHaveOutput) {
        const HRESULT got = take(out, error);
        if (FAILED(got) && got != MF_E_TRANSFORM_NEED_MORE_INPUT) return false;
      }
    }
  }

  const MfApi* mf_ = nullptr;
  PlatformCodec codec_ = PlatformCodec::kH264;
  PlatformVideoOptions options_;
  Com<IMFActivate> activate_;
  Com<IMFTransform> transform_;
  Com<IMFMediaEventGenerator> events_;  // an asynchronous transform's
  Com<ICodecAPI> api_;
  ParameterSets sets_;
  const std::vector<uint8_t>* record_ = nullptr;
  int wanted_ = 0;     // pictures it has asked for
  int inside_ = 0;     // pictures given whose packets are not out
  bool late_ = false;  // it holds a picture back until the next
  bool drained_ = false;
  int64_t key_ms_ = kNever;
};

}  // namespace

std::string_view platform_encoder_name(PlatformCodec c) {
  const auto lists = [](PlatformCodec codec) {
    std::string why;
    const MfApi* mf = mf_api(why);
    return mf && !encoders(*mf, codec).empty();
  };
  static const bool h264 = lists(PlatformCodec::kH264), hevc = lists(PlatformCodec::kHevc);
  return (c == PlatformCodec::kHevc ? hevc : h264) ? "media-foundation" : "";
}
// The decoder below reads H.264 alone.
std::string_view platform_decoder_name(PlatformCodec c) {
  return c == PlatformCodec::kH264 ? platform_encoder_name(c) : "";
}

struct PlatformEncoder::Impl {
  Session session;
};

PlatformEncoder::PlatformEncoder() = default;
PlatformEncoder::~PlatformEncoder() = default;

bool PlatformEncoder::open(PlatformCodec c, const PlatformVideoOptions& o, std::string& error) {
  if (!platform_options_ok(o, error)) return false;
  impl_.reset();
  config_.clear();
  std::string why;
  const MfApi* mf = mf_api(why);
  if (!mf) {
    error = "no platform video encoder: " + why + ", or --codec=auto to fall back to it";
    return false;
  }
  std::vector<uint8_t> black(i420_bytes(o.width, o.height), 16);
  std::fill(black.begin() + static_cast<std::ptrdiff_t>(o.width) * o.height, black.end(),
            uint8_t{128});
  std::string tried;
  const size_t n = encoders(*mf, c).size();
  for (size_t i = 0; i < n; i++) {
    // Listed again for each session: what a list opened once may refuse to open twice.
    const auto start = [&](Session& s, bool& card, std::string& e) {
      const std::vector<Found> all = encoders(*mf, c);
      if (i >= all.size()) {
        e = "it has gone from the machine";
        return false;
      }
      card = all[i].card;
      return s.start(*mf, all[i], c, o, e);
    };
    bool card = false;
    std::string e;
    std::vector<uint8_t> record;
    {
      Session probe;
      std::vector<Packet> ignored;
      if (start(probe, card, e) && probe.encode(black, 0, ignored, e) && probe.flush(ignored, e)) {
        record = probe.sets().record(c);
        if (record.empty()) e = "its first keyframe carried no parameter sets";
      }
    }
    if (!record.empty()) {
      auto impl = std::make_unique<Impl>();
      if (start(impl->session, card, e)) {
        config_ = std::move(record);
        impl->session.hold_to(&config_);
        impl_ = std::move(impl);
        hardware_ = card;
        return true;
      }
    }
    tried.append(tried.empty() ? "" : "; then ")
        .append(card ? "the graphics card's: " : "Windows' own: ");
    tried.append(e);
  }
  const char* name = c == PlatformCodec::kHevc ? "HEVC" : "H.264";
  error = "no platform video encoder for ";
  error.append(name).append(tried.empty() ? ": this Windows lists none" : " that works: " + tried);
  error.append("; record with --codec=auto to fall back to AV1 (skill: replay)");
  return false;
}

bool PlatformEncoder::encode(std::span<const uint8_t> i420, int64_t ms, std::vector<Packet>& out,
                             std::string& error) {
  if (!impl_) {
    error = "the platform encoder is not open";
    return false;
  }
  return impl_->session.encode(i420, ms, out, error);
}

bool PlatformEncoder::flush(std::vector<Packet>& out, std::string& error) {
  return !impl_ || impl_->session.flush(out, error);
}

bool PlatformEncoder::set_bitrate(int64_t bits_per_second) {
  return impl_ && bits_per_second > 0 && impl_->session.set_bitrate(bits_per_second);
}

struct PlatformDecoder::Impl {
  const MfApi* mf = nullptr;
  Com<IMFActivate> activate;
  Com<IMFTransform> transform;
  std::vector<uint8_t> head;  // the parameter sets, fed before the first packet
  int width = 0, height = 0;
  std::deque<std::vector<uint8_t>> ready;  // pictures decoded and not given yet, as I420
  bool ended = false;                      // told that no more packets come

  ~Impl() {
    transform.reset();
    if (activate) activate->ShutdownObject();
  }

  // The decoder's NV12 type taken; it names it only once it has read the stream's headers.
  HRESULT take_type() {
    for (DWORD i = 0;; i++) {
      Com<IMFMediaType> type;
      const HRESULT hr = transform->GetOutputAvailableType(0, i, type.put());
      if (FAILED(hr)) return hr;
      GUID format{};
      type->GetGUID(MF_MT_SUBTYPE, &format);
      if (format == MFVideoFormat_NV12) return transform->SetOutputType(0, type.get(), 0);
    }
  }

  // The decoder's own picture size, whole macroblocks.
  std::pair<size_t, size_t> size() {
    Com<IMFMediaType> type;
    UINT64 s = 0;
    if (FAILED(transform->GetOutputCurrentType(0, type.put()))) return {0, 0};
    type->GetUINT64(MF_MT_FRAME_SIZE, &s);
    return {static_cast<size_t>(s >> 32), static_cast<size_t>(s & 0xFFFFFFFF)};
  }
};

PlatformDecoder::PlatformDecoder() = default;
PlatformDecoder::~PlatformDecoder() = default;

bool PlatformDecoder::open(PlatformCodec c, std::span<const uint8_t> config, int width, int height,
                           std::string& error) {
  auto impl = std::make_unique<Impl>();
  impl->mf = mf_api(error);
  if (!impl->mf) return false;
  impl->head = record_to_annex_b(c, config);
  impl->width = width;
  impl->height = height;
  if (impl->head.empty()) {
    error = "the track's codec private is no avcC or hvcC record (skill: replay)";
    return false;
  }
  const MFT_REGISTER_TYPE_INFO in{MFMediaType_Video, subtype(c)};
  std::vector<Com<IMFActivate>> all =
      mf_transforms(*impl->mf, MFT_CATEGORY_VIDEO_DECODER,
                    MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_SORTANDFILTER, &in, nullptr);
  if (all.empty()) {
    error = "this Windows has no decoder for the track's codec; read the file with ffmpeg";
    return false;
  }
  impl->activate = std::move(all.front());
  HRESULT hr = impl->activate->ActivateObject(__uuidof(IMFTransform),
                                              reinterpret_cast<void**>(impl->transform.put()));
  if (FAILED(hr)) {
    error = mf_failed("the decoder's ActivateObject", hr);
    return false;
  }
  // Every packet's picture out with it, nothing reordered. It is a wish: on a busy machine the
  // decoder's own threads now and then finish a picture after its call, so `ready` holds them.
  Com<IMFAttributes> attributes;
  if (SUCCEEDED(impl->transform->GetAttributes(attributes.put())) && attributes) {
    attributes->SetUINT32(MF_LOW_LATENCY, TRUE);
  }
  set(impl->transform.as<ICodecAPI>().get(), CODECAPI_AVLowLatencyMode, true);
  PlatformVideoOptions o;
  o.width = width;
  o.height = height;
  Com<IMFMediaType> type;
  hr = video_type(*impl->mf, subtype(c), o, type);
  if (SUCCEEDED(hr)) hr = impl->transform->SetInputType(0, type.get(), 0);
  if (SUCCEEDED(hr)) hr = impl->take_type();
  if (FAILED(hr)) {
    error = mf_failed("the decoder's types", hr);
    return false;
  }
  impl->transform->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
  impl->transform->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
  impl_ = std::move(impl);
  return true;
}

bool PlatformDecoder::decode(std::span<const uint8_t> packet, std::vector<uint8_t>& i420,
                             int& width, int& height, bool& got, std::string& error) {
  got = false;
  if (!impl_) {
    error = "the platform decoder is not open";
    return false;
  }
  Impl& im = *impl_;
  HRESULT hr = S_OK;
  if (packet.empty()) {
    if (!im.ended) {
      im.transform->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
      hr = im.transform->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0);
      im.ended = true;
    }
  } else {
    im.ended = false;
    std::vector<uint8_t> annex_b = std::move(im.head);
    im.head.clear();
    const std::vector<uint8_t> units = track_to_annex_b(packet);
    annex_b.insert(annex_b.end(), units.begin(), units.end());
    Com<IMFSample> sample;
    hr = mf_sample(*im.mf, annex_b.size(), 0, 0, sample, [&](BYTE* p) {
      std::copy(annex_b.begin(), annex_b.end(), p);
      return annex_b.size();
    });
    if (SUCCEEDED(hr)) hr = im.transform->ProcessInput(0, sample.get(), 0);
  }
  if (FAILED(hr)) {
    error = mf_failed("the decoder's ProcessInput", hr);
    return false;
  }
  while (true) {
    std::vector<uint8_t> nv12;
    int64_t time = 0;
    hr = mf_output(*im.mf, *im.transform.get(), nv12, time);
    if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) break;
    if (hr == MF_E_TRANSFORM_STREAM_CHANGE) hr = im.take_type();
    if (FAILED(hr)) {
      error = mf_failed("the decoder's ProcessOutput", hr);
      return false;
    }
    if (nv12.empty()) continue;  // the type had changed
    const auto [w, h] = im.size();
    if (w < static_cast<size_t>(im.width) || h < static_cast<size_t>(im.height) ||
        nv12.size() < w * h * 3 / 2) {
      error = "the decoder's picture is smaller than its track's";
      return false;
    }
    nv12_to_i420(nv12.data(), w, nv12.data() + w * h, w, im.width, im.height,
                 im.ready.emplace_back());
  }
  if (im.ready.empty()) return true;
  i420 = std::move(im.ready.front());
  im.ready.pop_front();
  width = im.width;
  height = im.height;
  got = true;
  return true;
}

}  // namespace ge::capture

#endif
