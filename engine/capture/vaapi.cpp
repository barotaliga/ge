// The platform's encoder on Linux (platform_video.hpp): H.264 by the graphics card, through VA-API
// (va_api.hpp: the player's own library, loaded when it is there). Built with GE_VAAPI
// (cmake/Vaapi.cmake); platform_video.cpp is the stub elsewhere.
//
// OPENING tries every graphics card's node in turn and takes the first whose driver codes H.264:
// High profile, then Main, then Constrained Baseline, by the full encoder or the low-power one (all
// that newer Intel chips have). The encoder is asked for what the driver says it can do: a rate
// held around the bitrate (VBR, else CBR, else a constant quantiser), and the stream's headers
// written here (h264_headers.hpp) where it takes them, its own where it does not. `open` then codes
// one black picture: a driver that lists an encoder and fails to run it is found out there, so
// `auto` can still fall back to the engine's AV1, and the track's `avcC` record comes from what
// the driver really wrote.
//
// A PICTURE: copied as NV12 into the input surface (coded up to whole macroblocks, the edge
// repeated), an IDR picture every `key_seconds` of the pictures' own clock, else a P picture off
// the one before; the call waits for its coded bytes and turns them into the track's packet
// (annexb.hpp). Two reconstructed pictures take turns: the one being coded and the one it refers
// to.
//
// HEVC is not built here yet, and says so. THE DECODER is not either: a file is checked with
// ffmpeg, which decodes on the processor.
//
// ge:summary H.264 on Linux by the graphics card's encoder through VA-API, a packet a picture
// ge:keywords vaapi va-api libva linux hardware-encoder h264 render-node encslice low-power
// ge:keywords packed-header rate-control vbr cbr cqp idr nv12 avcc intel amd mesa
// ge:skill replay
// ge:test tests/capture_vaapi_test.cpp
#include "capture/platform_video.hpp"

#if GE_VAAPI

#include <va/va.h>
#include <va/va_enc_h264.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "capture/annexb.hpp"
#include "capture/h264_headers.hpp"
#include "capture/va_api.hpp"
#include "capture/yuv.hpp"

namespace ge::capture {

namespace {

constexpr const char* kFallBack =
    "; record with --codec=av1, or --codec=auto to fall back to it (skill: replay)";

// The library's own notes go nowhere: what matters comes back as an error here.
void quiet(void*, const char*) {}

struct Way {
  VAProfile profile;
  int idc;
};
constexpr Way kWays[] = {
    {VAProfileH264High, 100}, {VAProfileH264Main, 77}, {VAProfileH264ConstrainedBaseline, 66}};

}  // namespace

struct PlatformEncoder::Impl {
  const VaTable* va = nullptr;
  VADisplay display = nullptr;
  int node = -1;
  bool up = false;  // vaInitialize done
  VAConfigID config = VA_INVALID_ID;
  VAContextID context = VA_INVALID_ID;
  VASurfaceID surfaces[3] = {VA_INVALID_ID, VA_INVALID_ID, VA_INVALID_ID};  // input, two coded
  VABufferID coded = VA_INVALID_ID;
  VAImage image{};
  VAProfile profile = VAProfileNone;
  VAEntrypoint entry = VAEntrypointEncSlice;
  uint32_t rate_mode = VA_RC_CQP;
  uint32_t packed = 0;  // the packed headers the driver takes

  H264Stream stream;
  std::string driver;
  double key_ms = 2000;
  int qp = kH264InitQp;
  bool rate_told = false;
  bool need_key = true;
  int64_t last_key = 0;
  uint32_t frame = 0;  // since the last IDR picture
  uint32_t idr = 0;
  int recon = 0;  // which reconstructed surface the next picture is coded into
  std::vector<VABufferID> buffers;
  std::vector<uint8_t> stream_bytes;

  ~Impl() { close(); }

