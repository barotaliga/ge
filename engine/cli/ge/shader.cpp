// The three `ge shader` commands over engine/shader: the table of sizes, the text of a cut, and
// the per-set compile `make shaders-check` runs.
//
// ge:summary ge shader's commands: the size table and its budgets, a cut's text, the Tint run
// ge:keywords cli ge shader sizes cut check tint budget table resolved wgsl spirv msl
// ge:skill agent-interface gpu
// ge:test tests/cli_shader_test.cpp
#include "cli/ge/shader.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "cli/ge/json.hpp"
#include "shader/features.hpp"
#include "shader/reach.hpp"

namespace ge::cli {

namespace {

std::vector<std::string> split_commas(const std::string& list) {
  std::vector<std::string> out;
  size_t pos = 0;
  while (pos <= list.size() && !list.empty()) {
    size_t end = list.find(',', pos);
    if (end == std::string::npos) end = list.size();
    if (end > pos) out.push_back(list.substr(pos, end - pos));
    pos = end + 1;
  }
  return out;
}

std::vector<std::string_view> views(const std::vector<std::string>& list) {
  return {list.begin(), list.end()};
}

fs::path in_repo(const fs::path& repo, const std::string& file) {
  const fs::path p(file);
  return p.is_absolute() ? p : repo / p;
}

std::string shader_name(const fs::path& file) { return file.stem().string(); }

constexpr std::string_view kNextFeatures =
    "fix the shader's directive lines; skill: gpu, § Features (engine/shader/features.hpp "
    "lists them)";

// A shader's directive faults as findings at their lines. False when there were any.
bool report_faults(const std::vector<shader::Fault>& faults, const std::string& where, Outcome& o) {
  for (const shader::Fault& f : faults) {
    o.findings.push_back({Severity::error, f.what,
                          f.line ? where + ":" + std::to_string(f.line) : where,
                          std::string(kNextFeatures)});
  }
  return faults.empty();
}

struct EntryRow {
  std::string file, shader, set, entry, stage;
  size_t functions = 0, bindings = 0, bytes = 0, budget = 0, set_bytes = 0;
};

// One shader's rows, its faults and its budget overruns as findings.
void measure(const fs::path& repo, const fs::path& file, std::vector<EntryRow>& rows,
             std::string& json, Outcome& o) {
  const std::string where = rel_path(repo, file);
  const std::optional<std::string> text = read_text(file);
  if (!text) {
    o.findings.push_back({Severity::error, "cannot read the shader " + where, where,
                          "pass a resolved shader: build first (ge build), then a "
                          "build/<preset>/gen/**/<name>.wgsl"});
    return;
  }
  const shader::Declared d = shader::declared(*text);
  report_faults(d.faults, where, o);
  std::vector<std::string> set_objects;
  for (const shader::ShaderSet& set : shader::sets_of(d)) {
    const shader::Cut made = shader::cut(*text, set.features);
    const shader::Module module = shader::parse_module(made.text);
    for (const std::string& fault : module.faults) {
      o.findings.push_back({Severity::warn, fault + "; what its entries reach is not known past it",
                            where,
                            "write the declaration in the form the reader splits "
                            "(engine/shader/reach.hpp)"});
    }
    std::vector<std::string> entry_objects;
    for (const shader::EntryPoint& ep : shader::entry_points(module)) {
      const shader::Reach r = shader::reach(made.text, module, ep.name);
      EntryRow row;
      row.file = where;
      row.shader = shader_name(file);
      row.set = set.name;
      row.entry = ep.name;
      row.stage = std::string(shader::stage_name(ep.stage));
      row.functions = r.functions.size();
      row.bindings = r.bindings.size();
      row.bytes = r.bytes;
      row.budget = shader::budget_of(d, set.name, ep.name);
      row.set_bytes = made.text.size();
      if (row.bytes > row.budget) {
        o.findings.push_back(
            {Severity::error,
             "the entry point " + ep.name + (set.name.empty() ? "" : " of the set " + set.name) +
                 " reaches " + std::to_string(row.bytes) + " bytes of shader text, past its " +
                 "budget of " + std::to_string(row.budget),
             where,
             "move what only another look or game draws into a #if block or behind another "
             "entry point (ge shader cut " +
                 where + " --entries=" + ep.name +
                 " prints what it reaches); raising the #budget is a decision to state in the "
                 "PR"});
      }
      std::vector<std::string> bindings;
      bindings.reserve(r.bindings.size());
      for (const shader::Binding& b : r.bindings)
        bindings.push_back(json_obj({{"name", json_str(b.name)},
                                     {"group", std::to_string(b.group)},
                                     {"binding", std::to_string(b.binding)}}));
      entry_objects.push_back(json_obj({{"entry", json_str(ep.name)},
                                        {"stage", json_str(row.stage)},
                                        {"bytes", std::to_string(row.bytes)},
                                        {"budget", std::to_string(row.budget)},
                                        {"functions", json_strs(r.functions)},
                                        {"bindings", json_arr(bindings)},
                                        {"overrides", json_strs(r.overrides)}}));
      rows.push_back(std::move(row));
    }
    set_objects.push_back(json_obj({{"set", json_str(set.name)},
                                    {"features", json_strs(set.features)},
                                    {"bytes", std::to_string(made.text.size())},
                                    {"entries", json_arr(entry_objects)}}));
  }
  json = json_obj({{"file", json_str(where)},
                   {"shader", json_str(shader_name(file))},
                   {"bytes", std::to_string(text->size())},
                   {"sets", json_arr(set_objects)}});
}

// Every resolved shader under `dir`: a <name>.wgsl with its generated <name>.wgsl.hpp beside it.
std::vector<fs::path> resolved_under(const fs::path& dir) {
  std::vector<fs::path> out;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    const fs::path& p = it->path();
    if (p.extension() == ".wgsl" && fs::exists(p.string() + ".hpp")) out.push_back(p);
  }
  std::sort(out.begin(), out.end());
  return out;
}

struct Ran {
  int code;
  std::string output;
};

// Runs `command`, its stdout and stderr captured through `scratch`.
Ran run_captured(const std::string& command, const fs::path& scratch) {
  const std::string line = command + " > \"" + scratch.string() + "\" 2>&1";
#ifdef _WIN32
  int code = std::system(("\"" + line + "\"").c_str());
#else
  int code = std::system(line.c_str());
  if (code != -1) code = WEXITSTATUS(code);
#endif
  Ran r{code, read_text(scratch).value_or("")};
  std::error_code ec;
  fs::remove(scratch, ec);
  return r;
}

}  // namespace

