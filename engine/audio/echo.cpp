// The echo canceller (audio/echo.hpp): the two streams lined up, the partitioned Kalman filter and
// the gain over what it missed.
//
// ge:summary The echo canceller's stream alignment, partitioned Kalman filter and residual gain
// ge:keywords aec kalman overlap-save partition constraint residual gain sqrt-hann overlap-add
// ge:skill audio net
// ge:test tests/audio_echo_test.cpp
#include "audio/echo.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include "audio/fft.hpp"
#include "audio/voice.hpp"
#include "core/libm/libm.hpp"

namespace ge::audio {

namespace {

constexpr int kHop = kEchoHop;
constexpr int kSize = 1024;  // the transform: a hop of answer needs a hop of filter before it
constexpr int kBins = kSize / 2 + 1;
constexpr int kSlide = kRate / 10;  // what was played may lie 100 ms ahead before it is set right
constexpr double kForget = 0.998;   // how much of the way is kept, a hop (5 s)
constexpr double kUnsureAtFirst = 1.0;  // the way's power in a bin before anything is learnt
constexpr double kNoiseKeep = 0.9;      // the unexplained part's smoothing, a hop
constexpr double kMistrust = 0.02;      // of the echo taken away: what a real speaker bends
constexpr double kQuietest = 0.03;      // the lowest gain, -30 dB
constexpr double kSilence = 1e-9;       // a hop's mean square under which nothing was played
constexpr double kHeldUp = 0.98;        // what was expected against what came, kept a hop (0.5 s)
constexpr double kReal = 0.5;           // that much of what was expected came: a speaker is heard
constexpr double kFade = 0.1;           // the change to and from the plain microphone, a hop

using C = std::complex<double>;

// A spectrum a partition, its real and imaginary parts apart so the loops over it run wide.
struct Spectra {
  std::vector<float> re, im;
  void clear(size_t parts) {
    re.assign(parts * kBins, 0);
    im.assign(parts * kBins, 0);
  }
  float* r(int p) { return re.data() + static_cast<size_t>(p) * kBins; }
  float* i(int p) { return im.data() + static_cast<size_t>(p) * kBins; }
};

// sum += w * x
void add_product(float* __restrict sr, float* __restrict si, const float* __restrict wr,
                 const float* __restrict wi, const float* __restrict xr,
                 const float* __restrict xi) {
  for (int k = 0; k < kBins; k++) {
    sr[k] += wr[k] * xr[k] - wi[k] * xi[k];
    si[k] += wr[k] * xi[k] + wi[k] * xr[k];
  }
}

// sum += u * |x|^2
void add_missed(float* __restrict sum, const float* __restrict u, const float* __restrict xx) {
  for (int k = 0; k < kBins; k++) sum[k] += u[k] * xx[k];
}

// The Kalman step of one partition: `total` one over what the microphone may hold unexplained.
void step_way(float* __restrict wr, float* __restrict wi, float* __restrict u,
              const float* __restrict xr, const float* __restrict xi, const float* __restrict xx,
              const float* __restrict er, const float* __restrict ei,
              const float* __restrict total) {
  constexpr auto forget = static_cast<float>(kForget);
  constexpr auto keep = static_cast<float>(kForget * kForget);
  constexpr float share = static_cast<float>(kHop) / kSize;
  for (int k = 0; k < kBins; k++) {
    const float g = u[k] * total[k];
    wr[k] = forget * (wr[k] + g * (xr[k] * er[k] + xi[k] * ei[k]));
    wi[k] = forget * (wi[k] + g * (xr[k] * ei[k] - xi[k] * er[k]));
    u[k] = keep * (1 - share * g * xx[k]) * u[k] + (1 - keep) * (wr[k] * wr[k] + wi[k] * wi[k]) +
           1e-12f;
  }
}

double db10(double ratio) { return 4.3429448190325182 * core::libm::log(ratio); }

}  // namespace

struct EchoCanceller::Impl {
  int parts;
  Fft fft{kSize};
  std::vector<double> window;  // sqrt-Hann over two hops
  std::vector<float> queue;    // played, not yet paired with the microphone; a ring
  size_t head = 0, held = 0;
  bool started = false;
  float mic[kHop] = {};
  int filled = 0;

