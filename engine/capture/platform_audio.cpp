// The platform's AAC encoder (platform_audio.hpp).
//
// ge:summary PlatformAac over AudioToolbox and Media Foundation; the stamps, less the delay
// ge:keywords aac audioconverter imftransform priming delay packet
// ge:skill replay
// ge:test tests/capture_platform_audio_test.cpp
#include "capture/platform_audio.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#if GE_ENCODERS && defined(__APPLE__)
#include <AudioToolbox/AudioToolbox.h>
#elif GE_ENCODERS && defined(_WIN32)
#include "capture/mf_api.hpp"
#endif

namespace ge::capture {

namespace {
[[maybe_unused]] constexpr int kRate = kOpusRate;
}

#if GE_ENCODERS && defined(__APPLE__)

struct PlatformAac::Impl {
  AudioConverterRef converter = nullptr;
  const float* input = nullptr;  // the packet being taken, null once it was
  std::vector<uint8_t> packet;
  ~Impl() {
    if (converter) AudioConverterDispose(converter);
  }
  // Hands the converter one packet's samples, then says there are no more for now.
  static OSStatus feed(AudioConverterRef /*converter*/, UInt32* packets, AudioBufferList* data,
                       AudioStreamPacketDescription** /*described*/, void* user) {
    auto* self = static_cast<Impl*>(user);
    if (!self->input) {
      *packets = 0;
      return kNoMoreForNow;
    }
    *packets = kAacPacketSamples;
    data->mNumberBuffers = 1;
    data->mBuffers[0].mNumberChannels = 2;
    data->mBuffers[0].mDataByteSize = kAacPacketSamples * 2 * sizeof(float);
    data->mBuffers[0].mData = const_cast<float*>(self->input);
    self->input = nullptr;
    return noErr;
  }
  static constexpr OSStatus kNoMoreForNow = 0x67654D72;  // ours: any code but 0 keeps it open
};

std::string_view platform_aac_name() { return "audiotoolbox"; }

bool PlatformAac::open(int bitrate, std::string& error) {
  AudioStreamBasicDescription in{}, out{};
  in.mSampleRate = kRate;
  in.mFormatID = kAudioFormatLinearPCM;
  in.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
  in.mBytesPerPacket = in.mBytesPerFrame = 2 * sizeof(float);
  in.mFramesPerPacket = 1;
  in.mChannelsPerFrame = 2;
  in.mBitsPerChannel = 32;
  out.mSampleRate = kRate;
  out.mFormatID = kAudioFormatMPEG4AAC;
  out.mFramesPerPacket = kAacPacketSamples;
  out.mChannelsPerFrame = 2;
  OSStatus r = AudioConverterNew(&in, &out, &impl_->converter);
  if (r != noErr) {
    error =
        "AudioToolbox has no AAC encoder for 48 kHz stereo (OSStatus " + std::to_string(r) + ")";
    return false;
  }
  const auto rate = static_cast<UInt32>(bitrate);
  AudioConverterSetProperty(impl_->converter, kAudioConverterEncodeBitRate, sizeof(rate), &rate);
  AudioConverterPrimeInfo prime{};
  UInt32 size = sizeof(prime);
  delay_ = 2112;  // what the encoder has always had, when it does not say
  if (AudioConverterGetProperty(impl_->converter, kAudioConverterPrimeInfo, &size, &prime) ==
          noErr &&
      prime.leadingFrames > 0) {
    delay_ = static_cast<int>(prime.leadingFrames);
  }
  UInt32 most = 0;
  size = sizeof(most);
  AudioConverterGetProperty(impl_->converter, kAudioConverterPropertyMaximumOutputPacketSize, &size,
                            &most);
  impl_->packet.resize(std::max<UInt32>(most, 1536));
  return true;
}

bool PlatformAac::encode(const float* stereo, std::vector<Packet>& out, std::string& error) {
  impl_->input = stereo;
  for (;;) {
    AudioBufferList list{};
    list.mNumberBuffers = 1;
    list.mBuffers[0].mNumberChannels = 2;
    list.mBuffers[0].mDataByteSize = static_cast<UInt32>(impl_->packet.size());
    list.mBuffers[0].mData = impl_->packet.data();
    UInt32 packets = 1;
    AudioStreamPacketDescription described{};
    const OSStatus r = AudioConverterFillComplexBuffer(impl_->converter, &Impl::feed, impl_.get(),
                                                       &packets, &list, &described);
    if (r != noErr && r != Impl::kNoMoreForNow) {
      error = "AudioToolbox's AAC encoder failed (OSStatus " + std::to_string(r) + ")";
      return false;
    }
    if (packets > 0 && list.mBuffers[0].mDataByteSize > 0) {
      give({impl_->packet.begin(),
            impl_->packet.begin() + static_cast<ptrdiff_t>(list.mBuffers[0].mDataByteSize)},
           out);
    }
    if (r == Impl::kNoMoreForNow || packets == 0) return true;
  }
}

#elif GE_ENCODERS && defined(_WIN32)

struct PlatformAac::Impl {
  const MfApi* mf = nullptr;
  Com<IMFTransform> encoder;
};

std::string_view platform_aac_name() {
  static const bool has = [] {
    std::string why;
    const MfApi* mf = mf_api(why);
    if (!mf) return false;
    const MFT_REGISTER_TYPE_INFO out{MFMediaType_Audio, MFAudioFormat_AAC};
    return !mf_transforms(*mf, MFT_CATEGORY_AUDIO_ENCODER, MFT_ENUM_FLAG_SYNCMFT, nullptr, &out)
                .empty();
  }();
  return has ? "media-foundation" : "";
}

bool PlatformAac::open(int bitrate, std::string& error) {
  impl_->mf = mf_api(error);
  if (!impl_->mf) return false;
  const MfApi& mf = *impl_->mf;
  const MFT_REGISTER_TYPE_INFO kind{MFMediaType_Audio, MFAudioFormat_AAC};
  const auto found =
      mf_transforms(mf, MFT_CATEGORY_AUDIO_ENCODER, MFT_ENUM_FLAG_SYNCMFT, nullptr, &kind);
  if (found.empty()) {
    error = "this Windows has no AAC encoder; the N editions get one with the Media Feature Pack";
    return false;
  }
  HRESULT hr = found[0]->ActivateObject(__uuidof(IMFTransform),
                                        reinterpret_cast<void**>(impl_->encoder.put()));
  if (FAILED(hr)) {
    error = mf_failed("the AAC encoder's ActivateObject", hr);
    return false;
  }
  Com<IMFMediaType> in, out;
  mf.CreateMediaType(in.put());
  mf.CreateMediaType(out.put());
  if (!in || !out) {
    error = "Media Foundation made no media types for the AAC encoder; run it again";
    return false;
  }
  for (IMFMediaType* t : {in.get(), out.get()}) {
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, kRate);
    t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
  }
  in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
  in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
  in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, kRate * 4);
  out->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
  // The encoder has four rates; the nearest at or over the one asked.
  UINT32 bytes = 24000;
  for (const UINT32 b : {UINT32{20000}, UINT32{16000}, UINT32{12000}}) {
    if (static_cast<int>(b) * 8 >= bitrate) bytes = b;
  }
  out->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytes);
  hr = impl_->encoder->SetOutputType(0, out.get(), 0);
  if (SUCCEEDED(hr)) hr = impl_->encoder->SetInputType(0, in.get(), 0);
  if (FAILED(hr)) {
    error = mf_failed("the AAC encoder's types", hr);
    return false;
  }
  impl_->encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
  impl_->encoder->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
  delay_ = kAacPacketSamples;
  return true;
}