  void close() {
    if (up) {
      drop_buffers();
      if (image.image_id != VA_INVALID_ID && image.width > 0)
        va->DestroyImage(display, image.image_id);
      if (coded != VA_INVALID_ID) va->DestroyBuffer(display, coded);
      if (context != VA_INVALID_ID) va->DestroyContext(display, context);
      if (surfaces[0] != VA_INVALID_ID) va->DestroySurfaces(display, surfaces, 3);
      if (config != VA_INVALID_ID) va->DestroyConfig(display, config);
      va->Terminate(display);
    }
    if (display) va->close_node(node);
    up = false;
    display = nullptr;
    image = VAImage{};
    coded = context = config = VA_INVALID_ID;
    surfaces[0] = VA_INVALID_ID;
  }

  void drop_buffers() {
    for (const VABufferID b : buffers) va->DestroyBuffer(display, b);
    buffers.clear();
  }

  std::string failed(const char* what, VAStatus s) const {
    return std::string("the graphics card's encoder failed at ") + what + " (" + va->ErrorStr(s) +
           ")";
  }

  // Whether this display codes H.264: picks the profile, the entry point and the attributes.
  bool pick(int width, int height, std::string& why) {
    std::vector<VAEntrypoint> entries(
        static_cast<size_t>(std::max(1, va->MaxNumEntrypoints(display))));
    why = "its driver codes no H.264";
    for (const Way& w : kWays) {
      int n = 0;
      if (va->QueryConfigEntrypoints(display, w.profile, entries.data(), &n) != VA_STATUS_SUCCESS) {
        continue;
      }
      for (const VAEntrypoint e : {VAEntrypointEncSlice, VAEntrypointEncSliceLP}) {
        if (std::find(entries.begin(), entries.begin() + n, e) == entries.begin() + n) continue;
        VAConfigAttrib a[5] = {{VAConfigAttribRTFormat, 0},
                               {VAConfigAttribRateControl, 0},
                               {VAConfigAttribEncPackedHeaders, 0},
                               {VAConfigAttribMaxPictureWidth, 0},
                               {VAConfigAttribMaxPictureHeight, 0}};
        if (va->GetConfigAttributes(display, w.profile, e, a, 5) != VA_STATUS_SUCCESS) continue;
        const auto has = [&](int i) { return a[i].value != VA_ATTRIB_NOT_SUPPORTED; };
        if (!has(0) || (a[0].value & VA_RT_FORMAT_YUV420) == 0) continue;
        if ((has(3) && a[3].value > 0 && a[3].value < static_cast<uint32_t>(width)) ||
            (has(4) && a[4].value > 0 && a[4].value < static_cast<uint32_t>(height))) {
          why = "its H.264 encoder takes at most " + std::to_string(a[3].value) + "x" +
                std::to_string(a[4].value);
          continue;
        }
        profile = w.profile;
        entry = e;
        stream.profile = w.idc;
        stream.cabac = w.idc != 66;
        const uint32_t rates = has(1) ? a[1].value : VA_RC_CQP;
        rate_mode = (rates & VA_RC_VBR) != 0   ? VA_RC_VBR
                    : (rates & VA_RC_CBR) != 0 ? VA_RC_CBR
                                               : VA_RC_CQP;
        packed = has(2) ? a[2].value : 0;
        return true;
      }
    }
    return false;
  }