  std::vector<double> ref;  // the last kSize samples played
  Spectra x, way;           // what was played, a ring over the partitions; the filter
  std::vector<float> xx, unsure;
  int newest = 0, next_cut = 0;
  std::vector<double> noise;  // what the filter cannot explain, a bin's power
  std::vector<double> gain;
  std::vector<double> e, before, tail;  // this hop cleaned, the last; the overlap to add
  std::vector<float> yr, yi, er, ei, missed;
  std::vector<C> a, b;
  double coupling = 0;            // the filter's power
  double came = 0, expected = 0;  // the microphone along the echo expected, and that echo's power
  double trust = 0;               // 0: the microphone as it is (headphones); 1: cleaned
  double power_played = 0, power_mic = 0, power_out = 0;  // smoothed over a second of playing

  explicit Impl(const EchoSettings& s)
      : parts(std::clamp(static_cast<int>(std::ceil(s.tail_s * kRate / kHop)), 1, 100)),
        window(static_cast<size_t>(2 * kHop)),
        queue(static_cast<size_t>(kRate)),
        a(kSize),
        b(kSize) {
    for (int i = 0; i < 2 * kHop; i++)
      window[static_cast<size_t>(i)] =
          core::libm::sin(3.14159265358979323846 * (i + 0.5) / (2 * kHop));
    clear();
  }

  void clear() {
    const auto p = static_cast<size_t>(parts);
    head = held = 0;
    filled = newest = next_cut = 0;
    started = false;
    ref.assign(kSize, 0);
    x.clear(p);
    way.clear(p);
    xx.assign(p * kBins, 0);
    unsure.assign(p * kBins, static_cast<float>(kUnsureAtFirst / static_cast<double>(p)));
    noise.assign(kBins, 0);
    gain.assign(kBins, 1);
    before.assign(kHop, 0);
    tail.assign(kHop, 0);
    e.assign(kHop, 0);
    for (std::vector<float>* v : {&yr, &yi, &er, &ei, &missed}) v->assign(kBins, 0);
    coupling = came = expected = trust = 0;
    power_played = power_mic = power_out = 0;
  }

  void drop(size_t n) {
    n = std::min(n, held);
    head = (head + n) % queue.size();
    held -= n;
  }

  void take_played(const float* s, int n) {
    for (int i = 0; i < n; i++) {
      if (held == queue.size()) drop(1);
      queue[(head + held) % queue.size()] = s[i];
      held++;
    }
  }

