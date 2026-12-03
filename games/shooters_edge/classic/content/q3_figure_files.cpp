// A Quake III figure opened from a game's files (q3_figure_files.hpp).
//
// ge:summary The Quake III figure opener: the names tried, the models' levels, the all-or-nothing
// ge:keywords q3 q3-figure open_q3_figure open_q3_model skin-file-names head-file-names default
// ge:skill classic morph
// ge:test tests/classic_content_q3_figure_files_test.cpp
#include "shooters_edge/classic/content/q3_figure_files.hpp"

#include <array>
#include <initializer_list>
#include <span>
#include <utility>

#include "morph/read.hpp"
#include "morph/tags.hpp"

namespace ge::classic::content {

namespace {

constexpr std::string_view kPlayers = "models/players/";
constexpr int kLevels = 3;

bool held(const SearchPath& files, const std::string& name) {
  std::vector<uint8_t> store;
  return !find_file(files, name, store).empty();
}

std::string text_of(const SearchPath& files, const std::string& name) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, name, store);
  return {bytes.begin(), bytes.end()};
}

// What a file's name ends in before its ending: the skin's name, or in a team game the side's.
std::string_view side_word(Q3Side side) {
  return side == Q3Side::red ? "red" : side == Q3Side::blue ? "blue" : "default";
}

std::string joined(std::initializer_list<std::string_view> parts) {
  std::string out;
  for (const std::string_view part : parts) out.append(part);
  return out;
}

// The first of `names` the files hold; empty when none.
std::string first_held(const SearchPath& files, const std::vector<std::string>& names) {
  for (const std::string& name : names) {
    if (held(files, name)) return name;
  }
  return {};
}

// A part's skin file read from the first of `names` the files hold.
bool open_skin(const SearchPath& files, const std::vector<std::string>& names,
               std::string_view part, morph::SkinFile& out, std::string& error) {
  const std::string name = first_held(files, names);
  if (!name.empty()) out = morph::read_skin_file(text_of(files, name));
  if (!name.empty() && !out.pairs.empty()) return true;
  error = name.empty() ? joined({"the ", part, "'s skin file is not in the files (",
                                 names.empty() ? std::string_view() : names.back(), ")"})
                       : joined({name, " pairs no surface with a material"});
  return false;
}

// The first of `names` that opens as a model; a file that is there but damaged is passed over
// as a missing one is, its fault kept for the refusal.
bool open_first(const SearchPath& files, std::initializer_list<std::string> names, Q3Model& out,
                std::string& error) {
  std::string fault;
  for (const std::string& name : names) {
    if (open_q3_model(files, name, out, error)) return true;
    if (!error.empty()) fault = error;
  }
  error = !fault.empty() ? fault : joined({*(names.end() - 1), " is not in the files"});
  return false;
}

}  // namespace

bool open_q3_model(const SearchPath& files, const std::string& name, Q3Model& out,
                   std::string& error) {
  out.levels.clear();
  error.clear();
  const size_t dot = name.rfind('.');
  const std::string stem = name.substr(0, dot);
  for (int level = 0; level < kLevels; ++level) {
    const std::string file = level == 0 ? name : stem + "_" + std::to_string(level) + ".md3";
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, file, store);
    if (bytes.empty()) break;
    morph::Model model;
    if (!morph::read_model(bytes, file, &model, &error)) {
      out.levels.clear();
      return false;
    }
    out.levels.push_back(std::move(model));
  }
  return !out.levels.empty();
}

std::vector<std::string> q3_skin_file_names(const Q3FigureAsk& ask, std::string_view part) {
  std::vector<std::string> names;
  const std::string_view side = side_word(ask.side);
  for (const std::string_view folder : {std::string_view(), std::string_view("characters/")}) {
    const std::string stem = joined({kPlayers, folder, ask.model, "/", part, "_"});
    names.push_back(joined({stem, ask.skin, "_", side, ".skin"}));
    names.push_back(joined({stem, ask.side == Q3Side::none ? ask.skin : side, ".skin"}));
  }
  return names;
}