bool PlatformAac::encode(const float* stereo, std::vector<Packet>& out, std::string& error) {
  constexpr size_t kSamples = 2 * kAacPacketSamples;
  Com<IMFSample> sample;
  const int64_t time = (pushed_ - kAacPacketSamples) * 10'000'000 / kRate;
  HRESULT hr = mf_sample(*impl_->mf, kSamples * 2, time,
                         int64_t{kAacPacketSamples} * 10'000'000 / kRate, sample, [&](BYTE* p) {
                           for (size_t i = 0; i < kSamples; i++) {
                             const float v = std::clamp(stereo[i], -1.0f, 1.0f) * 32767.0f;
                             const auto s = static_cast<int16_t>(std::lround(v));
                             p[2 * i] = static_cast<BYTE>(s);
                             p[2 * i + 1] = static_cast<BYTE>(s >> 8);
                           }
                           return kSamples * 2;
                         });
  if (SUCCEEDED(hr)) hr = impl_->encoder->ProcessInput(0, sample.get(), 0);
  if (FAILED(hr)) {
    error = mf_failed("the AAC encoder's ProcessInput", hr);
    return false;
  }
  for (;;) {
    std::vector<uint8_t> data;
    int64_t at = 0;
    hr = mf_output(*impl_->mf, *impl_->encoder.get(), data, at);
    if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) return true;
    if (FAILED(hr)) {
      error = mf_failed("the AAC encoder's ProcessOutput", hr);
      return false;
    }
    if (!data.empty()) give(std::move(data), out);
  }
}

#else

struct PlatformAac::Impl {};

std::string_view platform_aac_name() { return ""; }

bool PlatformAac::open(int /*bitrate*/, std::string& error) {
  error = "this system has no AAC encoder; use Opus sound";
  return false;
}

bool PlatformAac::encode(const float* /*stereo*/, std::vector<Packet>& /*out*/,
                         std::string& error) {
  error = "the AAC encoder is not open; call open first";
  return false;
}

#endif

PlatformAac::PlatformAac() : impl_(std::make_unique<Impl>()) {}
PlatformAac::~PlatformAac() = default;

int64_t PlatformAac::next_ms() const {
  return std::max<int64_t>(0, (packets_ * kAacPacketSamples - delay_) * 1000 / kOpusRate);
}

void PlatformAac::give(std::vector<uint8_t> data, std::vector<Packet>& out) {
  Packet p;
  p.ms = next_ms();
  p.key = true;
  p.data = std::move(data);
  out.push_back(std::move(p));
  packets_++;
}

bool PlatformAac::push(const float* stereo, size_t frames, std::vector<Packet>& out,
                       std::string& error) {
  held_.insert(held_.end(), stereo, stereo + 2 * frames);
  constexpr size_t kPacket = 2 * size_t{kAacPacketSamples};
  size_t used = 0;
  for (; held_.size() - used >= kPacket; used += kPacket) {
    pushed_ += kAacPacketSamples;
    if (!encode(&held_[used], out, error)) return false;
  }
  held_.erase(held_.begin(), held_.begin() + static_cast<ptrdiff_t>(used));
  return true;
}

bool PlatformAac::finish(std::vector<Packet>& out, std::string& error) {
  const int64_t whole = pushed_ + static_cast<int64_t>(held_.size() / 2) + delay_;
  const std::vector<float> silence(2 * size_t{kAacPacketSamples}, 0.0f);
  // An encoder that gives nothing back is not waited for past its own delay.
  for (int i = 0; i < 8 && packets_ * kAacPacketSamples < whole; i++) {
    if (!push(silence.data(), kAacPacketSamples, out, error)) return false;
  }
  return true;
}

}  // namespace ge::capture