  bool start(const VaTable& table, const std::string& path, const PlatformVideoOptions& o,
             std::string& e) {
    va = &table;
    display = va->open_node(path, node);
    if (!display) {
      e = "it could not be opened";
      return false;
    }
    va->SetErrorCallback(display, quiet, nullptr);
    va->SetInfoCallback(display, quiet, nullptr);
    int major = 0, minor = 0;
    VAStatus s = va->Initialize(display, &major, &minor);
    if (s != VA_STATUS_SUCCESS) {
      e = std::string("it has no VA-API driver (") + va->ErrorStr(s) + ")";
      return false;
    }
    up = true;
    if (const char* v = va->QueryVendorString(display)) driver = v;
    if (!pick(o.width, o.height, e)) return false;
    // A constant quality is a constant quantiser, where the driver has one: 51 the worst, 10 as
    // good as a still needs.
    if (o.quality > 0) {
      rate_mode = VA_RC_CQP;
      qp = static_cast<int>(std::lround(51 - 41 * std::min(o.quality, 1.0)));
    }
    stream.width = o.width;
    stream.height = o.height;
    stream.fps = o.fps;
    stream.bitrate = o.bitrate > 0 ? o.bitrate : default_bitrate(o);
    stream.level = h264_level(stream);
    key_ms = o.key_seconds * 1000;

    VAConfigAttrib want[3] = {{VAConfigAttribRTFormat, VA_RT_FORMAT_YUV420},
                              {VAConfigAttribRateControl, rate_mode},
                              {VAConfigAttribEncPackedHeaders, packed}};
    s = va->CreateConfig(display, profile, entry, want, packed != 0 ? 3 : 2, &config);
    if (s != VA_STATUS_SUCCESS) return tell(e, "CreateConfig", s);
    const auto w = static_cast<uint32_t>(stream.mb_width() * 16);
    const auto h = static_cast<uint32_t>(stream.mb_height() * 16);
    s = va->CreateSurfaces(display, VA_RT_FORMAT_YUV420, w, h, surfaces, 3, nullptr, 0);
    if (s != VA_STATUS_SUCCESS) return tell(e, "CreateSurfaces", s);
    s = va->CreateContext(display, config, static_cast<int>(w), static_cast<int>(h), VA_PROGRESSIVE,
                          surfaces, 3, &context);
    if (s != VA_STATUS_SUCCESS) return tell(e, "CreateContext", s);
    // Room for the picture uncompressed, the most a macroblock can take, and the headers.
    s = va->CreateBuffer(display, context, VAEncCodedBufferType, w * h * 3 / 2 + 65536, 1, nullptr,
                         &coded);
    if (s != VA_STATUS_SUCCESS) return tell(e, "CreateBuffer", s);
    VAImageFormat nv12{};
    nv12.fourcc = VA_FOURCC_NV12;
    nv12.byte_order = VA_LSB_FIRST;
    nv12.bits_per_pixel = 12;
    s = va->CreateImage(display, &nv12, static_cast<int>(w), static_cast<int>(h), &image);
    if (s != VA_STATUS_SUCCESS) {
      image = VAImage{};
      return tell(e, "CreateImage", s);
    }
    return true;
  }

  bool tell(std::string& e, const char* what, VAStatus s) const {
    e = failed(what, s);
    return false;
  }

  bool add(VABufferType type, const void* data, size_t size, std::string& e) {
    VABufferID id = VA_INVALID_ID;
    // The library copies the bytes; its interface is only not const.
    const VAStatus s = va->CreateBuffer(display, context, type, static_cast<unsigned>(size), 1,
                                        const_cast<void*>(data), &id);
    if (s != VA_STATUS_SUCCESS) return tell(e, "CreateBuffer", s);
    buffers.push_back(id);
    return true;
  }

  template <typename T>
  bool add_misc(VAEncMiscParameterType type, const T& value, std::string& e) {
    std::vector<uint8_t> b(sizeof(VAEncMiscParameterBuffer) + sizeof(T));
    VAEncMiscParameterBuffer head{};
    head.type = type;
    std::memcpy(b.data(), &head, sizeof(head));
    std::memcpy(b.data() + sizeof(head), &value, sizeof(T));
    return add(VAEncMiscParameterBufferType, b.data(), b.size(), e);
  }

  // `nal` behind a start code, as a header the driver puts in the stream as it is.
  bool add_packed(uint32_t type, const std::vector<uint8_t>& nal, size_t bits, std::string& e) {
    std::vector<uint8_t> b = {0, 0, 0, 1};
    b.insert(b.end(), nal.begin(), nal.end());
    VAEncPackedHeaderParameterBuffer p{};
    p.type = type;
    p.bit_length = static_cast<uint32_t>(32 + bits);
    p.has_emulation_bytes = 1;
    return add(VAEncPackedHeaderParameterBufferType, &p, sizeof(p), e) &&
           add(VAEncPackedHeaderDataBufferType, b.data(), b.size(), e);
  }

