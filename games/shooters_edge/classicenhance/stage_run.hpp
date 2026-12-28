// WHAT A STAGE OF THE PIPELINE RUNS WITH (pipeline.cpp and the files its stages are split into):
// its resume journal, its reports to whoever watches, and a picture written whole. Not for use
// outside the pipeline.
//
// ge:summary A pipeline stage's resume journal, its reports and its pictures' writing
// ge:keywords pipeline stage journal resume partial reports progress cancel save_png
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>

#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"

namespace ge::classicenhance {

inline bool save_png(const std::filesystem::path& path, const assets::Image& img) {
  return classic::write_whole(path, lab::encode_png({img.width, img.height, img.rgba}));
}

// A STAGE'S RESUME JOURNAL, <dir>/<stage>.partial: its key on the first line, then one line an
// item finished ("<name>\t<what the stage keeps of it>"), appended as each item's files are
// written. A stage cut off (cancelled, killed, a failure) and run again with the same key skips
// every item the journal holds and takes its kept line instead of redoing the work; a changed key
// or --force starts the stage over. The journal goes once the stage's record is written.
struct Journal {
  std::filesystem::path path;
  std::map<std::string, std::string> done;
  std::ofstream out;

  void open(const std::filesystem::path& dir, const char* stage, const std::string& key,
            bool force) {
    path = dir / (std::string(stage) + ".partial");
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (!force) {
      std::ifstream in(path);
      std::string line;
      if (std::getline(in, line) && line == "key " + key) {
        while (std::getline(in, line)) {
          const size_t tab = line.find('\t');
          if (tab != std::string::npos) done[line.substr(0, tab)] = line.substr(tab + 1);
        }
      }
    }
    out.open(path, std::ios::trunc);
    out << "key " << key << "\n";
    for (const auto& [name, kept] : done) out << name << "\t" << kept << "\n";
    out.flush();
  }
  void finish() {
    out.close();
    std::error_code ec;
    std::filesystem::remove(path, ec);
  }
};

// The run's reports: a stage starting with its item count, and each item done. `item` is false
// once the run has been asked to stop, with the reason in `*error`. `resumed(name)` is the kept
// line of an item an earlier cut-off run of this stage finished (the journal above), else null;
// `keep(name, line)` journals an item once its files are written.
struct Reports {
  const RunOptions& o;
  Stage stage;
  Journal* journal = nullptr;
  uint32_t total = 0, done = 0, skipped = 0;

  const std::string* resumed(const std::string& name) {
    if (journal == nullptr) return nullptr;
    const auto it = journal->done.find(name);
    if (it == journal->done.end()) return nullptr;
    skipped++;
    return &it->second;
  }
  // Whether a run cut off before made `name`, asked without counting it as taken over.
  bool made(const std::string& name) const {
    return journal != nullptr && journal->done.count(name) != 0;
  }
  void keep(const std::string& name, const std::string& line) {
    if (journal == nullptr || !journal->out) return;
    journal->out << name << "\t" << line << "\n";
    journal->out.flush();
  }

  void started(size_t items) {
    total = uint32_t(items);
    if (o.progress) o.progress({Progress::Kind::started, stage, 0, total, {}, nullptr, nullptr});
  }
  bool item(const std::string& name, std::string* error, const assets::Image* before = nullptr,
            const assets::Image* after = nullptr) {
    done++;
    if (o.progress) o.progress({Progress::Kind::item, stage, done, total, name, before, after});
    return !cancelled(error);
  }
  // Whether the run was given up, with the reason in `*error`.
  bool cancelled(std::string* error) const {
    if (!o.leg.given_up()) return false;
    *error = "cancelled";
    return true;
  }
};

}  // namespace ge::classicenhance
