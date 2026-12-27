// A simulated graphics card for Linux's encoder (va_sim.hpp): the objects a VA-API driver keeps,
// the rules it holds a caller to, and H.264 with every macroblock uncompressed.
//
// THE CODING. An I_PCM macroblock is its 384 samples as they are, so the only arithmetic is the
// entropy coder's: with CAVLC a macroblock is its type and the bytes; with CABAC (ITU-T H.264
// § 9.3) the type is coded by the arithmetic coder, which stops for the bytes and starts again.
//
// ge:summary The simulated VA-API driver: its objects, its checks, the I_PCM coder both ways
// ge:keywords va-sim simulated-driver vaapi i-pcm cabac cavlc arithmetic-coder h264
// ge:skill replay
// ge:test tests/capture_vaapi_test.cpp
#include "capture/va_sim.hpp"

#if GE_VAAPI

#include <va/va.h>
#include <va/va_enc_h264.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "capture/annexb.hpp"
#include "capture/h264_headers.hpp"
#include "capture/va_api.hpp"

namespace ge::capture {

namespace {

// THE ARITHMETIC CODER, for the few symbols an I_PCM picture has.
class Cabac {
 public:
  Cabac(BitWriter& out, int qp) : out_(out) {
    // The contexts used and their starting points (m, n) for an I slice's macroblock type (3..5),
    // and for a P slice (cabac_init_idc 0) its skip flag (11..13), its type (14) and its intra type
    // (17).
    static constexpr struct {
      int ctx, m, n;
    } kInit[] = {{3, 20, -15}, {4, 2, 54},  {5, 3, 74}, {11, 23, 33},
                 {12, 23, 2},  {13, 21, 0}, {14, 1, 9}, {17, 5, 57}};
    for (const auto& i : kInit) {
      const int pre = std::clamp(((i.m * std::clamp(qp, 0, 51)) >> 4) + i.n, 1, 126);
      state_[static_cast<size_t>(i.ctx)] = pre <= 63 ? 63 - pre : pre - 64;
      mps_[static_cast<size_t>(i.ctx)] = pre > 63;
    }
  }

  void bin(int ctx, bool value) {
    static constexpr uint8_t kLps[64][4] = {
        {128, 176, 208, 240}, {128, 167, 197, 227}, {128, 158, 187, 216}, {123, 150, 178, 205},
        {116, 142, 169, 195}, {111, 135, 160, 185}, {105, 128, 152, 175}, {100, 122, 144, 166},
        {95, 116, 137, 158},  {90, 110, 130, 150},  {85, 104, 123, 142},  {81, 99, 117, 135},
        {77, 94, 111, 128},   {73, 89, 105, 122},   {69, 85, 100, 116},   {66, 80, 95, 110},
        {62, 76, 90, 104},    {59, 72, 86, 99},     {56, 69, 81, 94},     {53, 65, 77, 89},
        {51, 62, 73, 85},     {48, 59, 69, 80},     {46, 56, 66, 76},     {43, 53, 63, 72},
        {41, 50, 59, 69},     {39, 48, 56, 65},     {37, 45, 54, 62},     {35, 43, 51, 59},
        {33, 41, 48, 56},     {32, 39, 46, 53},     {30, 37, 43, 50},     {29, 35, 41, 48},
        {27, 33, 39, 45},     {26, 31, 37, 43},     {24, 30, 35, 41},     {23, 28, 33, 39},
        {22, 27, 32, 37},     {21, 26, 30, 35},     {20, 24, 29, 33},     {19, 23, 27, 31},
        {18, 22, 26, 30},     {17, 21, 25, 28},     {16, 20, 23, 27},     {15, 19, 22, 25},
        {14, 18, 21, 24},     {14, 17, 20, 23},     {13, 16, 19, 22},     {12, 15, 18, 21},
        {12, 14, 17, 20},     {11, 14, 16, 19},     {11, 13, 15, 18},     {10, 12, 15, 17},
        {10, 12, 14, 16},     {9, 11, 13, 15},      {9, 11, 12, 14},      {8, 10, 12, 14},
        {8, 9, 11, 13},       {7, 9, 11, 12},       {7, 9, 10, 12},       {7, 8, 10, 11},
        {6, 8, 9, 11},        {6, 7, 9, 10},        {6, 7, 8, 9},         {2, 2, 2, 2}};
    static constexpr uint8_t kNextLps[64] = {
        0,  0,  1,  2,  2,  4,  4,  5,  6,  7,  8,  9,  9,  11, 11, 12, 13, 13, 15, 15, 16, 16,
        18, 18, 19, 19, 21, 21, 22, 22, 23, 24, 24, 25, 26, 26, 27, 27, 28, 29, 29, 30, 30, 30,
        31, 32, 32, 33, 33, 33, 34, 34, 35, 35, 35, 36, 36, 36, 37, 37, 37, 38, 38, 63};
    int& s = state_[static_cast<size_t>(ctx)];
    bool& mps = mps_[static_cast<size_t>(ctx)];
    const uint32_t lps = kLps[s][(range_ >> 6) & 3];
    range_ -= lps;
    if (value != mps) {
      low_ += range_;
      range_ = lps;
      if (s == 0) mps = !mps;
      s = kNextLps[s];
    } else {
      s = std::min(s + 1, 62);
    }
    renormalise();
  }

