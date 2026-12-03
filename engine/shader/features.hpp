// A SHADER'S FEATURES: blocks of its text kept or dropped before anything compiles it. A shader
// that serves several looks or several games names what varies as FEATURES, wraps each one's code
// in a block, and a pipeline's module is made from the text with only its own features' blocks in
// it. A dropped block is gone from the text, not folded by a constant: the GPU's own compiler
// never sees it, so a feature another game added costs this one nothing (no parse, no layout, no
// fault of a compiler in code it would not have run). A block can hold anything a line can:
// functions, bindings, struct fields, one statement.
//
// THE DIRECTIVES, each on a line of its own that starts with '#' (WGSL has no '#', and the embed
// step keeps these lines: cmake/WgslEmbed.cmake):
//
//   #feature fog lightmaps            names this shader knows (a name is on or off)
//   #value taps = 4                   a named number with its default; where the line stands the
//                                     cut text gets `const taps = 4;` (or the value asked for)
//   #if fog && !lightmaps             keep the lines to the matching #elif, #else or #endif when
//   #elif taps >= 8                   the expression holds: names, numbers, ! && || ( ) and
//   #else                             == != < <= > >=; a feature reads 1 when on, 0 when off
//   #endif
//   #set lit = fog taps=8             a SET this shader ships, by name: the features on and the
//                                     values changed. `make shaders-check` compiles every set a
//                                     shader declares, entry by entry; a shader with none has one
//                                     set, the empty one (every feature off, every default)
//   #budget fs_main 12000             the most bytes of text an entry may reach (reach.hpp):
//   #budget lit:fs_main 20000         `<entry>`, `<set>:<entry>`, `<set>:*` or `*`; the most
//                                     exact line wins, and an entry no line covers is held to
//                                     kDefaultBudgetBytes. Held by `make shaders-check`
//
// A feature is asked for by its name ("fog") and a value by "name=number" ("taps=8"). Asking for
// a name the shader never declared is a fault, as is an `#if` on one: a misspelt feature fails
// instead of silently drawing the other look.
//
// ge:summary Shader features: #feature, #value, #if blocks, #set and #budget lines, the cut text
// ge:keywords shader wgsl feature features variant permutation preprocessor directive cut
// ge:keywords declared has_directives set_key shader-set budget conditional-block dead-code
// ge:keywords per-feature strip drop specialise specialize
// ge:skill gpu
// ge:test tests/shader_features_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::shader {

// One mistake in a shader's directives, or in what was asked of it.
struct Fault {
  uint32_t line = 0;  // 1-based, in the text given; 0 when it is about the request
  std::string what;   // what is wrong and what to write instead
};

// A set a shader ships: `#set <name> = <features and values>`.
struct ShaderSet {
  std::string name;
  std::vector<std::string> features;  // "fog", "taps=8"
};

// `#budget <who> <bytes>`: an empty `set` or `entry` stands for any.
struct Budget {
  std::string set;
  std::string entry;
  size_t bytes = 0;
  uint32_t line = 0;
};

struct Value {
  std::string name;
  std::string fallback;  // the default, as written
};

// Everything a shader's directives declare.
struct Declared {
  std::vector<std::string> features;
  std::vector<Value> values;
  std::vector<ShaderSet> sets;  // as declared; `sets_of` adds the empty set when there is none
  std::vector<Budget> budgets;
  std::vector<Fault> faults;
};

// Whether `text` has a directive line at all (a shader without one is handed on as it is).
bool has_directives(std::string_view text);

Declared declared(std::string_view text);

// The sets to build and check: the declared ones, or the one empty set (named "") when the
// shader declares none.
std::vector<ShaderSet> sets_of(const Declared& d);

// The budget of an entry no `#budget` line covers: every shader is held to it without writing
// one, so a shader grows past it only by a decision stated in its own text.
inline constexpr size_t kDefaultBudgetBytes = 64000;

// The budget in force for `entry` in `set`: the most exact `#budget` line, or the default.
size_t budget_of(const Declared& d, std::string_view set, std::string_view entry);

// `text` with every directive line gone and only the blocks `features` keep. With faults the
// text is still the best cut (a compile of it then fails near the mistake).
struct Cut {
  std::string text;
  std::vector<Fault> faults;
};
Cut cut(std::string_view text, std::span<const std::string_view> features);
Cut cut(std::string_view text, const std::vector<std::string>& features);

// A set's key for a label or a manifest: its features sorted and joined, "fog+taps=8"; "" for
// the empty set.
std::string set_key(std::span<const std::string_view> features);

}  // namespace ge::shader