  // The input surface filled with `i420`, its edge repeated to whole macroblocks.
  bool upload(std::span<const uint8_t> i420, std::string& e) {
    void* mapped = nullptr;
    VAStatus s = va->MapBuffer(display, image.buf, &mapped);
    if (s != VA_STATUS_SUCCESS) return tell(e, "MapBuffer", s);
    auto* base = static_cast<uint8_t*>(mapped);
    uint8_t* y = base + image.offsets[0];
    uint8_t* uv = base + image.offsets[1];
    const size_t ys = image.pitches[0], uvs = image.pitches[1];
    i420_to_nv12(i420, stream.width, stream.height, y, ys, uv, uvs);
    const auto w = static_cast<size_t>(stream.width), h = static_cast<size_t>(stream.height);
    const auto fw = static_cast<size_t>(stream.mb_width()) * 16;
    const auto fh = static_cast<size_t>(stream.mb_height()) * 16;
    for (size_t r = 0; r < h && fw > w; r++) std::memset(y + r * ys + w, y[r * ys + w - 1], fw - w);
    for (size_t r = 0; r < h / 2; r++) {
      for (size_t c = w; c < fw; c++) uv[r * uvs + c] = uv[r * uvs + c - 2];
    }
    for (size_t r = h; r < fh; r++) std::memcpy(y + r * ys, y + (h - 1) * ys, fw);
    for (size_t r = h / 2; r < fh / 2; r++) std::memcpy(uv + r * uvs, uv + (h / 2 - 1) * uvs, fw);
    va->UnmapBuffer(display, image.buf);
    s = va->PutImage(display, surfaces[0], image.image_id, 0, 0, static_cast<uint32_t>(fw),
                     static_cast<uint32_t>(fh), 0, 0, static_cast<uint32_t>(fw),
                     static_cast<uint32_t>(fh));
    return s == VA_STATUS_SUCCESS || tell(e, "PutImage", s);
  }

  bool add_rate(std::string& e) {
    if (rate_mode == VA_RC_CQP) return true;
    VAEncMiscParameterRateControl rc{};
    // VBR's ceiling is a quarter over its target; CBR's is the target itself.
    const bool vbr = rate_mode == VA_RC_VBR;
    rc.bits_per_second = static_cast<uint32_t>(vbr ? stream.bitrate * 5 / 4 : stream.bitrate);
    rc.target_percentage = vbr ? 80 : 100;
    rc.window_size = 1000;
    rc.initial_qp = kH264InitQp;
    rc.rc_flags.bits.disable_frame_skip = 1;
    VAEncMiscParameterHRD hrd{};
    hrd.buffer_size = rc.bits_per_second;  // a second of the stream
    hrd.initial_buffer_fullness = rc.bits_per_second / 4 * 3;
    VAEncMiscParameterFrameRate fr{};
    fr.framerate = 1000U << 16 | static_cast<uint32_t>(std::lround(stream.fps * 1000)) % 65536;
    if (stream.fps * 1000 >= 65536) fr.framerate = static_cast<uint32_t>(std::lround(stream.fps));
    rate_told = true;
    return add_misc(VAEncMiscParameterTypeRateControl, rc, e) &&
           add_misc(VAEncMiscParameterTypeFrameRate, fr, e) &&
           add_misc(VAEncMiscParameterTypeHRD, hrd, e);
  }