  // One hop: `mic` cleaned into `out`.
  void hop(float* out) {
    // ---- what was played beside it ----
    // The newest beside the newest to begin with. Where the device then takes its sound in bursts
    // the queue runs dry once, silence stands in, and from there on the queue holds enough.
    if (!started || held > size_t{kHop + kSlide}) {
      if (held > kHop) drop(held - kHop);
      started = true;
    }
    std::copy(ref.begin() + kHop, ref.end(), ref.begin());
    double played = 0;
    for (int i = 0; i < kHop; i++) {
      float s = 0;
      if (held > 0) {
        s = queue[head];
        drop(1);
      }
      ref[size_t{kSize - kHop} + static_cast<size_t>(i)] = s;
      played += static_cast<double>(s) * s;
    }
    played /= kHop;
    newest = (newest + parts - 1) % parts;
    for (int i = 0; i < kSize; i++) a[static_cast<size_t>(i)] = ref[static_cast<size_t>(i)];
    fft.transform(a, false);
    float* xr = x.r(newest);
    float* xi = x.i(newest);
    float* pn = xx.data() + static_cast<size_t>(newest) * kBins;
    for (size_t k = 0; k < kBins; k++) {
      xr[k] = static_cast<float>(a[k].real());
      xi[k] = static_cast<float>(a[k].imag());
      pn[k] = xr[k] * xr[k] + xi[k] * xi[k];
    }
    // ---- the echo expected, taken away ----
    std::fill(yr.begin(), yr.end(), 0.0f);
    std::fill(yi.begin(), yi.end(), 0.0f);
    for (int p = 0; p < parts; p++) {
      const int at = (newest + p) % parts;
      add_product(yr.data(), yi.data(), way.r(p), way.i(p), x.r(at), x.i(at));
    }
    for (size_t k = 0; k < kBins; k++) a[k] = {yr[k], yi[k]};
    to_time(a, b);
    double in = 0, left = 0, along = 0, echoed = 0;
    for (int i = 0; i < kHop; i++) {
      const double m = mic[i];
      const double y = b[size_t{kSize - kHop} + static_cast<size_t>(i)].real();
      const double v = m - y;
      along += m * y;
      echoed += y * y;
      e[static_cast<size_t>(i)] = v;
      in += m * m;
      left += v * v;
    }
    // A filter that adds more than it takes (the way changed under it) is not listened to.
    const bool worse = left > 2 * in;
    learn();
    // With headphones there is nothing to take away, and what the filter imagines (loud game sound
    // and a voice over it always agree a little by chance) would only cost the voice: the
    // microphone is given as it is. An echo that is there comes as expected, sample beside sample;
    // one imagined has nothing in common with the next hop, however large.
    came = kHeldUp * came + along;
    expected = kHeldUp * expected + echoed;
    const bool speakers = db10(coupling + 1e-12) > kHeadphonesDb && came > kReal * expected + 1e-12;
    trust = std::clamp(trust + (speakers ? kFade : -kFade), 0.0, 1.0);
    for (size_t i = 0; i < kHop; i++) e[i] = worse ? mic[i] : mic[i] + trust * (e[i] - mic[i]);
    // ---- what it missed, turned down ----
    std::fill(a.begin(), a.end(), C{});
    for (size_t i = 0; i < kHop; i++) {
      a[i] = before[i] * window[i];
      a[i + kHop] = e[i] * window[i + kHop];
    }
    fft.transform(a, false);
    std::fill(missed.begin(), missed.end(), 0.0f);
    for (int p = 0; p < parts; p++)
      add_missed(missed.data(), unsure.data() + static_cast<size_t>(p) * kBins,
                 xx.data() + static_cast<size_t>((newest + p) % parts) * kBins);
    for (size_t k = 0; k < kBins; k++) {
      // The spectra were taken over 1024 samples, this one over two hops under a window whose
      // square averages a half.
      const double echo = static_cast<double>(yr[k]) * yr[k] + static_cast<double>(yi[k]) * yi[k];
      const double over = trust * (missed[k] + kMistrust * echo) * kHop / kSize;
      const double want = std::max(kQuietest, 1 - over / (std::norm(a[k]) + 1e-12));
      gain[k] = want < gain[k] ? 0.5 * (gain[k] + want) : 0.7 * gain[k] + 0.3 * want;
      a[k] *= gain[k];
    }
    std::swap(before, e);
    to_time(a, b);
    double given = 0;
    for (size_t i = 0; i < kHop; i++) {
      const double v = tail[i] + b[i].real() * window[i];
      tail[i] = b[i + kHop].real() * window[i + kHop];
      out[i] = static_cast<float>(v);
      given += v * v;
    }
    if (played > kSilence) {
      const double keep = 0.99;
      power_played = keep * power_played + (1 - keep) * played;
      power_mic = keep * power_mic + (1 - keep) * in / kHop;
      power_out = keep * power_out + (1 - keep) * given / kHop;
    }
  }

  // The samples of `half`'s first kBins.
  void to_time(const std::vector<C>& half, std::vector<C>& t) {
    for (size_t k = 0; k < kBins; k++) t[k] = half[k];
    for (size_t k = kBins; k < kSize; k++) t[k] = std::conj(half[kSize - k]);
    fft.transform(t, true);
  }

