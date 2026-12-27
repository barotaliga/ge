// MEDIA FOUNDATION'S FUNCTIONS, for the files that code and decode with it on Windows
// (media_foundation.cpp, aac_windows.cpp): the few of mfplat.dll's functions they call, looked up
// in the library when it is there. Windows' N editions, and a Windows Server without its media
// feature, have no mfplat.dll, so a program that linked it would not start there; this way the
// platform's encoder is simply absent and AV1 is used.
//
// ge:summary Media Foundation's functions opened when they run, and its COM pointers and samples
// ge:keywords media-foundation mfplat mft imftransform com-pointer sample getprocaddress windows-n
// ge:skill replay
// ge:test tests/capture_platform_video_test.cpp
#pragma once

#if defined(_WIN32) && GE_ENCODERS

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
// The GUIDs below are defined in each file that names them, so nothing is linked for them.
#include <windows.h>

#include <objbase.h>

#include <initguid.h>

#include <codecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <mftransform.h>
#include <strmif.h>

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ge::capture {

// A COM reference, released when it goes.
template <typename T>
class Com {
 public:
  Com() = default;
  explicit Com(T* owned) : p_(owned) {}
  ~Com() { reset(); }
  Com(const Com&) = delete;
  Com& operator=(const Com&) = delete;
  Com(Com&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
  Com& operator=(Com&& o) noexcept {
    if (this != &o) {
      reset();
      p_ = std::exchange(o.p_, nullptr);
    }
    return *this;
  }
  void reset() {
    if (T* p = std::exchange(p_, nullptr)) p->Release();
  }
  // Where a function writes a new reference.
  T** put() {
    reset();
    return &p_;
  }
  // The same object's other interface; empty when it has none.
  template <typename U>
  Com<U> as() const {
    Com<U> u;
    if (p_) p_->QueryInterface(__uuidof(U), reinterpret_cast<void**>(u.put()));
    return u;
  }
  T* get() const { return p_; }
  T* operator->() const { return p_; }
  explicit operator bool() const { return p_ != nullptr; }

 private:
  T* p_ = nullptr;
};

struct MfApi {
  decltype(&::MFCreateMediaType) CreateMediaType = nullptr;
  decltype(&::MFCreateSample) CreateSample = nullptr;
  decltype(&::MFCreateMemoryBuffer) CreateMemoryBuffer = nullptr;
  decltype(&::MFTEnumEx) TEnumEx = nullptr;
};

// Media Foundation started for this process and COM for every thread of it, once; null with the
// reason in `why` when the machine has none.
const MfApi* mf_api(std::string& why);

// "<what> failed with 0x…" and what to run next.
std::string mf_failed(const char* what, HRESULT hr);

// The machine's transforms of `category` from `in` to `out` (either may be null), best first.
// `flags` are MFT_ENUM_FLAG_*.
std::vector<Com<IMFActivate>> mf_transforms(const MfApi& mf, const GUID& category, UINT32 flags,
                                            const MFT_REGISTER_TYPE_INFO* in,
                                            const MFT_REGISTER_TYPE_INFO* out);

// A sample of `bytes` bytes shown at `time` for `duration` (100 ns units), filled by `fill`
// (nothing for an output's empty one).
template <typename Fill>
HRESULT mf_sample(const MfApi& mf, size_t bytes, int64_t time, int64_t duration,
                  Com<IMFSample>& out, Fill&& fill) {
  Com<IMFMediaBuffer> buffer;
  HRESULT hr = mf.CreateMemoryBuffer(static_cast<DWORD>(bytes), buffer.put());
  if (FAILED(hr)) return hr;
  BYTE* p = nullptr;
  hr = buffer->Lock(&p, nullptr, nullptr);
  if (FAILED(hr)) return hr;
  const size_t filled = fill(p);
  buffer->Unlock();
  buffer->SetCurrentLength(static_cast<DWORD>(filled));
  hr = mf.CreateSample(out.put());
  if (FAILED(hr)) return hr;
  out->AddBuffer(buffer.get());
  out->SetSampleTime(time);
  out->SetSampleDuration(duration);
  return S_OK;
}

// What `transform` has ready on its one output: S_OK with `out` filled, or what it answered
// (MF_E_TRANSFORM_NEED_MORE_INPUT, MF_E_TRANSFORM_STREAM_CHANGE, a failure).
HRESULT mf_output(const MfApi& mf, IMFTransform& transform, std::vector<uint8_t>& out,
                  int64_t& time);

}  // namespace ge::capture

#endif