  // The symbol that ends something: a slice, or the coder before a macroblock's raw bytes.
  void end(bool value) {
    range_ -= 2;
    if (!value) {
      renormalise();
      return;
    }
    low_ += range_;
    range_ = 2;
    renormalise();
    put((low_ >> 9 & 1) != 0);
    out_.u((low_ >> 7 & 3) | 1, 2);
  }

  void restart() {
    low_ = 0;
    range_ = 510;
    first_ = true;
    outstanding_ = 0;
  }

 private:
  void put(bool bit) {
    if (first_) {
      first_ = false;
    } else {
      out_.flag(bit);
    }
    for (; outstanding_ > 0; outstanding_--) out_.flag(!bit);
  }
  void renormalise() {
    while (range_ < 256) {
      if (low_ < 256) {
        put(false);
      } else if (low_ >= 512) {
        low_ -= 512;
        put(true);
      } else {
        low_ -= 256;
        outstanding_++;
      }
      range_ <<= 1;
      low_ <<= 1;
    }
  }

  BitWriter& out_;
  uint32_t low_ = 0, range_ = 510;
  bool first_ = true;
  int outstanding_ = 0;
  std::array<int, 20> state_{};
  std::array<bool, 20> mps_{};
};

struct Buffer {
  VABufferType type{};
  std::vector<uint8_t> data;
};

struct Surface {
  int width = 0, height = 0;
  std::vector<uint8_t> nv12;
  bool coded = false;  // a picture was reconstructed into it
};

// One encoder at a time, on one thread at a time.
struct Driver {
  VaSimOptions opt;
  VaSimStats stats;
  int display = 0;  // its address is the display
  VAGenericID next = 1;
  std::map<VAGenericID, Buffer> buffers;
  std::map<VAGenericID, Surface> surfaces;
  std::map<VAGenericID, VAImage> images;
  int configs = 0, contexts = 0;
  VASurfaceID target = VA_INVALID_SURFACE, last = VA_INVALID_SURFACE;
  bool in_picture = false, rate = false;
  std::vector<VABufferID> rendered;
  VACodedBufferSegment segment{};
  H264Stream stream;  // from the sequence parameters
};
Driver g;

VAStatus wrong(VAStatus s = VA_STATUS_ERROR_INVALID_PARAMETER) {
  g.stats.broken++;
  return s;
}

std::vector<std::string> sim_nodes() {
  std::vector<std::string> out;
  out.reserve(static_cast<size_t>(g.opt.cards));
  for (int i = 0; i < g.opt.cards; i++) out.push_back("simulated" + std::to_string(i));
  return out;
}
VADisplay sim_open(const std::string& node, int& handle) {
  handle = g.opt.cards == 2 && node == "simulated0" ? 0 : 1;
  return handle == 1 ? static_cast<VADisplay>(&g.display) : static_cast<VADisplay>(&g.opt);
}
void sim_close(int) {}

VAStatus sim_initialize(VADisplay d, int* major, int* minor) {
  *major = VA_MAJOR_VERSION;
  *minor = VA_MINOR_VERSION;
  // The first of two cards has no driver at all.
  return d == &g.display ? VA_STATUS_SUCCESS : VA_STATUS_ERROR_UNKNOWN;
}
VAStatus sim_terminate(VADisplay) { return VA_STATUS_SUCCESS; }
const char* sim_error(VAStatus s) {
  return s == VA_STATUS_SUCCESS ? "success" : "simulated failure";
}
const char* sim_vendor(VADisplay) { return "simulated"; }
VAMessageCallback sim_callback(VADisplay, VAMessageCallback, void*) { return nullptr; }
int sim_max_entries(VADisplay) { return 4; }

VAStatus sim_entries(VADisplay, VAProfile p, VAEntrypoint* list, int* n) {
  *n = 0;
  const bool have = g.opt.high ? p == VAProfileH264High || p == VAProfileH264Main ||
                                     p == VAProfileH264ConstrainedBaseline
                               : p == VAProfileH264ConstrainedBaseline;
  if (!have) return VA_STATUS_ERROR_UNSUPPORTED_PROFILE;
  list[(*n)++] = VAEntrypointVLD;
  list[(*n)++] = g.opt.low_power ? VAEntrypointEncSliceLP : VAEntrypointEncSlice;
  return VA_STATUS_SUCCESS;
}

VAStatus sim_attributes(VADisplay, VAProfile, VAEntrypoint, VAConfigAttrib* a, int n) {
  for (VAConfigAttrib& k : std::span(a, static_cast<size_t>(n))) {
    switch (k.type) {
      case VAConfigAttribRTFormat:
        k.value = VA_RT_FORMAT_YUV420;
        break;
      case VAConfigAttribRateControl:
        k.value = g.opt.rate_control ? VA_RC_CQP | VA_RC_CBR | VA_RC_VBR : VA_RC_CQP;
        break;
      case VAConfigAttribEncPackedHeaders:
        k.value = g.opt.packed ? VA_ENC_PACKED_HEADER_SEQUENCE | VA_ENC_PACKED_HEADER_PICTURE |
                                     VA_ENC_PACKED_HEADER_SLICE
                               : VA_ATTRIB_NOT_SUPPORTED;
        break;
      case VAConfigAttribMaxPictureWidth:
      case VAConfigAttribMaxPictureHeight:
        k.value = 4096;
        break;
      default:
        k.value = VA_ATTRIB_NOT_SUPPORTED;
    }
  }
  return VA_STATUS_SUCCESS;
}

VAStatus sim_create_config(VADisplay, VAProfile, VAEntrypoint, VAConfigAttrib* a, int n,
                           VAConfigID* id) {
  g.rate = false;
  for (const VAConfigAttrib& k : std::span(a, static_cast<size_t>(n))) {
    if (k.type != VAConfigAttribRateControl) continue;
    g.rate = k.value != VA_RC_CQP;
    if (g.rate && !g.opt.rate_control) return wrong(VA_STATUS_ERROR_ATTR_NOT_SUPPORTED);
  }
  *id = g.next++;
  g.configs++;
  return VA_STATUS_SUCCESS;
}
VAStatus sim_destroy_config(VADisplay, VAConfigID) {
  g.configs--;
  return VA_STATUS_SUCCESS;
}

VAStatus sim_create_surfaces(VADisplay, unsigned format, unsigned w, unsigned h, VASurfaceID* ids,
                             unsigned n, VASurfaceAttrib*, unsigned) {
  if (format != VA_RT_FORMAT_YUV420 || w % 16 != 0 || h % 16 != 0) return wrong();
  for (VASurfaceID& id : std::span(ids, n)) {
    id = g.next++;
    Surface& s = g.surfaces[id];
    s.width = static_cast<int>(w);
    s.height = static_cast<int>(h);
    s.nv12.resize(size_t{w} * h * 3 / 2);
  }
  return VA_STATUS_SUCCESS;
}
VAStatus sim_destroy_surfaces(VADisplay, VASurfaceID* ids, int n) {
  for (const VASurfaceID id : std::span(ids, static_cast<size_t>(n))) {
    if (g.surfaces.erase(id) == 0) wrong();
  }
  return VA_STATUS_SUCCESS;
}

VAStatus sim_create_context(VADisplay, VAConfigID, int, int, int, VASurfaceID*, int,
                            VAContextID* id) {
  *id = g.next++;
  g.contexts++;
  g.last = VA_INVALID_SURFACE;
  return VA_STATUS_SUCCESS;
}
VAStatus sim_destroy_context(VADisplay, VAContextID) {
  g.contexts--;
  return VA_STATUS_SUCCESS;
}

VAStatus sim_create_buffer(VADisplay, VAContextID, VABufferType type, unsigned size, unsigned n,
                           void* data, VABufferID* id) {
  *id = g.next++;
  Buffer& b = g.buffers[*id];
  b.type = type;
  const size_t bytes = size_t{size} * n;
  if (type == VAEncCodedBufferType) {
    b.data.reserve(bytes);
  } else {
    const auto* p = static_cast<const uint8_t*>(data);
    if (p) {
      b.data.assign(p, p + bytes);
    } else {
      b.data.resize(bytes);
    }
  }
  return VA_STATUS_SUCCESS;
}
VAStatus sim_destroy_buffer(VADisplay, VABufferID id) {
  return g.buffers.erase(id) == 1 ? VA_STATUS_SUCCESS : wrong(VA_STATUS_ERROR_INVALID_BUFFER);
}
VAStatus sim_map(VADisplay, VABufferID id, void** out) {
  const auto it = g.buffers.find(id);
  if (it == g.buffers.end()) return wrong(VA_STATUS_ERROR_INVALID_BUFFER);
  if (it->second.type == VAEncCodedBufferType) {
    g.segment = VACodedBufferSegment{};
    g.segment.size = static_cast<uint32_t>(it->second.data.size());
    g.segment.buf = it->second.data.data();
    *out = &g.segment;
  } else {
    *out = it->second.data.data();
  }
  return VA_STATUS_SUCCESS;
}
VAStatus sim_unmap(VADisplay, VABufferID) { return VA_STATUS_SUCCESS; }

VAStatus sim_create_image(VADisplay d, VAImageFormat* f, int w, int h, VAImage* out) {
  if (f->fourcc != VA_FOURCC_NV12) return wrong();
  *out = VAImage{};
  out->image_id = g.next++;
  out->format = *f;
  out->width = static_cast<uint16_t>(w);
  out->height = static_cast<uint16_t>(h);
  // Rows padded, as a card's are.
  const uint32_t pitch = (static_cast<uint32_t>(w) + 255) / 256 * 256;
  out->num_planes = 2;
  out->pitches[0] = out->pitches[1] = pitch;
  out->offsets[1] = pitch * static_cast<uint32_t>(h);
  out->data_size = out->offsets[1] * 3 / 2;
  sim_create_buffer(d, 0, VAImageBufferType, out->data_size, 1, nullptr, &out->buf);
  g.images[out->image_id] = *out;
  return VA_STATUS_SUCCESS;
}
VAStatus sim_destroy_image(VADisplay d, VAImageID id) {
  const auto it = g.images.find(id);
  if (it == g.images.end()) return wrong(VA_STATUS_ERROR_INVALID_IMAGE);
  sim_destroy_buffer(d, it->second.buf);
  g.images.erase(it);
  return VA_STATUS_SUCCESS;
}
VAStatus sim_derive(VADisplay, VASurfaceID, VAImage*) {
  return VA_STATUS_ERROR_OPERATION_FAILED;  // a card whose surfaces are tiled
}
VAStatus sim_put(VADisplay, VASurfaceID id, VAImageID image, int, int, unsigned w, unsigned h, int,
                 int, unsigned, unsigned) {
  const auto s = g.surfaces.find(id);
  const auto i = g.images.find(image);
  if (s == g.surfaces.end() || i == g.images.end()) return wrong();
  const VAImage& m = i->second;
  if (static_cast<int>(w) != s->second.width || static_cast<int>(h) != s->second.height)
    return wrong();
  const uint8_t* from = g.buffers[m.buf].data.data();
  uint8_t* to = s->second.nv12.data();
  for (size_t r = 0; r < h; r++) std::memcpy(to + r * w, from + r * m.pitches[0], w);
  for (size_t r = 0; r < h / 2; r++) {
    std::memcpy(to + (h + r) * w, from + m.offsets[1] + r * m.pitches[1], w);
  }
  return VA_STATUS_SUCCESS;
}

VAStatus sim_begin(VADisplay, VAContextID, VASurfaceID target) {
  if (g.in_picture || g.surfaces.find(target) == g.surfaces.end()) return wrong();
  g.in_picture = true;
  g.target = target;
  g.rendered.clear();
  return VA_STATUS_SUCCESS;
}
VAStatus sim_render(VADisplay, VAContextID, VABufferID* ids, int n) {
  if (!g.in_picture) return wrong();
  for (const VABufferID id : std::span(ids, static_cast<size_t>(n))) {
    if (g.buffers.find(id) == g.buffers.end()) return wrong(VA_STATUS_ERROR_INVALID_BUFFER);
    g.rendered.push_back(id);
  }
  return VA_STATUS_SUCCESS;
}

template <typename T>
T as(const std::vector<uint8_t>& b, size_t at = 0) {
  T v{};
  if (b.size() >= at + sizeof(T)) std::memcpy(&v, b.data() + at, sizeof(T));
  return v;
}

// Every macroblock of `s` uncompressed, after the slice header in `b`.
void code_macroblocks(BitWriter& b, const Surface& s, bool key, bool cabac, int qp) {
  if (cabac) {
    while (b.bits() % 8 != 0) b.flag(true);
  }
  Cabac c(b, qp);
  const auto w = static_cast<size_t>(s.width);
  const int mw = s.width / 16, mh = s.height / 16;
  for (int my = 0; my < mh; my++) {
    for (int mx = 0; mx < mw; mx++) {
      const int beside = (mx > 0 ? 1 : 0) + (my > 0 ? 1 : 0);
      if (cabac) {
        if (key) {
          c.bin(3 + beside, true);
        } else {
          c.bin(11 + beside, false);  // not skipped
          c.bin(14, true);            // an intra macroblock in a P slice
          c.bin(17, true);
        }
        c.end(true);
      } else {
        if (!key) b.ue(0);  // no macroblocks skipped before it
        b.ue(key ? 25 : 30);
      }
      while (b.bits() % 8 != 0) b.flag(false);
      const size_t x = static_cast<size_t>(mx) * 16, y = static_cast<size_t>(my) * 16;
      for (size_t r = 0; r < 16; r++) b.raw(std::span(s.nv12).subspan((y + r) * w + x, 16));
      const uint8_t* uv = s.nv12.data() + w * static_cast<size_t>(s.height);
      for (size_t plane = 0; plane < 2; plane++) {
        for (size_t r = 0; r < 8; r++) {
          uint8_t row[8];
          for (size_t k = 0; k < 8; k++) row[k] = uv[(y / 2 + r) * w + x + 2 * k + plane];
          b.raw(row);
        }
      }
      if (cabac) {
        c.restart();
        c.end(my == mh - 1 && mx == mw - 1);
      }
    }
  }
  // The arithmetic coder's last bit is the stop bit.
  if (!cabac) b.flag(true);
  while (b.bits() % 8 != 0) b.flag(false);
}

void start_code(std::vector<uint8_t>& out) { out.insert(out.end(), {0, 0, 0, 1}); }

VAStatus sim_end(VADisplay, VAContextID) {
  if (!g.in_picture) return wrong();
  g.in_picture = false;
  VAEncPictureParameterBufferH264 pic{};
  VAEncSliceParameterBufferH264 slice{};
  bool have_pic = false, have_slice = false, have_rate = false;
  std::vector<uint8_t> headers, slice_head;
  size_t slice_bits = 0;
  VAEncPackedHeaderParameterBuffer named{};
  for (const VABufferID id : g.rendered) {
    const Buffer& b = g.buffers[id];
    switch (b.type) {
      case VAEncSequenceParameterBufferType: {
        const auto q = as<VAEncSequenceParameterBufferH264>(b.data);
        g.stream.width =
            q.picture_width_in_mbs * 16 - 2 * static_cast<int>(q.frame_crop_right_offset);
        g.stream.height =
            q.picture_height_in_mbs * 16 - 2 * static_cast<int>(q.frame_crop_bottom_offset);
        g.stream.fps = static_cast<double>(q.time_scale) / (2.0 * q.num_units_in_tick);
        g.stream.level = q.level_idc;
        g.stream.profile = g.opt.high ? 100 : 66;
        g.stream.cabac = g.opt.high;
        break;
      }
      case VAEncPictureParameterBufferType:
        pic = as<VAEncPictureParameterBufferH264>(b.data);
        have_pic = true;
        break;
      case VAEncSliceParameterBufferType:
        slice = as<VAEncSliceParameterBufferH264>(b.data);
        have_slice = true;
        break;
      case VAEncMiscParameterBufferType:
        if (as<VAEncMiscParameterBuffer>(b.data).type == VAEncMiscParameterTypeRateControl) {
          const auto rc =
              as<VAEncMiscParameterRateControl>(b.data, sizeof(VAEncMiscParameterBuffer));
          g.stats.rates++;
          g.stats.bitrate = int64_t{rc.bits_per_second} * rc.target_percentage / 100;
          have_rate = true;
        }
        break;
      case VAEncPackedHeaderParameterBufferType:
        named = as<VAEncPackedHeaderParameterBuffer>(b.data);
        break;
      case VAEncPackedHeaderDataBufferType:
        if (b.data.size() != (named.bit_length + 7) / 8 || named.has_emulation_bytes == 0) wrong();
        if (named.type == VAEncPackedHeaderSlice) {
          // Its start code off and its escapes out: the bits the macroblocks follow.
          const std::vector<uint8_t> nal(b.data.begin() + 4, b.data.end());
          slice_head = without_escapes(nal);
          slice_bits = named.bit_length - 32 - 8 * (nal.size() - slice_head.size());
        } else {
          headers.insert(headers.end(), b.data.begin(), b.data.end());
        }
        break;
      default:
        break;
    }
  }
  if (!have_pic || !have_slice) return wrong();
  const bool key = pic.pic_fields.bits.idr_pic_flag != 0;
  const auto coded = g.buffers.find(pic.coded_buf);
  const auto into = g.surfaces.find(pic.CurrPic.picture_id);
  if (coded == g.buffers.end() || into == g.surfaces.end()) return wrong();
  // A P picture refers to the picture coded just before it, and never to the one being coded.
  if (!key && (slice.RefPicList0[0].picture_id != g.last ||
               pic.ReferenceFrames[0].picture_id != g.last || g.last == pic.CurrPic.picture_id)) {
    return wrong();
  }
  if (key && g.rate && !have_rate) wrong();
  const Surface& from = g.surfaces[g.target];
  if (slice.num_macroblocks != static_cast<uint32_t>(from.width / 16 * (from.height / 16))) wrong();
  const int n = g.stats.pictures++;
  if (g.opt.fail_at >= 0 && n >= g.opt.fail_at) return VA_STATUS_ERROR_ENCODING_ERROR;

  const int qp = pic.pic_init_qp + slice.slice_qp_delta;
  if (g.opt.packed) {
    if ((key && headers.empty()) || slice_head.empty()) return wrong();
  } else {
    if (!headers.empty() || !slice_head.empty()) return wrong();
    if (key) {
      start_code(headers);
      const std::vector<uint8_t> sps = h264_sps(g.stream), pps = h264_pps(g.stream);
      headers.insert(headers.end(), sps.begin(), sps.end());
      start_code(headers);
      headers.insert(headers.end(), pps.begin(), pps.end());
    }
    H264Slice h{key, pic.frame_num, slice.idr_pic_id};
    h.qp_delta = qp - pic.pic_init_qp;
    slice_head = h264_slice_header(g.stream, h, slice_bits);
  }
  BitWriter b;
  for (size_t i = 0; i < slice_bits; i++) b.flag((slice_head[i / 8] >> (7 - i % 8) & 1) != 0);
  code_macroblocks(b, from, key, pic.pic_fields.bits.entropy_coding_mode_flag != 0,
                   qp);
  std::vector<uint8_t>& out = coded->second.data;
  out = std::move(headers);
  start_code(out);
  const std::vector<uint8_t> nal = with_escapes(b.bytes());
  out.insert(out.end(), nal.begin(), nal.end());
  if (key) g.stats.keys++;
  g.last = pic.CurrPic.picture_id;
  return VA_STATUS_SUCCESS;
}
VAStatus sim_sync(VADisplay, VASurfaceID) { return VA_STATUS_SUCCESS; }

const VaTable& sim_table() {
  static const VaTable t = [] {
    VaTable v;
    v.nodes = sim_nodes;
    v.open_node = sim_open;
    v.close_node = sim_close;
    v.Initialize = sim_initialize;
    v.Terminate = sim_terminate;
    v.ErrorStr = sim_error;
    v.QueryVendorString = sim_vendor;
    v.SetErrorCallback = sim_callback;
    v.SetInfoCallback = sim_callback;
    v.MaxNumEntrypoints = sim_max_entries;
    v.QueryConfigEntrypoints = sim_entries;
    v.GetConfigAttributes = sim_attributes;
    v.CreateConfig = sim_create_config;
    v.DestroyConfig = sim_destroy_config;
    v.CreateSurfaces = sim_create_surfaces;
    v.DestroySurfaces = sim_destroy_surfaces;
    v.CreateContext = sim_create_context;
    v.DestroyContext = sim_destroy_context;
    v.CreateBuffer = sim_create_buffer;
    v.DestroyBuffer = sim_destroy_buffer;
    v.MapBuffer = sim_map;
    v.UnmapBuffer = sim_unmap;
    v.CreateImage = sim_create_image;
    v.DestroyImage = sim_destroy_image;
    v.DeriveImage = sim_derive;
    v.PutImage = sim_put;
    v.BeginPicture = sim_begin;
    v.RenderPicture = sim_render;
    v.EndPicture = sim_end;
    v.SyncSurface = sim_sync;
    return v;
  }();
  return t;
}

}  // namespace

bool va_simulate(const VaSimOptions& o) {
  g.opt = o;
  g.stats = VaSimStats{};
  g.buffers.clear();
  g.surfaces.clear();
  g.images.clear();
  g.configs = g.contexts = 0;
  g.in_picture = false;
  va_use(&sim_table());
  return true;
}

void va_simulate_end() { va_use(nullptr); }

VaSimStats va_sim_stats() {
  VaSimStats s = g.stats;
  s.alive = static_cast<int>(g.buffers.size() + g.surfaces.size() + g.images.size()) + g.configs +
            g.contexts;
  return s;
}

}  // namespace ge::capture

#else

namespace ge::capture {

bool va_simulate(const VaSimOptions&) { return false; }
void va_simulate_end() {}
VaSimStats va_sim_stats() { return {}; }

}  // namespace ge::capture

#endif
