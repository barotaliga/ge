// ProRes by VideoToolbox (prores.hpp): a compression session of the kind asked for, fed 10-bit
// planes, one packet a picture, each waited for. The hardware encoder is asked for and the
// system's software one taken without it. Built only on Apple's platforms with GE_ENCODERS on.
//
// ge:summary VideoToolbox's ProRes session: 10-bit planes in, one packet a picture out
// ge:keywords prores videotoolbox vtcompressionsession x422 x444 macos
// ge:skill replay movie
// ge:test tests/capture_prores_test.cpp
#include "capture/prores.hpp"

#if defined(__APPLE__) && GE_ENCODERS

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>

#include <mutex>

namespace ge::capture {
namespace {

std::string failed(const char* what, OSStatus s) {
  return std::string(what) + " failed with OSStatus " + std::to_string(static_cast<int>(s)) +
         ": save it lossless instead";
}

}  // namespace

std::string_view prores_encoder_name() { return "videotoolbox"; }

struct ProResEncoder::Impl {
  VTCompressionSessionRef session = nullptr;
  int width = 0, height = 0;
  bool half = true;
  int64_t count = 0;
  int32_t ticks = 60000;
  int64_t each = 1000;
  std::mutex mu;  // the callback comes on a thread of the system's
  std::vector<uint8_t>* out = nullptr;
  std::string error;

  ~Impl() {
    if (!session) return;
    VTCompressionSessionInvalidate(session);
    CFRelease(session);
  }

  void encoded(OSStatus status, CMSampleBufferRef sample) {
    const std::lock_guard lock(mu);
    CMBlockBufferRef block =
        status == noErr && sample ? CMSampleBufferGetDataBuffer(sample) : nullptr;
    if (!block || !out) {
      error = status == noErr ? "the ProRes encoder gave no picture back"
                              : failed("the ProRes encoder", status);
      return;
    }
    const size_t at = out->size(), n = CMBlockBufferGetDataLength(block);
    out->resize(at + n);
    if (CMBlockBufferCopyDataBytes(block, 0, n, out->data() + at) != kCMBlockBufferNoErr)
      error = "a ProRes picture could not be copied out";
  }
};

ProResEncoder::ProResEncoder() = default;
ProResEncoder::~ProResEncoder() = default;

bool ProResEncoder::open(ProRes kind, int width, int height, double fps, std::string& error) {
  auto im = std::make_unique<Impl>();
  im->width = width;
  im->height = height;
  im->half = kind != ProRes::k4444;
  im->each = static_cast<int64_t>(60000 / fps + 0.5);
  const auto number = [](int64_t v) { return CFNumberCreate(nullptr, kCFNumberSInt64Type, &v); };
  const auto dictionary = [] {
    return CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                     &kCFTypeDictionaryValueCallBacks);
  };
  CFMutableDictionaryRef spec = dictionary(), pixels = dictionary(), surface = dictionary();
  CFDictionarySetValue(spec, kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder,
                       kCFBooleanTrue);
  const auto put = [&](CFStringRef key, int64_t v) {
    CFNumberRef n = number(v);
    CFDictionarySetValue(pixels, key, n);
    CFRelease(n);
  };
  put(kCVPixelBufferPixelFormatTypeKey,
      im->half ? int64_t{kCVPixelFormatType_422YpCbCr10BiPlanarVideoRange}
               : int64_t{kCVPixelFormatType_444YpCbCr10BiPlanarVideoRange});
  put(kCVPixelBufferWidthKey, width);
  put(kCVPixelBufferHeightKey, height);
  CFDictionarySetValue(pixels, kCVPixelBufferIOSurfacePropertiesKey, surface);
  const CMVideoCodecType type = kind == ProRes::k422     ? kCMVideoCodecType_AppleProRes422
                                : kind == ProRes::k422Hq ? kCMVideoCodecType_AppleProRes422HQ
                                                         : kCMVideoCodecType_AppleProRes4444;
  const VTCompressionOutputCallback back = [](void* self, void*, OSStatus status, VTEncodeInfoFlags,
                                              CMSampleBufferRef sample) {
    static_cast<Impl*>(self)->encoded(status, sample);
  };
  OSStatus s = VTCompressionSessionCreate(nullptr, width, height, type, spec, pixels, nullptr, back,
                                          im.get(), &im->session);
  CFRelease(spec), CFRelease(pixels), CFRelease(surface);
  if (s != noErr) {
    error = failed("the system's ProRes encoder", s);
    return false;
  }
  VTSessionSetProperty(im->session, kVTCompressionPropertyKey_RealTime, kCFBooleanFalse);
  VTSessionSetProperty(im->session, kVTCompressionPropertyKey_ColorPrimaries,
                       kCVImageBufferColorPrimaries_ITU_R_709_2);
  VTSessionSetProperty(im->session, kVTCompressionPropertyKey_TransferFunction,
                       kCVImageBufferTransferFunction_ITU_R_709_2);
  VTSessionSetProperty(im->session, kVTCompressionPropertyKey_YCbCrMatrix,
                       kCVImageBufferYCbCrMatrix_ITU_R_709_2);
  s = VTCompressionSessionPrepareToEncodeFrames(im->session);
  if (s != noErr) {
    error = failed("the system's ProRes encoder", s);
    return false;
  }
  CFTypeRef on = nullptr;
  hardware_ = VTSessionCopyProperty(im->session,
                                    kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder,
                                    nullptr, reinterpret_cast<void*>(&on)) == noErr &&
              on == kCFBooleanTrue;
  if (on) CFRelease(on);
  impl_ = std::move(im);
  return true;
}