  bool add_sequence(std::string& e) {
    VAEncSequenceParameterBufferH264 q{};
    q.level_idc = static_cast<uint8_t>(stream.level);
    q.intra_period = static_cast<uint32_t>(std::max(1L, std::lround(stream.fps * key_ms / 1000)));
    q.intra_idr_period = q.intra_period;
    q.ip_period = 1;
    q.bits_per_second = rate_mode == VA_RC_CQP ? 0 : static_cast<uint32_t>(stream.bitrate);
    q.max_num_ref_frames = 1;
    q.picture_width_in_mbs = static_cast<uint16_t>(stream.mb_width());
    q.picture_height_in_mbs = static_cast<uint16_t>(stream.mb_height());
    q.seq_fields.bits.chroma_format_idc = 1;
    q.seq_fields.bits.frame_mbs_only_flag = 1;
    q.seq_fields.bits.direct_8x8_inference_flag = 1;
    q.seq_fields.bits.log2_max_frame_num_minus4 = kH264FrameNumBits - 4;
    q.seq_fields.bits.log2_max_pic_order_cnt_lsb_minus4 = kH264OrderBits - 4;
    const int right = (stream.mb_width() * 16 - stream.width) / 2;
    const int bottom = (stream.mb_height() * 16 - stream.height) / 2;
    q.frame_cropping_flag = right > 0 || bottom > 0 ? 1 : 0;
    q.frame_crop_right_offset = static_cast<uint32_t>(right);
    q.frame_crop_bottom_offset = static_cast<uint32_t>(bottom);
    q.vui_parameters_present_flag = 1;
    q.vui_fields.bits.timing_info_present_flag = 1;
    q.vui_fields.bits.bitstream_restriction_flag = 1;
    q.vui_fields.bits.log2_max_mv_length_horizontal = 15;
    q.vui_fields.bits.log2_max_mv_length_vertical = 15;
    q.vui_fields.bits.motion_vectors_over_pic_boundaries_flag = 1;
    q.num_units_in_tick = 1000;
    q.time_scale = static_cast<uint32_t>(std::lround(stream.fps * 2000));
    return add(VAEncSequenceParameterBufferType, &q, sizeof(q), e);
  }

