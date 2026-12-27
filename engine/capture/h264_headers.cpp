// The headers of an H.264 stream (h264_headers.hpp).
//
// ge:summary The bit writer, the levels table, and H.264's SPS, PPS and slice header
// ge:keywords h264 sps pps slice-header exp-golomb level table emulation-prevention
// ge:skill replay
// ge:test tests/capture_h264_test.cpp
#include "capture/h264_headers.hpp"

#include <bit>
#include <cmath>

namespace ge::capture {

void BitWriter::u(uint32_t value, int bits) {
  for (int i = bits - 1; i >= 0; i--) {
    if (bits_ % 8 == 0) bytes_.push_back(0);
    if ((value >> i & 1U) != 0) {
      bytes_.back() = static_cast<uint8_t>(bytes_.back() | 0x80U >> (bits_ % 8));
    }
    bits_++;
  }
}

void BitWriter::ue(uint32_t value) {
  const uint32_t v = value + 1;
  const int n = std::bit_width(v);
  u(0, n - 1);
  u(v, n);
}

void BitWriter::se(int32_t value) {
  ue(value > 0 ? 2 * static_cast<uint32_t>(value) - 1 : 2 * static_cast<uint32_t>(-value));
}

void BitWriter::raw(std::span<const uint8_t> bytes) {
  bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
  bits_ += 8 * bytes.size();
}

void BitWriter::stop() {
  flag(true);
  while (bits_ % 8 != 0) flag(false);
}

std::vector<uint8_t> with_escapes(const std::vector<uint8_t>& rbsp) {
  std::vector<uint8_t> out;
  out.reserve(rbsp.size() + 4);
  int zeros = 0;
  for (const uint8_t b : rbsp) {
    if (zeros >= 2 && b <= 3) {
      out.push_back(3);
      zeros = 0;
    }
    zeros = b == 0 ? zeros + 1 : 0;
    out.push_back(b);
  }
  return out;
}

int h264_level(const H264Stream& s) {
  // Table A-1: the macroblocks a second, a frame, and the bitrate in kbit/s (Baseline and Main's;
  // High takes a quarter more).
  struct Level {
    int idc;
    double mb_rate, mbs, kbits;
  };
  static constexpr Level kLevels[] = {
      {30, 40500, 1620, 10000},      {31, 108000, 3600, 14000},     {32, 216000, 5120, 20000},
      {40, 245760, 8192, 20000},     {41, 245760, 8192, 50000},     {42, 522240, 8704, 50000},
      {50, 589824, 22080, 135000},   {51, 983040, 36864, 240000},   {52, 2073600, 36864, 240000},
      {60, 4177920, 139264, 240000}, {61, 8355840, 139264, 480000}, {62, 16711680, 139264, 800000},
  };
  const double mbs = static_cast<double>(s.mb_width()) * s.mb_height();
  const double kbits = static_cast<double>(s.bitrate) / (s.profile >= 100 ? 1250 : 1000);
  for (const Level& l : kLevels) {
    // A side may be no longer than sqrt(8 * mbs) macroblocks.
    const double side = std::sqrt(8 * l.mbs);
    if (mbs <= l.mbs && mbs * s.fps <= l.mb_rate && kbits <= l.kbits && s.mb_width() <= side &&
        s.mb_height() <= side) {
      return l.idc;
    }
  }
  return 62;
}

std::vector<uint8_t> h264_sps(const H264Stream& s) {
  BitWriter b;
  b.u(0x67, 8);  // a reference unit, type 7
  b.u(static_cast<uint32_t>(s.profile), 8);
  b.u(s.profile == 66 ? 0xC0 : 0, 8);  // Baseline's constraint sets 0 and 1: Constrained Baseline
  b.u(static_cast<uint32_t>(s.level), 8);
  b.ue(0);  // seq_parameter_set_id
  if (s.profile >= 100) {
    b.ue(1);        // chroma_format_idc: 4:2:0
    b.ue(0);        // 8-bit luma
    b.ue(0);        // 8-bit chroma
    b.flag(false);  // qpprime_y_zero_transform_bypass_flag
    b.flag(false);  // seq_scaling_matrix_present_flag
  }
  b.ue(kH264FrameNumBits - 4);
  b.ue(0);  // pic_order_cnt_type: the slice names the order count
  b.ue(kH264OrderBits - 4);
  b.ue(1);        // max_num_ref_frames
  b.flag(false);  // gaps_in_frame_num_value_allowed_flag
  b.ue(static_cast<uint32_t>(s.mb_width() - 1));
  b.ue(static_cast<uint32_t>(s.mb_height() - 1));
  b.flag(true);  // frame_mbs_only_flag
  b.flag(true);  // direct_8x8_inference_flag
  const int right = (s.mb_width() * 16 - s.width) / 2, bottom = (s.mb_height() * 16 - s.height) / 2;
  b.flag(right > 0 || bottom > 0);
  if (right > 0 || bottom > 0) {
    b.ue(0);
    b.ue(static_cast<uint32_t>(right));
    b.ue(0);
    b.ue(static_cast<uint32_t>(bottom));
  }
  b.flag(true);   // the VUI:
  b.flag(false);  // aspect_ratio_info_present_flag: square
  b.flag(false);  // overscan_info_present_flag
  b.flag(true);   // video_signal_type_present_flag
  b.u(5, 3);      // video_format: not said
  b.flag(false);  // video_full_range_flag: limited
  b.flag(true);   // colour_description_present_flag
  b.u(1, 8);      // BT.709 primaries, transfer and matrix
  b.u(1, 8);
  b.u(1, 8);
  b.flag(false);  // chroma_loc_info_present_flag
  b.flag(true);   // timing_info_present_flag: two ticks a frame, the nominal rate
  b.u(1000, 32);
  b.u(static_cast<uint32_t>(std::lround(s.fps * 2000)), 32);
  b.flag(false);  // fixed_frame_rate_flag: a live capture's pictures come as they come
  b.flag(false);  // nal_hrd_parameters_present_flag
  b.flag(false);  // vcl_hrd_parameters_present_flag
  b.flag(false);  // pic_struct_present_flag
  b.flag(true);   // bitstream_restriction_flag:
  b.flag(true);   // motion vectors may point outside the picture
  b.ue(0);        // max_bytes_per_pic_denom: no bound said
  b.ue(0);        // max_bits_per_mb_denom: no bound said
  b.ue(15);       // log2_max_mv_length_horizontal
  b.ue(15);       // log2_max_mv_length_vertical
  b.ue(0);        // max_num_reorder_frames: shown in the order they come
  b.ue(1);        // max_dec_frame_buffering
  b.stop();
  return with_escapes(b.bytes());
}

std::vector<uint8_t> h264_pps(const H264Stream& s) {
  BitWriter b;
  b.u(0x68, 8);
  b.ue(0);  // pic_parameter_set_id
  b.ue(0);  // seq_parameter_set_id
  b.flag(s.cabac);
  b.flag(false);  // bottom_field_pic_order_in_frame_present_flag
  b.ue(0);        // one slice group
  b.ue(0);        // one reference in list 0
  b.ue(0);
  b.flag(false);  // weighted_pred_flag
  b.u(0, 2);      // weighted_bipred_idc
  b.se(kH264InitQp - 26);
  b.se(0);        // pic_init_qs_minus26
  b.se(0);        // chroma_qp_index_offset
  b.flag(true);   // deblocking_filter_control_present_flag
  b.flag(false);  // constrained_intra_pred_flag
  b.flag(false);  // redundant_pic_cnt_present_flag
  if (s.profile >= 100) {
    b.flag(true);   // transform_8x8_mode_flag
    b.flag(false);  // pic_scaling_matrix_present_flag
    b.se(0);        // second_chroma_qp_index_offset
  }
  b.stop();
  return with_escapes(b.bytes());
}

std::vector<uint8_t> h264_slice_header(const H264Stream& s, const H264Slice& slice, size_t& bits) {
  BitWriter b;
  b.u(slice.key ? 0x65 : 0x61, 8);
  b.ue(0);                  // first_mb_in_slice
  b.ue(slice.key ? 2 : 0);  // slice_type: I or P
  b.ue(0);                  // pic_parameter_set_id
  b.u(slice.frame % (1U << kH264FrameNumBits), kH264FrameNumBits);
  if (slice.key) b.ue(slice.idr % 2);
  b.u(2 * slice.frame % (1U << kH264OrderBits), kH264OrderBits);
  if (!slice.key) {
    b.flag(false);         // num_ref_idx_active_override_flag
    b.flag(false);         // ref_pic_list_modification_flag_l0
    b.flag(false);         // adaptive_ref_pic_marking_mode_flag: the oldest reference slides out
    if (s.cabac) b.ue(0);  // cabac_init_idc
  } else {
    b.flag(false);  // no_output_of_prior_pics_flag
    b.flag(false);  // long_term_reference_flag
  }
  b.se(slice.qp_delta);
  b.ue(0);  // disable_deblocking_filter_idc: the filter on
  b.se(0);
  b.se(0);
  bits = b.bits();
  return b.bytes();
}

}  // namespace ge::capture