bool ProResEncoder::encode(const lab::Picture& p, std::vector<uint8_t>& out, std::string& error) {
  if (!impl_ || p.width != impl_->width || p.height != impl_->height) {
    error = impl_ ? "a picture is not the film's size" : "the ProRes encoder is not open";
    return false;
  }
  CVPixelBufferPoolRef pool = VTCompressionSessionGetPixelBufferPool(impl_->session);
  CVPixelBufferRef pixels = nullptr;
  if (!pool || CVPixelBufferPoolCreatePixelBuffer(nullptr, pool, &pixels) != kCVReturnSuccess) {
    error = "the ProRes encoder had no room for a picture";
    return false;
  }
  CVPixelBufferLockBaseAddress(pixels, 0);
  ten_bit_planes(p, impl_->half,
                 static_cast<uint16_t*>(CVPixelBufferGetBaseAddressOfPlane(pixels, 0)),
                 CVPixelBufferGetBytesPerRowOfPlane(pixels, 0) / 2,
                 static_cast<uint16_t*>(CVPixelBufferGetBaseAddressOfPlane(pixels, 1)),
                 CVPixelBufferGetBytesPerRowOfPlane(pixels, 1) / 2);
  CVPixelBufferUnlockBaseAddress(pixels, 0);
  const size_t before = out.size();
  {
    const std::lock_guard lock(impl_->mu);
    impl_->out = &out;
    impl_->error.clear();
  }
  const CMTime at = CMTimeMake(impl_->count++ * impl_->each, impl_->ticks);
  OSStatus s = VTCompressionSessionEncodeFrame(impl_->session, pixels, at, kCMTimeInvalid, nullptr,
                                               nullptr, nullptr);
  if (s == noErr) s = VTCompressionSessionCompleteFrames(impl_->session, kCMTimeInvalid);
  CVPixelBufferRelease(pixels);
  const std::lock_guard lock(impl_->mu);
  impl_->out = nullptr;
  if (s != noErr) error = failed("the ProRes encoder", s);
  if (s == noErr && !impl_->error.empty()) error = impl_->error;
  return s == noErr && impl_->error.empty() && out.size() > before;
}

}  // namespace ge::capture

#endif
