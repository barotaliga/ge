// WHAT AN ENTRY POINT REACHES in a shader's text: the functions it calls, the structs, constants
// and bindings those use, and how many bytes of text that is. A pipeline is one or two entry
// points of a module, and a GPU's compiler is handed what they reach, so this is the measure of
// what a pipeline costs to build and the check that a look draws with its own code only: a test
// walks from an entry and fails on a function or a binding that belongs to another look, and
// `ge shader sizes` holds every entry to its shader's `#budget` (features.hpp).
//
// `pruned` writes the text with only what some entries reach, so the module made for a pipeline
// holds nothing else: no function of another entry is parsed, checked or laid out for it.
//
// The text is read as declarations at module scope (fn, struct, const, override, var, alias, and
// the enable/requires/diagnostic/const_assert lines), each with the names it mentions. A name
// counts as a use wherever it stands except after a '.' and where it is itself being declared (a
// member, a parameter, a typed local), so a local that shares a global's name reaches that global
// too where it is used: the walk can only reach too much, never too little, and pruned text
// always compiles when the whole text did. The text has no directive lines left (`cut` it first).
//
// ALWAYS KEPT by `pruned`, reached or not: `override` declarations (a pipeline may set any
// override the module declares, by name, and setting one that is gone is an error), and the
// enable/requires/diagnostic/const_assert lines.
//
// ge:summary A shader's module-scope declarations, what an entry point reaches, the pruned text
// ge:keywords shader wgsl call-graph reach reachable entry-point declarations bindings overrides
// ge:keywords prune pruned dead-code strip bytes size budget parse_module tree-shake
// ge:skill gpu
// ge:test tests/shader_reach_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::shader {

enum class DeclKind : uint8_t {
  function,
  structure,
  constant,    // const
  overridden,  // override
  variable,    // var: a binding when it has @group and @binding, else a private
  alias,
  directive,  // enable, requires, diagnostic, const_assert: no name, always kept
};

enum class Stage : uint8_t { none, vertex, fragment, compute };

struct Declaration {
  DeclKind kind = DeclKind::directive;
  Stage stage = Stage::none;  // an entry point's
  std::string name;
  size_t begin = 0, end = 0;     // its bytes in the text, attributes included
  int group = -1, binding = -1;  // a binding's @group and @binding
  std::vector<uint32_t> uses;    // the declarations it mentions, as indices
};

struct Module {
  std::vector<Declaration> declarations;  // in the text's order
  std::vector<std::string> faults;        // text this reader could not split; reach is then unsure
};

Module parse_module(std::string_view text);

struct Binding {
  std::string name;
  int group = 0, binding = 0;
};

struct Reach {
  bool found = false;  // the entry exists
  Stage stage = Stage::none;
  std::vector<std::string>
      functions;                  // every function reached, the entry first, then by text order
  std::vector<Binding> bindings;  // the module-scope bindings read or written
  std::vector<std::string> overrides;  // the overrides read
  std::vector<std::string> names;      // every declaration reached, by text order
  size_t bytes = 0;                    // the text of those declarations
};

// What `entry` reaches in `text`.
Reach reach(std::string_view text, std::string_view entry);
Reach reach(std::string_view text, const Module& module, std::string_view entry);

// The entry points of `text`, in its order.
struct EntryPoint {
  std::string name;
  Stage stage = Stage::none;
};
std::vector<EntryPoint> entry_points(const Module& module);

// `text` with only what `entries` reach (and what is always kept, above), in the text's order.
// An entry that does not exist adds nothing.
std::string pruned(std::string_view text, std::span<const std::string_view> entries);

std::string_view stage_name(Stage s);

}  // namespace ge::shader