  bool encode(std::span<const uint8_t> i420, int64_t ms, std::vector<Packet>& out,
              ParameterSets* sets, std::string& e) {
    if (!upload(i420, e)) return false;
    // Half a frame early counts as due, so a steady rate gets its keyframe on the second.
    const bool key = need_key || static_cast<double>(ms - last_key) >=
                                     key_ms - 500.0 / std::max(1.0, stream.fps);
    if (key) {
      frame = 0;
      idr++;
      last_key = ms;
    }
    const VASurfaceID into = surfaces[1 + recon], from = surfaces[2 - recon];

    VAPictureH264 none{};
    none.picture_id = VA_INVALID_SURFACE;
    none.flags = VA_PICTURE_H264_INVALID;
    VAPictureH264 before{};
    before.picture_id = from;
    before.frame_idx = (frame - 1) % (1U << kH264FrameNumBits);
    before.flags = VA_PICTURE_H264_SHORT_TERM_REFERENCE;
    before.TopFieldOrderCnt = before.BottomFieldOrderCnt = static_cast<int32_t>(2 * frame) - 2;

    VAEncPictureParameterBufferH264 p{};
    p.CurrPic.picture_id = into;
    p.CurrPic.frame_idx = frame % (1U << kH264FrameNumBits);
    p.CurrPic.TopFieldOrderCnt = p.CurrPic.BottomFieldOrderCnt = static_cast<int32_t>(2 * frame);
    std::fill(std::begin(p.ReferenceFrames), std::end(p.ReferenceFrames), none);
    if (!key) p.ReferenceFrames[0] = before;
    p.coded_buf = coded;
    p.frame_num = static_cast<uint16_t>(p.CurrPic.frame_idx);
    p.pic_init_qp = kH264InitQp;
    p.pic_fields.bits.idr_pic_flag = key ? 1 : 0;
    p.pic_fields.bits.reference_pic_flag = 1;
    p.pic_fields.bits.entropy_coding_mode_flag = stream.cabac ? 1 : 0;
    p.pic_fields.bits.transform_8x8_mode_flag = stream.profile >= 100 ? 1 : 0;
    p.pic_fields.bits.deblocking_filter_control_present_flag = 1;

    VAEncSliceParameterBufferH264 l{};
    l.num_macroblocks = static_cast<uint32_t>(stream.mb_width() * stream.mb_height());
    l.macroblock_info = VA_INVALID_ID;
    l.slice_type = key ? 2 : 0;
    l.idr_pic_id = static_cast<uint16_t>(idr % 2);
    l.pic_order_cnt_lsb = static_cast<uint16_t>(2 * frame % (1U << kH264OrderBits));
    std::fill(std::begin(l.RefPicList0), std::end(l.RefPicList0), none);
    std::fill(std::begin(l.RefPicList1), std::end(l.RefPicList1), none);
    if (!key) l.RefPicList0[0] = before;
    const int qp_delta = rate_mode == VA_RC_CQP ? qp - kH264InitQp : 0;
    l.slice_qp_delta = static_cast<int8_t>(qp_delta);

    bool ok = true;
    if (key) ok = add_sequence(e);
    if (ok && (key || !rate_told)) ok = add_rate(e);
    if (ok) ok = add(VAEncPictureParameterBufferType, &p, sizeof(p), e);
    if (ok && key && (packed & VA_ENC_PACKED_HEADER_SEQUENCE) != 0) {
      const std::vector<uint8_t> sps = h264_sps(stream);
      ok = add_packed(VAEncPackedHeaderSequence, sps, sps.size() * 8, e);
    }
    if (ok && key && (packed & VA_ENC_PACKED_HEADER_PICTURE) != 0) {
      const std::vector<uint8_t> pps = h264_pps(stream);
      ok = add_packed(VAEncPackedHeaderPicture, pps, pps.size() * 8, e);
    }
    if (ok && (packed & VA_ENC_PACKED_HEADER_SLICE) != 0) {
      size_t bits = 0;
      H264Slice slice{key, frame, idr};
      slice.qp_delta = qp_delta;
      const std::vector<uint8_t> head = h264_slice_header(stream, slice, bits);
      const std::vector<uint8_t> safe = with_escapes(head);
      ok = add_packed(VAEncPackedHeaderSlice, safe, bits + 8 * (safe.size() - head.size()), e);
    }
    if (ok) ok = add(VAEncSliceParameterBufferType, &l, sizeof(l), e);
    if (ok) ok = run(e);
    drop_buffers();
    if (!ok) return false;

    stream_bytes.clear();
    if (!take(e)) return false;
    if (sets) sets->take(PlatformCodec::kH264, stream_bytes);
    Packet k;
    k.ms = ms;
    k.key = to_track(PlatformCodec::kH264, stream_bytes, k.data);
    if (k.data.empty()) {
      e = "the graphics card's encoder gave no picture back";
      return false;
    }
    out.push_back(std::move(k));
    need_key = false;
    frame++;
    recon = 1 - recon;
    return true;
  }

  bool run(std::string& e) {
    VAStatus s = va->BeginPicture(display, context, surfaces[0]);
    if (s != VA_STATUS_SUCCESS) return tell(e, "BeginPicture", s);
    s = va->RenderPicture(display, context, buffers.data(), static_cast<int>(buffers.size()));
    // A picture begun is always ended, or the next one is refused.
    const VAStatus ended = va->EndPicture(display, context);
    if (s != VA_STATUS_SUCCESS) return tell(e, "RenderPicture", s);
    if (ended != VA_STATUS_SUCCESS) return tell(e, "EndPicture", ended);
    s = va->SyncSurface(display, surfaces[0]);
    return s == VA_STATUS_SUCCESS || tell(e, "SyncSurface", s);
  }

