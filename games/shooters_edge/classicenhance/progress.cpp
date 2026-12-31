// The pipeline's board and job (progress.hpp).
//
// ge:summary The progress board's bookkeeping, the thumbnails, the time left, the job's thread
// ge:keywords classicenhance progress board thumbnail shrink eta job thread cancel
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_progress_test.cpp
#include "shooters_edge/classicenhance/progress.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>

#include "core/busy.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"

namespace ge::classicenhance {

namespace {

StageView* find_stage(std::vector<StageView>& stages, Stage s) {
  const auto at =
      std::find_if(stages.begin(), stages.end(), [s](const StageView& v) { return v.stage == s; });
  return at == stages.end() ? nullptr : &*at;
}

}  // namespace

const char* state_name(StageState s) {
  switch (s) {
    case StageState::waiting:
      return "waiting";
    case StageState::running:
      return "running";
    case StageState::skipped:
      return "skipped";
    case StageState::done:
      return "done";
    case StageState::failed:
      return "failed";
  }
  return "?";
}

std::string busy_words(Stage s, const std::string& whose) {
  const std::string of = whose.empty() ? " " : " " + whose + "'s ";
  switch (s) {
    case Stage::pack:
      return whose.empty() ? "Reading the pack" : "Reading" + of + "packs";
    case Stage::pictures:
      return "Upscaling" + of + "HUD";
    case Stage::textures:
      return "Upscaling" + of + "textures";
    case Stage::models:
      return "Upscaling" + of + "models";
    case Stage::sounds:
      return "Cleaning" + of + "sounds";
    case Stage::lightmaps:
      return "Relighting" + of + "maps";
  }
  return "Upscaling";
}

double BoardView::fraction() const {
  // Each stage that does work weighs alike; a skipped one is already there.
  double sum = 0;
  for (const StageView& s : stages) {
    if (s.state == StageState::done || s.state == StageState::skipped) {
      sum += 1;
    } else if (s.state == StageState::running && s.total > 0) {
      sum += double(s.done) / double(s.total);
    }
  }
  return stages.empty() ? 0.0 : std::max(share, sum / double(stages.size()));
}

assets::Image shrink(const assets::Image& image, int size) {
  const int longer = std::max(image.width, image.height);
  if (longer <= size || image.width <= 0 || image.height <= 0) return image;
  assets::Image out;
  out.width = std::max(1, image.width * size / longer);
  out.height = std::max(1, image.height * size / longer);
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 0);
  for (int y = 0; y < out.height; y++) {
    const int y0 = y * image.height / out.height, y1 = (y + 1) * image.height / out.height;
    for (int x = 0; x < out.width; x++) {
      const int x0 = x * image.width / out.width, x1 = (x + 1) * image.width / out.width;
      uint32_t sum[4] = {0, 0, 0, 0}, n = 0;
      for (int sy = y0; sy < std::max(y1, y0 + 1); sy++) {
        for (int sx = x0; sx < std::max(x1, x0 + 1); sx++) {
          const uint8_t* p = &image.rgba[(size_t(sy) * size_t(image.width) + size_t(sx)) * 4];
          for (int c = 0; c < 4; c++) sum[c] += p[c];
          n++;
        }
      }
      uint8_t* q = &out.rgba[(size_t(y) * size_t(out.width) + size_t(x)) * 4];
      for (int c = 0; c < 4; c++) q[c] = uint8_t((sum[c] + n / 2) / n);
    }
  }
  return out;
}

ProgressBoard::ProgressBoard() { ask({}); }

void ProgressBoard::ask(std::span<const Stage> only) {
  const std::lock_guard lock(mutex_);
  board_.stages.clear();
  for (const Stage s : kStages)
    if (only.empty() || std::find(only.begin(), only.end(), s) != only.end())
      board_.stages.push_back({s, StageState::waiting, 0, 0, {}, 0});
  stage_start_.assign(std::size(kStages), 0);
}