  void learn() {
    std::fill(a.begin(), a.end(), C{});
    for (size_t i = 0; i < kHop; i++) a[i + kSize - kHop] = e[i];
    fft.transform(a, false);
    constexpr double share = static_cast<double>(kHop) / kSize;
    std::fill(missed.begin(), missed.end(), 0.0f);
    for (int p = 0; p < parts; p++)
      add_missed(missed.data(), unsure.data() + static_cast<size_t>(p) * kBins,
                 xx.data() + static_cast<size_t>((newest + p) % parts) * kBins);
    for (size_t k = 0; k < kBins; k++) {
      noise[k] = kNoiseKeep * noise[k] + (1 - kNoiseKeep) * std::norm(a[k]);
      missed[k] = static_cast<float>(1 / (missed[k] + noise[k] / share + 1e-9));
      er[k] = static_cast<float>(a[k].real());
      ei[k] = static_cast<float>(a[k].imag());
    }
    for (int p = 0; p < parts; p++) {
      const int at = (newest + p) % parts;
      step_way(way.r(p), way.i(p), unsure.data() + static_cast<size_t>(p) * kBins, x.r(at), x.i(at),
               xx.data() + static_cast<size_t>(at) * kBins, er.data(), ei.data(), missed.data());
    }
    // Each partition is a hop of filter; the step spreads it over the whole transform. Two are cut
    // back each hop, side by side in one transform (one as its real part, one as its imaginary).
    const int p0 = next_cut, p1 = (next_cut + 1) % parts;
    next_cut = (next_cut + 2) % parts;
    float *r0 = way.r(p0), *i0 = way.i(p0), *r1 = way.r(p1), *i1 = way.i(p1);
    for (size_t k = 0; k < kBins; k++) b[k] = {r0[k] - i1[k], i0[k] + r1[k]};
    for (size_t k = 1; k < kBins - 1; k++) b[kSize - k] = {r0[k] + i1[k], r1[k] - i0[k]};
    b[0] = {r0[0], r1[0]};
    b[kBins - 1] = {r0[kBins - 1], r1[kBins - 1]};
    fft.transform(b, true);
    std::fill(b.begin() + kHop, b.end(), C{});
    fft.transform(b, false);
    for (size_t k = 0; k < kBins; k++) {
      const C u = b[k], v = std::conj(b[(kSize - k) % kSize]);
      r0[k] = static_cast<float>(0.5 * (u.real() + v.real()));
      i0[k] = static_cast<float>(0.5 * (u.imag() + v.imag()));
      r1[k] = static_cast<float>(0.5 * (u.imag() - v.imag()));
      i1[k] = static_cast<float>(0.5 * (v.real() - u.real()));
    }
    double power = 0;
    for (size_t k = 0; k < way.re.size(); k++)
      power += static_cast<double>(way.re[k] * way.re[k] + way.im[k] * way.im[k]);
    coupling = power / kBins;
  }
};

EchoCanceller::EchoCanceller(const EchoSettings& settings)
    : impl_(std::make_unique<Impl>(settings)) {}
EchoCanceller::~EchoCanceller() = default;

void EchoCanceller::played(const float* mono, int n) { impl_->take_played(mono, n); }

int EchoCanceller::heard(const float* mic, int n, float* out) {
  Impl& s = *impl_;
  int given = 0;
  for (int i = 0; i < n; i++) {
    s.mic[s.filled++] = mic[i];
    if (s.filled < kHop) continue;
    s.filled = 0;
    s.hop(out + given);
    given += kHop;
  }
  return given;
}

float EchoCanceller::coupling_db() const {
  return impl_->trust > 0 ? static_cast<float>(db10(impl_->coupling + 1e-12)) : -120.0f;
}

float EchoCanceller::removed_db() const {
  const Impl& s = *impl_;
  if (s.power_mic <= 1e-12) return 0;
  return static_cast<float>(-db10((s.power_out + 1e-12) / s.power_mic));
}

void EchoCanceller::reset() { impl_->clear(); }

}  // namespace ge::audio