std::vector<std::string> q3_head_file_names(const Q3FigureAsk& ask, std::string_view what,
                                            std::string_view ending) {
  std::vector<std::string> names;
  std::string_view head = ask.head_model.empty() ? ask.model : ask.head_model;
  const bool shared = !head.empty() && head.front() == '*';
  if (shared) head.remove_prefix(1);
  const std::string_view side = side_word(ask.side);
  for (const std::string_view folder : {std::string_view(), std::string_view("heads/")}) {
    if (shared && folder.empty()) continue;
    const std::string stem = joined({kPlayers, folder, head, "/"});
    names.push_back(joined({stem, ask.head_skin, "/", what, "_", side, ".", ending}));
    names.push_back(
        joined({stem, what, "_", ask.side == Q3Side::none ? ask.head_skin : side, ".", ending}));
  }
  return names;
}

bool open_q3_anim_table(const SearchPath& files, std::string_view model, Q3AnimTable& out,
                        std::string& error) {
  for (const std::string_view folder : {std::string_view(), std::string_view("characters/")}) {
    const std::string table = joined({kPlayers, folder, model, "/animation.cfg"});
    std::string why;
    if (held(files, table) && read_q3_anim_table(text_of(files, table), &out, &why)) return true;
    error = why.empty() ? joined({table, " is not in the files"}) : joined({table, ": ", why});
  }
  return false;
}

bool open_q3_figure(const SearchPath& files, const Q3FigureAsk& ask, Q3FigureFiles& out,
                    std::string& error) {
  out = {};
  for (const auto& [file, part] :
       {std::pair<std::string_view, Q3Model*>{"lower.md3", &out.legs}, {"upper.md3", &out.torso}}) {
    if (!open_first(files,
                    {joined({kPlayers, ask.model, "/", file}),
                     joined({kPlayers, "characters/", ask.model, "/", file})},
                    *part, error)) {
      return false;
    }
  }
  // The head: a shared one by its own name, else the one beside a body, then a shared one of
  // the name asked for.
  const std::string_view head = ask.head_model.empty() ? ask.model : ask.head_model;
  const bool shared = !head.empty() && head.front() == '*';
  const std::string_view own = shared ? head.substr(1) : std::string_view(ask.head_model);
  const std::string among = joined({kPlayers, "heads/", own, "/", own, ".md3"});
  if (shared
          ? !open_first(files, {among}, out.head, error)
          : !open_first(files, {joined({kPlayers, head, "/head.md3"}), among}, out.head, error)) {
    return false;
  }

  if (!open_skin(files, q3_skin_file_names(ask, "lower"), "legs", out.legs_skin, error) ||
      !open_skin(files, q3_skin_file_names(ask, "upper"), "torso", out.torso_skin, error) ||
      !open_skin(files, q3_head_file_names(ask, "head", "skin"), "head", out.head_skin, error)) {
    return false;
  }

  if (!open_q3_anim_table(files, ask.model, out.table, error)) return false;
  error.clear();

  out.icon = first_held(files, q3_head_file_names(ask, "icon", "skin"));
  if (out.icon.empty()) out.icon = first_held(files, q3_head_file_names(ask, "icon", "tga"));
  if (out.icon.empty()) {
    error = joined({"the head's icon is not in the files (",
                    q3_head_file_names(ask, "icon", "tga").back(), ")"});
    return false;
  }
  out.flag_clips = morph::tag_index(out.torso.levels[0], "tag_flag") >= 0;
  return true;
}

bool open_q3_figure_or_default(const SearchPath& files, const Q3FigureAsk& ask, Q3FigureFiles& out,
                               bool* stood_in, std::string& error) {
  if (stood_in != nullptr) *stood_in = false;
  if (open_q3_figure(files, ask, out, error)) return true;
  const std::string first = error;
  // The default figure: in a team game it keeps the skin asked for, on both parts.
  Q3FigureAsk fallback;
  fallback.head_model = fallback.model;
  fallback.side = ask.side;
  if (ask.side != Q3Side::none) fallback.skin = fallback.head_skin = ask.skin;
  if (stood_in != nullptr) *stood_in = true;
  if (open_q3_figure(files, fallback, out, error)) return true;
  error = "the figure asked for did not open (" + first + "), nor did the default (" + error + ")";
  return false;
}

}  // namespace ge::classic::content