Outcome run_shader_sizes(const fs::path& repo, const std::vector<std::string>& files,
                         const std::string& dir, int top) {
  Outcome o;
  std::vector<fs::path> paths;
  paths.reserve(files.size());
  for (const std::string& f : files) paths.push_back(in_repo(repo, f));
  if (paths.empty()) {
    const fs::path root = in_repo(repo, dir.empty() ? "build/debug/gen" : dir);
    paths = resolved_under(root);
    if (paths.empty()) {
      o.findings.push_back({Severity::error, "no resolved shader under " + rel_path(repo, root),
                            rel_path(repo, root),
                            "build first (ge build, or make build), or name the directory with "
                            "--dir=build/<preset>/gen"});
      return o;
    }
  }
  std::vector<EntryRow> rows;
  std::vector<std::string> shaders;
  for (const fs::path& p : paths) {
    std::string json;
    measure(repo, p, rows, json, o);
    if (!json.empty()) shaders.push_back(std::move(json));
  }
  o.result = json_obj({{"shaders", json_arr(shaders)}});
  std::vector<const EntryRow*> order;
  order.reserve(rows.size());
  for (const EntryRow& r : rows) order.push_back(&r);
  std::stable_sort(order.begin(), order.end(),
                   [](const EntryRow* a, const EntryRow* b) { return a->bytes > b->bytes; });
  const size_t shown = top > 0 ? std::min(order.size(), static_cast<size_t>(top)) : order.size();
  std::string text = "  reached   budget   set bytes  fns  binds  shader [set] entry\n";
  size_t most = 0;
  for (size_t i = 0; i < order.size(); ++i) {
    const EntryRow& r = *order[i];
    most = std::max(most, r.bytes);
    if (i >= shown) continue;
    char line[160];
    const std::string budget = std::to_string(r.budget);
    std::snprintf(line, sizeof line, "%9zu %8s %11zu %4zu %6zu  ", r.bytes, budget.c_str(),
                  r.set_bytes, r.functions, r.bindings);
    text += line + r.shader + (r.set.empty() ? "" : " [" + r.set + "]") + " " + r.entry + " (" +
            r.stage + ")\n";
  }
  if (shown < order.size())
    text +=
        "  ... " + std::to_string(order.size() - shown) + " smaller entries (--top=0 lists all)\n";
  o.text = text;
  o.summary = std::to_string(shaders.size()) + " shaders, " + std::to_string(rows.size()) +
              " entry points; the largest reaches " + std::to_string(most) + " bytes";
  return o;
}