  // The coded picture out of the driver's buffer, segment by segment.
  bool take(std::string& e) {
    void* mapped = nullptr;
    const VAStatus s = va->MapBuffer(display, coded, &mapped);
    if (s != VA_STATUS_SUCCESS) return tell(e, "MapBuffer", s);
    bool whole = true;
    for (auto* seg = static_cast<const VACodedBufferSegment*>(mapped); seg != nullptr;
         seg = static_cast<const VACodedBufferSegment*>(seg->next)) {
      whole = whole && (seg->status & VA_CODED_BUF_STATUS_SLICE_OVERFLOW_MASK) == 0;
      const auto* b = static_cast<const uint8_t*>(seg->buf);
      stream_bytes.insert(stream_bytes.end(), b, b + seg->size);
    }
    va->UnmapBuffer(display, coded);
    if (!whole) e = "the graphics card's encoder ran out of room for a picture";
    return whole;
  }
};

std::string_view platform_encoder_name(PlatformCodec c) {
  if (c != PlatformCodec::kH264) return "";
  std::string why;
  const VaTable* va = va_table(why);
  return va && !va->nodes().empty() ? "vaapi" : "";
}
std::string_view platform_decoder_name(PlatformCodec) { return ""; }

PlatformEncoder::PlatformEncoder() = default;
PlatformEncoder::~PlatformEncoder() = default;

bool PlatformEncoder::open(PlatformCodec c, const PlatformVideoOptions& o, std::string& error) {
  if (!platform_options_ok(o, error)) return false;
  impl_.reset();
  config_.clear();
  hardware_ = false;
  if (c == PlatformCodec::kHevc) {
    error = std::string("HEVC by the graphics card is not built on Linux yet; pass --codec=h264") +
            kFallBack;
    return false;
  }
  std::string why;
  const VaTable* va = va_table(why);
  if (!va) {
    error = "no platform video encoder: " + why + kFallBack;
    return false;
  }
  const std::vector<std::string> nodes = va->nodes();
  if (nodes.empty()) {
    error = std::string(
                "no platform video encoder: this machine has no graphics card a program "
                "may use (/dev/dri/renderD*; the user must be in the `render` group)") +
            kFallBack;
    return false;
  }
  std::vector<uint8_t> black(i420_bytes(o.width, o.height), 16);
  std::fill(black.begin() + static_cast<std::ptrdiff_t>(o.width) * o.height, black.end(), 128);
  for (const std::string& node : nodes) {
    auto impl = std::make_unique<Impl>();
    std::vector<Packet> ignored;
    ParameterSets sets;
    if (impl->start(*va, node, o, why) && impl->encode(black, 0, ignored, &sets, why)) {
      config_ = sets.record(PlatformCodec::kH264);
      if (!config_.empty()) {
        impl->need_key = true;
        impl_ = std::move(impl);
        hardware_ = true;
        return true;
      }
      why = "its first picture carried no parameter sets";
    }
    error.append(error.empty() ? "no platform video encoder: " : "; ").append(node);
    error.append(": ").append(why);
  }
  error += kFallBack;
  return false;
}

bool PlatformEncoder::encode(std::span<const uint8_t> i420, int64_t ms, std::vector<Packet>& out,
                             std::string& error) {
  if (!impl_) {
    error = "the platform encoder is not open";
    return false;
  }
  if (i420.size() != i420_bytes(impl_->stream.width, impl_->stream.height)) {
    error = platform_size_error(i420.size(), impl_->stream.width, impl_->stream.height);
    return false;
  }
  ParameterSets sets;
  if (!impl_->encode(i420, ms, out, &sets, error)) return false;
  return platform_same_record(config_, sets.record(PlatformCodec::kH264), ms, error);
}

bool PlatformEncoder::flush(std::vector<Packet>&, std::string&) {
  return true;  // every packet came out with its picture
}

bool PlatformEncoder::set_bitrate(int64_t bits_per_second) {
  if (!impl_ || impl_->rate_mode == VA_RC_CQP || bits_per_second <= 0) return false;
  impl_->stream.bitrate = bits_per_second;
  impl_->rate_told = false;
  return true;
}

struct PlatformDecoder::Impl {};
PlatformDecoder::PlatformDecoder() = default;
PlatformDecoder::~PlatformDecoder() = default;
bool PlatformDecoder::open(PlatformCodec, std::span<const uint8_t>, int, int, std::string& error) {
  error = "no platform video decoder is built on Linux; read the file with ffmpeg (skill: replay)";
  return false;
}
bool PlatformDecoder::decode(std::span<const uint8_t>, std::vector<uint8_t>&, int&, int&, bool& got,
                             std::string& error) {
  got = false;
  error = "the platform decoder is not open";
  return false;
}

}  // namespace ge::capture

#endif
