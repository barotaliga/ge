// Media Foundation's functions (mf_api.hpp): the library opened from the system's own directory,
// the platform started, a transform's output taken.
//
// ge:summary Media Foundation opened and started once; transforms listed, samples taken
// ge:keywords media-foundation mfplat mftenumex processoutput mta com
// ge:skill replay
// ge:test tests/capture_platform_video_test.cpp
#include "capture/mf_api.hpp"

#if defined(_WIN32) && GE_ENCODERS

#include <algorithm>
#include <cstdio>

namespace ge::capture {

namespace {

struct Opened {
  MfApi api;
  std::string why;  // empty when it opened
};

Opened open_library() {
  Opened o;
  // The system's directory only: a library of that name beside the game is not it.
  HMODULE lib = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!lib) {
    o.why =
        "this Windows has no Media Foundation (an N edition, or a server without its media "
        "feature); install Microsoft's Media Feature Pack, or record with --codec=av1";
    return o;
  }
  bool all = true;
  const auto find = [&](auto& f, const char* name) {
    f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(
        reinterpret_cast<void*>(GetProcAddress(lib, name)));
    all = all && f != nullptr;
  };
  decltype(&::MFStartup) startup = nullptr;
  find(startup, "MFStartup");
  find(o.api.CreateMediaType, "MFCreateMediaType");
  find(o.api.CreateSample, "MFCreateSample");
  find(o.api.CreateMemoryBuffer, "MFCreateMemoryBuffer");
  find(o.api.TEnumEx, "MFTEnumEx");
  if (!all) {
    o.why = "this Windows' mfplat.dll lacks a function the encoder calls; record with --codec=av1";
    return o;
  }
  // Every thread of the process that has no apartment of its own is in the multithreaded one from
  // here on, so the recorder's worker may call what the game's thread opened.
  CO_MTA_USAGE_COOKIE cookie = nullptr;
  CoIncrementMTAUsage(&cookie);
  const HRESULT hr = startup(MF_VERSION, MFSTARTUP_LITE);
  if (FAILED(hr)) o.why = mf_failed("MFStartup", hr);
  return o;
}

}  // namespace

const MfApi* mf_api(std::string& why) {
  static const Opened o = open_library();
  why = o.why;
  return o.why.empty() ? &o.api : nullptr;
}

std::string mf_failed(const char* what, HRESULT hr) {
  char code[16];
  std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
  std::string s = what;
  s.append(" failed with ").append(code);
  s.append("; run tests/capture_platform_video_test.cpp on this machine (skill: replay)");
  return s;
}

std::vector<Com<IMFActivate>> mf_transforms(const MfApi& mf, const GUID& category, UINT32 flags,
                                            const MFT_REGISTER_TYPE_INFO* in,
                                            const MFT_REGISTER_TYPE_INFO* out) {
  IMFActivate** list = nullptr;
  UINT32 n = 0;
  std::vector<Com<IMFActivate>> all;
  if (FAILED(mf.TEnumEx(category, flags, in, out, &list, &n))) return all;
  for (UINT32 i = 0; i < n; i++) all.emplace_back(list[i]);
  CoTaskMemFree(list);
  return all;
}

HRESULT mf_output(const MfApi& mf, IMFTransform& transform, std::vector<uint8_t>& out,
                  int64_t& time) {
  MFT_OUTPUT_STREAM_INFO info{};
  HRESULT hr = transform.GetOutputStreamInfo(0, &info);
  if (FAILED(hr)) return hr;
  Com<IMFSample> ours;
  constexpr DWORD kGivesItsOwn =
      MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES;
  if ((info.dwFlags & kGivesItsOwn) == 0) {
    hr = mf_sample(mf, std::max<DWORD>(info.cbSize, 1U << 16), 0, 0, ours,
                   [](BYTE*) { return size_t{0}; });
    if (FAILED(hr)) return hr;
  }
  MFT_OUTPUT_DATA_BUFFER slot{};
  slot.pSample = ours.get();
  DWORD status = 0;
  hr = transform.ProcessOutput(0, 1, &slot, &status);
  const Com<IMFCollection> events(slot.pEvents);
  Com<IMFSample> theirs;
  if (slot.pSample != ours.get()) theirs = Com<IMFSample>(slot.pSample);
  if (FAILED(hr)) return hr;
  if (!slot.pSample) return MF_E_TRANSFORM_NEED_MORE_INPUT;
  LONGLONG t = 0;
  slot.pSample->GetSampleTime(&t);
  time = t;
  Com<IMFMediaBuffer> whole;
  hr = slot.pSample->ConvertToContiguousBuffer(whole.put());
  if (FAILED(hr)) return hr;
  BYTE* p = nullptr;
  DWORD n = 0;
  hr = whole->Lock(&p, nullptr, &n);
  if (FAILED(hr)) return hr;
  out.assign(p, p + n);
  whole->Unlock();
  return S_OK;
}

}  // namespace ge::capture

#endif