Outcome run_shader_cut(const fs::path& repo, const ShaderCutOptions& options) {
  Outcome o;
  const fs::path file = in_repo(repo, options.file);
  const std::string where = rel_path(repo, file);
  const std::optional<std::string> text = read_text(file);
  if (!text) {
    o.findings.push_back({Severity::error, "cannot read the shader " + where, where,
                          "pass a resolved shader, build/<preset>/gen/**/<name>.wgsl"});
    return o;
  }
  std::vector<std::string> features = split_commas(options.features);
  if (!options.set.empty()) {
    const shader::Declared d = shader::declared(*text);
    const auto it = std::find_if(d.sets.begin(), d.sets.end(),
                                 [&](const shader::ShaderSet& s) { return s.name == options.set; });
    if (it == d.sets.end()) {
      std::string names;
      for (const shader::ShaderSet& s : d.sets) names += (names.empty() ? "" : ", ") + s.name;
      o.findings.push_back({Severity::error, "the shader declares no set '" + options.set + "'",
                            where,
                            names.empty() ? "it declares no #set at all: name features with "
                                            "--features=a,b"
                                          : "its sets are: " + names});
      return o;
    }
    features = it->features;
  }
  shader::Cut made = shader::cut(*text, features);
  if (!report_faults(made.faults, where, o)) return o;
  const std::vector<std::string> entries = split_commas(options.entries);
  if (!entries.empty()) {
    const shader::Module module = shader::parse_module(made.text);
    for (const std::string& e : entries) {
      if (!shader::reach(made.text, module, e).found) {
        o.findings.push_back({Severity::error, "the cut text has no function '" + e + "'", where,
                              "ge shader sizes " + where + " lists its entry points"});
        return o;
      }
    }
    const std::vector<std::string_view> list = views(entries);
    made.text = shader::pruned(made.text, std::span<const std::string_view>(list));
  }
  o.result = json_obj({{"features", json_strs(features)},
                       {"entries", json_strs(entries)},
                       {"bytes", std::to_string(made.text.size())},
                       {"text", json_str(made.text)}});
  o.summary = std::to_string(made.text.size()) + " bytes of " + std::to_string(text->size());
  if (options.out.empty()) {
    o.text = made.text;
    return o;
  }
  std::string error;
  const fs::path out = in_repo(repo, options.out);
  if (!write_text(out, made.text, error)) {
    o.findings.push_back({Severity::error, error, rel_path(repo, out), "name a writable --out"});
    return o;
  }
  o.written.push_back(rel_path(repo, out));
  return o;
}

