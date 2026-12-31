// `ge shader`: a shader's features and sizes from the command line (engine/shader; skill: gpu,
// § Features). The files are RESOLVED shaders, the `<name>.wgsl` the build writes beside each
// generated `<name>.wgsl.hpp` under build/<preset>/gen (its #include lines expanded, its comments
// gone, its directives kept).
//
//   ge shader sizes [<file.wgsl>...] [--dir=<dir>] [--top=N]
//                                   every shader, set and entry point: the functions and the
//                                   bytes of text the entry reaches, against its #budget; an
//                                   entry past its budget is an error. No files: every resolved
//                                   shader under --dir (default build/debug/gen)
//   ge shader cut <file.wgsl> [--set=<name> | --features=a,b=2] [--entries=vs,fs] [--out=<file>]
//                                   the text a cut gives: the blocks of a set (or of the features
//                                   named) kept, the rest gone; with --entries, only what those
//                                   entry points reach
//   ge shader check <file.wgsl> --tint=<tint> [--out=<dir>]
//                                   what `make shaders-check` runs a shader: every set the
//                                   shader declares is cut and compiled by Tint entry by entry,
//                                   whole and pruned to the entry, and held to its budgets
//
// ge:summary ge shader: sizes per set and entry against budgets, the text of a cut, the Tint check
// ge:keywords cli ge shader sizes cut check tint budget feature set entry reach bytes functions
// ge:keywords shaders-check resolved wgsl pruned
// ge:skill agent-interface gpu
// ge:test tests/cli_shader_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "cli/ge/finding.hpp"

namespace ge::cli {

// `dir` is used when `files` is empty; `top` rows are printed (0: all), the largest first.
Outcome run_shader_sizes(const std::filesystem::path& repo, const std::vector<std::string>& files,
                         const std::string& dir, int top);

struct ShaderCutOptions {
  std::string file;
  std::string set;       // a declared set's name
  std::string features;  // or the features themselves, comma-separated
  std::string entries;   // comma-separated entry points to prune to
  std::string out;       // write here instead of printing
};
Outcome run_shader_cut(const std::filesystem::path& repo, const ShaderCutOptions& options);

Outcome run_shader_check(const std::filesystem::path& repo, const std::string& file,
                         const std::string& tint, const std::string& out_dir);

}  // namespace ge::cli