void ProgressBoard::on(const Progress& p, double now_s) {
  // The thumbnails are made before the lock and outside the pipeline's pictures' lifetime.
  Thumb thumb;
  const bool has_thumb = p.kind == Progress::Kind::item && p.before && p.after;
  if (has_thumb) thumb = {p.item, shrink(*p.before, kThumbSize), shrink(*p.after, kThumbSize)};
  const std::lock_guard lock(mutex_);
  if (!board_.started) {
    board_.started = true;
    t0_ = now_s;
  }
  board_.elapsed = now_s - t0_;
  StageView unseen;  // a stage not asked for: only its failure counts
  StageView* const on_board = find_stage(board_.stages, p.stage);
  StageView& s = on_board != nullptr ? *on_board : unseen;
  switch (p.kind) {
    case Progress::Kind::started:
      s.state = StageState::running;
      s.total = p.total;
      s.done = 0;
      stage_start_[size_t(p.stage)] = now_s;
      break;
    case Progress::Kind::item:
      s.state = StageState::running;
      s.done = p.done;
      s.item = p.item;
      break;
    case Progress::Kind::finished:
      s.state = StageState::done;
      s.done = p.done;
      s.item = p.item;
      break;
    case Progress::Kind::skipped:
      s.state = StageState::skipped;
      s.item = p.item;
      break;
    case Progress::Kind::failed:
      s.state = StageState::failed;
      s.item = p.item;
      board_.failed = true;
      board_.error = std::string(stage_name(p.stage)) + ": " + p.item;
      break;
  }
  if (s.state == StageState::running || p.kind == Progress::Kind::finished ||
      p.kind == Progress::Kind::failed) {
    s.seconds = now_s - stage_start_[size_t(p.stage)];
  }
  if (has_thumb) {
    board_.textures_done++;
    board_.recent.insert(board_.recent.begin(), std::move(thumb));
    if (board_.recent.size() > kRecent) board_.recent.resize(kRecent);
  }
  board_.finished = !board_.failed &&
                    std::all_of(board_.stages.begin(), board_.stages.end(), [](const StageView& v) {
                      return v.state == StageState::done || v.state == StageState::skipped;
                    });
  // The time left: the running stage at its own rate, a waiting stage at the last rate seen.
  board_.left = board_.finished ? 0.0 : -1.0;
  double rate = -1;  // seconds an item
  for (const StageView& v : board_.stages) {
    if ((v.state == StageState::running || v.state == StageState::done) && v.done > 0 &&
        v.seconds > 0) {
      rate = v.seconds / double(v.done);
    }
  }
  if (!board_.finished && !board_.failed && rate >= 0) {
    // A waiting stage's item count comes when it starts, so until then it adds nothing.
    double left = 0;
    for (const StageView& v : board_.stages) {
      if (v.state != StageState::running) continue;
      const double own = v.done > 0 && v.seconds > 0 ? v.seconds / double(v.done) : rate;
      left += own * double(v.total - std::min(v.done, v.total));
    }
    board_.left = left;
  }
}

BoardView ProgressBoard::view() const {
  const std::lock_guard lock(mutex_);
  return board_;
}

EnhanceJob::~EnhanceJob() {
  cancel();
  if (thread_.joinable()) thread_.join();
}

bool EnhanceJob::start(Source source, std::filesystem::path root, RunOptions opts) {
  if (running_.load() || thread_.joinable()) return false;
  source_ = std::move(source);
  return start_at("", std::move(root), std::move(opts));
}

void EnhanceJob::run(const std::string& path, const std::filesystem::path& root,
                     const RunOptions& opts) {
  // Listed in the console from here to the run's end, whatever way it ends.
  const auto behind = std::find_if(opts.only.begin(), opts.only.end(),
                                   [](Stage stage) { return stage != Stage::pack; });
  core::Busy busy(busy_words(behind == opts.only.end() ? Stage::pictures : *behind, opts.whose), 0);
  busy_ = &busy;
  RunReport report;
  std::string error;
  if (!path.empty() && !open_source(path, &source_, &error)) {
    Progress failed;
    failed.kind = Progress::Kind::failed;
    failed.item = error;
    opts.progress(failed);
  } else {
    run_pipeline(source_, root, opts, &report, &error);
  }
  const std::lock_guard lock(mutex_);
  report_ = std::move(report);
}

bool EnhanceJob::start_at(std::string path, std::filesystem::path root, RunOptions opts) {
  if (running_.load() || thread_.joinable()) return false;
  running_.store(true);
  opts.leg = job_.leg();
  board_.ask(opts.only);
  opts.progress = [this, whose = opts.whose](const Progress& p) {
    const double now =
        std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    board_.on(p, now);
    // The pack is read in a moment: the run is known by the stage behind it.
    if (p.kind == Progress::Kind::started && p.stage != Stage::pack)
      busy_->say(busy_words(p.stage, whose));
    busy_->share(view().fraction());
    const uint32_t bit = 1u << unsigned(p.stage);
    if (p.kind == Progress::Kind::finished) wrote_.fetch_or(bit);  // before `past_`, read after it
    if (p.kind == Progress::Kind::finished || p.kind == Progress::Kind::skipped)
      past_.fetch_or(bit);
  };
  thread_ = std::thread(
      [this, path = std::move(path), root = std::move(root), opts = std::move(opts)]() mutable {
        core::give_way();
        run(path, root, opts);
        running_.store(false);
      });
  return true;
}

BoardView EnhanceJob::view() const {
  BoardView v = board_.view();
  v.share = job_.share();
  return v;
}

RunReport EnhanceJob::report() const {
  const std::lock_guard lock(mutex_);
  return report_;
}

}  // namespace ge::classicenhance