Outcome run_shader_check(const fs::path& repo, const std::string& file_arg, const std::string& tint,
                         const std::string& out_dir) {
  Outcome o;
  const fs::path file = in_repo(repo, file_arg);
  const std::string where = rel_path(repo, file);
  const std::optional<std::string> text = read_text(file);
  if (!text) {
    o.findings.push_back({Severity::error, "cannot read the shader " + where, where,
                          "pass a resolved shader, build/<preset>/gen/**/<name>.wgsl"});
    return o;
  }
  const fs::path out =
      out_dir.empty() ? fs::path(file.string() + ".check") : in_repo(repo, out_dir);
  std::error_code ec;
  fs::create_directories(out, ec);
  const fs::path scratch = out / "tint.out";
  // The writers this Tint was built with are on its --format line: SPIR-V where it has that
  // writer, MSL where it has only Metal's (a Mac's archive).
  const Ran help = run_captured("\"" + tint + "\" --help", scratch);
  const size_t format_at = help.output.find("--format <");
  if (format_at == std::string::npos) {
    o.findings.push_back({Severity::error, "'" + tint + "' did not answer --help like Tint", tint,
                          "pass the build's Tint with --tint (GE_TINT in the CMake cache)"});
    return o;
  }
  const std::string formats =
      help.output.substr(format_at, help.output.find('>', format_at) - format_at);
  const std::string format = formats.find("spirv") != std::string::npos ? "spirv" : "msl";

  const shader::Declared d = shader::declared(*text);
  if (!report_faults(d.faults, where, o)) return o;
  size_t compiled = 0;
  for (const shader::ShaderSet& set : shader::sets_of(d)) {
    const shader::Cut made = shader::cut(*text, set.features);
    const std::string of_set = set.name.empty() ? "" : " in the set '" + set.name + "'";
    if (!report_faults(made.faults, where, o)) continue;
    const std::string base = shader_name(file) + (set.name.empty() ? "" : "." + set.name);
    const fs::path whole = out / (base + ".wgsl");
    std::string error;
    if (!write_text(whole, made.text, error)) {
      o.findings.push_back(
          {Severity::error, error, rel_path(repo, whole), "name a writable --out"});
      return o;
    }
    const shader::Module module = shader::parse_module(made.text);
    const std::vector<shader::EntryPoint> entries = shader::entry_points(module);
    if (entries.empty()) {
      o.findings.push_back({Severity::error,
                            "the shader has no @vertex, @fragment or @compute entry point" + of_set,
                            where,
                            "add one, keep one outside the #if blocks, or stop embedding "
                            "the file; skill: gpu, § Shaders"});
      continue;
    }
    bool whole_fails = false;
    for (const shader::EntryPoint& ep : entries) {
      if (whole_fails) break;  // one error in the set's text fails every entry alike: say it once
      const std::string_view one[] = {ep.name};
      const fs::path cut_file = out / (base + "." + ep.name + ".wgsl");
      if (!write_text(cut_file, shader::pruned(made.text, one), error)) {
        o.findings.push_back(
            {Severity::error, error, rel_path(repo, cut_file), "name a writable --out"});
        return o;
      }
      // The whole text first (an error anywhere in the set shows), then the entry's own text
      // (what a pipeline pruned to it hands the GPU's compiler).
      for (const fs::path* source : {&whole, &cut_file}) {
        const std::string path = source->string();
        std::string command = "\"";
        for (const std::string_view piece :
             {std::string_view(tint), std::string_view("\" --format "), std::string_view(format),
              std::string_view(" --ep "), std::string_view(ep.name), std::string_view(" -o \""),
              std::string_view(path), std::string_view("."), std::string_view(ep.name),
              std::string_view("."), std::string_view(format), std::string_view("\" \""),
              std::string_view(path), std::string_view("\"")})
          command += piece;
        const Ran ran = run_captured(command, scratch);
        ++compiled;
        if (ran.code == 0) continue;
        const bool is_whole = source == &whole;
        whole_fails = is_whole;
        o.findings.push_back(
            {Severity::error,
             "the entry point " + ep.name + of_set + " does not compile" +
                 (is_whole ? "" : " once pruned to what it reaches") + ":\n" + ran.output,
             rel_path(repo, *source),
             is_whole ? "the line numbers are that file's (the resolved shader cut to the set); "
                        "fix the source .wgsl; skill: gpu"
                      : "the whole text compiled, so the pruning cut a declaration it needs: "
                        "report it with this file (engine/shader/reach.hpp), and until it is "
                        "fixed make the module without ShaderCut::entries"});
        break;
      }
    }
  }
  std::vector<EntryRow> rows;
  std::string json;
  Outcome sizes;
  measure(repo, file, rows, json, sizes);
  for (Finding& f : sizes.findings)
    if (f.severity == Severity::error && f.what.find("budget") != std::string::npos)
      o.findings.push_back(std::move(f));
  o.result = json_obj({{"format", json_str(format)}, {"compiles", std::to_string(compiled)}});
  o.summary = where + ": " + std::to_string(compiled) + " compiles to " + format;
  return o;
}

}  // namespace ge::cli
